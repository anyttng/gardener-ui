#include "GameFile.h"

std::string GameFile::Read(const std::string& a_path)
{
	RE::BSResourceNiBinaryStream file{ a_path };
	std::string                  content;
	if (!file.good()) {
		return content;
	}

	std::array<char, 4096> block;
	std::uint64_t          read = 0;
	do {
		file.stream->DoRead(block.data(), block.size(), read);
		content.append(block.data(), read);
	} while (read == block.size());
	return content;
}
