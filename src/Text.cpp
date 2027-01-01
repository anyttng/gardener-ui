#include "Text.h"

namespace
{
	constexpr auto kDefaultLanguage = "ENGLISH"sv;

	std::map<std::string, std::string, std::less<>> texts;

	std::string ReadFile(const std::string& a_path)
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

	// Translation files of Skyrim are UTF-16, plain UTF-8 is easier to edit: both are read.
	std::string ToUtf8(std::string a_content)
	{
		constexpr auto kUtf16Mark = "\xFF\xFE"sv;
		constexpr auto kUtf8Mark = "\xEF\xBB\xBF"sv;

		if (a_content.starts_with(kUtf16Mark)) {
			std::wstring wide((a_content.size() - kUtf16Mark.size()) / sizeof(wchar_t), L'\0');
			std::memcpy(wide.data(), a_content.data() + kUtf16Mark.size(), wide.size() * sizeof(wchar_t));
			return SKSE::stl::utf16_to_utf8(wide).value_or(""s);
		}
		if (a_content.starts_with(kUtf8Mark)) {
			a_content.erase(0, kUtf8Mark.size());
		}
		return a_content;
	}

	void LoadLanguage(std::string_view a_language)
	{
		const auto path = std::format("Interface\\Translations\\GardenerUI_{}.txt", a_language);
		const auto content = ToUtf8(ReadFile(path));

		std::size_t lines = 0;
		for (const auto part : std::views::split(content, '\n')) {
			std::string_view line(part);
			if (line.ends_with('\r')) {
				line.remove_suffix(1);
			}
			const auto tab = line.find('\t');
			if (!line.starts_with('$') || tab == std::string_view::npos || tab + 1 == line.size()) {
				continue;
			}
			texts.insert_or_assign(std::string(line.substr(0, tab)), std::string(line.substr(tab + 1)));
			++lines;
		}
		SKSE::log::info("{} texts from {}", lines, path);
	}
}

void Text::Load()
{
	LoadLanguage(kDefaultLanguage);

	const auto*            setting = RE::INISettingCollection::GetSingleton()->GetSetting("sLanguage:General");
	const std::string_view language = setting && setting->data.s ? setting->data.s : "";
	if (!language.empty() && _stricmp(language.data(), kDefaultLanguage.data()) != 0) {
		LoadLanguage(language);
	}
}

std::string_view Text::Get(std::string_view a_key)
{
	const auto found = texts.find(a_key);
	return found == texts.end() ? a_key : std::string_view(found->second);
}

const std::map<std::string, std::string, std::less<>>& Text::GetAll()
{
	return texts;
}
