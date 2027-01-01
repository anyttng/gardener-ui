#include "Menu.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_message)
	{
		if (a_message->type == SKSE::MessagingInterface::kDataLoaded) {
			Menu::Init();
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SKSE::log::info("loaded in Skyrim {}", a_skse->RuntimeVersion().string("."sv));

	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
