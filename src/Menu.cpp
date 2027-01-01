#include "Menu.h"

#include "ItemPicture.h"
#include "Planter.h"
#include "Text.h"

#include "PrismaUI_API.h"

namespace
{
	PRISMA_UI_API::IVPrismaUI2* prisma = nullptr;
	PrismaView                  view = 0;
	std::atomic_bool            ready = false;

	void Close()
	{
		prisma->Unfocus(view);
		prisma->Hide(view);
	}

	std::string Quoted(std::string_view a_text)
	{
		std::string out = "\"";
		for (const char c : a_text) {
			if (c == '"' || c == '\\') {
				out += '\\';
			}
			if (static_cast<unsigned char>(c) >= 0x20) {
				out += c;
			}
		}
		return out + '"';
	}

	std::string PlantsAsJson()
	{
		std::string out = "[";
		for (const auto& [item, count] : Planter::GetPlants()) {
			out += std::format(R"({}{{"id":{},"name":{},"count":{}}})", out.size() > 1 ? "," : "", item->GetFormID(), Quoted(item->GetName()), count);
		}
		return out + ']';
	}

	std::string TextsAsJson()
	{
		std::string out = "{";
		for (const auto& [key, text] : Text::GetAll()) {
			out += std::format("{}{}:{}", out.size() > 1 ? "," : "", Quoted(key), Quoted(text));
		}
		return out + '}';
	}

	void OnPageReady(PrismaView a_view)
	{
		prisma->InteropCall(a_view, "setTexts", TextsAsJson().c_str());
		ready = true;
	}

	RE::FormID ReadId(const char* a_text)
	{
		RE::FormID id = 0;
		std::from_chars(a_text, a_text + std::strlen(a_text), id);
		return id;
	}

	void OnPlantChosen(const char* a_id)
	{
		Close();
		SKSE::GetTaskInterface()->AddTask([id = ReadId(a_id)] { Planter::PlantItem(id); });
	}

	// The page asks for one picture at a time, so that drawing many does not freeze a frame.
	void OnPictureWanted(const char* a_id)
	{
		SKSE::GetTaskInterface()->AddTask([id = ReadId(a_id)] {
			const auto* model = skyrim_cast<RE::TESModel*>(RE::TESForm::LookupByID(id));
			const auto  picture = model ? ItemPicture::Draw(*model) : std::string{};
			prisma->InteropCall(view, "showPicture", std::format("{}|{}", id, picture).c_str());
		});
	}
}

bool Menu::Init()
{
	prisma = PRISMA_UI_API::RequestPluginAPI<PRISMA_UI_API::IVPrismaUI2>();
	if (!prisma) {
		SKSE::log::error("Prisma UI is missing or too old, planters keep the game's window");
		return false;
	}

	view = prisma->CreateView("GardenerUI/index.html", OnPageReady);
	prisma->Hide(view);
	prisma->RegisterConsoleCallback(view, [](PrismaView, PRISMA_UI_API::ConsoleMessageLevel, const char* a_message) {
		SKSE::log::info("page: {}", a_message);
	});
	prisma->RegisterJSListener(view, "closeMenu", [](const char*) { Close(); });
	prisma->RegisterJSListener(view, "choosePlant", OnPlantChosen);
	prisma->RegisterJSListener(view, "wantPicture", OnPictureWanted);
	return true;
}

void Menu::Open()
{
	if (!ready) {
		SKSE::log::error("the menu page is not loaded yet");
		return;
	}
	prisma->InteropCall(view, "showPlants", PlantsAsJson().c_str());
	prisma->Show(view);
	prisma->Focus(view, true);
}
