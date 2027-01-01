#include "KeyArt.h"

namespace
{
	constexpr auto kHud = "_root.HUDMovieBaseInstance"sv;
	constexpr int  kHeight = 26;  // the HUD draws its own key this high

	std::mutex                         lock;
	std::map<std::string, std::string> pictures;  // key name -> HTML, empty for a key the HUD has no picture of
	std::string                        plus = " + ";

	std::string NameOf(std::uint32_t a_key)
	{
		RE::BSFixedString name;
		RE::BSInputDeviceManager::GetSingleton()->GetButtonNameFromID(RE::INPUT_DEVICE::kKeyboard, static_cast<std::int32_t>(a_key), name);
		return name.c_str();
	}

	// The HUD sizes the picture of a key when it puts it next to the prompt, so it is asked to do that and the result is measured.
	double Measure(RE::GFxMovieView& a_hud, const std::string& a_name)
	{
		const RE::GFxValue argument(a_name.c_str());
		RE::GFxValue       width;
		const bool         known =
			a_hud.Invoke(std::format("{}.RefreshActivateButtonArt", kHud).c_str(), nullptr, &argument, 1) &&
			a_hud.GetVariable(&width, std::format("{}.RolloverButton_tf.textWidth", kHud).c_str());
		return known && width.IsNumber() ? width.GetNumber() : 0;
	}

	// The plus of the font stands on the line of the text, below the middle of the keys, so a drawn one takes its place.
	std::string FindPlus()
	{
		constexpr int kWidth = 10;

		static RE::BSScaleformExternalTexture picture;  // the HUD shows it for as long as the game runs
		for (const auto* path : { "Data/Interface/GardenerUI/Plus.png", "Interface/GardenerUI/Plus.png" }) {
			if (picture.LoadPNG(path)) {
				const std::string_view url = picture.filePath.c_str();
				SKSE::log::info("plus picture: {}", url);
				return std::format("<img src='{}{}' vspace='-5' height='{}' width='{}'>", url.starts_with("img://") ? "" : "img://", url, kHeight, kWidth);
			}
		}
		SKSE::log::warn("the picture of the plus did not load, the font's own is used");
		return " + ";
	}

	void FindPictures(const std::vector<std::string>& a_names, void (*a_onFound)())
	{
		const auto hud = RE::UI::GetSingleton()->GetMovieView(RE::HUDMenu::MENU_NAME);
		if (!hud) {
			return;
		}

		// The last name is the activation key, which leaves the HUD's own prompt as it was.
		std::map<std::string, std::string> found;
		for (const auto& name : a_names) {
			const auto width = Measure(*hud, name);
			const bool exists = width >= kHeight / 2;  // an unknown key leaves a space
			found[name] = exists ? std::format("<img src='{}.png' vspace='-5' height='{}' width='{:.0f}'>", name, kHeight, width) : std::string{};
			SKSE::log::info("key \"{}\": picture width {:.1f}", name, width);
		}
		{
			const std::scoped_lock guard(lock);
			pictures.merge(found);
			plus = FindPlus();
		}
		a_onFound();
	}
}

std::string KeyArt::Get(std::initializer_list<std::uint32_t> a_keys, void (*a_onFound)())
{
	std::vector<std::string> names;
	for (const auto key : a_keys) {
		names.push_back(NameOf(key));
	}

	std::string asPictures;
	bool        allFound = true;
	{
		const std::scoped_lock guard(lock);
		for (const auto& name : names) {
			const auto found = pictures.find(name);
			if (found == pictures.end()) {
				SKSE::GetTaskInterface()->AddUITask([names, a_onFound] { FindPictures(names, a_onFound); });
				allFound = false;
				break;
			}
			allFound &= !found->second.empty();
			asPictures += (asPictures.empty() ? "" : plus) + found->second;  // the pictures have empty edges of their own
		}
	}
	if (allFound) {
		return asPictures;
	}

	std::string asText;
	for (const auto& name : names) {
		asText += (asText.empty() ? "" : " + ") + name;
	}
	return asText + ':';
}
