#pragma once

namespace GameFile
{
	// Reads a file of the Data folder, loose or packed in an archive. Returns nothing when there is none.
	std::string Read(const std::string& a_path);
}
