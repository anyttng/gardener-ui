#pragma once

namespace ItemPicture
{
	// Sets up the graphics device for the pictures. It takes a while, so call it while the game loads.
	void Prepare();

	// Draws the item's model on a transparent background and returns it as a PNG data URL, empty on failure.
	// Call on the main thread: it loads the model and waits for the graphics card.
	std::string Draw(const RE::TESModel& a_model);
}
