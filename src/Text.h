#pragma once

// Every text of the mod comes from Interface/Translations/GardenerUI_<LANGUAGE>.txt, one "$Key<tab>text" per line.
namespace Text
{
	// Reads English, then the game's language over it, so that a missing line stays English.
	void Load();

	// Returns the key itself when no file has it.
	std::string_view Get(std::string_view a_key);

	const std::map<std::string, std::string, std::less<>>& GetAll();
}
