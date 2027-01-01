#pragma once

// The framed keys of the game's own prompts, for use in the text under the crosshair.
namespace KeyArt
{
	// The keys as pictures, or as "Shift + E:" while the pictures are not known or when the HUD has none.
	// a_onFound is called on the UI thread once they are found.
	std::string Get(std::initializer_list<std::uint32_t> a_keys, void (*a_onFound)());
}
