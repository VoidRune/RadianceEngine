#pragma once
#include "GameShared/Content/Cards.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Entity/Components.h"

namespace Game
{
	class World;

	struct AbilityContext
	{
		Vec2 Origin;
		Vec2 Direction;
		Vec2 Target;
		Team Side = Team::Players;
		uint32_t Owner = NoPlayer;
		Entity Source;
		uint16_t Tag = 0;
		float DamageScale = 1.0f;
		int32_t BaseDamage = -1;
		float Rewind = 0.0f;
		uint8_t ExtraProjectiles = 0;
		uint8_t ExtraPierce = 0;
		uint8_t ExtraChain = 0;
		float AreaScale = 1.0f;
		float ProjectileSpeedScale = 1.0f;
		float CritChance = 0.0f;
		float CritMultiplier = 1.5f;
		float LifeSteal = 0.0f;
		float PvpScale = 1.0f;
		float PushScale = 1.0f;
		float RangeScale = 1.0f;
		float Charge = 0.0f;
		float Overheat = 0.0f;
		CardMask Cards = 0;
		Vec2 Departure;
		uint32_t Runes = 0;
		uint8_t Depth = 0;
	};

	void ExecuteAbility(World& world, AbilityId id, const AbilityContext& context);
	void EruptFrostNova(World& world, Vec2 fallback, const AbilityContext& context, bool brittle);
}
