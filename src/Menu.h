#pragma once

namespace Menu
{
	// Call once the game data is loaded. Returns false without Prisma UI; then Open must not be called.
	bool Init();

	// Shows the plants for the last activated planter. Call on the main thread.
	void Open();
}
