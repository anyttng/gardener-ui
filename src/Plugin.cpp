#include "Choices.h"
#include "ItemPicture.h"
#include "Menu.h"
#include "Planter.h"
#include "Text.h"

namespace
{
	bool IsShiftHeld()
	{
		constexpr std::uint32_t kLeftShift = 0x2A;
		constexpr std::uint32_t kRightShift = 0x36;
		const auto* const       keyboard = RE::BSInputDeviceManager::GetSingleton()->GetKeyboard();
		return keyboard && (keyboard->IsPressed(kLeftShift) || keyboard->IsPressed(kRightShift));
	}

	// Shift plants the last choice right away; with none of it left the menu opens as usual.
	void OnEmptyPlanter()
	{
		if (!IsShiftHeld() || !Planter::PlantLast()) {
			Menu::Open();
		}
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		static bool menuWorks = false;

		switch (a_message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Text::Load();
			menuWorks = Menu::Init();
			if (menuWorks) {
				ItemPicture::Prepare();
				Planter::ChangePrompt(Menu::Prepare);
			}
			break;
		case SKSE::MessagingInterface::kNewGame:
		case SKSE::MessagingInterface::kPostLoadGame:
			if (menuWorks) {
				Planter::TakeOverWindows(OnEmptyPlanter);
			}
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SKSE::log::info("loaded in Skyrim {}", a_skse->RuntimeVersion().string("."sv));

	Choices::KeepInSave();
	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
