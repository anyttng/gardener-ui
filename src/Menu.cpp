#include "Menu.h"

#include "Choices.h"
#include "ItemPicture.h"
#include "Text.h"
#include "Theme.h"

#include "PrismaUI_API.h"

namespace
{
	PRISMA_UI_API::IVPrismaUI2* prisma = nullptr;
	PrismaView                  view = 0;

	// Any mod may add a file that names categories and places plants in them.
	constexpr auto kCategoryFolder = "Data/SKSE/Plugins/GardenerUI"sv;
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

	// Names a plant the same way in every load order: "Skyrim.esm|77E1C".
	std::string KeyOf(const RE::TESForm& a_form)
	{
		const auto* const file = a_form.GetFile(0);
		return std::format("{}|{:X}", file ? file->GetFilename() : ""sv, a_form.GetLocalFormID());
	}

	std::string PlantsAsJson()
	{
		std::string out = "[";
		for (const auto& [item, count] : Planter::GetPlants()) {
			const auto* const model = skyrim_cast<const RE::TESModel*>(item);
			out += std::format(R"({}{{"id":{},"name":{},"count":{},"key":{},"model":{}}})", out.size() > 1 ? "," : "",
				item->GetFormID(), Quoted(item->GetName()), count, Quoted(KeyOf(*item)), Quoted(model ? model->GetModel() : ""));
		}
		return out + ']';
	}

	std::string IdsAsJson(const std::vector<RE::FormID>& a_ids)
	{
		std::string out = "[";
		for (const auto id : a_ids) {
			out += std::format("{}{}", out.size() > 1 ? "," : "", id);
		}
		return out + ']';
	}

	std::string MenuAsJson()
	{
		const auto choices = Choices::GetState();
		return std::format(R"({{"plants":{},"favorites":{},"recent":{},"sortByCount":{}}})",
			PlantsAsJson(), IdsAsJson(choices.favorites), IdsAsJson(choices.recent), choices.sortByCount);
	}

	std::string CategoryFilesAsJson()
	{
		std::vector<std::filesystem::path> files;
		std::error_code                    error;
		for (const auto& entry : std::filesystem::directory_iterator(kCategoryFolder, error)) {
			if (entry.path().extension() == ".json") {
				files.push_back(entry.path());
			}
		}
		if (files.empty()) {
			SKSE::log::error("no category files in {}", kCategoryFolder);
		}
		std::ranges::sort(files);

		std::string out = "[";
		for (const auto& path : files) {
			std::ifstream     file(path, std::ios::binary);
			const std::string content(std::istreambuf_iterator<char>(file), {});
			out += std::format(R"({}{{"name":{},"content":{}}})", out.size() > 1 ? "," : "", Quoted(path.filename().string()), Quoted(content));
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
		prisma->InteropCall(a_view, "setTheme", Theme::Choose().c_str());
		prisma->InteropCall(a_view, "setTexts", TextsAsJson().c_str());
		prisma->InteropCall(a_view, "setCategories", CategoryFilesAsJson().c_str());
		ready = true;
	}

	RE::FormID ReadId(const char* a_text)
	{
		RE::FormID id = 0;
		std::from_chars(a_text, a_text + std::strlen(a_text), id);
		return id;
	}

	// The page has its plants in place; shown earlier, it would be empty for a moment.
	void OnMenuReady(const char*)
	{
		prisma->Show(view);
		prisma->Focus(view, true);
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
			const auto  show = [id](const std::string& a_picture) {
				prisma->InteropCall(view, "showPicture", std::format("{}|{}", id, a_picture).c_str());
			};
			if (model) {
				ItemPicture::Draw(*model, show);
			} else {
				show({});
			}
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
	prisma->RegisterJSListener(view, "menuReady", OnMenuReady);
	prisma->RegisterJSListener(view, "choosePlant", OnPlantChosen);
	prisma->RegisterJSListener(view, "wantPicture", OnPictureWanted);
	prisma->RegisterJSListener(view, "toggleFavorite", [](const char* a_id) { Choices::ToggleFavorite(ReadId(a_id)); });
	prisma->RegisterJSListener(view, "sortByCount", [](const char* a_byCount) { Choices::SetSortByCount(a_byCount == "true"sv); });
	return true;
}

void Menu::Prepare(const std::vector<Planter::Plant>& a_plants)
{
	if (!ready) {
		return;
	}
	std::vector<RE::FormID> ids;
	for (const auto& plant : a_plants) {
		ids.push_back(plant.item->GetFormID());
	}
	prisma->InteropCall(view, "preparePictures", IdsAsJson(ids).c_str());
}

void Menu::Open()
{
	if (!ready) {
		SKSE::log::error("the menu page is not loaded yet");
		return;
	}
	prisma->InteropCall(view, "openMenu", MenuAsJson().c_str());
}
