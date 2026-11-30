#pragma once
#include "GameShared/Entity/Components.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Game
{
	inline constexpr float ChronoStill = 1.2f;
	inline constexpr float ChronoWake = 2.3f;
	inline constexpr float ChronoWakeRise = 0.3f;
	inline constexpr float ChronoWalk = 0.65f;
	inline constexpr float ChronoVictimLag = 0.35f;
	inline constexpr float ChronoRelease = 5.05f;
	inline constexpr float ChronoSnap = 0.15f;
	inline constexpr float ChronoStagger = 1.0f;
	inline constexpr float ChronoStaggerSlow = 0.45f;
	inline constexpr float ChronoCooldown = 120.0f;
	inline constexpr float BotChronoRest = 12.0f;

	enum ChronoPerk : uint8_t
	{
		ChronoLonger = 1 << 0,
		ChronoUnburdened = 1 << 1,
		ChronoPrison = 1 << 2,
		ChronoShatter = 1 << 3,
	};

	inline constexpr float ChronoLongerExtra = 0.75f;
	inline constexpr float ChronoUnburdenedWalk = 0.85f;
	inline constexpr float ChronoPrisonExtra = 0.5f;
	inline constexpr float ChronoShatterDamage = 1.2f;

	inline float ChronoSmooth(float x)
	{
		x = std::clamp(x, 0.0f, 1.0f);
		return x * x * (3.0f - 2.0f * x);
	}

	struct ChronoStatus
	{
		float Clock = -1.0f;
		uint32_t Caster = NoPlayer;
		uint8_t Perks = 0;

		float Release() const { return ChronoRelease + ((Perks & ChronoLonger) ? ChronoLongerExtra : 0.0f); }
		float Seconds() const { return Release() + std::max(ChronoStagger, Lag() + ChronoSnap + 0.05f); }
		float Walk() const { return (Perks & ChronoUnburdened) ? ChronoUnburdenedWalk : ChronoWalk; }
		float Lag() const { return ChronoVictimLag + ((Perks & ChronoPrison) ? ChronoPrisonExtra : 0.0f); }
		bool Active() const { return Clock >= 0.0f && Clock < Seconds(); }

		float WorldAt(float clock) const
		{
			if (clock < 0.0f || clock >= Seconds())
				return 1.0f;
			if (clock < ChronoStill)
				return std::pow(1.0f - clock / ChronoStill, 1.6f);
			if (clock < Release())
				return 0.0f;
			return ChronoSmooth((clock - Release()) / ChronoSnap);
		}
		float WorldScale() const { return WorldAt(Clock); }
		float CasterScale() const
		{
			if (!Active())
				return 1.0f;
			if (Clock < ChronoWake)
				return 0.0f;
			if (Clock < Release())
				return Walk() * ChronoSmooth((Clock - ChronoWake) / ChronoWakeRise);
			return ChronoStaggerSlow + (1.0f - ChronoStaggerSlow) * ChronoSmooth((Clock - Release()) / ChronoStagger);
		}
		float ScaleFor(uint32_t playerId) const
		{
			if (!Active())
				return 1.0f;
			if (playerId == Caster)
				return CasterScale();
			return WorldAt(Clock >= Release() ? Clock - Lag() : Clock);
		}
		float ShotScale(uint32_t owner) const
		{
			const float world = WorldScale();
			if (!Active() || owner != Caster)
				return world;
			return std::max(world, CasterScale());
		}
		bool Frozen(uint32_t playerId) const { return Active() && playerId != Caster && ScaleFor(playerId) <= 0.0f; }
	};
}
