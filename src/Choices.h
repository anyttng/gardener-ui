#pragma once

// What the player chose in the menu. It is kept in the save, and a plant whose mod is gone drops out on loading.
namespace Choices
{
	struct State
	{
		std::vector<RE::FormID> favorites;
		std::vector<RE::FormID> recent;  // newest first
		bool                    sortByCount = false;
	};

	// Call while the plugin loads.
	void KeepInSave();

	State GetState();

	void ToggleFavorite(RE::FormID a_plant);
	void AddRecent(RE::FormID a_plant);
	void SetSortByCount(bool a_byCount);
}
