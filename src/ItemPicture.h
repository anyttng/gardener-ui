#pragma once

namespace ItemPicture
{
	// Draws the item's model on a transparent background and returns it as a PNG data URL, empty on failure.
	// Call on the main thread: it loads the model and waits for the graphics card.
	std::string Draw(const RE::TESModel& a_model);
}
