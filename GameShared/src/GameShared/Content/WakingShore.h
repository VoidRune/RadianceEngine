#pragma once
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Core/Math.h"
#include <algorithm>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class ShoreStep : uint8_t
	{
		Walk,
		Dodge,
		Strike,
		Shield,
		Duel,
		Leave,
		Count,
	};

	enum class ShoreHint : uint8_t
	{
		None,
		TookHit,
		Sidestepped,
		Unshielded,
		Defeated,
		Count,
	};

	enum class ShoreHabit : uint8_t
	{
		None,
		RollLeft,
		RollRight,
		RollBack,
		RollForward,
		Shield,
		Still,
		Count,
	};

	struct ShoreStatus
	{
		ShoreStep Step = ShoreStep::Walk;
		uint8_t Progress = 0;
		bool Crossing = false;
		bool Cleared = false;
		ShoreHint Hint = ShoreHint::None;
		ShoreHabit Habit = ShoreHabit::None;
		uint8_t HabitCount = 0;
		uint8_t Charge = 0;
	};

	struct ShorePocket
	{
		Vec2 Center;
		float Enter = 4.5f;
		Vec2 Respawn;
		Vec2 Statue;
		uint8_t Goal = 1;
	};

	inline constexpr ShorePocket ShorePockets[] = {
		{ .Center = { 20.0f, 12.0f }, .Respawn = { 19.5f, 9.5f }, .Goal = 1 },
		{ .Center = { 23.0f, 29.0f }, .Enter = 2.6f, .Respawn = { 23.5f, 28.0f }, .Statue = { 19.2f, 31.4f }, .Goal = 3 },
		{ .Center = { 19.5f, 46.5f }, .Enter = 3.4f, .Respawn = { 20.5f, 43.5f }, .Goal = 3 },
		{ .Center = { 23.5f, 64.0f }, .Enter = 2.6f, .Respawn = { 24.0f, 63.0f }, .Statue = { 27.2f, 66.6f }, .Goal = 2 },
		{ .Center = { 20.5f, 82.5f }, .Enter = 4.0f, .Respawn = { 21.5f, 79.5f }, .Goal = 1 },
		{ .Center = { 20.5f, 82.5f }, .Enter = 4.0f, .Respawn = { 21.5f, 79.5f }, .Goal = 1 },
	};
	static_assert(std::size(ShorePockets) == size_t(ShoreStep::Count));

	inline const ShorePocket& PocketOf(ShoreStep step)
	{
		return ShorePockets[size_t(step) < std::size(ShorePockets) ? size_t(step) : 0];
	}

	struct ShoreBridge
	{
		Vec2 From;
		Vec2 To;
	};

	inline constexpr ShoreBridge ShoreBridges[] = {
		{ { 22.2f, 17.0f }, { 23.2f, 24.5f } },
		{ { 24.8f, 34.0f }, { 22.2f, 41.5f } },
		{ { 18.8f, 51.5f }, { 21.2f, 59.0f } },
		{ { 22.4f, 69.0f }, { 21.2f, 76.5f } },
	};

	inline constexpr float ShoreBridgeWidth = 2.6f;
	inline constexpr Vec2 ShoreLight = { 21.8f, 13.6f };
	inline constexpr float ShoreLightReach = 1.3f;
	inline constexpr Vec2 ShoreDuelSpot = { 20.5f, 84.2f };
	inline constexpr Vec2 ShoreGate = { 20.5f, 88.6f };
	inline constexpr float ShoreGateReach = 2.8f;
	inline constexpr float ShoreStatueHeight = 1.5f;
	inline constexpr uint32_t ShoreVolley = 3;
	inline constexpr int32_t ShoreDummyHealth = 15;
	inline constexpr float ShoreRespawnDelay = 2.5f;

	inline uint8_t OpenBridges(const ShoreStatus& status)
	{
		const uint32_t crossed = std::min<uint32_t>(uint32_t(status.Step), uint32_t(std::size(ShoreBridges)));
		uint8_t mask = uint8_t((1u << crossed) - 1u);
		if (status.Step == ShoreStep::Duel && !status.Crossing && !status.Cleared)
			mask = uint8_t(mask & ~(1u << (std::size(ShoreBridges) - 1)));
		return mask;
	}

	inline PlayerTraits MakeShoreTraits(ShoreStep step)
	{
		BrawlLoadout loadout;
		loadout.Spells = { AbilityId::Count, AbilityId::Count, AbilityId::Count };
		if (step >= ShoreStep::Shield)
			loadout.Spells[0] = AbilityId::HexShield;
		PlayerTraits traits = MakeBrawlTraits(loadout);
		if (step < ShoreStep::Strike)
			traits.Skills[0] = {};
		traits.Dodge.Cooldown = 1.4f;
		return traits;
	}
}
