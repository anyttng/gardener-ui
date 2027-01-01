#include "Menu.h"
#include "Planter.h"
#include "Text.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		static bool menuWorks = false;

		switch (a_message->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			Text::Load();
			menuWorks = Menu::Init();
			if (menuWorks) {
				Planter::ChangePrompt(Menu::Prepare);
			}
			break;
		case SKSE::MessagingInterface::kNewGame:
		case SKSE::MessagingInterface::kPostLoadGame:
			if (menuWorks) {
				Planter::TakeOverWindows(Menu::Open);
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

	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
