#pragma once
#include "GameShared/World/Level.h"
#include <array>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class MasterId : uint8_t
	{
		None,
		Veyra,
		Count,
	};

	struct MasterDef
	{
		MasterId Id = MasterId::None;
		const char* Name = "";
		const char* Title = "";
		std::array<MapKind, 3> Zones{};
		MapKind Sanctum = MapKind::Hub;
		const char* SanctumName = "";
		const char* Story = "";
		const char* Minions = "";
	};

	inline constexpr MasterDef Masters[] = {
		{ MasterId::None, "", "", {}, MapKind::Hub, "", "", "" },
		{ MasterId::Veyra, "Veyra", "the Patient Frost", { MapKind::FrostShore, MapKind::RimeGorge, MapKind::BlackIce }, MapKind::FrozenLake, "Glacier Throne", "Calm and cold, Veyra waits on the frozen lake and lets her servants test you first. She punishes greed: stand still too long and the ice answers.", "Ice duelists and rime archers" },
	};
	static_assert(std::size(Masters) == size_t(MasterId::Count));

	inline constexpr uint8_t MasterZoneLayers = 2;

	inline const MasterDef& GetMaster(MasterId id)
	{
		return Masters[size_t(id) < std::size(Masters) ? size_t(id) : 0];
	}
}
