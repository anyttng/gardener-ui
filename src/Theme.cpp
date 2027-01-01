#include "Theme.h"

#include "GameFile.h"

#include <Windows.h>

namespace
{
	constexpr auto kSettings = "./Data/SKSE/Plugins/GardenerUI.ini";
	constexpr auto kAuto = "auto"sv;
	constexpr auto kDefault = "default"sv;

	// An interface mod is known by a line it writes into a file: the files themselves are shared by many mods.
	struct InterfaceMod
	{
		std::string_view theme;
		const char*      file;
		std::string_view option;
		std::string_view value;
	};

	constexpr std::array kInterfaceMods{
		InterfaceMod{ "veldun", "Interface\\deardiary_dm\\config.txt", "sVersion", "Vel'dun" },
	};

	bool IsInstalled(const InterfaceMod& a_mod)
	{
		const auto content = GameFile::Read(a_mod.file);
		return std::ranges::any_of(std::views::split(content, '\n'), [&](const auto& a_part) {
			const std::string_view line(a_part);
			return line.starts_with(a_mod.option) && line.contains(a_mod.value);
		});
	}

	std::string ReadSetting()
	{
		std::array<char, 64> value{};
		GetPrivateProfileStringA("Menu", "sTheme", kAuto.data(), value.data(), static_cast<DWORD>(value.size()), kSettings);
		return value.data();
	}
}

std::string Theme::Choose()
{
	const auto setting = ReadSetting();
	if (setting != kAuto) {
		SKSE::log::info("theme \"{}\", named by the settings", setting);
		return setting;
	}
	const auto  found = std::ranges::find_if(kInterfaceMods, IsInstalled);
	const auto  theme = found == kInterfaceMods.end() ? kDefault : found->theme;
	SKSE::log::info("theme \"{}\", chosen by the installed interface", theme);
	return std::string(theme);
}
