#pragma once

// A flat DDS picture with its smaller copies, read by the processor alone.
class DdsTexture
{
public:
	using Color = std::array<std::uint8_t, 4>;  // red, green, blue, opacity
	using Blend = std::array<float, 4>;         // the same, still from 0 to 255

	// Returns nothing and a reason when the file is damaged or of a kind that Skyrim's own textures are not.
	static std::optional<DdsTexture> Read(std::string a_file, std::string& a_reason);

	// The color at a place of the picture, which repeats beyond 0 and 1. The steps say how far the place moves from
	// one drawn pixel to the next, across and down; they choose the copy to read.
	struct Steps
	{
		std::array<float, 2> across;
		std::array<float, 2> down;
	};
	class Sampler;

private:
	struct Level
	{
		std::size_t                start;  // in the file
		std::uint32_t              width;
		std::uint32_t              height;
		std::uint32_t              columns;  // of blocks
		std::uint32_t              rows;
		std::unique_ptr<Color[]>   pixels;  // filled block by block as they are asked for
		std::vector<std::uint8_t>  unpacked;
	};

	enum class Kind
	{
		kBC1,
		kBC2,
		kBC3,
		kBC7,
		kRGBA,
		kBGRA,
		kBGRX
	};

	struct Layout
	{
		Kind          kind;
		std::uint32_t unit;  // bytes of a block
		std::uint32_t side;  // pixels on a side of a block, 1 when not compressed
	};

	static std::optional<Layout> LayoutOf(std::uint32_t a_format);

	void  Unpack(Level& a_level, std::uint32_t a_column, std::uint32_t a_row);
	Color At(Level& a_level, std::uint32_t a_x, std::uint32_t a_y);
	Blend Smooth(Level& a_level, float a_u, float a_v);

	std::string        file;
	Layout             layout{};
	std::vector<Level> levels;
};

// Reads a texture for one triangle, over which the steps stay the same.
class DdsTexture::Sampler
{
public:
	Sampler(DdsTexture& a_texture, const Steps& a_steps);

	Blend operator()(float a_u, float a_v) const;

private:
	DdsTexture&          texture;
	std::uint32_t        level = 0;
	float                nextShare = 0;  // of the next smaller copy
	int                  samples = 1;
	std::array<float, 2> stride{};  // between the samples
};
