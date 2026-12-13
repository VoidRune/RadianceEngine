#pragma once
#include "GameShared/Content/Cards.h"
#include <array>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class BoonFamily : uint8_t
	{
		Volley,
		Slinger,
		Pyre,
		Frost,
		Storm,
		Arcane,
		Survival,
		Count,
	};

	inline constexpr const char* BoonFamilyNames[] = { "Volley", "Spellslinger", "Pyromancer", "Cryomancer", "Stormcaller", "Arcanist", "Survivor" };
	static_assert(std::size(BoonFamilyNames) == size_t(BoonFamily::Count));

	enum class BoonId : uint8_t
	{
		Multishot,
		Piercing,
		Barrage,
		Seeker,
		Splinter,
		Starburst,
		EmberStorm,
		QuickHands,
		DeepWell,
		Efficiency,
		ManaLeech,
		Echo,
		Brimming,
		Overload,
		Unbound,
		Pyromancy,
		Kindling,
		EmberPyre,
		TwinComets,
		ReturnOrbit,
		Inferno,
		Cryomancy,
		Brittle,
		Shatter,
		IceShrapnel,
		AbsoluteZero,
		Electromancy,
		Static,
		ChainReaction,
		ForkedLightning,
		Thunderlord,
		Might,
		Precision,
		WideSigils,
		Cadence,
		GiantSlayer,
		Implosion,
		GlassEcho,
		GlassCannon,
		Vampirism,
		SecondWind,
		IronWill,
		BloodMagic,
		ArcaneConduit,
		Recursion,
		Velocity,
		Concentration,
		Swarm,
		Count,
	};

	struct BoonDef
	{
		BoonId Id;
		const char* Name;
		CardRarity Rarity;
		BoonFamily Family;
		uint8_t Stack;
		const char* Text;
		AbilityId Needs = AbilityId::Count;
		CardId Grants = CardId::Count;
	};

	inline constexpr BoonDef Boons[] = {
		{ BoonId::Multishot, "Multishot", CardRarity::Common, BoonFamily::Volley, 3, "Projectile spells fire 1 more projectile. Ground spells land once more beside the target at half strength. Obsidian Blades throws 2 more." },
		{ BoonId::Piercing, "Piercing", CardRarity::Common, BoonFamily::Volley, 2, "Projectiles pass through 2 more enemies." },
		{ BoonId::Barrage, "Barrage", CardRarity::Rare, BoonFamily::Volley, 1, "Every hit of your basic spell's combo is followed by a second one, for no extra mana." },
		{ BoonId::Seeker, "Seeker", CardRarity::Rare, BoonFamily::Volley, 1, "All your projectiles curve toward the nearest enemy ahead of them." },
		{ BoonId::Splinter, "Splinter", CardRarity::Rare, BoonFamily::Volley, 1, "Your bolts burst into 3 shards on impact that hunt the nearest enemy, even the one just hit, for 40% of the hit each." },
		{ BoonId::Starburst, "Starburst", CardRarity::Rare, BoonFamily::Volley, 1, "Every third cast of your basic spell also fires 7 bolts in all directions around you." },
		{ BoonId::EmberStorm, "Ember Storm", CardRarity::Legendary, BoonFamily::Volley, 1, "Your basic spell fires 4 more bolts and deals 30% more damage, but costs double mana." },
		{ BoonId::QuickHands, "Quick Hands", CardRarity::Common, BoonFamily::Slinger, 3, "Your spells cast and recharge 20% faster." },
		{ BoonId::DeepWell, "Deep Well", CardRarity::Common, BoonFamily::Slinger, 3, "40 more max mana, and 2 more mana a second." },
		{ BoonId::Efficiency, "Efficiency", CardRarity::Common, BoonFamily::Slinger, 2, "Your spells cost 20% less mana." },
		{ BoonId::ManaLeech, "Mana Leech", CardRarity::Common, BoonFamily::Slinger, 2, "Every hit with any spell, your basic included, gives back 2 mana." },
		{ BoonId::Echo, "Echo", CardRarity::Rare, BoonFamily::Slinger, 1, "Every 4th spell you cast is cast a second time, for free." },
		{ BoonId::Brimming, "Brimming", CardRarity::Rare, BoonFamily::Slinger, 1, "Spells cast while you hold over 70% of your mana deal 50% more damage." },
		{ BoonId::Overload, "Overload", CardRarity::Rare, BoonFamily::Slinger, 1, "Your spells deal 60% more damage, but cost 60% more mana." },
		{ BoonId::Unbound, "Unbound", CardRarity::Legendary, BoonFamily::Slinger, 1, "Your spells have no cooldowns. Mana is the only limit, and spells cost 50% more." },
		{ BoonId::Pyromancy, "Pyromancy", CardRarity::Common, BoonFamily::Pyre, 3, "Fire spells deal 30% more damage." },
		{ BoonId::Kindling, "Kindling", CardRarity::Common, BoonFamily::Pyre, 3, "Fire hits set enemies alight. They burn for 40% of the hit over 3 seconds, and burns pile up." },
		{ BoonId::EmberPyre, "Ember Pyre", CardRarity::Rare, BoonFamily::Pyre, 1, "Enemies that die while burning explode for 30% of their health." },
		{ BoonId::TwinComets, "Twin Comets", CardRarity::Rare, BoonFamily::Pyre, 1, "A second comet lands on the same spot right after the first.", AbilityId::Comet, CardId::TwinComets },
		{ BoonId::ReturnOrbit, "Return Orbit", CardRarity::Rare, BoonFamily::Arcane, 1, "After the slam, both arcs fly back to you and cut everything the slam missed.", AbilityId::Eclipse, CardId::ReturnOrbit },
		{ BoonId::Inferno, "Inferno", CardRarity::Legendary, BoonFamily::Pyre, 1, "Every spell you cast sets enemies alight, and your burns deal double damage." },
		{ BoonId::Cryomancy, "Cryomancy", CardRarity::Common, BoonFamily::Frost, 3, "Cold spells deal 30% more damage, and your chills last 50% longer." },
		{ BoonId::Brittle, "Brittle", CardRarity::Common, BoonFamily::Frost, 2, "Chilled enemies take 25% more damage from you." },
		{ BoonId::Shatter, "Shatter", CardRarity::Rare, BoonFamily::Frost, 1, "Chilled enemies that die shatter, hitting everything nearby for 35% of their health." },
		{ BoonId::IceShrapnel, "Ice Shrapnel", CardRarity::Rare, BoonFamily::Frost, 1, "Frost Nova's eruption bursts into shrapnel that flies outward.", AbilityId::GlacialNova, CardId::IceShrapnel },
		{ BoonId::AbsoluteZero, "Absolute Zero", CardRarity::Legendary, BoonFamily::Frost, 1, "Cold hits freeze chilled enemies solid for 0.8 s, and frozen enemies take 50% more damage. Masters only chill." },
		{ BoonId::Electromancy, "Electromancy", CardRarity::Common, BoonFamily::Storm, 3, "Lightning spells deal 30% more damage." },
		{ BoonId::Static, "Static", CardRarity::Common, BoonFamily::Storm, 3, "Lightning hits shock enemies: they take 15% more damage from everything for 3 seconds." },
		{ BoonId::ChainReaction, "Chain Reaction", CardRarity::Common, BoonFamily::Storm, 2, "Chaining spells jump to 2 more enemies." },
		{ BoonId::ForkedLightning, "Forked Lightning", CardRarity::Rare, BoonFamily::Storm, 1, "A second bolt follows every Storm Strike.", AbilityId::StormStrike, CardId::ForkedLightning },
		{ BoonId::Thunderlord, "Thunderlord", CardRarity::Legendary, BoonFamily::Storm, 1, "Every 3rd spell you cast also calls a full-strength Storm Strike down on the nearest enemy." },
		{ BoonId::Might, "Might", CardRarity::Common, BoonFamily::Arcane, 3, "All your spells deal 20% more damage." },
		{ BoonId::Precision, "Precision", CardRarity::Common, BoonFamily::Arcane, 3, "10% more critical strike chance. Your crits deal double, and 25% more for each extra Precision." },
		{ BoonId::WideSigils, "Wide Sigils", CardRarity::Common, BoonFamily::Arcane, 2, "Area spells cover 25% more ground." },
		{ BoonId::Cadence, "Cadence", CardRarity::Rare, BoonFamily::Arcane, 1, "Every second spell you cast deals double damage. The others deal 25% less." },
		{ BoonId::GiantSlayer, "Giant Slayer", CardRarity::Rare, BoonFamily::Arcane, 1, "You deal 50% more damage to elites, champions and masters." },
		{ BoonId::Implosion, "Implosion", CardRarity::Rare, BoonFamily::Arcane, 1, "Void Gaze bursts when the eye closes, hitting everything it gathered.", AbilityId::GravityWell, CardId::Implosion },
		{ BoonId::GlassEcho, "Glass Echo", CardRarity::Legendary, BoonFamily::Arcane, 1, "Your basic spell recasts your last spell at 50% strength, at most once a second." },
		{ BoonId::GlassCannon, "Glass Cannon", CardRarity::Legendary, BoonFamily::Arcane, 1, "You deal 60% more damage, and take 30% more." },
		{ BoonId::Vampirism, "Vampirism", CardRarity::Common, BoonFamily::Survival, 2, "Every enemy you kill heals you for 3 health." },
		{ BoonId::SecondWind, "Second Wind", CardRarity::Rare, BoonFamily::Survival, 1, "Once per room, a hit that would down you leaves you at 1 health and untouchable for 1.5 s." },
		{ BoonId::IronWill, "Iron Will", CardRarity::Legendary, BoonFamily::Survival, 1, "40 more max health and you take 30% less damage, but you deal 30% less." },
		{ BoonId::BloodMagic, "Blood Magic", CardRarity::Legendary, BoonFamily::Slinger, 1, "When your mana runs dry, your spells cost health instead: half a point per mana. They never take your last point." },
		{ BoonId::ArcaneConduit, "Arcane Conduit", CardRarity::Legendary, BoonFamily::Arcane, 1, "Your trigger gems recharge twice as fast, and the spells they cast deal 50% more damage." },
		{ BoonId::Recursion, "Recursion", CardRarity::Rare, BoonFamily::Arcane, 1, "Spells cast by your gems can set off your gems one more time, and Cascade chains once more." },
		{ BoonId::Velocity, "Velocity", CardRarity::Common, BoonFamily::Volley, 2, "Your projectiles fly 30% faster and 25% farther, and projectile spells deal 15% more damage." },
		{ BoonId::Concentration, "Concentration", CardRarity::Rare, BoonFamily::Volley, 1, "Projectile spells fire no extra projectiles. Each extra projectile they lose adds 35% damage to the one that remains." },
		{ BoonId::Swarm, "Swarm", CardRarity::Rare, BoonFamily::Volley, 1, "Projectile spells fire 1 more projectile for every 2 Volley boons you hold. Swarm and every stack count." },
	};
	static_assert(std::size(Boons) == size_t(BoonId::Count));

	inline constexpr size_t BoonCount = size_t(BoonId::Count);
	using BoonStacks = std::array<uint8_t, BoonCount>;

	inline constexpr uint16_t BoonPrices[] = { 40, 65, 95 };
	inline constexpr float BoonSellShare = 0.5f;
	inline constexpr float BoonRareWeight = 0.45f;
	inline constexpr float BoonLegendaryWeight = 0.12f;
	inline constexpr float BoonDepthWeight = 0.08f;
	inline constexpr float BoonFamilyWeight = 2.0f;

	inline constexpr float BarrageDelay = 0.1f;
	inline constexpr uint8_t EmberStormShots = 4;
	inline constexpr float EmberStormDamage = 1.3f;
	inline constexpr float EmberStormCost = 2.0f;
	inline constexpr float QuickHandsScale = 0.8f;
	inline constexpr float WellMana = 40.0f;
	inline constexpr float WellRegen = 2.0f;
	inline constexpr float EfficiencyScale = 0.8f;
	inline constexpr float LeechBasic = 2.0f;
	inline constexpr float LeechSpell = 2.0f;
	inline constexpr uint32_t EchoCastEvery = 4;
	inline constexpr float EchoCastDelay = 0.25f;
	inline constexpr float BrimShare = 0.7f;
	inline constexpr float BrimDamage = 1.5f;
	inline constexpr float OverloadDamage = 1.6f;
	inline constexpr float OverloadCost = 1.6f;
	inline constexpr float UnboundCooldown = 0.12f;
	inline constexpr float UnboundCost = 1.5f;
	inline constexpr float ElementDamage = 0.3f;
	inline constexpr float BurnShare = 0.4f;
	inline constexpr float BurnSeconds = 3.0f;
	inline constexpr float BurnTickSeconds = 0.25f;
	inline constexpr float EmberPyreShare = 0.3f;
	inline constexpr float EmberPyreRadius = 2.8f;
	inline constexpr float InfernoBurn = 2.0f;
	inline constexpr float CryomancyChill = 1.5f;
	inline constexpr float BrittleDamage = 0.25f;
	inline constexpr float ShatterShare = 0.35f;
	inline constexpr float ShatterRadius = 2.5f;
	inline constexpr float FreezeSeconds = 0.8f;
	inline constexpr float FreezeGuard = 2.5f;
	inline constexpr float FrozenDamage = 1.5f;
	inline constexpr float StaticShock = 0.15f;
	inline constexpr float StaticSpan = 3.0f;
	inline constexpr uint8_t ChainReactionJumps = 2;
	inline constexpr uint32_t ThunderEvery = 3;
	inline constexpr float ThunderReach = 11.0f;
	inline constexpr float MightDamage = 0.2f;
	inline constexpr float PrecisionChance = 0.1f;
	inline constexpr float PrecisionCrit = 2.0f;
	inline constexpr float PrecisionCritStep = 0.25f;
	inline constexpr float WideArea = 0.25f;
	inline constexpr float CadenceStrong = 2.0f;
	inline constexpr float CadenceWeak = 0.75f;
	inline constexpr float GiantSlayerDamage = 1.5f;
	inline constexpr float GlassEchoShare = 0.5f;
	inline constexpr float GlassEchoSpacing = 1.0f;
	inline constexpr float GlassCannonDealt = 1.6f;
	inline constexpr float GlassCannonTaken = 1.3f;
	inline constexpr int32_t VampirismHeal = 3;
	inline constexpr float SecondWindSeconds = 1.5f;
	inline constexpr int32_t IronWillHealth = 40;
	inline constexpr float IronWillTaken = 0.7f;
	inline constexpr float IronWillDealt = 0.7f;
	inline constexpr uint32_t StarburstRays = 7;
	inline constexpr float RunBloodRate = 0.5f;
	inline constexpr float ConduitRecharge = 0.5f;
	inline constexpr float ConduitDamage = 1.5f;
	inline constexpr float VelocitySpeed = 1.3f;
	inline constexpr float VelocityRange = 1.25f;
	inline constexpr float VelocityDamage = 0.15f;
	inline constexpr float ConcentrationDamage = 0.35f;
	inline constexpr uint32_t SwarmEvery = 2;

	inline const BoonDef& GetBoon(BoonId id)
	{
		return Boons[size_t(id) < std::size(Boons) ? size_t(id) : 0];
	}

	inline uint8_t StackOf(const BoonStacks& boons, BoonId id)
	{
		return size_t(id) < BoonCount ? boons[size_t(id)] : uint8_t(0);
	}

	inline bool HasBoon(const BoonStacks& boons, BoonId id)
	{
		return StackOf(boons, id) > 0;
	}

	inline uint16_t BoonPrice(BoonId id)
	{
		return BoonPrices[std::min<size_t>(size_t(GetBoon(id).Rarity), std::size(BoonPrices) - 1)];
	}

	inline uint16_t BoonSellPrice(BoonId id)
	{
		return uint16_t(float(BoonPrice(id)) * BoonSellShare);
	}

	inline CardMask BoonCards(const BoonStacks& boons)
	{
		CardMask cards = 0;
		for (const BoonDef& def : Boons)
			if (def.Grants != CardId::Count && HasBoon(boons, def.Id))
				cards |= CardBit(def.Grants);
		return cards;
	}

	inline uint32_t BoonFamilies(const BoonStacks& boons)
	{
		uint32_t families = 0;
		for (const BoonDef& def : Boons)
			if (HasBoon(boons, def.Id))
				families |= 1u << uint32_t(def.Family);
		return families;
	}

	inline float BoonRarityWeight(CardRarity rarity, uint32_t depth)
	{
		const float deeper = 1.0f + BoonDepthWeight * float(depth);
		switch (rarity)
		{
		case CardRarity::Common:
			return 1.0f;
		case CardRarity::Rare:
			return BoonRareWeight * deeper;
		default:
			return BoonLegendaryWeight * deeper * deeper;
		}
	}
}
