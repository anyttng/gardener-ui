#pragma once

namespace Png
{
	// a_pixels holds a_width * a_height RGBA pixels, top row first.
	std::string ToDataUrl(std::span<const std::uint8_t> a_pixels, std::uint32_t a_width, std::uint32_t a_height);
}
