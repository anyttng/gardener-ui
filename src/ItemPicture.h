#pragma once

namespace ItemPicture
{
	// Draws the item's model on a transparent background and hands it over as a PNG data URL, empty on failure.
	// Call on the main thread, which loads the model; the drawing goes on beside the game, and a_onDone is called
	// on the main thread again.
	void Draw(const RE::TESModel& a_model, std::function<void(const std::string&)> a_onDone);
}
