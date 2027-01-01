#pragma once

#include "Planter.h"

namespace Menu
{
	// Call once the game data is loaded. Returns false without Prisma UI; then Open must not be called.
	bool Init();

	// Draws the pictures of these plants ahead of the opening. Call on the main thread.
	void Prepare(const std::vector<Planter::Plant>& a_plants);

	// Shows the plants for the last activated planter. Call on the main thread.
	void Open();
}
