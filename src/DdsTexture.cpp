#include "DdsTexture.h"

#include <dxgiformat.h>

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include "bcdec.h"

namespace
{
	struct PixelFormat
	{
		std::uint32_t size;
		std::uint32_t flags;
		char          code[4];
		std::uint32_t bits;
		std::uint32_t redMask;
		std::uint32_t greenMask;
		std::uint32_t blueMask;
		std::uint32_t alphaMask;
	};

	struct Header
	{
		char          mark[4];
		std::uint32_t size;
		std::uint32_t flags;
		std::uint32_t height;
		std::uint32_t width;
		std::uint32_t pitch;
		std::uint32_t depth;
		std::uint32_t levels;
		std::uint32_t reserved[11];
		PixelFormat   format;
		std::uint32_t caps[4];
		std::uint32_t reserved2;
	};
	static_assert(sizeof(Header) == 128);

	struct ExtendedHeader  // follows when the code of the format is "DX10"
	{
		DXGI_FORMAT   format;
		std::uint32_t dimension;
		std::uint32_t flags;
		std::uint32_t count;
		std::uint32_t flags2;
	};

	constexpr std::uint32_t kMaxSize = 16384;  // the limit of Direct3D 11
	constexpr std::uint32_t kBlock = 4;        // pixels on a side of a compressed block

	DXGI_FORMAT OldFormat(const PixelFormat& a_format)
	{
		const std::string_view code(a_format.code, 4);
		if (code == "DXT1") {
			return DXGI_FORMAT_BC1_UNORM;
		}
		if (code == "DXT2" || code == "DXT3") {
			return DXGI_FORMAT_BC2_UNORM;
		}
		if (code == "DXT4" || code == "DXT5") {
			return DXGI_FORMAT_BC3_UNORM;
		}
		if (a_format.bits == 32 && a_format.greenMask == 0x0000FF00) {
			if (a_format.redMask == 0x000000FF) {
				return DXGI_FORMAT_R8G8B8A8_UNORM;
			}
			if (a_format.redMask == 0x00FF0000) {
				return a_format.alphaMask ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_B8G8R8X8_UNORM;
			}
		}
		return DXGI_FORMAT_UNKNOWN;
	}

	template <class T>
	bool Take(std::string_view& a_file, T& a_value)
	{
		if (a_file.size() < sizeof(T)) {
			return false;
		}
		std::memcpy(&a_value, a_file.data(), sizeof(T));
		a_file.remove_prefix(sizeof(T));
		return true;
	}
}

// The colors are taken as they are stored, so the sRGB kinds are read as the plain ones.
std::optional<DdsTexture::Layout> DdsTexture::LayoutOf(std::uint32_t a_format)
{
	switch (a_format) {
	case DXGI_FORMAT_BC1_UNORM:
	case DXGI_FORMAT_BC1_UNORM_SRGB:
		return Layout{ Kind::kBC1, 8, kBlock };
	case DXGI_FORMAT_BC2_UNORM:
	case DXGI_FORMAT_BC2_UNORM_SRGB:
		return Layout{ Kind::kBC2, 16, kBlock };
	case DXGI_FORMAT_BC3_UNORM:
	case DXGI_FORMAT_BC3_UNORM_SRGB:
		return Layout{ Kind::kBC3, 16, kBlock };
	case DXGI_FORMAT_BC7_UNORM:
	case DXGI_FORMAT_BC7_UNORM_SRGB:
		return Layout{ Kind::kBC7, 16, kBlock };
	case DXGI_FORMAT_R8G8B8A8_UNORM:
	case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
		return Layout{ Kind::kRGBA, 4, 1 };
	case DXGI_FORMAT_B8G8R8A8_UNORM:
	case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
		return Layout{ Kind::kBGRA, 4, 1 };
	case DXGI_FORMAT_B8G8R8X8_UNORM:
	case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
		return Layout{ Kind::kBGRX, 4, 1 };
	default:
		return std::nullopt;
	}
}

std::optional<DdsTexture> DdsTexture::Read(std::string a_file, std::string& a_reason)
{
	const auto fail = [&](std::string a_why) {
		a_reason = std::move(a_why);
		return std::nullopt;
	};

	std::string_view left = a_file;
	Header           header;
	if (!Take(left, header) || std::string_view(header.mark, 4) != "DDS ") {
		return fail("not a DDS file");
	}
	auto format = OldFormat(header.format);
	if (std::string_view(header.format.code, 4) == "DX10") {
		ExtendedHeader extended;
		if (!Take(left, extended)) {
			return fail("the file is cut short");
		}
		format = extended.format;
	}
	const auto layout = LayoutOf(format);
	if (!layout) {
		return fail(std::format("format {} is not supported", static_cast<int>(format)));
	}
	if (header.width == 0 || header.height == 0 || header.width > kMaxSize || header.height > kMaxSize) {
		return fail(std::format("size {}x{}", header.width, header.height));
	}

	DdsTexture read;
	read.layout = *layout;

	// A level that is missing at the end of the file is left out, the larger ones are enough.
	const auto possible = static_cast<std::uint32_t>(std::bit_width(std::max(header.width, header.height)));
	const auto wanted = std::clamp(header.levels, 1u, possible);
	for (std::uint32_t i = 0; i < wanted; ++i) {
		Level level;
		level.start = a_file.size() - left.size();
		level.width = std::max(header.width >> i, 1u);
		level.height = std::max(header.height >> i, 1u);
		level.columns = (level.width + layout->side - 1) / layout->side;
		level.rows = (level.height + layout->side - 1) / layout->side;
		const auto size = static_cast<std::size_t>(level.columns) * level.rows * layout->unit;
		if (left.size() < size) {
			break;
		}
		left.remove_prefix(size);
		read.levels.push_back(std::move(level));
	}
	if (read.levels.empty()) {
		return fail("the file is cut short");
	}
	read.file = std::move(a_file);
	return read;
}

void DdsTexture::Unpack(Level& a_level, std::uint32_t a_column, std::uint32_t a_row)
{
	const auto  block = static_cast<std::size_t>(a_row) * a_level.columns + a_column;
	const auto* from = file.data() + a_level.start + block * layout.unit;
	const auto  width = static_cast<std::size_t>(a_level.columns) * layout.side;
	auto&       to = a_level.pixels[a_row * layout.side * width + a_column * layout.side];
	const auto  pitch = static_cast<int>(width * sizeof(Color));

	switch (layout.kind) {
	case Kind::kBC1:
		bcdec_bc1(from, &to, pitch);
		break;
	case Kind::kBC2:
		bcdec_bc2(from, &to, pitch);
		break;
	case Kind::kBC3:
		bcdec_bc3(from, &to, pitch);
		break;
	case Kind::kBC7:
		bcdec_bc7(from, &to, pitch);
		break;
	case Kind::kRGBA:
	case Kind::kBGRA:
	case Kind::kBGRX:
		std::memcpy(&to, from, sizeof(Color));
		if (layout.kind != Kind::kRGBA) {
			std::swap(to[0], to[2]);
		}
		if (layout.kind == Kind::kBGRX) {
			to[3] = 255;
		}
		break;
	}
	a_level.unpacked[block] = 1;
}

DdsTexture::Color DdsTexture::At(Level& a_level, std::uint32_t a_x, std::uint32_t a_y)
{
	const auto column = a_x / layout.side;
	const auto row = a_y / layout.side;
	if (!a_level.unpacked[static_cast<std::size_t>(row) * a_level.columns + column]) {
		Unpack(a_level, column, row);
	}
	return a_level.pixels[static_cast<std::size_t>(a_y) * a_level.columns * layout.side + a_x];
}

DdsTexture::Blend DdsTexture::Smooth(Level& a_level, float a_u, float a_v)
{
	struct Pair
	{
		std::uint32_t first;
		std::uint32_t second;
		float         share;  // of the second
	};
	const auto pair = [](float a_place, std::uint32_t a_size) {
		a_place -= std::floor(a_place);
		if (!(a_place >= 0.0f && a_place < 1.0f)) {  // also when it is not a number
			a_place = 0.0f;
		}
		const float at = a_place * static_cast<float>(a_size) + static_cast<float>(a_size) - 0.5f;
		const auto  whole = static_cast<std::uint32_t>(at);
		return Pair{ whole % a_size, (whole + 1) % a_size, at - static_cast<float>(whole) };
	};
	const auto x = pair(a_u, a_level.width);
	const auto y = pair(a_v, a_level.height);

	const Color colors[]{ At(a_level, x.first, y.first), At(a_level, x.second, y.first), At(a_level, x.first, y.second), At(a_level, x.second, y.second) };
	const float shares[]{ (1 - x.share) * (1 - y.share), x.share * (1 - y.share), (1 - x.share) * y.share, x.share * y.share };
	Blend       out{};
	for (int i = 0; i < 4; ++i) {
		for (int part = 0; part < 4; ++part) {
			out[part] += static_cast<float>(colors[i][part]) * shares[i];
		}
	}
	return out;
}

// A slanted surface is read several times along its longer step, as a graphics card does, so that it stays sharp.
DdsTexture::Sampler::Sampler(DdsTexture& a_texture, const Steps& a_steps) :
	texture(a_texture)
{
	constexpr float kMostSamples = 8;

	const auto length = [&](const std::array<float, 2>& a_step) {
		return std::hypot(a_step[0] * static_cast<float>(texture.levels[0].width), a_step[1] * static_cast<float>(texture.levels[0].height));
	};
	const float across = length(a_steps.across);
	const float down = length(a_steps.down);
	const float longer = std::max(across, down);
	if (longer > 1.0f && std::isfinite(longer)) {
		const float count = std::clamp(std::ceil(longer / std::max(std::min(across, down), 1.0f)), 1.0f, kMostSamples);
		samples = static_cast<int>(count);
		stride = across > down ? a_steps.across : a_steps.down;
		stride[0] /= count;
		stride[1] /= count;

		const float last = static_cast<float>(texture.levels.size() - 1);
		const float wanted = std::clamp(std::log2(longer / count), 0.0f, last);
		level = static_cast<std::uint32_t>(wanted);
		nextShare = wanted - static_cast<float>(level);
	}

	for (auto i = level; i <= level + (nextShare > 0 ? 1 : 0); ++i) {
		auto& used = texture.levels[i];
		if (!used.pixels) {
			const auto blocks = static_cast<std::size_t>(used.columns) * used.rows;
			used.pixels = std::make_unique_for_overwrite<Color[]>(blocks * texture.layout.side * texture.layout.side);
			used.unpacked.resize(blocks);
		}
	}
}

DdsTexture::Blend DdsTexture::Sampler::operator()(float a_u, float a_v) const
{
	Blend      out{};
	const auto add = [&](std::uint32_t a_level, float a_u2, float a_v2, float a_share) {
		const auto color = texture.Smooth(texture.levels[a_level], a_u2, a_v2);
		for (int part = 0; part < 4; ++part) {
			out[part] += color[part] * a_share;
		}
	};
	for (int i = 0; i < samples; ++i) {
		const float offset = static_cast<float>(i) - static_cast<float>(samples - 1) * 0.5f;
		const float u = a_u + stride[0] * offset;
		const float v = a_v + stride[1] * offset;
		add(level, u, v, (1 - nextShare) / static_cast<float>(samples));
		if (nextShare > 0) {
			add(level + 1, u, v, nextShare / static_cast<float>(samples));
		}
	}
	return out;
}
