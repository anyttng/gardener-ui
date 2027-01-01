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

	// An empty planter opens a_openMenu, a planted one is dug up at once, and neither shows a message box.
	// Every other call stays the game's. Call it after each load.
	void TakeOverWindows(OpenMenu a_openMenu);

	// Makes the prompt of a planter say what activating it does. Call once.
	void ChangePrompt();

	// What the last activated planter accepts and the player carries.
	std::vector<Plant> GetPlants();

	// Hands one item to the planter, whose own script plants it.
	void PlantItem(RE::FormID a_item);
}
