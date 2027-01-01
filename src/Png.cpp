#include "Png.h"

namespace
{
	using Bytes = std::vector<std::uint8_t>;

	constexpr auto kCrcTable = [] {
		std::array<std::uint32_t, 256> table{};
		for (std::uint32_t i = 0; i < table.size(); ++i) {
			auto value = i;
			for (int bit = 0; bit < 8; ++bit) {
				value = (value & 1) ? 0xEDB88320u ^ (value >> 1) : value >> 1;
			}
			table[i] = value;
		}
		return table;
	}();

	void AppendBigEndian(Bytes& a_out, std::uint32_t a_value)
	{
		for (int shift = 24; shift >= 0; shift -= 8) {
			a_out.push_back(static_cast<std::uint8_t>(a_value >> shift));
		}
	}

	void AppendChunk(Bytes& a_out, std::string_view a_type, const Bytes& a_data)
	{
		AppendBigEndian(a_out, static_cast<std::uint32_t>(a_data.size()));
		const auto checkedFrom = a_out.size();
		a_out.append_range(a_type);
		a_out.append_range(a_data);

		std::uint32_t crc = 0xFFFFFFFF;
		for (auto i = checkedFrom; i < a_out.size(); ++i) {
			crc = kCrcTable[(crc ^ a_out[i]) & 0xFF] ^ (crc >> 8);
		}
		AppendBigEndian(a_out, ~crc);
	}

	// A zlib stream of stored blocks: valid PNG data without a compressor.
	Bytes Store(const Bytes& a_data)
	{
		constexpr std::size_t kMaxBlock = 0xFFFF;

		Bytes out{ 0x78, 0x01 };
		for (std::size_t at = 0; at < a_data.size(); at += kMaxBlock) {
			const auto size = static_cast<std::uint16_t>(std::min(kMaxBlock, a_data.size() - at));
			const auto inverse = static_cast<std::uint16_t>(~size);
			out.push_back(at + size == a_data.size() ? 1 : 0);
			for (const auto value : { size, inverse }) {
				out.push_back(static_cast<std::uint8_t>(value));
				out.push_back(static_cast<std::uint8_t>(value >> 8));
			}
			out.append_range(std::span(a_data).subspan(at, size));
		}

		std::uint32_t a = 1;
		std::uint32_t b = 0;
		for (const auto byte : a_data) {
			a = (a + byte) % 65521;
			b = (b + a) % 65521;
		}
		AppendBigEndian(out, (b << 16) | a);
		return out;
	}

	std::string Base64(const Bytes& a_data)
	{
		constexpr auto kAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"sv;

		std::string out;
		out.reserve((a_data.size() + 2) / 3 * 4);
		for (std::size_t i = 0; i < a_data.size(); i += 3) {
			const auto    left = a_data.size() - i;
			std::uint32_t group = a_data[i] << 16;
			group |= left > 1 ? a_data[i + 1] << 8 : 0;
			group |= left > 2 ? a_data[i + 2] : 0;
			out += kAlphabet[group >> 18];
			out += kAlphabet[(group >> 12) & 63];
			out += left > 1 ? kAlphabet[(group >> 6) & 63] : '=';
			out += left > 2 ? kAlphabet[group & 63] : '=';
		}
		return out;
	}
}

std::string Png::ToDataUrl(std::span<const std::uint8_t> a_pixels, std::uint32_t a_width, std::uint32_t a_height)
{
	const std::size_t rowSize = a_width * 4;

	Bytes rows;
	rows.reserve((rowSize + 1) * a_height);
	for (std::uint32_t y = 0; y < a_height; ++y) {
		rows.push_back(0);  // no filter
		rows.append_range(a_pixels.subspan(y * rowSize, rowSize));
	}

	Bytes header;
	AppendBigEndian(header, a_width);
	AppendBigEndian(header, a_height);
	header.append_range(std::array<std::uint8_t, 5>{ 8, 6, 0, 0, 0 });  // 8 bits, RGBA

	Bytes file{ 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	AppendChunk(file, "IHDR"sv, header);
	AppendChunk(file, "IDAT"sv, Store(rows));
	AppendChunk(file, "IEND"sv, {});
	return "data:image/png;base64," + Base64(file);
}
