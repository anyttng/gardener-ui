#pragma once

#include "DdsTexture.h"

// A picture drawn by the processor. Nothing here touches Direct3D: ENB, ReShade and other graphics mods stand in
// the way of every device in the game, one of our own included.
class Canvas
{
public:
	struct Point
	{
		float                x;  // the picture goes from -1 to 1, left to right
		float                y;  // and bottom to top
		float                depth;
		float                u;
		float                v;
		std::array<float, 3> normal;  // right, up, toward the viewer
	};

	explicit Canvas(std::uint32_t a_size);

	// Every three indices are a triangle, seen from both sides. Parts less opaque than a_threshold, 0 to 1, are left out.
	void Draw(std::span<const Point> a_points, std::span<const std::uint16_t> a_indices, DdsTexture& a_texture, float a_threshold);

	// RGBA pixels, top row first.
	std::vector<std::uint8_t> Finish() const;

private:
	void DrawTriangle(const Point& a_first, const Point& a_second, const Point& a_third, DdsTexture& a_texture, float a_threshold);

	struct Pixel
	{
		float             depth = FLT_MAX;
		DdsTexture::Color color{};
	};

	std::uint32_t      size;
	std::uint32_t      drawSize;
	std::vector<Pixel> pixels;
};
