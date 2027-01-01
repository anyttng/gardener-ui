#pragma once

// An empty planter asks the game for the gift window: the hidden actor that holds the planted item calls
// Actor.ShowGiftMenu with the list of plants it accepts. Hearthfire, Farming and mods built like them all do it.
namespace Planter
{
	struct Plant
	{
		RE::TESBoundObject* item;
		std::int32_t        count;
	};

	using OpenMenu = void (*)();
	using Prepare = void (*)(const std::vector<Plant>& a_plants);

	// An empty planter opens a_openMenu, a planted one is dug up at once, and neither shows a message box.
	// Every other call stays the game's. Call it after each load.
	void TakeOverWindows(OpenMenu a_openMenu);

	// Makes the prompt of a planter say what activating it does. Call once.
	// a_prepare gets the plants for an empty planter as soon as the player looks at it.
	void ChangePrompt(Prepare a_prepare);

	// What the last activated planter accepts and the player carries.
	std::vector<Plant> GetPlants();

	// Hands one item to the planter, whose own script plants it.
	void PlantItem(RE::FormID a_item);

	// Plants what was planted last. Returns false when nothing was, or the player carries none of it.
	bool PlantLast();
}
