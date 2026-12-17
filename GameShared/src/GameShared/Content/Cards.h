#pragma once
#include "GameShared/Content/Definitions.h"
#include "GameShared/Content/Rift.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iterator>
#include <vector>

namespace Game
{
	enum class CardId : uint8_t
	{
		SplittingEmber,
		Aftershock,
		TwinComets,
		Ambush,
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
		ReturnOrbit,
		HarvestMoon,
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
		BorrowedTime,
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
		MeteorShower,
		FallingStar,
		SteeredDescent,
		UmbralBurst,
		ShadowRecall,
		Nightfall,
		IcePrison,
		BlackFrost,
		DeepFreeze,
		MobileBloom,
		Expulsion,
		WanderingEye,
		SilencingGaze,
		RavenousGaze,
		BallLightning,
		FinalJolt,
		GroundedArc,
		Shatterburst,
		PrismaticRefund,
		StillMind,
		SharedFacets,
		Impaler,
		ShardVolley,
		HeldBreath,
		LunarPull,
		Totality,
		SearingArcs,
		Blackout,
		BladeRecall,
		BleedingEdge,
		GlassHalo,
		RideTheBolt,
		Supercell,
		QuickStrike,
		Detonate,
		ClusterCharge,
		VioletTrail,
		Overheat,
		PerfectBlock,
		ShieldBash,
		Absorption,
		HexDome,
		Wildfire,
		RapidFire,
		NarrowRift,
		GlacialWall,
		ShatterLine,
		Rimebite,
		GraviticCore,
		Collapse,
		LingeringVoid,
		VoidSiphon,
		EventHorizon,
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
		TeamsOnly = 1 << 2,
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
		{ CardId::Ambush, CardKind::Upgrade, CardRarity::Common, AbilityId::Warp, "Ambush", "The first spell you cast within 1 s of reforming from Shadow Step deals 30% more damage.", TagMana },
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
		{ CardId::ReturnOrbit, CardKind::Upgrade, CardRarity::Common, AbilityId::Eclipse, "Return Orbit", "After Eclipse slams together, both arcs fly back to you and cut every rival the slam missed.", TagGuard, InRun },
		{ CardId::HarvestMoon, CardKind::Upgrade, CardRarity::Rare, AbilityId::Eclipse, "Harvest Moon", "Catching a rival in Eclipse's slam cuts its remaining cooldown in half.", TagGuard },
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
		{ CardId::Kindling, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Kindling", "Your spells, except your basic one, set rivals alight for 4 damage over 2 seconds.", TagFire },
		{ CardId::Brittle, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Brittle", "Your chills last twice as long, and chilled rivals take 25% more damage from you.", TagFrost, InBrawl, AbilityId::FrostSpear, AbilityId::GlacialNova },
		{ CardId::Conductive, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Conductive", "Your lightning marks rivals. Your next basic spell hit on a marked rival deals double.", TagStorm, InBrawl, AbilityId::ArcLightning, AbilityId::StormStrike },
		{ CardId::Overload, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Overload", "Every fourth spell you cast costs nothing and deals 50% more.", TagStorm | TagMana },
		{ CardId::CrystalWard, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Crystal Ward", "A crystal ward blocks the next hit completely, then shatters and re-forms 20 seconds later. Burns and lava get through.", TagGuard },
		{ CardId::Rally, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Rally", "Under 40% health you regenerate 1.25 health a second, up to 40%. Taking damage pauses it for 2 seconds.", TagGuard },
		{ CardId::Precise, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Precise", "Your spells have a 15% chance to deal double damage.", TagGuard },
		{ CardId::WideSigils, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Wide Sigils", "Your area spells and explosions cover 20% more ground.", TagFire },
		{ CardId::Epicenter, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Epicenter", "Your area spells and explosions cover 35% more ground, but deal 15% less damage.", TagFire },
		{ CardId::ResonantGround, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Resonant Ground", "Your area spells shake the ground: rivals they hit stagger and move 30% slower for 1.5 seconds.", TagFire | TagStorm },
		{ CardId::SwiftRunes, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Swift Runes", "Your spells recharge 20% faster.", TagMana },
		{ CardId::Flow, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Flow", "Every hit you land takes 0.6 s off your other spells' cooldowns.", TagMana | TagStorm },
		{ CardId::Rewind, CardKind::Wild, CardRarity::Legendary, AbilityId::Count, "Rewind", "Each spell you cast has a 20% chance to skip its cooldown.", TagMana },
		{ CardId::QuickTongue, CardKind::Wild, CardRarity::Common, AbilityId::Count, "Quick Tongue", "You cast and charge spells 20% faster.", TagStorm },
		{ CardId::Tempo, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Tempo", "Each spell you cast makes your casting 6% faster for 3 seconds, stacking up to 30%.", TagStorm },
		{ CardId::SnapCast, CardKind::Wild, CardRarity::Rare, AbilityId::Count, "Snap Cast", "The first spell you cast within 1.5 s of a dodge goes off instantly. Charged spells start fully charged.", TagStorm | TagGuard },
		{ CardId::ApexOfMagic, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Apex of Magic", "Casting and cooldowns are 300% faster, but every spell costs 30% more mana.", TagStorm | TagMana },
		{ CardId::BorrowedTime, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Borrowed Time", "Cast spells even while they recharge: skipping the rest of a cooldown costs 6 mana per second skipped. Each skip makes the next one 50% dearer, and that debt eases by one skip every 4 s. Dodge, Hex Shield and Chronobreak can't be skipped.", TagMana },
		{ CardId::MindOverMatter, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Mind over Matter", "30% of every hit drains your mana instead of your health, at 1.5 mana per point. The mana you lose builds Resolve: your next damaging spell spends it for +1% damage per point, up to +50%. While Resolve is full, hits stop draining mana. Resolve fades 5 s after your last absorbed hit.", TagMana | TagGuard },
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
		{ CardId::Wellspring, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Wellspring", "Mana regenerates 50% faster, but you have 25 less maximum mana." },
		{ CardId::Stoneskin, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Stoneskin", "You take 10% less damage, but cast and charge spells 10% slower." },
		{ CardId::RecklessHaste, CardKind::Aspect, CardRarity::Common, AbilityId::Count, "Reckless Haste", "You cast and charge spells 25% faster, but take 8% more damage." },
		{ CardId::MeteorShower, CardKind::Upgrade, CardRarity::Rare, AbilityId::Comet, "Meteor Shower", "Three smaller comets fall in a line from you to the target, 0.2 s apart. Each covers 60% of the ground and deals 45% damage.", TagFire },
		{ CardId::FallingStar, CardKind::Upgrade, CardRarity::Common, AbilityId::Comet, "Falling Star", "The comet lands 40% sooner, but covers 25% less ground.", TagFire },
		{ CardId::SteeredDescent, CardKind::Upgrade, CardRarity::Legendary, AbilityId::Comet, "Steered Descent", "While the comet falls it follows your cursor, drifting up to 2.5 m from where you aimed.", TagFire },
		{ CardId::UmbralBurst, CardKind::Upgrade, CardRarity::Rare, AbilityId::Warp, "Umbral Burst", "When you reform from Shadow Step, shadow bursts out around you, hitting rivals within 2.5 m for 6 and shoving them away.", TagMana },
		{ CardId::ShadowRecall, CardKind::Upgrade, CardRarity::Rare, AbilityId::Warp, "Recall", "For 2 s after you reform, press Shadow Step again to snap back to where you started.", TagMana },
		{ CardId::Nightfall, CardKind::Upgrade, CardRarity::Rare, AbilityId::Warp, "Nightfall", "Rivals you pass through during Shadow Step can't cast for 0.75 s.", TagMana },
		{ CardId::IcePrison, CardKind::Upgrade, CardRarity::Rare, AbilityId::GlacialNova, "Ice Prison", "A brittle eruption leaves a ring of ice standing at its edge for 1.5 s. Rivals can't cross it; you can.", TagFrost },
		{ CardId::BlackFrost, CardKind::Upgrade, CardRarity::Common, AbilityId::GlacialNova, "Black Frost", "Rivals the eruption hits slide on black ice for 2 seconds, so they fly farther and can't stop.", TagFrost },
		{ CardId::DeepFreeze, CardKind::Upgrade, CardRarity::Common, AbilityId::GlacialNova, "Deep Freeze", "The first ring of spikes freezes rivals solid for 0.3 s instead of only slowing them.", TagFrost },
		{ CardId::MobileBloom, CardKind::Upgrade, CardRarity::Rare, AbilityId::GlacialNova, "Mobile Bloom", "The frost follows you while it ripens, so the eruption goes off wherever you stand when you press again.", TagFrost },
		{ CardId::Expulsion, CardKind::Upgrade, CardRarity::Rare, AbilityId::GravityWell, "Expulsion", "When the eye closes, it hurls everyone it held out in the direction you aimed.", TagMana },
		{ CardId::WanderingEye, CardKind::Upgrade, CardRarity::Common, AbilityId::GravityWell, "Wandering Eye", "While it is open, the eye drifts toward your cursor.", TagMana },
		{ CardId::SilencingGaze, CardKind::Upgrade, CardRarity::Rare, AbilityId::GravityWell, "Silencing Gaze", "Rivals caught in the eye can't cast for 1 second.", TagMana },
		{ CardId::RavenousGaze, CardKind::Upgrade, CardRarity::Common, AbilityId::GravityWell, "Ravenous Gaze", "The eye drags rivals from 20% farther out and pulls 30% harder.", TagMana },
		{ CardId::BallLightning, CardKind::Upgrade, CardRarity::Legendary, AbilityId::ArcLightning, "Ball Lightning", "Instead of a fast bolt, a slow orb of lightning rolls forward and zaps every rival within 2.5 m for 3 every 0.4 s. It no longer jumps.", TagStorm },
		{ CardId::FinalJolt, CardKind::Upgrade, CardRarity::Rare, AbilityId::ArcLightning, "Final Jolt", "The last rival the bolt reaches is stunned for 0.4 s.", TagStorm },
		{ CardId::GroundedArc, CardKind::Upgrade, CardRarity::Common, AbilityId::ArcLightning, "Grounded Arc", "When the bolt runs out of new rivals it arcs back through you and out again, so it can strike the same rival two or three times.", TagStorm },
		{ CardId::Shatterburst, CardKind::Upgrade, CardRarity::Rare, AbilityId::DiamondWard, "Shatterburst", "When your Diamond Ward ends or breaks, its facets burst outward, hitting rivals within 2.2 m for 6 and shoving them away.", TagGuard },
		{ CardId::PrismaticRefund, CardKind::Upgrade, CardRarity::Rare, AbilityId::DiamondWard, "Prismatic Refund", "Each spell your Diamond Ward reflects takes 4 s off its cooldown.", TagGuard },
		{ CardId::StillMind, CardKind::Upgrade, CardRarity::Common, AbilityId::DiamondWard, "Still Mind", "While your Diamond Ward stands, your mana comes back three times as fast.", TagGuard | TagMana },
		{ CardId::SharedFacets, CardKind::Upgrade, CardRarity::Rare, AbilityId::DiamondWard, "Shared Facets", "Your Diamond Ward also encases teammates within 2.5 m, at 60% strength.", TagGuard, InBrawl | TeamsOnly },
		{ CardId::Impaler, CardKind::Upgrade, CardRarity::Rare, AbilityId::FrostSpear, "Impaler", "A rival your Ice Spear pins to a wall stays pinned 0.5 s longer and takes 50% more from that hit.", TagFrost },
		{ CardId::ShardVolley, CardKind::Upgrade, CardRarity::Common, AbilityId::FrostSpear, "Shard Volley", "A tap throws three shards in a narrow fan instead of one. Each deals 60% damage.", TagFrost },
		{ CardId::HeldBreath, CardKind::Upgrade, CardRarity::Rare, AbilityId::FrostSpear, "Held Breath", "You charge Ice Spear 35% faster, and a full charge no longer flies on its own. Hold it as long as you like while it drains 8 mana a second.", TagFrost | TagMana },
		{ CardId::LunarPull, CardKind::Upgrade, CardRarity::Rare, AbilityId::Eclipse, "Lunar Pull", "When the arcs close the ring, rivals inside are dragged toward the dark core before it bursts.", TagGuard },
		{ CardId::Totality, CardKind::Upgrade, CardRarity::Common, AbilityId::Eclipse, "Totality", "The dark core is 30% wider and stuns 0.25 s longer, but the light around it does no damage.", TagGuard },
		{ CardId::SearingArcs, CardKind::Upgrade, CardRarity::Common, AbilityId::Eclipse, "Searing Arcs", "The arcs hit twice as hard and chill every rival they pass through.", TagGuard | TagFrost },
		{ CardId::Blackout, CardKind::Upgrade, CardRarity::Rare, AbilityId::Eclipse, "Blackout", "Rivals stunned by the dark core are blinded for 1 s: they can't see past a small circle around themselves.", TagGuard },
		{ CardId::BladeRecall, CardKind::Upgrade, CardRarity::Rare, AbilityId::ObsidianBlades, "Recall", "The blades stick in the ground where they stop. Press Obsidian Blades again within 3 s to rip them back to you, cutting everyone in their way.", TagMana },
		{ CardId::BleedingEdge, CardKind::Upgrade, CardRarity::Common, AbilityId::ObsidianBlades, "Bleeding Edge", "Every blade that hits makes the rival bleed for 1 more damage over 3 seconds. Bleeds stack.", TagBlood },
		{ CardId::GlassHalo, CardKind::Upgrade, CardRarity::Legendary, AbilityId::ObsidianBlades, "Glass Halo", "The blades circle you for 0.9 s first, shattering rival spells that touch them, then fly at your cursor.", TagMana | TagGuard },
		{ CardId::RideTheBolt, CardKind::Upgrade, CardRarity::Rare, AbilityId::StormStrike, "Ride the Bolt", "You ride the lightning: right after the strike lands, you appear where it hit.", TagStorm },
		{ CardId::Supercell, CardKind::Upgrade, CardRarity::Legendary, AbilityId::StormStrike, "Supercell", "The lightning jumps three times instead of once. Each jump is 30% weaker than the last.", TagStorm },
		{ CardId::QuickStrike, CardKind::Upgrade, CardRarity::Common, AbilityId::StormStrike, "Quick Strike", "The lightning lands twice as fast, but no longer jumps.", TagStorm },
		{ CardId::Detonate, CardKind::Upgrade, CardRarity::Rare, AbilityId::PurpleFireball, "Detonate", "Press Purple Fireball again while it flies to blow it up right there.", TagFire },
		{ CardId::ClusterCharge, CardKind::Upgrade, CardRarity::Rare, AbilityId::PurpleFireball, "Cluster Charge", "A full charge also throws three embers ahead of the blast. Each explodes where it lands for 35% damage.", TagFire },
		{ CardId::VioletTrail, CardKind::Upgrade, CardRarity::Common, AbilityId::PurpleFireball, "Violet Trail", "The fireball leaves a line of violet flame behind it that burns rivals for 2 a second.", TagFire },
		{ CardId::Overheat, CardKind::Upgrade, CardRarity::Legendary, AbilityId::PurpleFireball, "Overheat", "Keep charging up to 1 s past full and the fireball keeps growing, up to a 40% wider blast and 30% more damage. Overheating burns you for 8 health a second.", TagFire | TagBlood },
		{ CardId::PerfectBlock, CardKind::Upgrade, CardRarity::Rare, AbilityId::HexShield, "Perfect Block", "A spell that strikes Hex Shield within 0.25 s of you raising it flies back at whoever cast it.", TagGuard },
		{ CardId::ShieldBash, CardKind::Upgrade, CardRarity::Common, AbilityId::HexShield, "Shield Bash", "Lower Hex Shield within 0.4 s of it blocking a hit and it slams forward, hitting rivals in front of you for 3 and shoving them hard.", TagGuard },
		{ CardId::Absorption, CardKind::Upgrade, CardRarity::Rare, AbilityId::HexShield, "Absorption", "Hex Shield no longer drains your mana when it blocks. Every point of damage it soaks gives you 2 mana instead.", TagGuard | TagMana },
		{ CardId::HexDome, CardKind::Upgrade, CardRarity::Legendary, AbilityId::HexShield, "Hex Dome", "Hex Shield wraps all the way around you, but it holds 40% less.", TagGuard },
		{ CardId::Wildfire, CardKind::Upgrade, CardRarity::Common, AbilityId::EmberBolt, "Wildfire", "Ember Bolt's heavy fireball sets rivals alight for 3 over 1.5 seconds.", TagFire },
		{ CardId::RapidFire, CardKind::Upgrade, CardRarity::Rare, AbilityId::EmberBolt, "Rapid Fire", "You flick four quick bolts before the heavy fireball instead of two, but the fireball shoves 25% less.", TagFire },
		{ CardId::NarrowRift, CardKind::Upgrade, CardRarity::Common, AbilityId::FrostRift, "Narrow Rift", "The wave stays 40% narrower, but reaches 25% farther and hits 30% harder.", TagFrost },
		{ CardId::GlacialWall, CardKind::Upgrade, CardRarity::Rare, AbilityId::FrostRift, "Glacial Wall", "The spikes stand 1 s longer as a wall rivals can't cross. You can.", TagFrost | TagGuard },
		{ CardId::ShatterLine, CardKind::Upgrade, CardRarity::Common, AbilityId::FrostRift, "Shatter Line", "Shattering standing spikes deals double damage.", TagFrost },
		{ CardId::Rimebite, CardKind::Upgrade, CardRarity::Common, AbilityId::FrostRift, "Rimebite", "Rivals the rift catches are chilled, slowing them by 30% instead of 20%.", TagFrost },
		{ CardId::GraviticCore, CardKind::Upgrade, CardRarity::Rare, AbilityId::DarkBolt, "Gravitic Core", "The orb's ring gently pulls rivals toward its path as it rolls past.", TagMana },
		{ CardId::Collapse, CardKind::Upgrade, CardRarity::Common, AbilityId::DarkBolt, "Collapse", "At the end of its range the orb collapses, hitting everyone around it for 5 and shoving them.", TagMana },
		{ CardId::LingeringVoid, CardKind::Upgrade, CardRarity::Common, AbilityId::DarkBolt, "Lingering Void", "The orb rolls 30% slower, and its ring is 30% wider.", TagMana },
		{ CardId::VoidSiphon, CardKind::Upgrade, CardRarity::Rare, AbilityId::DarkBolt, "Void Siphon", "Each time the orb's ring grinds a rival, you get 1 mana back.", TagMana },
		{ CardId::EventHorizon, CardKind::Wild, CardRarity::Apex, AbilityId::Count, "Event Horizon", "Time slows around you. Rivals inside your horizon slow down, a little at its edge and sharply toward you: up to 80% slower right beside you. Their spells in flight slow far more, almost stopping before they reach you. The horizon reaches 2 m, plus 1 m for every 40 mana you hold.", TagMana | TagGuard },
	};
	static_assert(std::size(Cards) == size_t(CardId::Count));

	struct CardMask
	{
		static constexpr size_t Words = 3;
		std::array<uint64_t, Words> Bits{};

		constexpr CardMask() = default;
		constexpr CardMask(uint64_t low) : Bits{ low, 0, 0 } {}

		constexpr explicit operator bool() const
		{
			for (const uint64_t word : Bits)
				if (word != 0)
					return true;
			return false;
		}
		constexpr CardMask operator~() const
		{
			CardMask result;
			for (size_t i = 0; i < Words; i++)
				result.Bits[i] = ~Bits[i];
			return result;
		}
		constexpr CardMask& operator|=(const CardMask& other)
		{
			for (size_t i = 0; i < Words; i++)
				Bits[i] |= other.Bits[i];
			return *this;
		}
		constexpr CardMask& operator&=(const CardMask& other)
		{
			for (size_t i = 0; i < Words; i++)
				Bits[i] &= other.Bits[i];
			return *this;
		}
		constexpr CardMask& operator^=(const CardMask& other)
		{
			for (size_t i = 0; i < Words; i++)
				Bits[i] ^= other.Bits[i];
			return *this;
		}
		friend constexpr CardMask operator|(CardMask a, const CardMask& b) { return a |= b; }
		friend constexpr CardMask operator&(CardMask a, const CardMask& b) { return a &= b; }
		friend constexpr CardMask operator^(CardMask a, const CardMask& b) { return a ^= b; }
		friend constexpr bool operator==(const CardMask& a, const CardMask& b) { return a.Bits == b.Bits; }
	};
	static_assert(size_t(CardId::Count) <= CardMask::Words * 64);

	inline const CardDef& GetCard(CardId id)
	{
		return Cards[size_t(id) < std::size(Cards) ? size_t(id) : 0];
	}

	inline constexpr CardMask CardBit(CardId id)
	{
		const uint32_t bit = uint32_t(id);
		CardMask mask;
		if (bit < CardMask::Words * 64)
			mask.Bits[bit / 64] = uint64_t(1) << (bit % 64);
		return mask;
	}

	inline constexpr bool HasCard(CardMask mask, CardId id)
	{
		const uint32_t bit = uint32_t(id);
		return bit < CardMask::Words * 64 && (mask.Bits[bit / 64] & (uint64_t(1) << (bit % 64))) != 0;
	}

	inline uint32_t CountCards(CardMask mask)
	{
		uint32_t count = 0;
		for (const uint64_t word : mask.Bits)
			count += uint32_t(std::popcount(word));
		return count;
	}

	inline uint32_t LowestCard(CardMask mask)
	{
		for (size_t i = 0; i < CardMask::Words; i++)
			if (mask.Bits[i] != 0)
				return uint32_t(i * 64) + uint32_t(std::countr_zero(mask.Bits[i]));
		return uint32_t(CardMask::Words * 64);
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
	inline constexpr float HarvestRefund = 0.5f;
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
	inline constexpr float WideSigilsArea = 0.20f;
	inline constexpr float EpicenterArea = 0.35f;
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
	inline constexpr float WellspringRegen = 1.5f;
	inline constexpr float WellspringMana = 25.0f;
	inline constexpr float StoneskinDamageTaken = 0.9f;
	inline constexpr float StoneskinCast = 1.1f;
	inline constexpr float RecklessCast = 1.25f;
	inline constexpr float RecklessDamageTaken = 1.08f;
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
	inline constexpr float BorrowedRate = 6.0f;
	inline constexpr float BorrowedDebtStep = 0.5f;
	inline constexpr float BorrowedDebtFade = 0.25f;
	inline constexpr float BorrowedDebtCap = 15.0f;
	inline constexpr float BorrowedPack = 16.0f;
	inline constexpr float BorrowedGrace = 0.25f;
	inline constexpr float HorizonBase = 2.0f;
	inline constexpr float HorizonPerMana = 0.025f;
	inline constexpr float HorizonEdge = 0.1f;
	inline constexpr float HorizonCore = 0.8f;
	inline constexpr float HorizonCurve = 2.5f;
	inline constexpr float HorizonSoft = 0.12f;
	inline constexpr float HorizonPack = 8.0f;
	inline constexpr float HorizonShotFloor = 0.1f;
	inline constexpr float MindOverMatterShare = 0.3f;
	inline constexpr float MindOverMatterRatio = 1.5f;
	inline constexpr float MindOverMatterDamage = 0.01f;
	inline constexpr float MindOverMatterCap = 50.0f;
	inline constexpr float MindOverMatterHold = 5.0f;
	inline constexpr float MindOverMatterFade = 15.0f;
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
	inline constexpr float AmbushSeconds = 1.0f;
	inline constexpr float AmbushScale = 1.3f;
	inline constexpr uint32_t MeteorCount = 3;
	inline constexpr float MeteorSpacing = 1.5f;
	inline constexpr float MeteorStep = 0.2f;
	inline constexpr float MeteorArea = 0.6f;
	inline constexpr float MeteorDamage = 0.45f;
	inline constexpr float MeteorPush = 0.6f;
	inline constexpr float FallingStarPace = 0.6f;
	inline constexpr float FallingStarArea = 0.75f;
	inline constexpr float SteerReach = 2.5f;
	inline constexpr float SteerSpeed = 4.5f;
	inline constexpr float UmbralRadius = 2.5f;
	inline constexpr int32_t UmbralDamage = 6;
	inline constexpr float UmbralPush = 11.0f;
	inline constexpr float RecallWindow = 2.0f;
	inline constexpr float NightfallSeconds = 0.75f;
	inline constexpr float NightfallReach = 0.85f;
	inline constexpr float PrisonSeconds = 1.5f;
	inline constexpr uint32_t PrisonPosts = 12;
	inline constexpr float PrisonPostRadius = 0.3f;
	inline constexpr float DeepFreezeSeconds = 0.3f;
	inline constexpr float ExpulsionPush = 17.0f;
	inline constexpr float WanderSpeed = 3.0f;
	inline constexpr float ExpulsionDelay = 0.35f;
	inline constexpr float WanderReach = 3.0f;
	inline constexpr float GazeHushSeconds = 1.0f;
	inline constexpr float HorizonArea = 1.2f;
	inline constexpr float HorizonPull = 1.3f;
	inline constexpr float BallSpeed = 5.0f;
	inline constexpr float BallField = 2.5f;
	inline constexpr float BallStep = 0.4f;
	inline constexpr int32_t BallZapDamage = 3;
	inline constexpr float BallSize = 2.4f;
	inline constexpr uint8_t BallMark = 1;
	inline constexpr float FinalJoltSeconds = 0.4f;
	inline constexpr float WardBurstRadius = 2.2f;
	inline constexpr int32_t WardBurstDamage = 6;
	inline constexpr float WardBurstPush = 12.0f;
	inline constexpr float PrismaticRefundSeconds = 4.0f;
	inline constexpr float StillMindRegen = 3.0f;
	inline constexpr float SharedFacetsReach = 2.5f;
	inline constexpr float SharedFacetsShare = 0.6f;
	inline constexpr float ImpalerSeconds = 0.5f;
	inline constexpr float ImpalerScale = 1.5f;
	inline constexpr uint32_t SpearVolleyShards = 3;
	inline constexpr float SpearVolleyFan = 0.17f;
	inline constexpr float SpearVolleyShare = 0.6f;
	inline constexpr float SpearVolleyTap = 0.05f;
	inline constexpr float HeldBreathCharge = 1.35f;
	inline constexpr float HeldBreathDrain = 8.0f;
	inline constexpr float LunarPullForce = -1.3f;
	inline constexpr float TotalityCore = 1.3f;
	inline constexpr float TotalityStun = 0.25f;
	inline constexpr float SearingArcScale = 2.0f;
	inline constexpr float SearingArcChill = 1.2f;
	inline constexpr float BlackoutSeconds = 1.0f;
	inline constexpr float BladeRecallSeconds = 3.0f;
	inline constexpr float DetonateWindow = 2.5f;
	inline constexpr float BladeRecallSpeed = 20.0f;
	inline constexpr float BleedDamage = 1.0f;
	inline constexpr float BleedSeconds = 3.0f;
	inline constexpr float GlassHaloSeconds = 0.9f;
	inline constexpr float GlassHaloRadius = 1.05f;
	inline constexpr float GlassHaloSpin = 7.0f;
	inline constexpr uint32_t SupercellJumps = 3;
	inline constexpr float SupercellFade = 0.7f;
	inline constexpr float QuickStrikePace = 0.5f;
	inline constexpr uint32_t ClusterEmbers = 3;
	inline constexpr float ClusterShare = 0.35f;
	inline constexpr float ClusterSpread = 0.55f;
	inline constexpr float ClusterReach = 2.2f;
	inline constexpr float ClusterRadius = 1.1f;
	inline constexpr float ClusterDelay = 0.3f;
	inline constexpr float VioletTrailStep = 0.12f;
	inline constexpr float VioletTrailSeconds = 1.5f;
	inline constexpr float VioletTrailPulse = 0.5f;
	inline constexpr float VioletTrailRadius = 0.6f;
	inline constexpr float OverheatSeconds = 1.0f;
	inline constexpr float OverheatDamage = 1.3f;
	inline constexpr float OverheatBlast = 1.4f;
	inline constexpr float OverheatBurn = 8.0f;
	inline constexpr float PerfectBlockWindow = 0.25f;
	inline constexpr float ShieldBashWindow = 0.4f;
	inline constexpr float AbsorptionMana = 2.0f;
	inline constexpr float HexDomeDurability = 0.6f;
	inline constexpr float WildfireDamage = 3.0f;
	inline constexpr float WildfireSeconds = 1.5f;
	inline constexpr uint8_t RapidFireBolts = 2;
	inline constexpr float RapidFirePush = 0.75f;
	inline constexpr float NarrowRiftWidth = 0.6f;
	inline constexpr float NarrowRiftReach = 1.25f;
	inline constexpr float NarrowRiftDamage = 1.3f;
	inline constexpr float GlacialWallSeconds = 1.0f;
	inline constexpr float GlacialWallRadius = 0.32f;
	inline constexpr float ShatterLineScale = 2.0f;
	inline constexpr float RimebiteChill = 1.0f;
	inline constexpr float GraviticPull = -0.5f;
	inline constexpr float CollapseRadius = 1.6f;
	inline constexpr int32_t CollapseDamage = 5;
	inline constexpr float CollapsePush = 9.0f;
	inline constexpr float LingeringVoidSpeed = 0.7f;
	inline constexpr float LingeringVoidRing = 1.3f;
	inline constexpr float VoidSiphonMana = 1.0f;

	inline float CometPace(CardMask cards)
	{
		return HasCard(cards, CardId::FallingStar) ? FallingStarPace : 1.0f;
	}

	inline float StrikePace(AbilityId id, CardMask cards)
	{
		if (id == AbilityId::Comet)
			return CometPace(cards);
		if (id == AbilityId::StormStrike && HasCard(cards, CardId::QuickStrike))
			return QuickStrikePace;
		return 1.0f;
	}

	inline RiftShape CardRift(Vec2 origin, Vec2 axis, float area, CardMask cards)
	{
		const bool narrow = HasCard(cards, CardId::NarrowRift);
		return { origin, axis, area, narrow ? NarrowRiftWidth : 1.0f, narrow ? NarrowRiftReach : 1.0f };
	}

	inline float RiftStandExtra(CardMask cards)
	{
		return HasCard(cards, CardId::GlacialWall) ? GlacialWallSeconds : 0.0f;
	}

	inline float RiftSeconds(const RiftShape& shape, CardMask cards)
	{
		return shape.GetReach() / RiftSpeed + RiftStand + RiftStandExtra(cards);
	}

	inline uint8_t ComboBolts(AbilityId root, CardMask cards)
	{
		return root == AbilityId::EmberBolt && HasCard(cards, CardId::RapidFire) ? RapidFireBolts : uint8_t(0);
	}

	enum class ArcanaSurge : uint8_t
	{
		None,
		Power,
		Area,
		Copies,
		Refund,
	};

	enum ProjectilePerk : uint32_t
	{
		PerkSplit = 1 << 0,
		PerkPinball = 1 << 1,
		PerkSlick = 1 << 2,
		PerkSeek = 1 << 3,
		PerkBurst = 1 << 4,
		PerkReach = 1 << 5,
		PerkDebt = 1 << 6,
		PerkShatter = 1 << 7,
		PerkJolt = 1 << 8,
		PerkGrounded = 1 << 9,
		PerkHome = 1 << 10,
		PerkImpale = 1 << 11,
		PerkBleed = 1 << 12,
		PerkRecall = 1 << 13,
		PerkTrail = 1 << 14,
		PerkCluster = 1 << 15,
		PerkGravitic = 1 << 16,
		PerkSiphon = 1 << 17,
		PerkCollapse = 1 << 18,
		PerkBall = 1 << 19,
		PerkSearing = 1 << 20,
	};

	enum StrikePerk : uint8_t
	{
		PerkRide = 1 << 0,
		PerkAlong = 1 << 1,
		PerkHush = 1 << 2,
		PerkStatic = 1 << 3,
		PerkZone = 1 << 4,
		PerkSteer = 1 << 5,
		PerkSilent = 1 << 6,
		PerkNoJump = 1 << 7,
	};

	enum ProjectileHold : uint8_t
	{
		HoldNone,
		HoldParked,
		HoldOrbit,
	};

	inline uint8_t PackHorizon(float mana)
	{
		return uint8_t(std::clamp(std::lround((HorizonBase + std::max(mana, 0.0f) * HorizonPerMana) * HorizonPack), 1l, 255l));
	}

	inline float UnpackHorizon(uint8_t packed)
	{
		return float(packed) / HorizonPack;
	}

	inline float HorizonTimeScale(float distance, float radius)
	{
		if (radius <= 0.0f || distance >= radius)
			return 1.0f;
		const float depth = 1.0f - distance / radius;
		const float t = std::clamp(depth / HorizonSoft, 0.0f, 1.0f);
		const float steep = (std::exp(HorizonCurve * depth) - 1.0f) / (std::exp(HorizonCurve) - 1.0f);
		return 1.0f - (HorizonEdge + (HorizonCore - HorizonEdge) * steep) * t * t * (3.0f - 2.0f * t);
	}

	inline float HorizonShotScale(float scale) { return scale >= 1.0f ? 1.0f : std::max(scale * scale, HorizonShotFloor); }

	inline float BorrowedPrice(float debt, float skipped)
	{
		return skipped * BorrowedRate * (1.0f + BorrowedDebtStep * debt);
	}
}
