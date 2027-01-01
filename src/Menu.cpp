#include "Menu.h"

#include "PrismaUI_API.h"

namespace
{
	using Clock = std::chrono::steady_clock;

	constexpr std::uint32_t kOpenKey = 0x41;  // F7
	constexpr auto          kReopenDelay = 300ms;  // the press that closed the menu must not open it again

	PRISMA_UI_API::IVPrismaUI2* prisma = nullptr;
	PrismaView                  view = 0;
	bool                        ready = false;
	std::atomic<Clock::time_point> closedAt{};

	void Open()
	{
		prisma->Show(view);
		const bool focused = prisma->Focus(view, true);
		SKSE::log::info("menu opened, focused: {}", focused);
	}

	void Close()
	{
		prisma->Unfocus(view);
		prisma->Hide(view);
		closedAt = Clock::now();
		SKSE::log::info("menu closed");
	}

	class OpenKeyListener : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			for (auto* event = a_events ? *a_events : nullptr; event; event = event->next) {
				const auto* button = event->AsButtonEvent();
				if (!button || event->GetDevice() != RE::INPUT_DEVICE::kKeyboard || button->GetIDCode() != kOpenKey || !button->IsDown()) {
					continue;
				}
				// While the menu is open its page gets the keys and closes it.
				if (ready && prisma->IsHidden(view) && !RE::UI::GetSingleton()->GameIsPaused() && Clock::now() - closedAt.load() > kReopenDelay) {
					Open();
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	OpenKeyListener openKeyListener;
}

void Menu::Init()
{
	prisma = PRISMA_UI_API::RequestPluginAPI<PRISMA_UI_API::IVPrismaUI2>();
	if (!prisma) {
		SKSE::log::error("Prisma UI is missing or too old, the menu is off");
		return;
	}

	view = prisma->CreateView("GardenerUI/index.html", [](PrismaView) {
		ready = true;
		SKSE::log::info("menu page is ready");
	});
	prisma->Hide(view);
	prisma->RegisterConsoleCallback(view, [](PrismaView, PRISMA_UI_API::ConsoleMessageLevel, const char* a_message) {
		SKSE::log::info("page: {}", a_message);
	});
	prisma->RegisterJSListener(view, "closeMenu", [](const char*) { Close(); });

	RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&openKeyListener);
}
