#include "Canvas.h"

namespace
{
	constexpr std::uint32_t kSamples = 3;  // per side: the picture is drawn larger and averaged down

	// The light comes from the upper left, from behind the viewer.
	float LightOn(float a_right, float a_up, float a_toward)
	{
		constexpr std::array kLight{ -0.476731f, 0.667424f, 0.572078f };

		const float length = std::sqrt(a_right * a_right + a_up * a_up + a_toward * a_toward);
		const float side = a_toward < 0 ? -1.0f : 1.0f;  // leaves are seen from both sides
		const float facing = (a_right * kLight[0] + a_up * kLight[1] + a_toward * kLight[2]) * side / std::max(length, 1e-6f);
		return 0.65f + 0.85f * std::clamp(facing, 0.0f, 1.0f);
	}
}

Canvas::Canvas(std::uint32_t a_size) :
	size(a_size), drawSize(a_size * kSamples), pixels(static_cast<std::size_t>(drawSize) * drawSize)
{}

void Canvas::Draw(std::span<const Point> a_points, std::span<const std::uint16_t> a_indices, DdsTexture& a_texture, float a_threshold)
{
	for (std::size_t i = 0; i + 2 < a_indices.size(); i += 3) {
		const auto first = a_indices[i];
		const auto second = a_indices[i + 1];
		const auto third = a_indices[i + 2];
		if (std::max({ first, second, third }) < a_points.size()) {
			DrawTriangle(a_points[first], a_points[second], a_points[third], a_texture, a_threshold);
		}
	}
}

void Canvas::DrawTriangle(const Point& a_first, const Point& a_second, const Point& a_third, DdsTexture& a_texture, float a_threshold)
{
	const float half = static_cast<float>(drawSize) * 0.5f;
	const auto  column = [&](const Point& a_point) { return (a_point.x + 1) * half - 0.5f; };
	const auto  row = [&](const Point& a_point) { return (1 - a_point.y) * half - 0.5f; };

	const float x = column(a_first);
	const float y = row(a_first);
	const float x2 = column(a_second) - x;
	const float y2 = row(a_second) - y;
	const float x3 = column(a_third) - x;
	const float y3 = row(a_third) - y;
	const float area = x2 * y3 - x3 * y2;
	if (!std::isfinite(area) || area == 0) {
		return;
	}

	// The shares of the second and the third point grow evenly over the picture, and every value with them.
	const float secondAcross = y3 / area;
	const float secondDown = -x3 / area;
	const float thirdAcross = -y2 / area;
	const float thirdDown = x2 / area;
	const auto  step = [&](float Point::*a_value, float a_second2, float a_third2) {
        return (a_second.*a_value - a_first.*a_value) * a_second2 + (a_third.*a_value - a_first.*a_value) * a_third2;
	};
	const DdsTexture::Sampler sample(a_texture, { { step(&Point::u, secondAcross, thirdAcross), step(&Point::v, secondAcross, thirdAcross) },
													{ step(&Point::u, secondDown, thirdDown), step(&Point::v, secondDown, thirdDown) } });

	const float last = static_cast<float>(drawSize - 1);
	const auto  from = [&](float a_place) { return static_cast<std::uint32_t>(std::clamp(std::ceil(a_place), 0.0f, last)); };
	const auto  to = [&](float a_place) { return static_cast<std::uint32_t>(std::clamp(std::floor(a_place), 0.0f, last)); };
	const auto  left = from(x + std::min({ 0.0f, x2, x3 }));
	const auto  right = to(x + std::max({ 0.0f, x2, x3 }));
	const auto  top = from(y + std::min({ 0.0f, y2, y3 }));
	const auto  bottom = to(y + std::max({ 0.0f, y2, y3 }));

	for (auto atRow = top; atRow <= bottom; ++atRow) {
		for (auto atColumn = left; atColumn <= right; ++atColumn) {
			const float across = static_cast<float>(atColumn) - x;
			const float down = static_cast<float>(atRow) - y;
			const float second = across * secondAcross + down * secondDown;
			const float third = across * thirdAcross + down * thirdDown;
			const float first = 1 - second - third;
			if (first < 0 || second < 0 || third < 0) {
				continue;
			}
			const auto blend = [&](float a_1, float a_2, float a_3) { return a_1 * first + a_2 * second + a_3 * third; };

			auto&       pixel = pixels[static_cast<std::size_t>(atRow) * drawSize + atColumn];
			const float depth = blend(a_first.depth, a_second.depth, a_third.depth);
			if (!(depth < pixel.depth)) {
				continue;
			}
			const auto color = sample(blend(a_first.u, a_second.u, a_third.u), blend(a_first.v, a_second.v, a_third.v));
			if (color[3] < a_threshold * 255) {
				continue;
			}
			const float light = LightOn(
				blend(a_first.normal[0], a_second.normal[0], a_third.normal[0]),
				blend(a_first.normal[1], a_second.normal[1], a_third.normal[1]),
				blend(a_first.normal[2], a_second.normal[2], a_third.normal[2]));
			const auto lit = [&](float a_part) { return static_cast<std::uint8_t>(std::min(a_part * light, 255.0f) + 0.5f); };
			pixel = { depth, { lit(color[0]), lit(color[1]), lit(color[2]), 255 } };
		}
	}
}

// Averages the large drawing down to the picture; what is not drawn adds to neither the color nor the opacity.
std::vector<std::uint8_t> Canvas::Finish() const
{
	std::vector<std::uint8_t> out(static_cast<std::size_t>(size) * size * 4);
	for (std::uint32_t y = 0; y < size; ++y) {
		for (std::uint32_t x = 0; x < size; ++x) {
			std::array<std::uint32_t, 3> color{};
			std::uint32_t                drawn = 0;
			for (std::uint32_t sample = 0; sample < kSamples * kSamples; ++sample) {
				const auto& from = pixels[static_cast<std::size_t>(y * kSamples + sample / kSamples) * drawSize + x * kSamples + sample % kSamples].color;
				if (from[3]) {
					++drawn;
					for (int i = 0; i < 3; ++i) {
						color[i] += from[i];
					}
				}
			}
			auto* to = &out[(static_cast<std::size_t>(y) * size + x) * 4];
			for (int i = 0; i < 3; ++i) {
				to[i] = static_cast<std::uint8_t>(drawn ? color[i] / drawn : 0);
			}
			to[3] = static_cast<std::uint8_t>(drawn * 255 / (kSamples * kSamples));
		}
	}
	return out;
}
