#pragma once
#include "GameShared/Content/Cards.h"
#include "GameShared/Content/Chrono.h"
#include "GameShared/Content/Definitions.h"
#include "GameShared/Content/Forge.h"
#include "GameShared/Content/Pvp.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Core/Random.h"
#include "GameShared/World/Level.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <tuple>

namespace Game
{
	enum class BrawlPhase : uint8_t
	{
		Draft,
		Countdown,
		Fight,
		Over,
		Pick,
	};

	using CardOffer = std::array<CardId, CardChoices>;
	using BrawlSpells = std::array<AbilityId, BrawlSlots>;

	inline constexpr AbilityId BasicSpells[] = { AbilityId::EmberBolt, AbilityId::CrystalSword, AbilityId::FrostRift, AbilityId::DarkBolt };
	inline constexpr AbilityId DefaultBasic = AbilityId::EmberBolt;
	inline constexpr AbilityId BrawlSpellPool[] = {
		AbilityId::Comet,
		AbilityId::Warp,
		AbilityId::GlacialNova,
		AbilityId::GravityWell,
		AbilityId::ArcLightning,
		AbilityId::DiamondWard,
		AbilityId::FrostSpear,
		AbilityId::Eclipse,
		AbilityId::ObsidianBlades,
		AbilityId::StormStrike,
		AbilityId::EarthSpike,
		AbilityId::PurpleFireball,
		AbilityId::HexShield,
		AbilityId::Ashlings,
	};
	inline constexpr BrawlSpells DefaultBrawlSpells = { AbilityId::ArcLightning, AbilityId::Comet, AbilityId::GlacialNova };

	inline bool IsBasic(AbilityId id)
	{
		return std::find(std::begin(BasicSpells), std::end(BasicSpells), id) != std::end(BasicSpells);
	}

	inline bool IsBrawlSpell(AbilityId id)
	{
		return std::find(std::begin(BrawlSpellPool), std::end(BrawlSpellPool), id) != std::end(BrawlSpellPool);
	}

	inline bool AssignSpell(BrawlSpells& spells, uint32_t slot, AbilityId spell)
	{
		if (slot >= spells.size() || !IsBrawlSpell(spell))
			return false;
		const auto existing = std::find(spells.begin(), spells.end(), spell);
		if (existing != spells.end())
			std::swap(*existing, spells[slot]);
		else
			spells[slot] = spell;
		return true;
	}

	inline bool ChooseSpell(AbilityId& basic, BrawlSpells& spells, uint32_t slot, AbilityId spell)
	{
		if (!IsBasic(spell))
			return AssignSpell(spells, slot, spell);
		basic = spell;
		return true;
	}

	inline constexpr float DummyRadius = 0.36f;
	inline constexpr int32_t DummyHealth = 100;
	inline constexpr float DummyBurnPerSecond = 60.0f;
	inline constexpr float DummyRegenPerSecond = 8.0f;
	inline constexpr float DummyMendDelay = 3.0f;
	inline constexpr float DummyWalkSpeed = 1.8f;
	inline constexpr float DummyPatrolSpeed = 2.2f;
	inline constexpr float DummyRestSeconds = 1.2f;
	inline constexpr float DummyRespawnSeconds = 2.5f;
	inline constexpr float DummyStraySeconds = 8.0f;
	inline constexpr uint32_t GoldenDummyOdds = 12;

	struct BrawlLoadout
	{
		AbilityId Basic = DefaultBasic;
		BrawlSpells Spells = DefaultBrawlSpells;
		CardMask Cards = 0;
		CardOffer Offer{ CardId::Count, CardId::Count, CardId::Count };
		bool OfferPending = false;
		bool Ready = false;
	};

	struct Crater
	{
		Vec2 Center;
		float Radius = 0.0f;
		float Time = 0.0f;
	};

	inline constexpr size_t MaxCraters = 16;

	struct LightningBolt
	{
		Vec2 Center;
		float Time = 0.0f;
	};

	inline constexpr size_t MaxBolts = 8;

	struct Crust
	{
		Vec2 Center;
		float Radius = 0.0f;
		float Time = 0.0f;
	};

	inline constexpr size_t MaxCrusts = 12;

	enum class BrawlShape : uint8_t
	{
		Disc,
		Lake,
		Ruins,
		Peak,
		Caldera,
		Count,
	};

	struct CollapsePlan
	{
		Vec2 Center;
		float StartRadius = 12.0f;
		uint32_t Seed = 1;
		BrawlShape Shape = BrawlShape::Disc;
		std::array<Crater, MaxCraters> Craters{};
		uint8_t CraterCount = 0;
		std::array<LightningBolt, MaxBolts> Bolts{};
		uint8_t BoltCount = 0;
		std::array<Crust, MaxCrusts> Crusts{};
		uint8_t CrustCount = 0;
		bool Steady = false;
	};

	struct BrawlStatus
	{
		BrawlPhase Phase = BrawlPhase::Draft;
		uint8_t Round = 0;
		uint8_t Rounds = 8;
		float Timer = 0.0f;
		float Clock = -1e5f;
		CollapsePlan Plan;
		uint32_t RoundWinner = NoPlayer;
		uint8_t RoundTeam = NoTeam;
		uint8_t Ready = 0;
		uint8_t Players = 0;
	};

	inline constexpr int32_t BrawlHealth = 100;
	inline constexpr float BrawlMoveSpeed = 4.5f;
	inline constexpr float BrawlDodgeCooldown = 3.0f;
	inline constexpr float PushFriction = 3.2f;
	inline constexpr float PushControlSpeed = 9.0f;
	inline constexpr float PushControlLoss = 0.85f;
	inline constexpr float PushStop = 0.25f;
	inline constexpr float MaxPush = 42.0f;
	inline constexpr float PushStagger = 12.0f;

	struct ComboDef
	{
		std::array<AbilityId, 3> Steps{};
		float Gap = 0.0f;
		float Window = 0.0f;
		bool Hastens = false;
	};

	inline constexpr ComboDef Combos[] = {
		{ { AbilityId::EmberBolt, AbilityId::EmberBolt, AbilityId::EmberFlare }, 0.4f, 0.8f, true },
		{ { AbilityId::CrystalSword, AbilityId::SwordSweep, AbilityId::SwordCleave }, 0.28f, 0.47f, false },
	};
	inline constexpr uint8_t ComboFollowUps = uint8_t(std::tuple_size_v<decltype(ComboDef::Steps)> - 1);

	inline constexpr const ComboDef* FindCombo(AbilityId root)
	{
		for (const ComboDef& combo : Combos)
			if (combo.Steps[0] == root)
				return &combo;
		return nullptr;
	}

	inline constexpr AbilityId ComboStep(AbilityId root, uint8_t charges)
	{
		const ComboDef* combo = FindCombo(root);
		return combo ? combo->Steps[ComboFollowUps + 1u - std::clamp<uint8_t>(charges, 1, ComboFollowUps)] : root;
	}

	inline constexpr AbilityId ComboFinisher(AbilityId root)
	{
		return ComboStep(root, 1);
	}

	inline constexpr bool IsFinisher(AbilityId id)
	{
		for (const ComboDef& combo : Combos)
			if (combo.Steps.back() == id)
				return true;
		return false;
	}

	inline AbilityId BoltOf(AbilityId basic)
	{
		return basic != AbilityId::DarkBolt && GetAbility(basic).Kind == AbilityKind::Projectile ? basic : DefaultBasic;
	}

	inline constexpr float RimeMoveScale = 0.8f;
	inline constexpr float DarkFieldStep = 0.2f;
	inline constexpr float DarkFieldFirst = 0.05f;
	inline constexpr float DarkFieldRime = 0.45f;
	inline constexpr uint32_t ComboEvery = uint32_t(ComboFollowUps) + 1u;

	inline constexpr float SwordStrike = 0.14f;
	inline constexpr float SwordLungeInput = 0.2f;
	inline constexpr float SwordLungeCone = 0.4f;
	inline constexpr float SwordBreakPush = 4.0f;
	inline constexpr float SwordMinLunge = 0.3f;
	inline constexpr float SwordStandoff = 1.0f;

	inline constexpr uint8_t AshlingBrood = 3;
	inline constexpr float AshlingRadius = 0.3f;
	inline constexpr int32_t AshlingHealth = 8;
	inline constexpr uint8_t AshlingSwarm = 5;
	inline constexpr int32_t AshlingStokedHealth = 14;
	inline constexpr float AshlingStokedSize = 1.2f;

	inline uint8_t AshlingCount(CardMask cards)
	{
		return HasCard(cards, CardId::Brood) ? AshlingSwarm : AshlingBrood;
	}
	inline constexpr float AshlingAreaTaken = 1.0f / 3.0f;
	inline constexpr float AshlingLife = 18.0f;
	inline constexpr float AshlingRiseSeconds = 0.4f;
	inline constexpr float AshlingHopSeconds = 0.34f;
	inline constexpr float AshlingHopReach = 1.3f;
	inline constexpr float AshlingRushSeconds = 0.28f;
	inline constexpr float AshlingRushReach = 1.9f;
	inline constexpr float AshlingRushRest = 0.06f;
	inline constexpr float AshlingIdleRest = 0.45f;
	inline constexpr float AshlingIdleRestSpread = 1.1f;
	inline constexpr float AshlingNear = 1.0f;
	inline constexpr float AshlingFar = 2.4f;
	inline constexpr float AshlingLeash = 3.4f;
	inline constexpr float AshlingWindup = 0.24f;
	inline constexpr float AshlingWindupStagger = 0.08f;
	inline constexpr float AshlingPounceRange = 2.6f;
	inline constexpr float AshlingPounceReach = 3.2f;
	inline constexpr float AshlingPounceSeconds = 0.3f;
	inline constexpr float AshlingBounceSeconds = 0.24f;
	inline constexpr float AshlingHuntSeconds = 5.0f;
	inline constexpr float AshlingFocusSeconds = 4.0f;
	inline constexpr float AshlingAggroRange = 9.0f;
	inline constexpr float AshlingChaseLeash = 11.0f;
	inline constexpr float AshlingAmbushRange = 3.0f;
	inline constexpr float AshlingCircleNear = 1.3f;
	inline constexpr float AshlingCircleFar = 2.1f;
	inline constexpr float AshlingBlinkRange = 8.0f;
	inline constexpr float AshlingStuckSeconds = 0.8f;
	inline constexpr float AshlingFeedReach = 2.0f;
	inline constexpr int32_t AshlingFeedHeal = 3;
	inline constexpr float AshlingSeekRadius = 3.0f;
	inline constexpr float AshlingCallScale = 0.75f;
	inline constexpr float AshlingPingScale = 0.5f;
	inline constexpr float AshlingPostSeconds = 4.0f;
	inline constexpr float AshlingPostRadius = 1.0f;
	inline constexpr float AshlingDyingSeconds = 0.4f;
	inline constexpr float AshlingRekindle = 1.5f;
	inline constexpr float AshlingSputter = 1.6f;

	inline constexpr float FrostNovaWindow = 1.2f;
	static_assert(FrostNovaWindow < Abilities[size_t(AbilityId::GlacialNova)].EffectDuration);
	inline constexpr float FrostNovaUnripe = 0.3f;
	inline constexpr float FrostNovaRipe = 0.8f;
	inline constexpr float FrostNovaUnripeScale = 0.5f;
	inline constexpr float FrostNovaBrittlePush = 1.2f;
	static_assert(FrostNovaRipe < FrostNovaWindow);

	inline bool IsNovaBrittle(float age)
	{
		return age >= FrostNovaRipe;
	}

	inline float NovaRipeness(float age)
	{
		return std::clamp((age - FrostNovaUnripe) / (FrostNovaRipe - FrostNovaUnripe), 0.0f, 1.0f);
	}

	inline float NovaEruptionScale(float age)
	{
		return FrostNovaUnripeScale + (1.0f - FrostNovaUnripeScale) * NovaRipeness(age);
	}

	inline float NovaEruptionPush(float age)
	{
		return IsNovaBrittle(age) ? FrostNovaBrittlePush : NovaEruptionScale(age);
	}
	inline constexpr float ChargeHoldSeconds = 1.0f;
	inline constexpr float SpearFullSpeed = 23.0f;
	inline constexpr float SpearFullRange = 7.5f;
	inline constexpr float SpearFullRadius = 0.38f;
	inline constexpr float SpearFullPush = 24.0f;
	inline constexpr int32_t SpearTapDamage = 8;
	inline constexpr int32_t SpearFullDamage = 22;
	inline constexpr float SpearFullChill = 2.2f;
	inline constexpr uint8_t SpearFullPierce = 2;
	inline constexpr float SpearFullSize = 2.6f;
	inline constexpr float SpearBurstRadius = 1.3f;
	inline constexpr int32_t SpearBurstDamage = 10;
	inline constexpr float SpearBurstPush = 10.0f;
	inline constexpr float SpearBurstChill = 1.0f;
	inline constexpr float SpearPinReach = 2.0f;
	inline constexpr float SpearPinCarry = 0.1f;
	inline constexpr float SpearPinSeconds = 0.5f;
	inline constexpr float SpearPinEnemySeconds = 0.9f;
	inline constexpr float FireballFullSpeed = 12.0f;
	inline constexpr float FireballFullRange = 7.0f;
	inline constexpr float FireballFullRadius = 0.56f;
	inline constexpr float FireballFullBlast = 2.6f;
	inline constexpr float FireballFullPush = 32.0f;
	inline constexpr int32_t FireballFullDamage = 26;
	inline constexpr float FireballFullSize = 2.6f;
	inline constexpr float HexShieldDurability = 30.0f;
	inline constexpr float HexShieldManaPerPoint = 0.5f;
	inline constexpr float HexShieldMendDelay = 1.0f;
	inline constexpr float HexShieldMendRate = 0.25f;
	inline constexpr float HexShieldBreakCooldown = 7.0f;
	inline constexpr float HexShieldBrace = 0.25f;
	inline constexpr float HexShieldOverhead = 0.35f;
	inline constexpr float DiamondWardDurability = 30.0f;
	inline constexpr float DiamondWardBreakCooldown = 1.3f;
	inline constexpr float DiamondWardReach = 0.62f;
	inline constexpr uint8_t DiamondWardReflects = 2;
	inline constexpr float DiamondWardShatterSeconds = 0.5f;
	inline constexpr float SpikeAimDeadzone = 0.35f;
	inline constexpr float SpikeGroundStep = 0.2f;
	inline constexpr AbilityId EclipseBlades[] = { AbilityId::EclipseSun, AbilityId::EclipseMoon };
	inline constexpr float EclipseBow = 0.6f;
	inline constexpr float EclipseNearest = 0.25f;
	inline constexpr float EclipseLaunchSeconds = 0.1f;
	inline constexpr float EclipseSecondsPerMeter = 0.063f;
	inline constexpr float EclipseCloseSeconds = 0.08f;
	inline constexpr float EclipseClosePerMeter = 0.0185f;
	inline constexpr float EclipseCore = 0.5f;
	inline constexpr float EclipseOuterDamage = 0.4f;
	inline constexpr float EclipseOuterPush = 0.6f;
	inline constexpr float EclipseOvershoot = 0.15f;
	inline constexpr float EclipseMeet = 1.0f;
	inline constexpr float EclipseEnemyStun = 0.35f;
	inline constexpr uint32_t ObsidianVolley = 7;
	inline constexpr float ObsidianSpread = 0.56f;
	inline constexpr float ObsidianFlare = 1.35f;
	inline constexpr float LavaDamagePerSecond = 14.0f;
	inline constexpr float AfterburnSeconds = 0.8f;
	inline constexpr float AfterburnDamagePerSecond = 8.0f;
	inline constexpr float BrawlDraftSeconds = 20.0f;
	inline constexpr float BrawlPickSeconds = 12.0f;
	inline constexpr float BrawlCountdownSeconds = 3.0f;
	inline constexpr float BrawlOverSeconds = 3.5f;
	inline constexpr float CollapseGrace = 9.0f;
	inline constexpr float CollapseRate = 0.13f;
	inline constexpr float CollapseMinRadius = 2.8f;
	inline constexpr float CollapseJitter = 1.6f;
	inline constexpr float FinalCollapseStart = 92.0f;
	inline constexpr float FinalCollapseRate = 0.3f;
	inline constexpr float CollapseWarning = 2.5f;
	inline constexpr float BrawlSpawnRing = 0.62f;
	inline constexpr uint16_t RoundWinPoints = 3;
	inline constexpr uint16_t KnockoutPoints = 1;
	inline constexpr uint16_t PlacementPoints[] = { 3, 2, 1 };
	inline constexpr float DamagePushScale = 0.3f;
	inline constexpr float DamagePullScale = 0.55f;
	inline constexpr float BrawlMana = 100.0f;
	inline constexpr float BrawlManaRegen = 16.0f;
	inline constexpr float DamageCreditSeconds = 8.0f;
	inline constexpr float AssistShare = 0.3f;
	inline constexpr float LakeScale = 1.4f;
	inline constexpr float LakeAspect = 1.8f;
	inline constexpr float LakeBays = 0.14f;
	inline constexpr float IceFriction = 0.625f;
	inline constexpr float IceBounce = 0.8f;
	inline constexpr float BounceSpeed = 2.0f;
	inline constexpr float HoleStartRadius = 0.9f;
	inline constexpr float HoleRate = 0.062f;
	inline constexpr float HoleSpawnClearance = 2.6f;
	inline constexpr float WaterDamagePerSecond = 13.0f;
	inline constexpr float RuinsScale = 2.0f;
	inline constexpr float RuinsStartRadius = 10.6f;
	inline constexpr float RuinsSpawnRank = 4.0f;
	inline constexpr float SkyFallSeconds = 0.9f;
	inline constexpr float PeakScale = 2.0f;
	inline constexpr float PeakStartRadius = 8.2f;
	inline constexpr float PeakSpawnRank = 4.3f;
	inline constexpr float BoltFirst = 7.0f;
	inline constexpr float BoltWarning = 1.6f;
	inline constexpr float BoltLinger = 1.0f;
	inline constexpr float BoltRadius = 1.35f;
	inline constexpr float BoltIntervalEarly = 3.2f;
	inline constexpr float BoltIntervalLate = 1.3f;
	inline constexpr float BoltPush = 7.0f;
	inline constexpr float BoltStun = 0.35f;
	inline constexpr int32_t BoltDamage = 14;
	inline constexpr float FuryFull = 46.0f;
	inline constexpr float MetalDamagePerSecond = 20.0f;
	inline constexpr float SmoulderDamagePerSecond = 8.0f;
	inline constexpr int32_t FrontDamage = 15;
	inline constexpr float FrontPush = 6.0f;
	inline constexpr float ForgeLookAhead = 30.0f;
	inline constexpr float CrustSeconds = 4.2f;
	inline constexpr float CrustMelt = 1.0f;
	inline constexpr float NovaCrustShare = 0.8f;
	inline constexpr float SpearCrustRadius = 1.15f;
	inline constexpr float SpearCrustCharged = 1.6f;
	inline constexpr float SteadyFury = 0.3f;
	inline constexpr float RingStart = 30.0f;
	inline constexpr float RingWarning = 6.0f;
	inline constexpr float RingSettle = 66.0f;
	inline constexpr float RingClose = 78.0f;
	inline constexpr float RingClosing = 10.0f;
	inline constexpr float RingOuter = 17.5f;
	inline constexpr float RingInner = 4.4f;
	inline constexpr float RingDamageEarly = 7.0f;
	inline constexpr float RingDamageLate = 16.0f;
	inline constexpr float HallRingStart = 22.0f;
	inline constexpr float HallRingSettle = 64.0f;
	inline constexpr float HallRingClose = 74.0f;
	inline constexpr float HallRingClosing = 8.0f;
	inline constexpr float HallRingOuter = 20.0f;
	inline constexpr float HallRingInner = 6.4f;

	struct EclipseArc
	{
		Vec2 Start;
		Vec2 Velocity;
		float Turn = 0.0f;
		float Seconds = 0.0f;
	};

	inline float EclipseSeconds(float distance)
	{
		return EclipseLaunchSeconds + distance * EclipseSecondsPerMeter;
	}

	inline float EclipseClose(float distance)
	{
		return EclipseCloseSeconds + distance * EclipseClosePerMeter;
	}

	inline float EclipseSpan(float distance)
	{
		return EclipseSeconds(distance) + EclipseClose(distance);
	}

	inline float EclipseDistance(float span)
	{
		return std::max((span - EclipseLaunchSeconds - EclipseCloseSeconds) / (EclipseSecondsPerMeter + EclipseClosePerMeter), EclipseNearest);
	}

	inline Vec2 EclipseTarget(Vec2 origin, Vec2 target, Vec2 direction)
	{
		return Length(target - origin) >= EclipseNearest ? target : origin + Normalize(direction) * EclipseNearest;
	}

	inline Vec2 EclipsePoint(Vec2 from, Vec2 to, bool left, float t)
	{
		const Vec2 across = to - from;
		const float distance = std::max(Length(across), 0.1f);
		const Vec2 axis = across / distance;
		const float heading = EclipseBow * (1.0f - 2.0f * t);
		const float radius = distance / (2.0f * std::sin(EclipseBow));
		return from + axis * ((std::sin(EclipseBow) - std::sin(heading)) * radius) + Perpendicular(axis) * ((std::cos(heading) - std::cos(EclipseBow)) * radius * (left ? 1.0f : -1.0f));
	}

	inline EclipseArc GetEclipseArc(Vec2 from, Vec2 to, bool left, float offset)
	{
		const float distance = std::max(Length(to - from), 0.1f);
		const float length = distance * EclipseBow / std::sin(EclipseBow);
		const float start = std::min(offset / length, 0.3f);
		const float side = left ? 1.0f : -1.0f;
		EclipseArc arc;
		arc.Seconds = EclipseSeconds(distance);
		arc.Start = EclipsePoint(from, to, left, start);
		arc.Velocity = FromAngle(AngleOf(to - from) + side * EclipseBow * (1.0f - 2.0f * start)) * (length * (1.0f - start) / arc.Seconds);
		arc.Turn = -side * 2.0f * EclipseBow * (1.0f - start) / arc.Seconds;
		return arc;
	}

	inline float BrawlStartRadius(uint32_t players, BrawlShape shape = BrawlShape::Disc)
	{
		if (shape == BrawlShape::Ruins)
			return RuinsStartRadius;
		if (shape == BrawlShape::Peak)
			return PeakStartRadius;
		return std::clamp(6.5f + 1.1f * float(players), 8.5f, 12.0f);
	}

	inline BrawlShape ShapeOf(MapKind map)
	{
		switch (map)
		{
		case MapKind::FrozenLake:
			return BrawlShape::Lake;
		case MapKind::SkyRuins:
			return BrawlShape::Ruins;
		case MapKind::StormPeak:
			return BrawlShape::Peak;
		case MapKind::Caldera:
			return BrawlShape::Caldera;
		default:
			return BrawlShape::Disc;
		}
	}

	struct BrawlTerms
	{
		const char* Hazard = "";
		const char* Floor = "";
		const char* Breaking = "";
		const char* Sudden = "";
		const char* Out = "";
		const char* Fell = "";
		const char* Danger = "";
		const char* Place = "";
		const char* Title = "";
		const char* Rules = "";
	};

	inline const BrawlTerms& TermsFor(MapKind map)
	{
		static constexpr BrawlTerms Caldera{ "molten metal", "iron", "The forge is overflowing", "Sudden death, the heart floods", "Burned Away", "burned in the molten metal", "You are burning! Get out of the metal", "Molten Heart", "the Molten Heart",
			"Spells hurt and cost mana, and they still nudge. The titan's crucible pours molten metal down the sword-shaped trench, the pit below the plate burns, and late in the round the forge floods the plate from the edge inward." };
		static constexpr BrawlTerms Lake{ "freezing water", "ice", "The ice is breaking up", "Sudden death, the last floe is sinking", "Through the Ice", "went through the ice", "You are freezing! Get back onto the ice", "lake", "the Frozen Lake",
			"Spells hurt and cost mana, and on the ice even a nudge slides far. Snow drifts grip, ice pillars bounce you back, and the ice breaks up from the shore and around the air holes." };
		static constexpr BrawlTerms Ruins{ "abyss", "stone", "The core's field is closing in", "Sudden death, the field has closed", "Lost to the Sky", "fell from the ruins", "The field is burning you! Get inside the circle", "ruins", "the Sky Ruins",
			"Spells hurt and cost mana, and they still nudge. Whoever falls off is out. A hole gapes in the middle of the observatory, and the old core's burning field closes in around it, driving everyone toward the drop." };
		static constexpr BrawlTerms Peak{ "abyss", "rock", "The storm is closing in", "Sudden death, the storm has closed over the circle", "Lost to the Storm", "fell from the peak", "The storm is tearing at you! Get inside the circle", "peak", "the Storm Peak",
			"Spells hurt and cost mana, and they still nudge. Off the edge you're out. Lightning falls at random where the ground crackles, and later the storm closes in on the ritual circle at the summit." };
		switch (map)
		{
		case MapKind::FrozenLake:
			return Lake;
		case MapKind::SkyRuins:
			return Ruins;
		case MapKind::StormPeak:
			return Peak;
		default:
			return Caldera;
		}
	}

	inline float ShapeScale(BrawlShape shape)
	{
		return shape == BrawlShape::Ruins ? RuinsScale : shape == BrawlShape::Peak ? PeakScale : 1.0f;
	}

	inline Vec2 ArenaPoint(const CollapsePlan& plan, float angle, float radius)
	{
		const Vec2 direction = FromAngle(angle) * radius;
		if (plan.Shape == BrawlShape::Lake)
			return plan.Center + Vec2(direction.x * LakeScale, direction.y * LakeScale / LakeAspect);
		return plan.Center + direction * ShapeScale(plan.Shape);
	}

	inline float ArenaRank(const CollapsePlan& plan, Vec2 point)
	{
		const Vec2 offset = point - plan.Center;
		if (plan.Shape == BrawlShape::Lake)
			return Length(Vec2(offset.x, offset.y * LakeAspect)) / LakeScale;
		return Length(offset) / ShapeScale(plan.Shape);
	}

	inline float SpawnRank(const CollapsePlan& plan)
	{
		return plan.Shape == BrawlShape::Ruins ? RuinsSpawnRank : plan.Shape == BrawlShape::Peak ? PeakSpawnRank : plan.StartRadius * BrawlSpawnRing;
	}

	inline float CollapseNoise(int32_t x, int32_t y, uint32_t seed)
	{
		uint32_t h = uint32_t(x) * 0x8DA6B343u ^ uint32_t(y) * 0xD8163841u ^ seed * 0xCB1AB31Fu;
		h ^= h >> 15;
		h *= 0x2C1B3C6Du;
		h ^= h >> 12;
		h *= 0x297A2D39u;
		h ^= h >> 15;
		return float(h & 0xFFFFu) / 65535.0f;
	}

	struct CellCoord
	{
		int32_t X = 0;
		int32_t Y = 0;

		bool operator==(const CellCoord&) const = default;
	};

	inline constexpr float ChunkSize = 2.0f;

	inline Vec2 CellSeed(CellCoord cell)
	{
		return { float(cell.X) + 0.2f + 0.6f * CollapseNoise(cell.X, cell.Y, 0x51A7u), float(cell.Y) + 0.2f + 0.6f * CollapseNoise(cell.X, cell.Y, 0x7E3Bu) };
	}

	inline Vec2 ChunkSeed(CellCoord chunk)
	{
		return Vec2(float(chunk.X) + 0.2f + 0.6f * CollapseNoise(chunk.X, chunk.Y, 0x3C91u), float(chunk.Y) + 0.2f + 0.6f * CollapseNoise(chunk.X, chunk.Y, 0x95D3u)) * ChunkSize;
	}

	template<typename SeedOf>
	CellCoord NearestSeed(Vec2 point, Vec2 lattice, SeedOf seedOf)
	{
		const int32_t x = int32_t(std::floor(lattice.x));
		const int32_t y = int32_t(std::floor(lattice.y));
		CellCoord best{ x, y };
		float nearest = std::numeric_limits<float>::max();
		for (int32_t dy = -1; dy <= 1; dy++)
			for (int32_t dx = -1; dx <= 1; dx++)
				if (const float distance = LengthSquared(point - seedOf(CellCoord{ x + dx, y + dy })); distance < nearest)
				{
					nearest = distance;
					best = { x + dx, y + dy };
				}
		return best;
	}

	inline CellCoord CellAt(Vec2 position)
	{
		return NearestSeed(position, position, CellSeed);
	}

	inline CellCoord ChunkOf(CellCoord cell)
	{
		const Vec2 seed = CellSeed(cell);
		return NearestSeed(seed, seed / ChunkSize, ChunkSeed);
	}

	inline uint32_t HoleCount(const CollapsePlan& plan)
	{
		return plan.Shape != BrawlShape::Lake ? 0u : plan.StartRadius >= 10.5f ? 3u : 2u;
	}

	inline Vec2 HoleCenter(const CollapsePlan& plan, uint32_t index)
	{
		const float angle = 2.0f * Pi * (float(index) + 0.7f * CollapseNoise(int32_t(index), 0x4C, plan.Seed)) / float(std::max(HoleCount(plan), 1u));
		return ArenaPoint(plan, angle, plan.StartRadius * (0.36f + 0.3f * CollapseNoise(int32_t(index), 0x4D, plan.Seed)));
	}

	inline float HoleCollapseTime(const CollapsePlan& plan, Vec2 point)
	{
		float time = 1e6f;
		for (uint32_t i = 0; i < HoleCount(plan); i++)
		{
			const float reach = Length(point - HoleCenter(plan, i)) - HoleStartRadius;
			time = std::min(time, reach <= 0.0f ? -1e6f : reach / HoleRate);
		}
		return time;
	}

	inline float LakeOutline(const CollapsePlan& plan, Vec2 seed)
	{
		if (plan.Shape != BrawlShape::Lake)
			return 1.0f;
		const Vec2 offset = seed - plan.Center;
		const float angle = std::atan2(offset.y * LakeAspect, offset.x);
		const float first = 6.2832f * CollapseNoise(1, 0x4E, plan.Seed);
		const float second = 6.2832f * CollapseNoise(2, 0x4E, plan.Seed);
		const float third = 6.2832f * CollapseNoise(3, 0x4E, plan.Seed);
		const float fourth = 6.2832f * CollapseNoise(4, 0x4E, plan.Seed);
		return 1.0f + LakeBays * (0.55f * std::sin(3.0f * angle + first) + 0.5f * std::sin(5.0f * angle + second) + 0.4f * std::sin(7.0f * angle + third) + 0.32f * std::sin(11.0f * angle + fourth));
	}

	inline float PlannedCollapseTime(const CollapsePlan& plan, Vec2 seed, CellCoord chunk)
	{
		if (plan.Shape == BrawlShape::Peak || plan.Shape == BrawlShape::Ruins)
			return 1e6f;
		const float shaped = ArenaRank(plan, seed) * LakeOutline(plan, seed);
		const float rank = shaped + (CollapseNoise(chunk.X, chunk.Y, plan.Seed) - 0.5f) * CollapseJitter;
		if (rank >= plan.StartRadius)
			return -1e6f;
		const float hole = HoleCollapseTime(plan, seed);
		if (plan.Steady)
			return hole < 0.0f ? hole : 1e6f;
		if (rank >= CollapseMinRadius)
			return std::min(hole, CollapseGrace + (plan.StartRadius - rank) / CollapseRate);
		const float settled = CollapseGrace + (plan.StartRadius - CollapseMinRadius) / CollapseRate;
		return std::min(hole, std::max(settled, FinalCollapseStart) + (CollapseMinRadius - rank) / FinalCollapseRate);
	}

	inline float ChunkCollapseTime(const CollapsePlan& plan, CellCoord chunk)
	{
		const Vec2 seed = ChunkSeed(chunk);
		float time = PlannedCollapseTime(plan, seed, chunk);
		for (uint32_t i = 0; i < std::min<uint32_t>(plan.CraterCount, MaxCraters); i++)
			if (const Crater& crater = plan.Craters[i]; LengthSquared(seed - crater.Center) <= crater.Radius * crater.Radius)
				time = std::min(time, crater.Time);
		return time;
	}

	inline float TileCollapseTime(const CollapsePlan& plan, int32_t x, int32_t y)
	{
		return ChunkCollapseTime(plan, ChunkOf({ x, y }));
	}

	inline bool UsesForge(const Level& level)
	{
		return level.Kind == MapKind::Caldera;
	}

	inline float PositionCollapseTime(const Level& level, const CollapsePlan& plan, Vec2 position)
	{
		if (UsesForge(level))
			return !OnForgePlate(position) ? -1e6f : plan.Steady ? 1e6f : FloodTimeAt(ForgeLocal(position));
		const CellCoord cell = CellAt(position);
		return TileCollapseTime(plan, cell.X, cell.Y);
	}

	inline bool IsLavaTerrain(const Level& level, Vec2 position)
	{
		const CellCoord cell = CellAt(position);
		const TerrainId terrain = level.Map.GetTerrain(cell.X, cell.Y);
		if (IsBrawlHazard(terrain))
			return true;
		if (IsBrawlFloor(terrain))
			return false;
		return IsBrawlHazard(level.Map.GetTerrain(int32_t(std::floor(position.x)), int32_t(std::floor(position.y))));
	}

	inline std::span<const Crust> CrustsOf(const CollapsePlan& plan)
	{
		return { plan.Crusts.data(), std::min<size_t>(plan.CrustCount, MaxCrusts) };
	}

	inline bool OnCrust(const CollapsePlan& plan, float clock, Vec2 position)
	{
		if (plan.Shape != BrawlShape::Caldera)
			return false;
		for (const Crust& crust : CrustsOf(plan))
			if (clock >= crust.Time && clock < crust.Time + CrustSeconds && LengthSquared(position - crust.Center) <= crust.Radius * crust.Radius)
				return true;
		return false;
	}

	inline bool IsBrawlLava(const Level& level, const CollapsePlan& plan, float clock, Vec2 position)
	{
		if (OnCrust(plan, clock, position))
			return false;
		if (UsesForge(level))
			return ForgeHazardAt(position, clock, plan.Steady) != ForgeHazard::None;
		if (!level.Peak.IsEmpty())
			return level.Peak.RimDistance(position) < 0.0f;
		if (!level.Hall.IsEmpty())
			return level.Hall.Outline.RimDistance(position) < 0.0f;
		const CellCoord cell = CellAt(position);
		const TerrainId terrain = level.Map.GetTerrain(cell.X, cell.Y);
		if (IsBrawlHazard(terrain))
			return true;
		if (IsBrawlFloor(terrain))
			return TileCollapseTime(plan, cell.X, cell.Y) <= clock;
		return level.Skyborne || IsBrawlHazard(level.Map.GetTerrain(int32_t(std::floor(position.x)), int32_t(std::floor(position.y))));
	}

	inline bool IsBrawlLava(const Level& level, const BrawlStatus& brawl, Vec2 position)
	{
		return IsBrawlLava(level, brawl.Plan, brawl.Clock, position);
	}

	inline float GroundLeft(const Level& level, const CollapsePlan& plan, float clock, Vec2 position)
	{
		if (!level.Peak.IsEmpty())
			return level.Peak.RimDistance(position) < 0.0f ? 0.0f : 1e6f;
		if (!level.Hall.IsEmpty())
			return level.Hall.Outline.RimDistance(position) < 0.0f ? 0.0f : 1e6f;
		if (UsesForge(level))
		{
			if (ForgeHazardAt(position, clock, plan.Steady) != ForgeHazard::None)
				return 0.0f;
			const Vec2 local = ForgeLocal(position);
			const float metal = InTrench(local) && !OnBridge(local) ? NextMetalTime(local, clock, ForgeLookAhead) : 1e9f;
			return std::min(metal, PositionCollapseTime(level, plan, position)) - clock;
		}
		const CellCoord cell = CellAt(position);
		if (!IsBrawlFloor(level.Map.GetTerrain(cell.X, cell.Y)))
			return 0.0f;
		return TileCollapseTime(plan, cell.X, cell.Y) - clock;
	}

	inline bool SinksProps(const Level& level)
	{
		return (level.Skyborne && level.Hall.IsEmpty()) || level.Kind == MapKind::FrozenLake;
	}

	inline bool PropFallen(const Level& level, const CollapsePlan& plan, float clock, const PlacedProp& prop)
	{
		if (!level.Hall.IsEmpty())
			return false;
		const CellCoord cell = CellAt(prop.Position);
		if (level.Kind == MapKind::FrozenLake)
			return prop.Id == PropId::IcePillar && TileCollapseTime(plan, cell.X, cell.Y) <= clock;
		return level.Skyborne && TileCollapseTime(plan, cell.X, cell.Y) <= clock;
	}

	inline void SinkFallenProps(Level& level, const CollapsePlan& plan, float clock)
	{
		if (!SinksProps(level))
			return;
		level.Sunk.resize(level.Shapes.size(), 0);
		uint32_t prop = UINT32_MAX;
		uint8_t fallen = 0;
		for (size_t i = 0; i < level.ShapeProps.size(); i++)
		{
			if (level.ShapeProps[i] != prop)
			{
				prop = level.ShapeProps[i];
				fallen = PropFallen(level, plan, clock, level.Props[prop]) ? 1 : 0;
			}
			level.Sunk[i] = fallen;
		}
	}

	struct StormRing
	{
		Vec2 Center;
		float Radius = 1e9f;
		float Damage = 0.0f;
		bool Active = false;

		bool Outside(Vec2 position) const { return Active && LengthSquared(position - Center) > Radius * Radius; }
	};

	inline StormRing RingAt(const CollapsePlan& plan, float clock)
	{
		StormRing ring;
		ring.Center = plan.Center;
		const bool hall = plan.Shape == BrawlShape::Ruins;
		const float start = hall ? HallRingStart : RingStart;
		const float settle = hall ? HallRingSettle : RingSettle;
		const float close = hall ? HallRingClose : RingClose;
		const float closing = hall ? HallRingClosing : RingClosing;
		const float outer = hall ? HallRingOuter : RingOuter;
		const float inner = hall ? HallRingInner : RingInner;
		if ((plan.Shape != BrawlShape::Peak && !hall) || plan.Steady || clock < start)
			return ring;
		ring.Active = true;
		ring.Radius = outer + (inner - outer) * std::clamp((clock - start) / (settle - start), 0.0f, 1.0f);
		if (clock > close)
			ring.Radius *= std::max(1.0f - (clock - close) / closing, 0.0f);
		ring.Damage = RingDamageEarly + (RingDamageLate - RingDamageEarly) * std::clamp((clock - start) / (close + closing - start), 0.0f, 1.0f);
		return ring;
	}

	inline float HallDusk(const CollapsePlan& plan, float clock)
	{
		if (plan.Shape != BrawlShape::Ruins || plan.Steady)
			return 0.0f;
		return std::clamp(clock / (HallRingClose + HallRingClosing), 0.0f, 1.0f);
	}

	inline float StormBuild(const CollapsePlan& plan, float clock)
	{
		return plan.Shape == BrawlShape::Peak ? std::clamp(0.25f + 0.75f * clock / RingSettle, 0.25f, 1.0f) : 0.0f;
	}

	inline float BoltReach(const CollapsePlan& plan, float clock)
	{
		const StormRing ring = RingAt(plan, clock);
		return ring.Active ? std::min(ring.Radius, RingOuter) : RingOuter;
	}

	inline float BoltInterval(float reach)
	{
		return BoltIntervalEarly + (BoltIntervalLate - BoltIntervalEarly) * std::clamp((RingOuter - reach) / (RingOuter - RingInner), 0.0f, 1.0f);
	}

	inline std::span<const LightningBolt> BoltsOf(const CollapsePlan& plan)
	{
		return { plan.Bolts.data(), std::min<size_t>(plan.BoltCount, MaxBolts) };
	}

	inline const LightningBolt* BoltStriking(const CollapsePlan& plan, Vec2 position, float from, float to)
	{
		for (const LightningBolt& bolt : BoltsOf(plan))
			if (bolt.Time > from && bolt.Time <= to && LengthSquared(position - bolt.Center) <= BoltRadius * BoltRadius)
				return &bolt;
		return nullptr;
	}

	inline std::optional<float> BoltThreat(const CollapsePlan& plan, Vec2 position, float clock, float margin = 0.0f)
	{
		std::optional<float> first;
		for (const LightningBolt& bolt : BoltsOf(plan))
			if (bolt.Time > clock && LengthSquared(position - bolt.Center) <= (BoltRadius + margin) * (BoltRadius + margin) && (!first || bolt.Time < *first))
				first = bolt.Time;
		return first;
	}

	inline float CalderaFury(const CollapsePlan& plan, float clock)
	{
		if (plan.Shape != BrawlShape::Caldera)
			return 0.0f;
		return plan.Steady ? SteadyFury : std::clamp(clock / FuryFull, 0.0f, 1.0f);
	}

	inline float SurfaceFriction(const Level& level, Vec2 position)
	{
		const CellCoord cell = CellAt(position);
		return level.Map.GetTerrain(cell.X, cell.Y) == TerrainId::Ice ? IceFriction : 1.0f;
	}

	struct ChargedShot
	{
		float Speed = 0.0f;
		float Range = 0.0f;
		float Radius = 0.0f;
		float Push = 0.0f;
		float DamageScale = 1.0f;
		float Chill = 0.0f;
		uint8_t Pierce = 0;
		float Size = 1.0f;
		float Blast = 0.0f;
	};

	inline float SpearDamageScale(float power, int32_t tap)
	{
		return (float(tap) + float(SpearFullDamage - tap) * std::clamp(power, 0.0f, 1.0f)) / float(std::max(GetAbility(AbilityId::FrostSpear).BrawlDamage, 1));
	}

	inline ChargedShot SpearShot(float power)
	{
		const AbilityDef& spear = GetAbility(AbilityId::FrostSpear);
		const float p = std::clamp(power, 0.0f, 1.0f);
		const auto mix = [p](float tap, float full) { return tap + (full - tap) * p; };
		return {
			.Speed = mix(spear.ProjectileSpeed, SpearFullSpeed),
			.Range = mix(spear.ProjectileRange, SpearFullRange),
			.Radius = mix(spear.ProjectileRadius, SpearFullRadius),
			.Push = mix(spear.Push, SpearFullPush),
			.DamageScale = SpearDamageScale(p, SpearTapDamage),
			.Chill = mix(spear.Chill, SpearFullChill),
			.Pierce = p >= 0.999f ? SpearFullPierce : uint8_t(0),
			.Size = mix(1.0f, SpearFullSize),
		};
	}

	inline ChargedShot FireballShot(float power)
	{
		const AbilityDef& fireball = GetAbility(AbilityId::PurpleFireball);
		const float p = std::clamp(power, 0.0f, 1.0f);
		const auto mix = [p](float tap, float full) { return tap + (full - tap) * p; };
		return {
			.Speed = mix(fireball.ProjectileSpeed, FireballFullSpeed),
			.Range = mix(fireball.ProjectileRange, FireballFullRange),
			.Radius = mix(fireball.ProjectileRadius, FireballFullRadius),
			.Push = mix(fireball.Push, FireballFullPush),
			.DamageScale = mix(float(fireball.BrawlDamage), float(FireballFullDamage)) / float(std::max(fireball.BrawlDamage, 1)),
			.Size = mix(1.0f, FireballFullSize),
			.Blast = mix(fireball.ImpactRadius, FireballFullBlast),
		};
	}

	inline uint8_t CardPierce(AbilityId id, CardMask cards)
	{
		return id == AbilityId::ObsidianBlades && HasCard(cards, CardId::RazorGlass) ? 1 : 0;
	}

	inline bool IsChargedShot(AbilityId id)
	{
		return id == AbilityId::FrostSpear || id == AbilityId::PurpleFireball;
	}

	inline ChargedShot ChargedShotOf(const AbilityDef& ability, float power)
	{
		if (ability.Id == AbilityId::FrostSpear)
			return SpearShot(power);
		if (ability.Id == AbilityId::PurpleFireball)
			return FireballShot(power);
		return { .Speed = ability.ProjectileSpeed, .Range = ability.ProjectileRange, .Radius = ability.ProjectileRadius, .Push = ability.Push, .Chill = ability.Chill, .Blast = ability.ImpactRadius };
	}

	inline ProjectilePattern ShotPattern(const AbilityDef& ability, ProjectilePattern pattern, float charge, float speedScale)
	{
		if (ability.Id == AbilityId::ObsidianBlades)
		{
			pattern.Spread = ObsidianSpread * float(pattern.Count - 1) / float(ObsidianVolley - 1);
			pattern.Flare = ObsidianFlare;
			return pattern;
		}
		if (!IsChargedShot(ability.Id))
			return pattern;
		const ChargedShot shot = ChargedShotOf(ability, charge);
		pattern.Speed = shot.Speed * speedScale;
		pattern.Pierce = uint8_t(std::min(pattern.Pierce + shot.Pierce, 8));
		return pattern;
	}

	inline ProjectilePattern BladePattern()
	{
		return ShotPattern(GetAbility(AbilityId::ObsidianBlades), { .Count = ObsidianVolley }, 0.0f, 1.0f);
	}

	inline float ChargedRange(const AbilityDef& ability, float charge)
	{
		return ChargedShotOf(ability, charge).Range;
	}

	inline float BrawlCooldownOf(AbilityId id)
	{
		const AbilityDef& def = GetAbility(id);
		return def.BrawlCooldown > 0.0f ? def.BrawlCooldown : def.Cooldown;
	}

	inline SkillTraits MakeBrawlSkill(AbilityId id, float cooldownScale)
	{
		const AbilityDef& def = GetAbility(id);
		SkillTraits skill;
		skill.Ability = id;
		skill.Usable = true;
		skill.CastTime = def.CastTime;
		skill.ChargeTime = def.ChargeTime;
		skill.Cooldown = BrawlCooldownOf(id) * cooldownScale;
		skill.MoveScale = def.CastMove;
		skill.ManaCost = def.BrawlMana;
		if (def.Kind == AbilityKind::Ward)
			skill.Durability = DiamondWardDurability;
		if (def.Kind == AbilityKind::Shield)
			skill.Durability = HexShieldDurability;
		return skill;
	}

	inline bool Refracts(AbilityId id)
	{
		const AbilityKind kind = GetAbility(id).Kind;
		return (kind == AbilityKind::Projectile || kind == AbilityKind::Ground);
	}

	inline float SigilArea(CardMask cards, float scale)
	{
		if (HasCard(cards, CardId::WideSigils))
			scale = GrowArea(scale, 1.0f + WideSigilsArea);
		if (HasCard(cards, CardId::Epicenter))
			scale = GrowArea(scale, 1.0f + EpicenterArea);
		return scale;
	}

	inline float SwordAreaFromCards(CardMask cards)
	{
		return SigilArea(cards, HasCard(cards, CardId::ColossusBlade) ? ColossusArea : 1.0f);
	}

	inline bool IsAreaSpell(AbilityId id)
	{
		const AbilityDef& def = GetAbility(id);
		return CreditOf(id) == AbilityId::CrystalSword || def.Kind == AbilityKind::Ground || def.Kind == AbilityKind::Nova || def.ImpactRadius > 0.0f;
	}

	inline bool Quakes(AbilityId id)
	{
		if (id >= AbilityId::Count)
			return false;
		const AbilityId spell = CreditOf(id);
		return !IsBasic(spell) && spell != AbilityId::Ashlings && GetAbility(spell).Spell && IsAreaSpell(spell);
	}

	inline void ApplyApex(PlayerTraits& traits, CardMask cards)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			SkillTraits& skill = traits.Skills[slot];
			if (skill.IsEmpty())
				continue;
			if (HasCard(cards, CardId::ApexOfMagic))
			{
				skill.CastTime /= ApexMagicSpeed;
				skill.ChargeTime /= ApexMagicSpeed;
				skill.Cooldown /= ApexMagicSpeed;
				skill.ManaCost *= ApexMagicCost;
			}
			if (HasCard(cards, CardId::Refraction) && Refracts(skill.Ability))
				skill.Cooldown *= RefractionCooldown;
		}
		if (HasCard(cards, CardId::BloodMagic))
		{
			traits.MaxMana = 0.0f;
			traits.ManaRegen = 0.0f;
			traits.BloodRate = BloodMagicRate;
			traits.MaxHealth += int32_t(std::lround(float(traits.MaxHealth) * BloodMagicHealth));
			traits.Regeneration = BloodMagicRegen;
		}
		if (HasCard(cards, CardId::Archmage))
			traits.WeaveStacks = ArchmageStacks;
		traits.ShadeTime = ShadeSeconds;
		traits.ShadeUnseen = HasCard(cards, CardId::Unseen);
	}

	inline void ApplyCasting(PlayerTraits& traits, CardMask cards)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			SkillTraits& skill = traits.Skills[slot];
			if (skill.IsEmpty() || GetAbility(skill.Ability).Kind == AbilityKind::Shield)
				continue;
			if (IsAreaSpell(skill.Ability))
			{
				skill.AreaScale = SigilArea(cards, skill.AreaScale);
				if (HasCard(cards, CardId::Epicenter))
					skill.DamageScale *= EpicenterDamage;
			}
			if (HasCard(cards, CardId::SwiftRunes))
				skill.Cooldown *= SwiftRunesCooldown;
			if (HasCard(cards, CardId::QuickTongue))
			{
				skill.CastTime /= QuickTongueSpeed;
				skill.ChargeTime /= QuickTongueSpeed;
			}
		}
		traits.TempoStep = HasCard(cards, CardId::Tempo) ? TempoStep : 0.0f;
		traits.SnapWindow = HasCard(cards, CardId::SnapCast) ? SnapWindow : 0.0f;
	}

	inline void ApplyAspects(PlayerTraits& traits, CardMask cards)
	{
		int32_t health = 0;
		float mana = 0.0f;
		float cast = 1.0f;
		if (HasCard(cards, CardId::Fleet))
		{
			traits.MoveSpeed *= FleetSpeed;
			health -= FleetHealth;
		}
		if (HasCard(cards, CardId::Ironhide))
		{
			health += IronhideHealth;
			traits.Dodge.Cooldown += IronhideDodge;
		}
		if (HasCard(cards, CardId::SecondBreath))
			traits.BreathTime = SecondBreathSeconds;
		if (HasCard(cards, CardId::Nimble))
		{
			traits.Dodge.Cooldown -= NimbleDodge;
			mana -= NimbleMana;
		}
		if (HasCard(cards, CardId::Wellspring))
		{
			traits.ManaRegen *= WellspringRegen;
			mana -= WellspringMana;
		}
		if (HasCard(cards, CardId::Stoneskin))
			cast *= StoneskinCast;
		if (HasCard(cards, CardId::RecklessHaste))
			cast /= RecklessCast;
		traits.MaxHealth = std::max(traits.MaxHealth + health, traits.MaxHealth / 2);
		traits.MaxMana = std::max(traits.MaxMana + mana, traits.MaxMana * 0.5f);
		if (cast != 1.0f)
			for (SkillTraits& skill : traits.Skills)
			{
				skill.CastTime *= cast;
				skill.ChargeTime *= cast;
			}
	}

	inline void ApplySpellCards(PlayerTraits& traits, CardMask cards)
	{
		for (SkillTraits& skill : traits.Skills)
		{
			switch (skill.Ability)
			{
			case AbilityId::FrostSpear:
				if (HasCard(cards, CardId::HeldBreath))
				{
					skill.CastTime /= HeldBreathCharge;
					skill.ChargeTime /= HeldBreathCharge;
				}
				break;
			case AbilityId::HexShield:
				if (HasCard(cards, CardId::HexDome))
					skill.Durability *= HexDomeDurability;
				break;
			case AbilityId::GravityWell:
				if (HasCard(cards, CardId::RavenousGaze))
				{
					skill.AreaScale *= HorizonArea;
					skill.PushScale *= HorizonPull;
				}
				break;
			case AbilityId::Comet:
				if (HasCard(cards, CardId::FallingStar))
					skill.AreaScale *= FallingStarArea;
				break;
			case AbilityId::DarkBolt:
				if (HasCard(cards, CardId::LingeringVoid))
					skill.AreaScale *= LingeringVoidRing;
				break;
			default:
				break;
			}
		}
	}

	inline PlayerTraits MakeBrawlTraits(const BrawlLoadout& loadout, const MatchRules& rules)
	{
		PlayerTraits traits;
		traits.MoveSpeed = BrawlMoveSpeed * float(rules.MoveSpeed) / 100.0f * (HasCard(loadout.Cards, CardId::HeavyRobes) ? HeavyRobesSpeed : 1.0f);
		traits.MaxHealth = rules.Health;
		traits.MaxMana = float(rules.Mana) + (HasCard(loadout.Cards, CardId::DeepWell) ? DeepWellMana : 0.0f);
		traits.ManaRegen = BrawlManaRegen * float(rules.ManaRegen) / 100.0f * (HasCard(loadout.Cards, CardId::Quickening) ? QuickeningRegen : 1.0f);
		traits.OverloadEvery = HasCard(loadout.Cards, CardId::Overload) ? OverloadEvery : uint8_t(0);
		traits.CritChance = HasCard(loadout.Cards, CardId::Precise) ? PreciseChance : 0.0f;
		traits.CritMultiplier = PreciseMultiplier;
		traits.Skills[0] = MakeBrawlSkill(loadout.Basic, 1.0f);
		if (loadout.Basic == AbilityId::CrystalSword && HasCard(loadout.Cards, CardId::ColossusBlade))
		{
			traits.Skills[0].AreaScale = GrowArea(traits.Skills[0].AreaScale, ColossusArea);
			traits.Skills[0].CastTime *= ColossusPace;
		}
		for (uint32_t i = 0; i < BrawlSlots; i++)
		{
			traits.Skills[i + 1] = IsBrawlSpell(loadout.Spells[i]) ? MakeBrawlSkill(loadout.Spells[i], 1.0f) : SkillTraits{};
			if (loadout.Spells[i] == AbilityId::EarthSpike && HasCard(loadout.Cards, CardId::StoneBarrage))
			{
				traits.Skills[i + 1].Recasts = BarrageCharges;
				traits.Skills[i + 1].Cooldown *= BarrageCooldown;
			}
		}
		for (SkillTraits& skill : traits.Skills)
		{
			skill.CastTime /= float(rules.CastSpeed) / 100.0f;
			skill.ChargeTime /= float(rules.CastSpeed) / 100.0f;
			skill.Cooldown /= float(rules.CooldownSpeed) / 100.0f;
		}
		traits.Dodge = MakeBrawlSkill(AbilityId::Roll, 1.0f);
		traits.Dodge.Cooldown = BrawlDodgeCooldown;
		ApplySpellCards(traits, loadout.Cards);
		ApplyCasting(traits, loadout.Cards);
		ApplyAspects(traits, loadout.Cards);
		ApplyApex(traits, loadout.Cards);
		traits.Cards = loadout.Cards;
		if (const AbilityId forbidden = ForbiddenSpell(HeldForbidden(loadout.Cards)); forbidden != AbilityId::Count)
			traits.Skills[BrawlSlots + 1] = MakeBrawlSkill(forbidden, 1.0f);
		return traits;
	}

	inline PlayerTraits MakeBrawlTraits(const BrawlLoadout& loadout)
	{
		return MakeBrawlTraits(loadout, MatchRules{});
	}

	inline bool NeedsChosenSpell(const CardDef& card)
	{
		return (card.Kind == CardKind::Upgrade && !IsBasic(card.Spell)) || card.Needs != AbilityId::Count;
	}

	inline BrawlSpells DealSpells(Random& random)
	{
		std::array<AbilityId, std::size(BrawlSpellPool)> pool{};
		std::copy(std::begin(BrawlSpellPool), std::end(BrawlSpellPool), pool.begin());
		BrawlSpells spells{};
		for (uint32_t slot = 0; slot < BrawlSlots; slot++)
		{
			const uint32_t pick = slot + random.Below(uint32_t(pool.size()) - slot);
			std::swap(pool[slot], pool[pick]);
			spells[slot] = pool[slot];
		}
		return spells;
	}

	inline bool CardFitsLoadout(const BrawlLoadout& loadout, CardId id)
	{
		const CardDef& card = GetCard(id);
		if (HasCard(loadout.Cards, id) || (card.Modes & InBrawl) == 0)
			return false;
		if (card.Rarity == CardRarity::Apex && (loadout.Cards & ApexMask) != 0)
			return false;
		if (IsForbidden(id) && (loadout.Cards & ForbiddenMask) != 0)
			return false;
		if (HasCard(ForbiddenUpgradeMask, id) && (loadout.Cards & ForbiddenUpgradeMask) != 0)
			return false;
		if (card.NeedsCard != CardId::Count && !HasCard(loadout.Cards, card.NeedsCard))
			return false;
		const auto owns = [&](AbilityId spell) { return spell != AbilityId::Count && (spell == loadout.Basic || std::find(loadout.Spells.begin(), loadout.Spells.end(), spell) != loadout.Spells.end()); };
		if (card.Needs != AbilityId::Count && !owns(card.Needs) && !owns(card.NeedsAlt))
			return false;
		if (card.Kind != CardKind::Upgrade)
			return true;
		if (!owns(card.Spell))
			return false;
		uint32_t owned = 0;
		for (const CardDef& other : Cards)
			owned += other.Kind == CardKind::Upgrade && other.Spell == card.Spell && HasCard(loadout.Cards, other.Id) ? 1u : 0u;
		return owned < MaxUpgradesPerSpell;
	}
}
