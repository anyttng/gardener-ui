#include "Planter.h"

#include "ScriptFunction.h"
#include "Text.h"

namespace
{
	using RE::BSScript::StackFrame;
	using ScriptObject = RE::BSTSmartPointer<RE::BSScript::Object>;

	struct Request
	{
		RE::ActorHandle  holder;
		RE::BGSListForm* accepted = nullptr;
	};

	std::mutex        requestLock;
	Request           lastRequest;
	Planter::OpenMenu openMenu = nullptr;

	// A soil whose grown plant is going: its script is asked before it changes its state, and the prompt must not wait.
	std::atomic<RE::FormID> clearedSoil = 0;

	Request GetRequest()
	{
		const std::scoped_lock lock(requestLock);
		return lastRequest;
	}

	// The scripts of a planter: one on the soil the player activates, one on the hidden actor that holds the item.
	struct Scripts
	{
		const char*                soil;
		const char*                holder;
		const char*                acceptedList;
		std::array<const char*, 3> plantedState;  // what the holder forgets when its plant is dug up
	};

	constexpr std::array kScripts{
		Scripts{ "BYOHPlanterSoilScript", "BYOHPlanterContainerScript", "flPlanterPlantableItem", { "plantedItem", "plantedItemRef", "plantedFloraBase" } },
		Scripts{ "ccVSVSSE004_PlanterSoilScript", "ccVSVSSE004_PlanterContainerScript", "listPlantableItems", { "myPlantedItem", "myPlantedFloraBase", nullptr } },
	};

	constexpr auto kPlantedState = "planted"sv;
	constexpr auto kEmptySoilAnimation = "PlayAnim01";

	ScriptObject FindScript(RE::TESObjectREFR& a_ref, const char* a_name)
	{
		auto* const  vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		const auto   handle = vm->GetObjectHandlePolicy()->GetHandleForObject(a_ref.GetFormType(), &a_ref);
		ScriptObject script;
		vm->FindBoundObject(handle, a_name, script);
		return script;
	}

	struct Soil
	{
		const Scripts* names;
		ScriptObject   script;
		RE::Actor*     holder;

		static std::optional<Soil> From(RE::TESObjectREFR& a_ref)
		{
			for (const auto& names : kScripts) {
				if (auto script = FindScript(a_ref, names.soil)) {
					auto* const linked = a_ref.GetLinkedRef(nullptr);
					auto* const holder = linked ? linked->As<RE::Actor>() : nullptr;
					return holder ? std::optional(Soil{ &names, std::move(script), holder }) : std::nullopt;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] bool IsGrown() const { return _stricmp(script->currentState.c_str(), kPlantedState.data()) == 0; }

		[[nodiscard]] bool IsPlanted(const RE::TESObjectREFR& a_ref) const { return (IsGrown() && clearedSoil != a_ref.GetFormID()) || GrowingItem(); }

		// The item waits with the holder until the plant has grown.
		[[nodiscard]] RE::TESBoundObject* GrowingItem() const
		{
			const auto* const property = script->GetProperty(names->acceptedList);
			const auto* const accepted = property ? property->Unpack<RE::BGSListForm*>() : nullptr;
			if (!accepted) {
				return nullptr;
			}
			for (const auto& [item, count] : holder->GetInventoryCounts()) {
				if (count > 0 && accepted->HasForm(item)) {
					return item;
				}
			}
			return nullptr;
		}
	};

	void UpdatePrompt()
	{
		RE::PlayerCharacter::GetSingleton()->UpdateCrosshairs();
	}

	// The planter's own script digs up grown plants only, so a growing one is taken back here.
	void DigUpGrowing(RE::TESObjectREFR& a_soil)
	{
		auto        soil = Soil::From(a_soil);
		auto* const item = soil ? soil->GrowingItem() : nullptr;
		if (!item) {
			return;
		}

		if (const auto holderScript = FindScript(*soil->holder, soil->names->holder)) {
			for (const auto* name : soil->names->plantedState) {
				if (auto* const property = name ? holderScript->GetProperty(name) : nullptr) {
					property->SetNone();
				}
			}
		}
		soil->holder->RemoveItem(item, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, RE::PlayerCharacter::GetSingleton());

		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> noResult;
		RE::BSScript::Internal::VirtualMachine::GetSingleton()->DispatchMethodCall(
			soil->script, "PlayAnimation", RE::MakeFunctionArguments(RE::BSFixedString(kEmptySoilAnimation)), noResult);
		SKSE::log::info("dug up growing {}", item->GetName());
		UpdatePrompt();
	}

	template <class T>
	T* SelfOf(const StackFrame* a_frame)
	{
		return a_frame && a_frame->self.IsObject() ? a_frame->self.Unpack<T*>() : nullptr;
	}

	// A planter's call comes from an object linked to the actor and names the accepted plants.
	std::optional<std::int32_t> OnGiftWindow(const StackFrame& a_call, const StackFrame* a_caller)
	{
		auto* const holder = SelfOf<RE::Actor>(&a_call);
		auto* const soilRef = SelfOf<RE::TESObjectREFR>(a_caller);
		if (!holder || !soilRef || soilRef->GetLinkedRef(nullptr) != holder) {
			return std::nullopt;
		}
		auto* const accepted = a_call.GetStackFrameVariable(1, a_call.GetPageForFrame()).Unpack<RE::BGSListForm*>();
		if (!accepted) {
			return std::nullopt;
		}

		if (const auto soil = Soil::From(*soilRef); soil && soil->GrowingItem()) {
			SKSE::GetTaskInterface()->AddTask([handle = soilRef->GetHandle()] {
				if (const auto ref = handle.get()) {
					DigUpGrowing(*ref);
				}
			});
			return 0;
		}

		{
			const std::scoped_lock lock(requestLock);
			lastRequest = { holder->GetHandle(), accepted };
		}
		clearedSoil = 0;
		SKSE::GetTaskInterface()->AddTask(openMenu);
		return 0;
	}

	std::optional<std::int32_t> OnMessageBox(const StackFrame&, const StackFrame* a_caller)
	{
		constexpr std::int32_t kNoButton = 0;
		constexpr std::int32_t kDigUpButton = 1;

		auto* const caller = SelfOf<RE::TESObjectREFR>(a_caller);
		if (!caller) {
			return std::nullopt;
		}
		if (Soil::From(*caller)) {  // the only thing a soil asks is whether to dig up
			SKSE::log::info("dug up a grown plant");
			clearedSoil = caller->GetFormID();
			SKSE::GetTaskInterface()->AddTask(UpdatePrompt);
			return kDigUpButton;
		}
		const bool isHolder = std::ranges::any_of(kScripts, [&](const Scripts& a_names) { return static_cast<bool>(FindScript(*caller, a_names.holder)); });
		return isHolder ? std::optional(kNoButton) : std::nullopt;
	}

	struct ActivatorPrompt
	{
		static bool GetActivateText(RE::TESObjectACTI* a_this, RE::TESObjectREFR* a_activator, RE::BSString& a_text)
		{
			const bool shown = original(a_this, a_activator, a_text);
			if (!shown) {
				return false;
			}
			const auto target = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get();
			const auto soilRef = a_activator && a_activator->GetBaseObject() == a_this ? a_activator : target.get();
			const auto soil = soilRef && soilRef->GetBaseObject() == a_this ? Soil::From(*soilRef) : std::nullopt;
			if (soil) {
				const auto action = Text::Get(soil->IsPlanted(*soilRef) ? "$GardenerUI_DigUp"sv : "$GardenerUI_Plant"sv);
				// The first line is the action, the second the name.
				const std::string_view text = a_text.c_str();
				const auto             name = text.find('\n');
				a_text = std::format("{}{}", action, name == std::string_view::npos ? ""sv : text.substr(name)).c_str();
			}
			return true;
		}

		static inline REL::Relocation<decltype(GetActivateText)> original;
	};
}

void Planter::TakeOverWindows(OpenMenu a_openMenu)
{
	openMenu = a_openMenu;
	if (ScriptFunction::TakeOver("Actor", "ShowGiftMenu", OnGiftWindow)) {
		ScriptFunction::TakeOver("Message", "Show", OnMessageBox);
	}
}

void Planter::ChangePrompt()
{
	constexpr std::size_t           kGetActivateText = 0x4C;
	REL::Relocation<std::uintptr_t> activators{ RE::VTABLE_TESObjectACTI[0] };
	ActivatorPrompt::original = activators.write_vfunc(kGetActivateText, ActivatorPrompt::GetActivateText);
}

std::vector<Planter::Plant> Planter::GetPlants()
{
	const auto         request = GetRequest();
	std::vector<Plant> plants;
	if (!request.accepted) {
		return plants;
	}

	const auto carried = RE::PlayerCharacter::GetSingleton()->GetInventoryCounts();
	request.accepted->ForEachForm([&](RE::TESForm* a_form) {
		auto* const item = a_form->As<RE::TESBoundObject>();
		const auto  found = item ? carried.find(item) : carried.end();
		const bool  listed = std::ranges::contains(plants, item, &Plant::item);
		if (found != carried.end() && found->second > 0 && !listed) {
			plants.push_back({ item, found->second });
		}
		return RE::BSContainer::ForEachResult::kContinue;
	});
	return plants;
}

void Planter::PlantItem(RE::FormID a_item)
{
	const auto holder = GetRequest().holder.get();
	const auto plants = GetPlants();
	const auto plant = std::ranges::find(plants, a_item, [](const Plant& a_plant) { return a_plant.item->GetFormID(); });
	if (!holder || plant == plants.end()) {
		SKSE::log::error("cannot plant {:08X}: the planter is gone or the item is not carried", a_item);
		return;
	}

	RE::PlayerCharacter::GetSingleton()->RemoveItem(plant->item, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, holder.get());
	UpdatePrompt();
	SKSE::log::info("planted {} ({:08X}), {} left", plant->item->GetName(), a_item, plant->count - 1);
}
