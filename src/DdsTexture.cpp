#include "DdsTexture.h"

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

	struct Layout
	{
		DXGI_FORMAT   format;
		std::uint32_t unit;  // bytes of a block, or of a pixel when not compressed
		bool          compressed;
	};

	// The colors are taken as they are stored, so the sRGB kinds are read as the plain ones.
	std::optional<Layout> LayoutOf(DXGI_FORMAT a_format)
	{
		switch (a_format) {
		case DXGI_FORMAT_BC1_UNORM:
		case DXGI_FORMAT_BC1_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_BC1_UNORM, 8, true };
		case DXGI_FORMAT_BC2_UNORM:
		case DXGI_FORMAT_BC2_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_BC2_UNORM, 16, true };
		case DXGI_FORMAT_BC3_UNORM:
		case DXGI_FORMAT_BC3_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_BC3_UNORM, 16, true };
		case DXGI_FORMAT_BC7_UNORM:
		case DXGI_FORMAT_BC7_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_BC7_UNORM, 16, true };
		case DXGI_FORMAT_R8G8B8A8_UNORM:
		case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_R8G8B8A8_UNORM, 4, false };
		case DXGI_FORMAT_B8G8R8A8_UNORM:
		case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_B8G8R8A8_UNORM, 4, false };
		case DXGI_FORMAT_B8G8R8X8_UNORM:
		case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
			return Layout{ DXGI_FORMAT_B8G8R8X8_UNORM, 4, false };
		default:
			return std::nullopt;
		}
	}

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

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> DdsTexture::Create(ID3D11Device* a_device, std::string_view a_file, std::string& a_reason)
{
	const auto fail = [&](std::string a_why) {
		a_reason = std::move(a_why);
		return nullptr;
	};

	Header header;
	if (!Take(a_file, header) || std::string_view(header.mark, 4) != "DDS ") {
		return fail("not a DDS file");
	}
	auto format = OldFormat(header.format);
	if (std::string_view(header.format.code, 4) == "DX10") {
		ExtendedHeader extended;
		if (!Take(a_file, extended)) {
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

	// A level that is missing at the end of the file is left out, the larger ones are enough.
	const auto                          possible = static_cast<std::uint32_t>(std::bit_width(std::max(header.width, header.height)));
	const auto                          wanted = std::clamp(header.levels, 1u, possible);
	std::vector<D3D11_SUBRESOURCE_DATA> levels;
	for (std::uint32_t level = 0; level < wanted; ++level) {
		const auto width = std::max(header.width >> level, 1u);
		const auto height = std::max(header.height >> level, 1u);
		const auto columns = layout->compressed ? (width + kBlock - 1) / kBlock : width;
		const auto rows = layout->compressed ? (height + kBlock - 1) / kBlock : height;
		const auto size = static_cast<std::size_t>(columns) * rows * layout->unit;
		if (a_file.size() < size) {
			break;
		}
		levels.push_back({ a_file.data(), columns * layout->unit, 0 });
		a_file.remove_prefix(size);
	}
	if (levels.empty()) {
		return fail("the file is cut short");
	}

	const CD3D11_TEXTURE2D_DESC description(layout->format, header.width, header.height, 1, static_cast<UINT>(levels.size()),
		D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE);
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          texture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
	if (const auto result = a_device->CreateTexture2D(&description, levels.data(), &texture); FAILED(result)) {
		return fail(std::format("the graphics card refused it with {:08X}", static_cast<std::uint32_t>(result)));
	}
	if (const auto result = a_device->CreateShaderResourceView(texture.Get(), nullptr, &view); FAILED(result)) {
		return fail(std::format("no view of it, {:08X}", static_cast<std::uint32_t>(result)));
	}
	return view;
}
