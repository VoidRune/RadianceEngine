#pragma once
#include "GameShared/Content/Definitions.h"
#include <array>
#include <cstdint>
#include <iterator>

namespace Game
{
	inline constexpr uint8_t ShopSlots = 6;

	enum class ServiceId : uint8_t
	{
		Heal,
		Reroll,
		Banish,
		Count,
	};

	struct ServiceDef
	{
		ServiceId Id;
		const char* Name;
		const char* Text;
		uint16_t Price;
	};

	inline constexpr ServiceDef Services[] = {
		{ ServiceId::Heal, "Crystal Draught", "Heal 25% of your health. The price rises each time you buy one.", 35 },
		{ ServiceId::Reroll, "Reroll Token", "One more reroll for card offers.", 25 },
		{ ServiceId::Banish, "Banish Token", "One more banish for card offers.", 25 },
	};
	static_assert(std::size(Services) == size_t(ServiceId::Count));

	inline const ServiceDef& GetService(ServiceId id)
	{
		return Services[size_t(id) < std::size(Services) ? size_t(id) : 0];
	}

	enum class ShrineChoice : uint8_t
	{
		None,
		Bless,
		Transform,
		BloodRank,
		Count,
	};

	inline constexpr const char* ShrineNames[] = { "", "Bless", "Transform", "Blood Rank" };
	inline constexpr const char* ShrineTexts[] = { "", "Receive a choice of three rare boons.", "Turn one of your boons, at random, into a different boon of the same rarity.", "Give up 15% of your max health for the rest of the run to rank up a spell." };
	static_assert(std::size(ShrineNames) == size_t(ShrineChoice::Count));

	inline constexpr uint16_t ShardsPerRoom = 5;
	inline constexpr uint16_t ShardsPerTier = 2;
	inline constexpr uint16_t MedalShards[] = { 0, 2, 4, 6 };
	inline constexpr uint16_t EliteShards = 15;
	inline constexpr uint16_t CacheShards = 40;
	inline constexpr uint16_t MaxShards = 9999;
	inline constexpr float BloodRankShare = 0.15f;
	inline constexpr float ShopHeal = 0.25f;
	inline constexpr uint16_t DraughtPriceStep = 20;
}
