#include "Choices.h"

namespace
{
	using Plants = std::vector<RE::FormID>;

	constexpr std::uint32_t kSaveId = 'SGUI';
	constexpr std::uint32_t kFavorites = 'FAVS';
	constexpr std::uint32_t kRecent = 'RCNT';
	constexpr std::uint32_t kSorting = 'SORT';
	constexpr std::uint32_t kVersion = 1;
	constexpr std::size_t   kRecentLimit = 12;  // three rows of the menu

	std::mutex     lock;
	Choices::State state;

	void OnRevert(SKSE::SerializationInterface*)
	{
		const std::scoped_lock guard(lock);
		state = {};
	}

	void OnSave(SKSE::SerializationInterface* a_save)
	{
		const auto         kept = Choices::GetState();
		const std::uint8_t byCount = kept.sortByCount;

		bool saved = a_save->WriteRecord(kSorting, kVersion, byCount);
		for (const auto& [type, plants] : { std::pair{ kFavorites, &kept.favorites }, std::pair{ kRecent, &kept.recent } }) {
			saved &= a_save->WriteRecord(type, kVersion, plants->data(), static_cast<std::uint32_t>(plants->size() * sizeof(RE::FormID)));
		}
		if (!saved) {
			SKSE::log::error("could not keep favorites and recent plants in the save");
		}
	}

	Plants ReadPlants(SKSE::SerializationInterface& a_save, std::uint32_t a_length)
	{
		Plants stored(a_length / sizeof(RE::FormID));
		a_save.ReadRecordData(stored.data(), a_length);

		Plants plants;
		for (const auto id : stored) {
			if (RE::FormID current = 0; a_save.ResolveFormID(id, current) && RE::TESForm::LookupByID(current)) {
				plants.push_back(current);
			}
		}
		return plants;
	}

	void OnLoad(SKSE::SerializationInterface* a_save)
	{
		Choices::State loaded;
		std::uint32_t  type = 0;
		std::uint32_t  version = 0;
		std::uint32_t  length = 0;
		while (a_save->GetNextRecordInfo(type, version, length)) {
			if (version != kVersion) {
				SKSE::log::error("skipped a record of version {} in the save", version);
				continue;
			}
			switch (type) {
			case kFavorites:
				loaded.favorites = ReadPlants(*a_save, length);
				break;
			case kRecent:
				loaded.recent = ReadPlants(*a_save, length);
				break;
			case kSorting:
				{
					std::uint8_t byCount = 0;
					a_save->ReadRecordData(byCount);
					loaded.sortByCount = byCount != 0;
					break;
				}
			default:
				break;
			}
		}
		SKSE::log::info("from the save: {} favorites, {} recent plants", loaded.favorites.size(), loaded.recent.size());

		const std::scoped_lock guard(lock);
		state = std::move(loaded);
	}
}

void Choices::KeepInSave()
{
	const auto* const save = SKSE::GetSerializationInterface();
	save->SetUniqueID(kSaveId);
	save->SetRevertCallback(OnRevert);
	save->SetSaveCallback(OnSave);
	save->SetLoadCallback(OnLoad);
}

Choices::State Choices::GetState()
{
	const std::scoped_lock guard(lock);
	return state;
}

void Choices::ToggleFavorite(RE::FormID a_plant)
{
	const std::scoped_lock guard(lock);
	if (std::erase(state.favorites, a_plant) == 0) {
		state.favorites.push_back(a_plant);
	}
}

void Choices::AddRecent(RE::FormID a_plant)
{
	const std::scoped_lock guard(lock);
	std::erase(state.recent, a_plant);
	state.recent.insert(state.recent.begin(), a_plant);
	if (state.recent.size() > kRecentLimit) {
		state.recent.resize(kRecentLimit);
	}
}

void Choices::SetSortByCount(bool a_byCount)
{
	const std::scoped_lock guard(lock);
	state.sortByCount = a_byCount;
}
