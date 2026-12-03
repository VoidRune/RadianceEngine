#pragma once
#include "GameShared/Content/Definitions.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class CardId : uint8_t
	{
		SplittingEmber,
		Aftershock,
		TwinComets,
		LongShadow,
		Unseen,
		IceShrapnel,
		Implosion,
		Pinball,
		Overcharge,
		ThornedMirror,
		BlackIce,
		GlassCannon,
		Echo,
		HeavyRobes,
		ColossusBlade,
		ShatteringFinale,
		ClusterBomb,
		StickyFire,
		RazorGlass,
		SeekerBlades,
		ForkedLightning,
		StaticCharge,
		DeepWell,
		Quickening,
		Siphon,
		Brimming,
		BloodPact,
		LastStand,
		Vampirism,
		Kindling,
		Brittle,
		Conductive,
		Overload,
		CrystalWard,
		Rally,
		Precise,
		WideSigils,
		Epicenter,
		ResonantGround,
		SwiftRunes,
		Flow,
		Rewind,
		QuickTongue,
		Tempo,
		SnapCast,
		ApexOfMagic,
		ManaSingularity,
		MindOverMatter,
		BloodMagic,
		Refraction,
		UnstableArcana,
		Archmage,
		Multishot,
		Piercing,
		ChainReaction,
		KeenEdge,
		Shatter,
		Shock,
		SpikeBloom,
		Bulwark,
		SpikeShrapnel,
		StoneBarrage,
		Riposte,
		HurledEdge,
		Brood,
		Stoked,
		Cinderfuse,
		Chronobreak,
		LongerSilence,
		Unburdened,
		GlassPrison,
		Shatterpoint,
		Fleet,
		Ironhide,
		SecondBreath,
		Nimble,
		Wellspring,
		Stoneskin,
		RecklessHaste,
		Count,
	};

	enum class CardKind : uint8_t
	{
		Upgrade,
		Wild,
		Aspect,
	};

	enum class CardRarity : uint8_t
	{
		Common,
		Rare,
		Legendary,
		Apex,
		Forbidden,
	};

	enum class CardTag : uint8_t
	{
		Fire,
		Frost,
		Storm,
		Mana,
		Blood,
		Guard,
		Count,
	};

	inline constexpr const char* CardTagNames[] = { "Fire", "Frost", "Storm", "Mana", "Blood", "Guard" };
	static_assert(std::size(CardTagNames) == size_t(CardTag::Count));

	using TagMask = uint8_t;

	inline constexpr TagMask TagBit(CardTag tag)
	{
		return TagMask(1u << uint32_t(tag));
	}

	inline constexpr TagMask TagFire = TagBit(CardTag::Fire);
	inline constexpr TagMask TagFrost = TagBit(CardTag::Frost);
	inline constexpr TagMask TagStorm = TagBit(CardTag::Storm);
	inline constexpr TagMask TagMana = TagBit(CardTag::Mana);
	inline constexpr TagMask TagBlood = TagBit(CardTag::Blood);
	inline constexpr TagMask TagGuard = TagBit(CardTag::Guard);

	enum CardModes : uint8_t
	{
		InBrawl = 1 << 0,
		InRun = 1 << 1,
	};

	struct CardDef
	{
		CardId Id = CardId::SplittingEmber;
		CardKind Kind = CardKind::Upgrade;
		CardRarity Rarity = CardRarity::Common;
		AbilityId Spell = AbilityId::Count;
		const char* Name = "";
		const char* Description = "";
		TagMask Tags = 0;
		uint8_t Modes = InBrawl;
		AbilityId Needs = AbilityId::Count;
		AbilityId NeedsAlt = AbilityId::Count;
		CardId NeedsCard = CardId::Count;
		const char* RunDescription = nullptr;
	};

	inline constexpr CardDef Cards[] = {
		{ CardId::SplittingEmber, CardKind::Upgrade, CardRarity::Common, AbilityId::EmberBolt, "Splitting Ember", "At the end of its range, Ember Bolt splits into three bolts that deal 60% damage.", TagFire },
		{ CardId::Aftershock, CardKind::Upgrade, CardRarity::Rare, AbilityId::Comet, "Molten Crater", "The comet's crater stays molten for 2 seconds, burning rivals inside it for 3 every half second.", TagFire },
		{ CardId::TwinComets, CardKind::Upgrade, CardRarity::Common, AbilityId::Comet, "Twin Comets", "A second comet lands on the same spot half a second later.", TagFire },
		{ CardId::LongShadow, CardKind::Upgrade, CardRarity::Common, AbilityId::Warp, "Long Shadow", "Your Shadow Step lasts 0.25 s longer.", TagMana },
		{ CardId::Unseen, CardKind::Upgrade, CardRarity::Rare, AbilityId::Warp, "Unseen", "During Shadow Step you vanish completely. Rivals see no body and no trail, only a faint shimmer in the air.", TagMana },
		{ CardId::IceShrapnel, CardKind::Upgrade, CardRarity::Common, AbilityId::GlacialNova, "Ice Shrapnel", "When the erupted spikes shatter, their shards burst outward for 50% damage.", TagFrost },
		{ CardId::Implosion, CardKind::Upgrade, CardRarity::Rare, AbilityId::GravityWell, "Implosion", "When the eye closes the void bursts, hitting everyone inside for 5.", TagMana },
		{ CardId::Pinball, CardKind::Upgrade, CardRarity::Rare, AbilityId::ArcLightning, "Pinball", "Every jump hits half again as hard as the one before.", TagStorm },
		{ CardId::Overcharge, CardKind::Upgrade, CardRarity::Common, AbilityId::ArcLightning, "Overcharge", "Arc Lightning hits 25% harder, jumps 60% farther and reaches one more rival.", TagStorm },
		{ CardId::ThornedMirror, CardKind::Upgrade, CardRarity::Common, AbilityId::DiamondWard, "Razor Facets", "Spells your Diamond Ward reflects come back 50% stronger.", TagGuard },
		{ CardId::BlackIce, CardKind::Upgrade, CardRarity::Common, AbilityId::FrostSpear, "Black Ice", "A rival your Ice Spear hits freezes solid for half a second and stays chilled a second longer.", TagFrost },
		{ CardId::GlassCannon, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Glass Cannon", "You deal 40% more damage, but take 10% more.", TagBlood },
		{ CardId::Echo, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Echo", "After a dodge, your next spell casts again 0.3 s later at half strength.", TagMana },
		{ CardId::HeavyRobes, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Heavy Robes", "You take 12% less damage, but move 15% slower.", TagGuard },
		{ CardId::ColossusBlade, CardKind::Upgrade, CardRarity::Common, AbilityId::CrystalSword, "Colossus Blade", "Your Crystal Sword grows 35% larger and reaches 35% farther, but every strike winds up 15% slower.", TagBlood },
		{ CardId::ShatteringFinale, CardKind::Upgrade, CardRarity::Rare, AbilityId::CrystalSword, "Shattering Finale", "Crystal Sword's overhead cleave bursts into crystal shards at the tip of the blade, hitting everyone around the tip for 4.", TagBlood },
		{ CardId::ClusterBomb, CardKind::Upgrade, CardRarity::Common, AbilityId::Firebomb, "Cluster Bomb", "Firebomb skips twice and bursts three times, the last time biggest.", TagFire },
		{ CardId::StickyFire, CardKind::Upgrade, CardRarity::Rare, AbilityId::Firebomb, "Sticky Fire", "Every Firebomb landing keeps burning for a second, scorching anyone who walks in.", TagFire },
		{ CardId::RazorGlass, CardKind::Upgrade, CardRarity::Common, AbilityId::ObsidianBlades, "Razor Glass", "Obsidian blades deal 20% more damage and cut through the first rival they hit.", TagMana },
		{ CardId::SeekerBlades, CardKind::Upgrade, CardRarity::Rare, AbilityId::ObsidianBlades, "Seeker Blades", "Obsidian blades curve toward the nearest rival, but deal 40% less and shove 15% less.", TagMana },
		{ CardId::ForkedLightning, CardKind::Upgrade, CardRarity::Common, AbilityId::StormStrike, "Forked Lightning", "A second bolt strikes the same spot 0.4 s later for 60% damage.", TagStorm },
		{ CardId::StaticCharge, CardKind::Upgrade, CardRarity::Rare, AbilityId::StormStrike, "Static Charge", "Rivals Storm Strike hits can't dodge for 1.5 seconds.", TagStorm },
		{ CardId::DeepWell, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Deep Well", "50 more maximum mana.", TagMana },
		{ CardId::Quickening, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Quickening", "Your mana comes back 40% faster.", TagMana },
		{ CardId::Siphon, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Siphon", "Each hit you land restores 4 mana.", TagMana },
		{ CardId::Brimming, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Brimming", "Spells cast with over 80% mana deal 30% more damage.", TagMana },
		{ CardId::BloodPact, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Blood Pact", "Every point of damage you take restores 2 mana.", TagBlood | TagMana },
		{ CardId::LastStand, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Last Stand", "You deal 50% more damage while under 40% health.", TagBlood },
		{ CardId::Vampirism, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Vampirism", "Heal for 12% of all the damage you deal.", TagBlood },
		{ CardId::Kindling, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Kindling", "Your spells, except Ember Bolt, set rivals alight for 4 damage over 2 seconds.", TagFire },
		{ CardId::Brittle, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Brittle", "Your chills last twice as long, and chilled rivals take 25% more damage from you.", TagFrost, InBrawl, AbilityId::FrostSpear, AbilityId::GlacialNova },
		{ CardId::Conductive, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Conductive", "Your lightning marks rivals. Your next Ember Bolt on a marked rival deals double.", TagStorm, InBrawl, AbilityId::ArcLightning, AbilityId::StormStrike },
		{ CardId::Overload, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Overload", "Every fourth spell you cast costs nothing and deals 50% more.", TagStorm | TagMana },
		{ CardId::CrystalWard, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Crystal Ward", "A crystal ward blocks the next hit completely, then shatters and re-forms 20 seconds later. Burns and lava get through.", TagGuard },
		{ CardId::Rally, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Rally", "Under 40% health you regenerate 1.25 health a second, up to 40%. Taking damage pauses it for 2 seconds.", TagGuard },
		{ CardId::Precise, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Precise", "Your spells have a 15% chance to deal double damage.", TagGuard },
		{ CardId::WideSigils, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Wide Sigils", "Your area spells and explosions cover 25% more ground.", TagFire },
		{ CardId::Epicenter, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Epicenter", "Your area spells and explosions cover 45% more ground, but deal 15% less damage.", TagFire },
		{ CardId::ResonantGround, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Resonant Ground", "Your area spells shake the ground: rivals they hit stagger and move 30% slower for 1.5 seconds.", TagFire | TagStorm },
		{ CardId::SwiftRunes, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Swift Runes", "Your spells recharge 20% faster.", TagMana },
		{ CardId::Flow, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Flow", "Every hit you land takes 0.6 s off your other spells' cooldowns.", TagMana | TagStorm },
		{ CardId::Rewind, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Rewind", "Each spell you cast has a 20% chance to skip its cooldown.", TagMana },
		{ CardId::QuickTongue, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Quick Tongue", "You cast and charge spells 20% faster.", TagStorm },
		{ CardId::Tempo, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Tempo", "Each spell you cast makes your casting 6% faster for 3 seconds, stacking up to 30%.", TagStorm },
		{ CardId::SnapCast, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Snap Cast", "The first spell you cast within 1.5 s of a dodge goes off instantly. Charged spells start fully charged.", TagStorm | TagGuard },
		{ CardId::ApexOfMagic, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Apex of Magic", "Casting and cooldowns are 300% faster, but every spell costs 30% more mana.", TagStorm | TagMana },
		{ CardId::ManaSingularity, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Mana Singularity", "Spells cost no mana and deal 1% more damage for every 2 mana you hold. Hits drain your mana as well as your health.", TagMana },
		{ CardId::MindOverMatter, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Mind over Matter", "Half of every hit drains your mana instead of your health. After a hit, your mana comes back 75% slower for 2 seconds.", TagMana | TagGuard },
		{ CardId::BloodMagic, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Blood Magic", "No mana: spells cost 1 health per 5 mana and heal you for all the damage they deal. You get 20% more health, and overhealing builds a blood shield worth up to 20% more. Under 30% health you regenerate 1 health a second.", TagBlood },
		{ CardId::Refraction, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Refraction", "Every spell refracts into two extra copies at 50% strength: projectiles fan out beside it and area spells land around your target. Cooldowns are 40% longer. Shadow Step, wards, Crystal Sword and Frost Nova don't refract.", TagStorm },
		{ CardId::UnstableArcana, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Unstable Arcana", "Every spell you cast surges at random: double damage, 75% more area, two extra copies, or no cooldown.", 0 },
		{ CardId::Archmage, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Archmage", "Each spell unlike your last adds a Weave, up to 4. Per Weave: +30% damage, 15% faster cooldowns, 12.5% cheaper spells. At 4 your next new spell is instant and restarts the weave. Repeating a spell or 5 s idle unravels it.", TagStorm | TagMana },
		{ CardId::Multishot, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Multishot", "Your projectile spells fire one more projectile, each 10% weaker.", TagMana, InRun },
		{ CardId::Piercing, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Piercing", "Your projectiles pass through one more crawler.", TagFrost, InRun },
		{ CardId::ChainReaction, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Chain Reaction", "Your chaining spells jump one more time. At rank II every projectile chains once.", TagStorm, InRun },
		{ CardId::KeenEdge, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Keen Edge", "Your critical hits deal 50% more, and you crit 5% more often.", TagGuard, InRun },
		{ CardId::Shatter, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Shatter", "Chilled crawlers you kill burst into shards that hit everything nearby for a third of their health.", TagFrost, InRun },
		{ CardId::Shock, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Shock", "Your lightning shocks crawlers for 3 seconds. Shocked crawlers take 15% more damage from everyone.", TagStorm, InRun },
		{ CardId::SpikeBloom, CardKind::Upgrade, CardRarity::Rare, AbilityId::EarthSpike, "Spike Bloom", "0.3 s after Earth Spike erupts, two smaller spikes burst out at its flanks. Keep steering: they point at your cursor. Each deals 60% damage.", TagGuard },
		{ CardId::Bulwark, CardKind::Upgrade, CardRarity::Rare, AbilityId::EarthSpike, "Bulwark", "Earth Spike stands for 1.6 seconds as a wall that blocks movement and every projectile, yours included.", TagGuard },
		{ CardId::SpikeShrapnel, CardKind::Upgrade, CardRarity::Common, AbilityId::EarthSpike, "Shrapnel", "When Earth Spike shatters, its rock bursts outward and hits everyone nearby for half damage.", TagGuard },
		{ CardId::StoneBarrage, CardKind::Upgrade, CardRarity::Legendary, AbilityId::EarthSpike, "Stone Barrage", "For 1.4 s after Earth Spike, press it again to burst up to three more spikes at your cursor, each smaller than the last. Earth Spike recharges 30% slower.", TagGuard },
		{ CardId::Riposte, CardKind::Upgrade, CardRarity::Rare, AbilityId::CrystalSword, "Riposte", "In the last moment before each Crystal Sword strike lands, the blade shatters rival projectiles that fly into its arc in front of you.", TagGuard },
		{ CardId::HurledEdge, CardKind::Upgrade, CardRarity::Rare, AbilityId::CrystalSword, "Hurled Edge", "Your third strike hurls the Crystal Sword instead: it spins through every rival in a long line and shatters where it stops.", TagBlood },
		{ CardId::Brood, CardKind::Upgrade, CardRarity::Rare, AbilityId::Ashlings, "Ember Brood", "You kindle five ashlings instead of three.", TagFire },
		{ CardId::Stoked, CardKind::Upgrade, CardRarity::Common, AbilityId::Ashlings, "Stoked Embers", "Your ashlings burn bigger and take 75% more punishment before they go out.", TagFire | TagGuard },
		{ CardId::Cinderfuse, CardKind::Upgrade, CardRarity::Rare, AbilityId::Ashlings, "Cinderfuse", "Your ashlings explode when they pounce, dealing double damage to everyone around the target. Each explosion spends the ashling.", TagFire },
		{ CardId::Chronobreak, CardKind::Wild, CardRarity::Forbidden, AbilityId::Count, "Chronobreak", "Press F to stop time. After a heartbeat you alone wake inside it while everything else hangs still, and you move on at a heavy, slowed pace. Once per round." },
		{ CardId::LongerSilence, CardKind::Wild, CardRarity::Forbidden, AbilityId::Count, "Longer Silence", "Chronobreak holds the world still for 0.75 seconds longer.", 0, InBrawl, AbilityId::Count, AbilityId::Count, CardId::Chronobreak },
		{ CardId::Unburdened, CardKind::Wild, CardRarity::Forbidden, AbilityId::Count, "Unburdened", "Inside your Chronobreak you move, cast and recover at 85% speed instead of 65%.", 0, InBrawl, AbilityId::Count, AbilityId::Count, CardId::Chronobreak },
		{ CardId::GlassPrison, CardKind::Wild, CardRarity::Forbidden, AbilityId::Count, "Glass Prison", "Rivals stay sealed in glass half a second longer after your Chronobreak ends.", 0, InBrawl, AbilityId::Count, AbilityId::Count, CardId::Chronobreak },
		{ CardId::Shatterpoint, CardKind::Wild, CardRarity::Forbidden, AbilityId::Count, "Shatterpoint", "Rivals frozen by your Chronobreak take 20% more damage from you.", 0, InBrawl, AbilityId::Count, AbilityId::Count, CardId::Chronobreak },
		{ CardId::Fleet, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Fleet", "You move 8% faster, but have 5 less maximum health." },
		{ CardId::Ironhide, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Ironhide", "15 more maximum health, but your dodge recharges 0.5 s slower." },
		{ CardId::SecondBreath, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Second Breath", "For 1.5 s after you dodge, you move 20% faster." },
		{ CardId::Nimble, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Nimble", "Your dodge recharges 0.5 s faster, but you have 20 less maximum mana." },
		{ CardId::Wellspring, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Wellspring", "Mana regenerates 25% faster, but you have 8 less maximum health." },
		{ CardId::Stoneskin, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Stoneskin", "You take 10% less damage, but cast and charge spells 10% slower." },
		{ CardId::RecklessHaste, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Reckless Haste", "You cast and charge spells 12% faster, but take 6% more damage." },
	};
	static_assert(std::size(Cards) == size_t(CardId::Count));

	struct CardMask
	{
		uint64_t Low = 0;
		uint64_t High = 0;

		constexpr CardMask() = default;
		constexpr CardMask(uint64_t low) : Low(low) {}
		constexpr CardMask(uint64_t low, uint64_t high) : Low(low), High(high) {}

		constexpr explicit operator bool() const { return (Low | High) != 0; }
		constexpr CardMask operator~() const { return { ~Low, ~High }; }
		constexpr CardMask& operator|=(const CardMask& other) { Low |= other.Low; High |= other.High; return *this; }
		constexpr CardMask& operator&=(const CardMask& other) { Low &= other.Low; High &= other.High; return *this; }
		constexpr CardMask& operator^=(const CardMask& other) { Low ^= other.Low; High ^= other.High; return *this; }
		friend constexpr CardMask operator|(CardMask a, const CardMask& b) { return a |= b; }
		friend constexpr CardMask operator&(CardMask a, const CardMask& b) { return a &= b; }
		friend constexpr CardMask operator^(CardMask a, const CardMask& b) { return a ^= b; }
		friend constexpr bool operator==(const CardMask& a, const CardMask& b) { return a.Low == b.Low && a.High == b.High; }
	};
	static_assert(size_t(CardId::Count) <= 128);

	inline const CardDef& GetCard(CardId id)
	{
		return Cards[size_t(id) < std::size(Cards) ? size_t(id) : 0];
	}

	inline constexpr CardMask CardBit(CardId id)
	{
		const uint32_t bit = uint32_t(id);
		return bit < 64 ? CardMask(uint64_t(1) << bit, 0) : CardMask(0, uint64_t(1) << (bit - 64));
	}

	inline constexpr bool HasCard(CardMask mask, CardId id)
	{
		return bool(mask & CardBit(id));
	}

	inline uint32_t CountCards(CardMask mask)
	{
		return uint32_t(std::popcount(mask.Low) + std::popcount(mask.High));
	}

	inline uint32_t LowestCard(CardMask mask)
	{
		return mask.Low != 0 ? uint32_t(std::countr_zero(mask.Low)) : 64u + uint32_t(std::countr_zero(mask.High));
	}

	inline TagMask CardTags(CardMask mask)
	{
		TagMask tags = 0;
		for (const CardDef& card : Cards)
			if (HasCard(mask, card.Id))
				tags |= card.Tags;
		return tags;
	}

	inline constexpr CardMask ApexMask = []
	{
		CardMask mask = 0;
		for (const CardDef& card : Cards)
			if (card.Rarity == CardRarity::Apex)
				mask |= CardBit(card.Id);
		return mask;
	}();

	inline bool IsApex(CardId id)
	{
		return HasCard(ApexMask, id);
	}

	inline CardId HeldApex(CardMask mask)
	{
		const CardMask held = mask & ApexMask;
		return held ? CardId(LowestCard(held)) : CardId::Count;
	}

	inline constexpr CardMask ForbiddenMask = []
	{
		CardMask mask = 0;
		for (const CardDef& card : Cards)
			if (card.Rarity == CardRarity::Forbidden && card.NeedsCard == CardId::Count)
				mask |= CardBit(card.Id);
		return mask;
	}();

	inline constexpr CardMask ForbiddenUpgradeMask = []
	{
		CardMask mask = 0;
		for (const CardDef& card : Cards)
			if (card.Rarity == CardRarity::Forbidden && card.NeedsCard != CardId::Count)
				mask |= CardBit(card.Id);
		return mask;
	}();

	inline bool IsForbidden(CardId id)
	{
		return HasCard(ForbiddenMask, id);
	}

	inline CardId HeldForbidden(CardMask mask)
	{
		const CardMask held = mask & ForbiddenMask;
		return held ? CardId(LowestCard(held)) : CardId::Count;
	}

	inline AbilityId ForbiddenSpell(CardId id)
	{
		switch (id)
		{
		case CardId::Chronobreak:
			return AbilityId::Chronobreak;
		default:
			return AbilityId::Count;
		}
	}

	inline constexpr uint8_t ForbiddenFromRound = 4;
	inline constexpr float ForbiddenChance = 0.03f;
	inline constexpr float ForbiddenUpgradeChance = 0.35f;

	inline constexpr size_t CardChoices = 3;
	inline constexpr uint32_t MaxUpgradesPerSpell = 2;
	inline constexpr float CardRarityByOffer[][3] = { { 70.0f, 25.0f, 5.0f }, { 60.0f, 30.0f, 10.0f }, { 50.0f, 35.0f, 15.0f }, { 40.0f, 40.0f, 20.0f } };
	inline constexpr float CatchUpRarity[] = { -35.0f, 15.0f, 20.0f };
	inline constexpr float TagAffinity = 0.5f;

	inline std::array<float, 3> OfferClassWeights(uint8_t round, float behind)
	{
		const size_t stage = std::min<size_t>(size_t(std::max<uint8_t>(round, 1)) - 1, std::size(CardRarityByOffer) - 1);
		std::array<float, 3> classes{};
		for (size_t rarity = 0; rarity < classes.size(); rarity++)
			classes[rarity] = std::max(CardRarityByOffer[stage][rarity] + CatchUpRarity[rarity] * behind, 1.0f);
		return classes;
	}

	inline constexpr uint32_t SplitShards = 3;
	inline constexpr float SplitSpread = 0.42f;
	inline constexpr float SplitRange = 3.0f;
	inline constexpr float SplitPushScale = 0.6f;
	inline constexpr float SplitRadiusScale = 0.8f;
	inline constexpr float TwinDelay = 0.5f;
	inline constexpr float TwinScale = 0.7f;
	inline constexpr float MoltenFirstDelay = 0.25f;
	inline constexpr float MoltenInterval = 0.5f;
	inline constexpr uint32_t MoltenPulses = 4;
	inline constexpr float MoltenRadius = 0.7f;
	inline constexpr float MoltenSeconds = 2.0f;
	inline constexpr float ShrapnelDelay = 0.55f;
	inline constexpr float ShrapnelScale = 0.5f;
	inline constexpr float ShrapnelReach = 1.2f;
	inline constexpr float BloomDelay = 0.3f;
	inline constexpr float BloomAngle = 1.95f;
	inline constexpr float BloomSpread = 1.6f;
	inline constexpr float BloomScale = 0.6f;
	inline constexpr float BloomArea = 0.72f;
	inline constexpr uint8_t BarrageCharges = 3;
	inline constexpr float BarrageWindow = 1.4f;
	inline constexpr float BarrageGap = 0.15f;
	inline constexpr float BarrageSpacing = 1.6f;
	inline constexpr float BarrageShares[] = { 0.6f, 0.45f, 0.35f };
	inline constexpr float BarrageAreas[] = { 0.8f, 0.7f, 0.62f };
	inline constexpr float BarrageCooldown = 1.3f;
	inline constexpr float BulwarkSeconds = 1.6f;
	inline constexpr float BulwarkRadius = 0.5f;
	inline constexpr float SpikeShrapnelScale = 0.5f;
	inline constexpr float SpikeShrapnelRadius = 1.9f;
	inline constexpr float SpikeShrapnelCenter = 0.45f;
	inline constexpr uint8_t SpikeWallFlag = 1;
	inline constexpr uint8_t SpikeShrapnelFlag = 2;

	inline uint8_t SpikeFlags(CardMask cards)
	{
		return uint8_t((HasCard(cards, CardId::Bulwark) ? SpikeWallFlag : 0) | (HasCard(cards, CardId::SpikeShrapnel) ? SpikeShrapnelFlag : 0));
	}

	inline float SpikeSeconds(CardMask cards, float base)
	{
		return HasCard(cards, CardId::Bulwark) ? BulwarkSeconds : base;
	}

	inline CardMask FollowUpCards(CardMask cards)
	{
		return cards & ~(CardBit(CardId::SpikeBloom) | CardBit(CardId::StoneBarrage) | CardBit(CardId::Bulwark) | CardBit(CardId::SpikeShrapnel));
	}

	inline Vec2 BloomBase(Vec2 base, float facing, float area, uint32_t side)
	{
		return base + FromAngle(facing + (side == 0 ? BloomAngle : -BloomAngle)) * (BloomSpread * area);
	}
	inline constexpr float ImplosionDelay = 0.35f;
	inline constexpr float ImplosionPush = 18.0f;
	inline constexpr float PinballGrowth = 1.5f;
	inline constexpr float OverchargeReach = 1.6f;
	inline constexpr float OverchargeScale = 1.25f;
	inline constexpr float ThornScale = 1.5f;
	inline constexpr float BlackIceSeconds = 2.0f;
	inline constexpr float BlackIceFriction = 1.0f / 1.6f;
	inline constexpr float BlackIceFreeze = 0.5f;
	inline constexpr float HeavyRobesSpeed = 0.85f;
	inline constexpr float EchoDelay = 0.3f;
	inline constexpr float EchoPushScale = 0.5f;
	inline constexpr float ColossusArea = 1.35f;
	inline constexpr float ColossusPace = 1.15f;
	inline constexpr float RiposteReach = 1.7f;
	inline constexpr float RiposteWindow = 0.2f;
	inline constexpr float RiposteArc = 1.35f;
	inline constexpr float ShatterTip = 0.92f;
	inline constexpr float ShatterDelay = 0.05f;
	inline constexpr uint32_t ClusterSkips = 2;
	inline constexpr uint32_t StickyPulses = 3;
	inline constexpr float StickyFirstDelay = 0.3f;
	inline constexpr float StickyInterval = 0.35f;
	inline constexpr float StickyRadius = 1.7f;
	inline constexpr float StickyPush = 9.0f;
	inline constexpr float RazorGlassScale = 1.2f;
	inline constexpr float SeekRange = 5.0f;
	inline constexpr float SeekTurnRate = 8.0f;
	inline constexpr float ForkedDelay = 0.4f;
	inline constexpr float ForkedScale = 0.6f;
	inline constexpr float StaticSeconds = 1.5f;
	inline constexpr float DeepWellMana = 50.0f;
	inline constexpr float QuickeningRegen = 1.4f;
	inline constexpr float SiphonMana = 4.0f;
	inline constexpr float BrimmingShare = 0.8f;
	inline constexpr float BrimmingScale = 1.3f;
	inline constexpr float BloodPactMana = 2.0f;
	inline constexpr float LastStandHealth = 0.4f;
	inline constexpr float LastStandScale = 1.5f;
	inline constexpr float VampirismShare = 0.12f;
	inline constexpr float KindlingDamage = 4.0f;
	inline constexpr float KindlingSeconds = 2.0f;
	inline constexpr float BrittleScale = 1.25f;
	inline constexpr float BrittleChill = 2.0f;
	inline constexpr float ConductiveSeconds = 4.0f;
	inline constexpr float ConductiveScale = 2.0f;
	inline constexpr uint8_t OverloadEvery = 4;
	inline constexpr float OverloadScale = 1.5f;
	inline constexpr float CrystalWardSeconds = 20.0f;
	inline constexpr float RallyHealth = 0.4f;
	inline constexpr float RallyRate = 1.25f;
	inline constexpr float RallyPause = 2.0f;
	inline constexpr float PreciseChance = 0.15f;
	inline constexpr float PreciseMultiplier = 2.0f;
	inline constexpr float WideSigilsArea = 0.25f;
	inline constexpr float EpicenterArea = 0.45f;
	inline constexpr float EpicenterDamage = 0.85f;
	inline constexpr float QuakeSeconds = 1.5f;
	inline constexpr float QuakeMoveScale = 0.7f;
	inline constexpr float AreaLimit = 2.0f;

	inline float GrowArea(float scale, float bonus)
	{
		if (scale < 1.0f || bonus <= 1.0f)
			return scale * bonus;
		return AreaLimit - (AreaLimit - scale) * std::max(AreaLimit - bonus, 0.0f) / (AreaLimit - 1.0f);
	}
	inline constexpr float SwiftRunesCooldown = 0.8f;
	inline constexpr float FlowRefund = 0.6f;
	inline constexpr float FlowSpacing = 0.15f;
	inline constexpr float RewindChance = 0.2f;
	inline constexpr float QuickTongueSpeed = 1.2f;
	inline constexpr float TempoStep = 0.06f;
	inline constexpr uint8_t TempoMaxStacks = 5;
	inline constexpr float TempoSeconds = 3.0f;
	inline constexpr float SnapWindow = 1.5f;
	inline constexpr float GlassCannonDamageDealt = 1.4f;
	inline constexpr float GlassCannonDamageTaken = 1.1f;
	inline constexpr float HeavyRobesDamageTaken = 0.88f;
	inline constexpr float AspectChance = 0.5f;
	inline constexpr float FleetSpeed = 1.08f;
	inline constexpr int32_t FleetHealth = 5;
	inline constexpr int32_t IronhideHealth = 15;
	inline constexpr float IronhideDodge = 0.5f;
	inline constexpr float SecondBreathSeconds = 1.5f;
	inline constexpr float SecondBreathSpeed = 1.2f;
	inline constexpr float NimbleDodge = 0.5f;
	inline constexpr float NimbleMana = 20.0f;
	inline constexpr float WellspringRegen = 1.25f;
	inline constexpr int32_t WellspringHealth = 8;
	inline constexpr float StoneskinDamageTaken = 0.9f;
	inline constexpr float StoneskinCast = 1.1f;
	inline constexpr float RecklessCast = 1.12f;
	inline constexpr float RecklessDamageTaken = 1.06f;
	inline constexpr float BlackIceChill = 2.0f;
	inline constexpr float ImplosionDamage = 0.45f;
	inline constexpr float SeekerDamage = 0.6f;
	inline constexpr float SeekerPush = 0.85f;
	inline constexpr float TwinDamage = 1.0f;
	inline constexpr uint8_t ApexFromRound = 4;
	inline constexpr float ApexChance = 0.12f;
	inline constexpr float ApexCatchUp = 0.25f;
	inline constexpr float ApexMagicSpeed = 4.0f;
	inline constexpr float ApexMagicCost = 1.3f;
	inline constexpr float ManaSingularityDamage = 0.005f;
	inline constexpr float ManaSingularityDrain = 1.0f;
	inline constexpr float MindOverMatterShare = 0.5f;
	inline constexpr float MindOverMatterRatio = 1.25f;
	inline constexpr float MindOverMatterStall = 2.0f;
	inline constexpr float MindOverMatterRegen = 0.25f;
	inline constexpr float BloodMagicRate = 0.2f;
	inline constexpr float BloodMagicDamage = 1.0f;
	inline constexpr float BloodMagicHeal = 1.0f;
	inline constexpr float BloodMagicHealth = 0.2f;
	inline constexpr float BloodMagicRegen = 0.0f;
	inline constexpr float BloodMagicMendHealth = 0.3f;
	inline constexpr float BloodMagicMendRate = 1.0f;
	inline constexpr float BloodMagicOverheal = 0.2f;
	inline constexpr float RefractionShare = 0.5f;
	inline constexpr float RefractionCooldown = 1.4f;
	inline constexpr float RefractionFan = 0.21f;
	inline constexpr float RefractionArea = 0.7f;
	inline constexpr float ArcanaDamage = 2.0f;
	inline constexpr float ArcanaArea = 1.75f;
	inline constexpr uint8_t ArchmageStacks = 4;
	inline constexpr float ArchmageDamage = 0.3f;
	inline constexpr float ArchmageCooldown = 0.15f;
	inline constexpr float ArchmageMana = 0.125f;
	inline constexpr float ArchmageFade = 5.0f;

	enum class ArcanaSurge : uint8_t
	{
		None,
		Power,
		Area,
		Copies,
		Refund,
	};

	enum ProjectilePerk : uint8_t
	{
		PerkSplit = 1 << 0,
		PerkPinball = 1 << 1,
		PerkSlick = 1 << 2,
		PerkSeek = 1 << 3,
		PerkBurst = 1 << 4,
		PerkReach = 1 << 5,
		PerkDebt = 1 << 6,
		PerkShatter = 1 << 7,
	};

	enum StrikePerk : uint8_t
	{
		PerkAlong = 1 << 1,
		PerkStatic = 1 << 3,
	};
}
