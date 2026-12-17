#pragma once
#include "GameShared/Entity/Components.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class AbilityKind : uint8_t
	{
		Projectile,
		Melee,
		Nova,
		Dash,
		Ground,
		Heal,
		Ward,
		Shield,
		Summon,
	};

	enum class AbilityId : uint8_t
	{
		Roll,
		Bite,
		Spit,
		Slam,
		Firestrike,
		TomeVolley,
		PageStorm,
		ShelfCrush,
		ArcaneRing,
		ArcaneBurst,
		InkSpiral,
		CrystalSpike,
		TailSweep,
		Eruption,
		ShardBurst,
		CrystalRain,
		EmberBolt,
		Gust,
		Comet,
		Warp,
		GlacialNova,
		GravityWell,
		ArcLightning,
		DiamondWard,
		FrostSpear,
		CrystalSword,
		Eclipse,
		ObsidianBlades,
		StormStrike,
		EclipseSun,
		EclipseMoon,
		StormJump,
		SwordSweep,
		SwordCleave,
		SwordShatter,
		Ignite,
		ShatterBurst,
		EarthSpike,
		PurpleFireball,
		HexShield,
		GlacialEruption,
		WellBurst,
		WarpWake,
		CrawlerBite,
		Pounce,
		ShardSpit,
		RubyBurst,
		RubyShard,
		Aftershock,
		Resonance,
		Ascension,
		ShardBomb,
		FrostClock,
		DuelistSlash,
		DuelistCleave,
		DuelistThrust,
		DuelistLunge,
		ArcherShot,
		ArcherVolley,
		PerfectDodge,
		BruteSlam,
		BruteQuake,
		MothDust,
		MothDive,
		LensBeam,
		LensFlare,
		ObeliskPulse,
		VolatileBlast,
		GeodeToss,
		LensSweep,
		RuneZone,
		RuneBlast,
		SwordThrow,
		Ashlings,
		AshlingDive,
		AshlingBlast,
		Chronobreak,
		EmberFlare,
		FrostRift,
		RiftShatter,
		DarkBolt,
		DarkField,
		SpearPin,
		BladeBleed,
		IcePrison,
		VioletFlame,
		HexBash,
		WardBurst,
		Count,
	};

	struct AbilityDef
	{
		AbilityId Id = AbilityId::Roll;
		const char* Name = "";
		const char* Description = "";
		AbilityKind Kind = AbilityKind::Projectile;
		Element Damages = Element::Physical;
		bool Spell = false;
		float CastTime = 0.0f;
		float CastMove = 1.0f;
		float ManaCost = 0.0f;
		float Cooldown = 0.5f;
		int32_t Damage = 0;
		float ProjectileSpeed = 0.0f;
		float ProjectileRadius = 0.0f;
		float ProjectileRange = 0.0f;
		uint8_t ProjectileCount = 1;
		float ProjectileSpread = 0.0f;
		uint8_t Pierce = 0;
		uint8_t Chain = 0;
		float SpawnOffset = 0.45f;
		float Reach = 0.0f;
		float HalfArc = 0.0f;
		float Lunge = 0.0f;
		float DashDistance = 0.0f;
		float DashDuration = 0.0f;
		float Invulnerability = 0.0f;
		float EffectDuration = 0.15f;
		float ImpactRadius = 0.0f;
		float ImpactDelay = 0.0f;
		float Range = 0.0f;
		float Chill = 0.0f;
		float Stun = 0.0f;
		float Heal = 0.0f;
		StrikeShape Shape = StrikeShape::Circle;
		float Width = 0.0f;
		float InnerRadius = 0.0f;
		float PvpScale = 1.0f;
		float Push = 0.0f;
		float Ward = 0.0f;
		AbilityId Parent = AbilityId::Count;
		int32_t BrawlDamage = 0;
		float BrawlMana = 0.0f;
		float BrawlCooldown = 0.0f;
		float ChargeTime = 0.0f;
	};

	inline constexpr AbilityDef Abilities[] = {
		{ .Id = AbilityId::Roll, .Name = "Dodge", .Description = "Dodge roll, briefly invulnerable.", .Kind = AbilityKind::Dash, .Cooldown = 1.1f, .DashDistance = 3.2f, .DashDuration = 0.22f, .Invulnerability = 0.28f },
		{ .Id = AbilityId::Bite, .Name = "Bite", .Kind = AbilityKind::Melee, .Cooldown = 1.4f, .Damage = 14, .Reach = 2.0f, .HalfArc = 0.9f, .EffectDuration = 0.15f },
		{ .Id = AbilityId::Spit, .Name = "Spit", .Damages = Element::Poison, .Cooldown = 2.2f, .Damage = 13, .ProjectileSpeed = 8.0f, .ProjectileRadius = 0.2f, .ProjectileRange = 8.5f, .SpawnOffset = 0.4f },
		{ .Id = AbilityId::Slam, .Name = "Slam", .Kind = AbilityKind::Nova, .Cooldown = 2.8f, .Damage = 34, .Reach = 2.3f, .EffectDuration = 0.3f },
		{ .Id = AbilityId::Firestrike, .Name = "Firestrike", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .Cooldown = 3.2f, .Damage = 26, .EffectDuration = 0.35f, .ImpactRadius = 1.7f, .ImpactDelay = 0.85f, .Range = 9.0f },
		{ .Id = AbilityId::TomeVolley, .Name = "Tome Volley", .Damages = Element::Lightning, .Cooldown = 0.0f, .Damage = 24, .ProjectileSpeed = 9.0f, .ProjectileRadius = 0.32f, .ProjectileRange = 12.5f, .SpawnOffset = 1.0f },
		{ .Id = AbilityId::PageStorm, .Name = "Page Storm", .Kind = AbilityKind::Ground, .Damages = Element::Lightning, .Cooldown = 0.0f, .Damage = 40, .EffectDuration = 0.35f, .ImpactRadius = 2.0f, .ImpactDelay = 1.25f },
		{ .Id = AbilityId::ShelfCrush, .Name = "Shelf Crush", .Kind = AbilityKind::Ground, .Cooldown = 0.0f, .Damage = 55, .Reach = 12.0f, .EffectDuration = 0.4f, .ImpactDelay = 1.1f, .Shape = StrikeShape::Line, .Width = 2.4f },
		{ .Id = AbilityId::ArcaneRing, .Name = "Arcane Ring", .Kind = AbilityKind::Ground, .Damages = Element::Lightning, .Cooldown = 0.0f, .Damage = 50, .EffectDuration = 0.45f, .ImpactRadius = 10.0f, .ImpactDelay = 1.5f, .Shape = StrikeShape::Ring, .InnerRadius = 3.5f },
		{ .Id = AbilityId::ArcaneBurst, .Name = "Arcane Burst", .Kind = AbilityKind::Ground, .Damages = Element::Lightning, .Cooldown = 0.0f, .Damage = 55, .EffectDuration = 0.45f, .ImpactRadius = 4.5f, .ImpactDelay = 1.5f },
		{ .Id = AbilityId::InkSpiral, .Name = "Ink Spiral", .Damages = Element::Poison, .Cooldown = 0.0f, .Damage = 20, .ProjectileSpeed = 7.0f, .ProjectileRadius = 0.28f, .ProjectileRange = 13.0f, .SpawnOffset = 1.0f },
		{ .Id = AbilityId::CrystalSpike, .Name = "Crystal Spike", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .Cooldown = 0.0f, .Damage = 45, .Reach = 11.0f, .EffectDuration = 0.4f, .ImpactDelay = 0.95f, .Shape = StrikeShape::Line, .Width = 1.7f },
		{ .Id = AbilityId::TailSweep, .Name = "Tail Sweep", .Kind = AbilityKind::Ground, .Cooldown = 0.0f, .Damage = 60, .Reach = 5.5f, .HalfArc = 1.2f, .EffectDuration = 0.35f, .ImpactDelay = 0.8f, .Shape = StrikeShape::Cone },
		{ .Id = AbilityId::Eruption, .Name = "Eruption", .Kind = AbilityKind::Ground, .Cooldown = 0.0f, .Damage = 70, .EffectDuration = 0.45f, .ImpactRadius = 3.2f, .ImpactDelay = 1.0f },
		{ .Id = AbilityId::ShardBurst, .Name = "Shard Burst", .Damages = Element::Cold, .Cooldown = 0.0f, .Damage = 22, .ProjectileSpeed = 10.0f, .ProjectileRadius = 0.25f, .ProjectileRange = 13.0f, .SpawnOffset = 1.1f },
		{ .Id = AbilityId::CrystalRain, .Name = "Crystal Rain", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .Cooldown = 0.0f, .Damage = 40, .EffectDuration = 0.35f, .ImpactRadius = 1.9f, .ImpactDelay = 1.35f },
		{ .Id = AbilityId::EmberBolt, .Name = "Ember Bolt", .Description = "Flicks two quick bolts of fire, then hurls a heavy fireball that shoves hard.", .Damages = Element::Fire, .Spell = true, .CastTime = 0.18f, .CastMove = 0.65f, .Cooldown = 1.2f, .ProjectileSpeed = 11.5f, .ProjectileRadius = 0.24f, .ProjectileRange = 6.5f, .EffectDuration = 0.2f, .Push = 6.0f, .BrawlDamage = 5, .BrawlMana = 6.0f },
		{ .Id = AbilityId::Gust, .Name = "Gust", .Description = "A blast of wind in front of you that hurls rivals away.", .Kind = AbilityKind::Melee, .Spell = true, .CastTime = 0.18f, .CastMove = 0.55f, .Cooldown = 7.5f, .Reach = 3.3f, .HalfArc = 0.7f, .EffectDuration = 0.3f, .Push = 13.0f, .BrawlDamage = 10, .BrawlMana = 25.0f },
		{ .Id = AbilityId::Comet, .Name = "Comet", .Description = "Calls a comet down on the target area. The impact flings everyone near it.", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .Spell = true, .CastTime = 0.35f, .CastMove = 0.35f, .Cooldown = 5.0f, .EffectDuration = 0.4f, .ImpactRadius = 2.8f, .ImpactDelay = 0.7f, .Range = 6.5f, .Push = 22.0f, .BrawlDamage = 20, .BrawlMana = 30.0f },
		{ .Id = AbilityId::Warp, .Name = "Shadow Step", .Description = "Dissolve into shadow for 0.75 s: you burst out 225% faster, easing to 50% faster as you reform, untouchable, passing through rivals and spells. Stand still to just dodge. You can't cast until you reform. Your way back out of the lava.", .Kind = AbilityKind::Dash, .Spell = true, .CastTime = 0.0f, .CastMove = 0.0f, .Cooldown = 8.0f, .Range = 7.0f, .BrawlDamage = 0, .BrawlMana = 20.0f },
		{ .Id = AbilityId::GlacialNova, .Name = "Frost Nova", .Description = "Frost races across the ground around you and a ring of small ice spikes breaks through it, nicking and slowing every rival it reaches. Press again before the ice thaws and the spikes erupt into jagged blades of ice that hit far harder and hurl rivals away. The ice ripens as the frost spreads: an instant eruption is only a weak poke, and once the spikes turn brittle they erupt at full strength and hurl rivals even farther. The cooldown starts once the spikes turn brittle or erupt.", .Kind = AbilityKind::Nova, .Damages = Element::Cold, .Spell = true, .CastTime = 0.2f, .CastMove = 0.35f, .Cooldown = 8.0f, .Reach = 3.0f, .EffectDuration = 1.35f, .Chill = 2.6f, .BrawlDamage = 4, .BrawlMana = 30.0f },
		{ .Id = AbilityId::GravityWell, .Name = "Void Gaze", .Description = "Tears open a cursed eye at the target that drags everyone inside through its center.", .Kind = AbilityKind::Ground, .Spell = true, .CastTime = 0.3f, .CastMove = 0.35f, .Cooldown = 4.5f, .EffectDuration = 0.45f, .ImpactRadius = 4.0f, .ImpactDelay = 0.5f, .Range = 6.5f, .Push = -1.7f, .BrawlDamage = 9, .BrawlMana = 30.0f },
		{ .Id = AbilityId::ArcLightning, .Name = "Arc Lightning", .Description = "A bolt that jumps between up to three rivals and jolts each of them.", .Damages = Element::Lightning, .Spell = true, .CastTime = 0.25f, .CastMove = 0.65f, .Cooldown = 4.5f, .ProjectileSpeed = 26.0f, .ProjectileRadius = 0.16f, .ProjectileRange = 6.5f, .Chain = 2, .Push = 9.0f, .BrawlDamage = 8, .BrawlMana = 25.0f },
		{ .Id = AbilityId::DiamondWard, .Name = "Diamond Ward", .Description = "Instantly encase yourself in a crystal diamond. While it stands nothing harms or shoves you, and spells that strike it fly back at whoever cast them. Every blow it takes wears it down, cracking the facets; a blow it can't hold shatters it, the rest gets through, and a shattered ward takes longer to recast.", .Kind = AbilityKind::Ward, .Spell = true, .CastTime = 0.0f, .CastMove = 1.0f, .Cooldown = 18.0f, .EffectDuration = 0.3f, .Ward = 1.25f, .BrawlDamage = 0, .BrawlMana = 45.0f, .BrawlCooldown = 22.0f },
		{ .Id = AbilityId::FrostSpear, .Name = "Ice Spear", .Description = "Hold to conjure a spear of ice at your shoulder and release to hurl it. A tap flicks a quick shard; the longer you charge, the bigger, faster and farther the spear flies. A full charge pierces and bursts where it stops, and a rival it drives into a wall is pinned there, frozen. If you keep holding it flies on its own a moment later.", .Damages = Element::Cold, .Spell = true, .CastTime = 0.15f, .CastMove = 0.5f, .Cooldown = 4.0f, .ProjectileSpeed = 15.0f, .ProjectileRadius = 0.18f, .ProjectileRange = 4.5f, .Chill = 1.0f, .Push = 6.0f, .BrawlDamage = 6, .BrawlMana = 18.0f, .ChargeTime = 1.2f },
		{ .Id = AbilityId::CrystalSword, .Name = "Crystal Sword", .Description = "Conjures a sword of crystal that hovers at your shoulder and swings at your command in a three-strike combo. Each strike draws back, then lunges you toward the cursor: a sweep from right to left, a sweep back from left to right, then an overhead cleave that reaches farther along a narrow line, hits hardest and shatters the sword. Every strike costs mana. Hold or tap to continue the combo. A hard shove, a ward or a shield from the front breaks the combo.", .Kind = AbilityKind::Melee, .Spell = true, .CastTime = 0.34f, .CastMove = 0.35f, .Cooldown = 2.0f, .Reach = 3.5f, .HalfArc = 1.2f, .Lunge = 1.15f, .EffectDuration = 0.3f, .Push = 4.5f, .BrawlDamage = 7, .BrawlMana = 7.0f, .BrawlCooldown = 0.9f },
		{ .Id = AbilityId::Eclipse, .Name = "Eclipse", .Description = "Sends out two arcs of raw energy, golden sunfire and violet moonlight. They swing wide to either side, pour into a ring around your cursor and ignite an eclipse that bursts a moment later. The closer you aim it, the faster they meet and the sooner it bursts. One arc alone only nicks whoever it passes through. The dark core of the eclipse hurts badly and stuns for a moment, while the light thrown out around it only singes. An arc that breaks on a wall or a shield leaves the other with nothing to close on.", .Kind = AbilityKind::Ground, .Spell = true, .CastTime = 0.25f, .CastMove = 0.55f, .Cooldown = 4.0f, .EffectDuration = 0.6f, .ImpactRadius = 2.3f, .ImpactDelay = 0.15f, .Range = 6.5f, .Stun = 2.15f, .Push = 8.0f, .BrawlDamage = 10, .BrawlMana = 25.0f },
		{ .Id = AbilityId::ObsidianBlades, .Name = "Obsidian Blades", .Description = "Snaps seven razor blades of volcanic glass out of the air and flings them in a fan toward the cursor. The middle blades fly close together and the outer ones flare wide, so up close the whole fan carves into one rival, while farther out only the blades you aimed well still land.", .Spell = true, .CastTime = 0.12f, .CastMove = 0.75f, .Cooldown = 2.0f, .ProjectileSpeed = 17.0f, .ProjectileRadius = 0.12f, .ProjectileRange = 4.8f, .ProjectileCount = 7, .SpawnOffset = 0.6f, .EffectDuration = 0.2f, .Push = 1.5f, .BrawlDamage = 2, .BrawlMana = 36.0f, .BrawlCooldown = 1.5f },
		{ .Id = AbilityId::StormStrike, .Name = "Storm Strike", .Description = "Lightning hits the target a moment after you cast, then jumps once to the nearest rival.", .Kind = AbilityKind::Ground, .Damages = Element::Lightning, .Spell = true, .CastTime = 0.15f, .CastMove = 0.6f, .Cooldown = 5.0f, .EffectDuration = 0.35f, .ImpactRadius = 1.3f, .ImpactDelay = 0.3f, .Range = 6.5f, .Push = 13.0f, .BrawlDamage = 6, .BrawlMana = 45.0f },
		{ .Id = AbilityId::EclipseSun, .Name = "Eclipse", .ProjectileSpeed = 12.0f, .ProjectileRadius = 0.35f, .ProjectileRange = 6.5f, .Pierce = 8, .SpawnOffset = 0.6f, .EffectDuration = 0.2f, .Push = 4.0f, .Parent = AbilityId::Eclipse, .BrawlDamage = 5 },
		{ .Id = AbilityId::EclipseMoon, .Name = "Eclipse", .ProjectileSpeed = 12.0f, .ProjectileRadius = 0.35f, .ProjectileRange = 6.5f, .Pierce = 8, .SpawnOffset = 0.6f, .EffectDuration = 0.2f, .Push = 4.0f, .Parent = AbilityId::Eclipse, .BrawlDamage = 5 },
		{ .Id = AbilityId::StormJump, .Name = "Storm Strike", .Damages = Element::Lightning, .EffectDuration = 0.3f, .Range = 3.5f, .Push = 10.0f, .Parent = AbilityId::StormStrike, .BrawlDamage = 3 },
		{ .Id = AbilityId::SwordSweep, .Name = "Crystal Sword", .Kind = AbilityKind::Melee, .CastTime = 0.3f, .Reach = 3.5f, .HalfArc = 1.2f, .Lunge = 1.15f, .EffectDuration = 0.3f, .Push = 4.5f, .Parent = AbilityId::CrystalSword, .BrawlDamage = 7, .BrawlMana = 7.0f },
		{ .Id = AbilityId::SwordCleave, .Name = "Crystal Sword", .Kind = AbilityKind::Melee, .CastTime = 0.5f, .Reach = 4.4f, .Lunge = 1.4f, .EffectDuration = 0.34f, .Shape = StrikeShape::Line, .Width = 0.9f, .Push = 10.0f, .Parent = AbilityId::CrystalSword, .BrawlDamage = 11, .BrawlMana = 10.0f },
		{ .Id = AbilityId::SwordShatter, .Name = "Crystal Sword", .Kind = AbilityKind::Ground, .EffectDuration = 0.4f, .ImpactRadius = 1.5f, .Push = 11.0f, .Parent = AbilityId::CrystalSword, .BrawlDamage = 4 },
		{ .Id = AbilityId::Ignite, .Name = "Burning", .Damages = Element::Fire },
		{ .Id = AbilityId::ShatterBurst, .Name = "Shatter", .Kind = AbilityKind::Nova, .Damages = Element::Cold, .Reach = 2.5f, .EffectDuration = 0.35f, .ImpactRadius = 2.5f },
		{ .Id = AbilityId::EarthSpike, .Name = "Earth Spike", .Description = "Pick a spot and the ground there splits open. Steer the crack with your cursor for a moment, then a massive spike of rock bursts out of it in that direction and skewers every rival in its way.", .Kind = AbilityKind::Ground, .Spell = true, .CastTime = 0.3f, .CastMove = 0.55f, .Cooldown = 5.5f, .Reach = 2.5f, .EffectDuration = 0.7f, .Range = 6.0f, .Shape = StrikeShape::Line, .Width = 1.1f, .Push = 13.0f, .BrawlDamage = 8, .BrawlMana = 30.0f },
		{ .Id = AbilityId::PurpleFireball, .Name = "Purple Fireball", .Description = "Hold to pour your power into a fireball at your hand and release to hurl it. A tap flings a small ember; the longer you charge, the bigger it swells and the deeper its flames burn, from orange to violet. It explodes on the first rival it touches, on a wall or at the end of its flight, and a full charge blasts a huge area. Once full it flies on its own a moment later if you keep holding.", .Damages = Element::Fire, .Spell = true, .CastTime = 0.15f, .CastMove = 0.6f, .Cooldown = 5.0f, .ProjectileSpeed = 12.5f, .ProjectileRadius = 0.2f, .ProjectileRange = 5.0f, .SpawnOffset = 0.6f, .EffectDuration = 0.6f, .ImpactRadius = 1.1f, .Push = 11.0f, .BrawlDamage = 6, .BrawlMana = 25.0f, .ChargeTime = 1.4f },
		{ .Id = AbilityId::HexShield, .Name = "Hex Shield", .Description = "Hold to raise a curved wall of glowing hexagons in front of you, turned toward your cursor. It soaks up the spells that strike it from the front, cracking as it weakens; a hit it can't hold shatters it, and the rest gets through. Let go to cast or run again. It mends while lowered, but once shattered it takes a long while to reform.", .Kind = AbilityKind::Shield, .Spell = true, .CastTime = 0.0f, .CastMove = 0.55f, .Cooldown = 0.6f, .Reach = 1.0f, .HalfArc = 1.0f, .EffectDuration = 0.3f, .BrawlDamage = 0, .BrawlMana = 10.0f },
		{ .Id = AbilityId::GlacialEruption, .Name = "Frost Nova", .Kind = AbilityKind::Nova, .Damages = Element::Cold, .Reach = 3.4f, .EffectDuration = 0.9f, .Push = 14.0f, .Parent = AbilityId::GlacialNova, .BrawlDamage = 12 },
		{ .Id = AbilityId::WellBurst, .Name = "Void Gaze", .Kind = AbilityKind::Nova, .Damages = Element::Lightning, .Reach = 3.3f, .EffectDuration = 0.35f, .Push = 13.5f, .Parent = AbilityId::GravityWell, .BrawlDamage = 11 },
		{ .Id = AbilityId::WarpWake, .Name = "Shadow Step", .Kind = AbilityKind::Nova, .Reach = 2.5f, .EffectDuration = 0.5f, .Push = 11.0f, .Parent = AbilityId::Warp, .BrawlDamage = 6 },
		{ .Id = AbilityId::CrawlerBite, .Name = "Crystal Bite", .Kind = AbilityKind::Melee, .Cooldown = 1.3f, .Damage = 8, .Reach = 1.25f, .HalfArc = 0.8f, .EffectDuration = 0.12f },
		{ .Id = AbilityId::Pounce, .Name = "Pounce", .Kind = AbilityKind::Melee, .Cooldown = 3.2f, .Damage = 12, .Reach = 3.0f, .EffectDuration = 0.2f, .Shape = StrikeShape::Line, .Width = 0.8f },
		{ .Id = AbilityId::ShardSpit, .Name = "Shard Spit", .Cooldown = 3.0f, .Damage = 10, .ProjectileSpeed = 6.5f, .ProjectileRadius = 0.22f, .ProjectileRange = 8.0f, .ProjectileSpread = 0.32f, .SpawnOffset = 0.5f },
		{ .Id = AbilityId::RubyBurst, .Name = "Ruby Burst", .Kind = AbilityKind::Ground, .EffectDuration = 0.3f, .ImpactRadius = 0.9f, .ImpactDelay = 0.5f, .Shape = StrikeShape::Ring, .InnerRadius = 0.55f },
		{ .Id = AbilityId::RubyShard, .Name = "Ruby Shard", .Damage = 10, .ProjectileSpeed = 7.5f, .ProjectileRadius = 0.15f, .ProjectileRange = 5.5f, .SpawnOffset = 0.0f },
		{ .Id = AbilityId::Aftershock, .Name = "Comet", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .EffectDuration = 0.3f, .ImpactRadius = 2.0f, .Parent = AbilityId::Comet, .BrawlDamage = 3 },
		{ .Id = AbilityId::Resonance, .Name = "Resonant Ground", .Kind = AbilityKind::Ground, .EffectDuration = 0.5f, .ImpactRadius = 1.0f, .ImpactDelay = 1.0f, .Push = 10.0f, .BrawlDamage = 10 },
		{ .Id = AbilityId::Ascension, .Name = "Ascension", .Kind = AbilityKind::Nova, .Damages = Element::Lightning, .Reach = 4.5f, .EffectDuration = 0.7f },
		{ .Id = AbilityId::ShardBomb, .Name = "Shard Bomb", .Kind = AbilityKind::Nova, .Damages = Element::Fire, .Reach = 14.0f, .EffectDuration = 0.9f },
		{ .Id = AbilityId::FrostClock, .Name = "Frost Clock", .Kind = AbilityKind::Nova, .Damages = Element::Cold, .Reach = 14.0f, .EffectDuration = 1.2f },
		{ .Id = AbilityId::DuelistSlash, .Name = "Crystal Slash", .Kind = AbilityKind::Melee, .Damage = 12, .Reach = 2.1f, .HalfArc = 1.1f, .EffectDuration = 0.18f },
		{ .Id = AbilityId::DuelistCleave, .Name = "Crystal Cleave", .Kind = AbilityKind::Melee, .Damage = 12, .Reach = 2.1f, .HalfArc = 1.2f, .EffectDuration = 0.18f },
		{ .Id = AbilityId::DuelistThrust, .Name = "Crystal Thrust", .Kind = AbilityKind::Melee, .Damage = 16, .Reach = 2.7f, .EffectDuration = 0.2f, .Shape = StrikeShape::Line, .Width = 0.9f },
		{ .Id = AbilityId::DuelistLunge, .Name = "Lunging Thrust", .Kind = AbilityKind::Melee, .Damage = 15, .Reach = 2.4f, .EffectDuration = 0.2f, .Shape = StrikeShape::Line, .Width = 1.0f },
		{ .Id = AbilityId::ArcherShot, .Name = "Shard Arrow", .Damage = 12, .ProjectileSpeed = 9.0f, .ProjectileRadius = 0.24f, .ProjectileRange = 13.0f, .SpawnOffset = 0.6f },
		{ .Id = AbilityId::ArcherVolley, .Name = "Shard Volley", .Damage = 8, .ProjectileSpeed = 8.0f, .ProjectileRadius = 0.2f, .ProjectileRange = 11.0f, .ProjectileCount = 3, .ProjectileSpread = 0.5f, .SpawnOffset = 0.6f },
		{ .Id = AbilityId::PerfectDodge, .Name = "Perfect Dodge", .Kind = AbilityKind::Dash },
		{ .Id = AbilityId::BruteSlam, .Name = "Geode Slam", .Kind = AbilityKind::Nova, .Damage = 18, .Reach = 3.0f, .EffectDuration = 0.4f, .Push = 14.0f },
		{ .Id = AbilityId::BruteQuake, .Name = "Fault Line", .Kind = AbilityKind::Melee, .Damage = 15, .Reach = 7.5f, .EffectDuration = 0.45f, .Shape = StrikeShape::Line, .Width = 1.6f, .Push = 10.0f },
		{ .Id = AbilityId::MothDust, .Name = "Mirror Dust", .Damage = 7, .ProjectileSpeed = 7.5f, .ProjectileRadius = 0.24f, .ProjectileRange = 9.0f, .ProjectileCount = 3, .ProjectileSpread = 0.55f, .SpawnOffset = 0.5f },
		{ .Id = AbilityId::MothDive, .Name = "Glass Dive", .Kind = AbilityKind::Melee, .Damage = 12, .Reach = 1.8f, .EffectDuration = 0.2f, .Shape = StrikeShape::Line, .Width = 1.1f },
		{ .Id = AbilityId::LensBeam, .Name = "Focused Beam", .Kind = AbilityKind::Melee, .Damages = Element::Lightning, .Damage = 18, .Reach = 13.0f, .EffectDuration = 0.35f, .Shape = StrikeShape::Line, .Width = 0.9f, .Push = 8.0f },
		{ .Id = AbilityId::LensFlare, .Name = "Lens Flare", .Kind = AbilityKind::Nova, .Damages = Element::Lightning, .Damage = 8, .Reach = 2.6f, .EffectDuration = 0.3f, .Push = 12.0f },
		{ .Id = AbilityId::ObeliskPulse, .Name = "Obelisk Pulse", .Kind = AbilityKind::Nova, .Damage = 12, .Reach = 3.4f, .EffectDuration = 0.4f, .Push = 16.0f },
		{ .Id = AbilityId::VolatileBlast, .Name = "Volatile Blast", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .Damage = 15, .EffectDuration = 0.35f, .ImpactRadius = 2.4f, .ImpactDelay = 1.3f, .Push = 12.0f },
		{ .Id = AbilityId::GeodeToss, .Name = "Geode Toss", .Kind = AbilityKind::Ground, .Damage = 14, .EffectDuration = 0.4f, .ImpactRadius = 1.6f, .ImpactDelay = 1.1f, .Range = 11.0f, .Push = 10.0f },
		{ .Id = AbilityId::LensSweep, .Name = "Focused Beam", .Kind = AbilityKind::Melee, .Damages = Element::Lightning, .Damage = 12, .Reach = 13.0f, .EffectDuration = 0.35f, .Shape = StrikeShape::Line, .Width = 0.9f, .Push = 6.0f },
		{ .Id = AbilityId::RuneZone, .Name = "Lingering Zone", .Kind = AbilityKind::Ground, .EffectDuration = 0.45f, .ImpactRadius = 1.0f },
		{ .Id = AbilityId::RuneBlast, .Name = "Combustion", .Kind = AbilityKind::Nova, .Damages = Element::Fire, .Reach = 2.4f, .EffectDuration = 0.35f, .ImpactRadius = 2.4f },
		{ .Id = AbilityId::SwordThrow, .Name = "Crystal Sword", .ProjectileSpeed = 15.0f, .ProjectileRadius = 0.38f, .ProjectileRange = 7.0f, .Pierce = 3, .SpawnOffset = 0.8f, .EffectDuration = 0.3f, .Push = 11.0f, .Parent = AbilityId::CrystalSword, .BrawlDamage = 12 },
		{ .Id = AbilityId::Ashlings, .Name = "Ashlings", .Description = "Kindles three ashlings, little spirits of living flame that hop around near you and get in the way of rival spells. They pounce on whoever you damage and on whoever damages you. Press again while they burn to send them after the rival nearest your cursor, or to guard the spot itself if no one is there. Area blasts only scorch them for a third, and your own fire blasts feed them back to strength. They burn out on their own after a while, and the cooldown starts once the last one is gone.", .Kind = AbilityKind::Summon, .Damages = Element::Fire, .Spell = true, .CastTime = 0.3f, .CastMove = 0.5f, .Cooldown = 4.0f, .EffectDuration = 0.5f, .Range = 9.0f, .BrawlDamage = 0, .BrawlMana = 30.0f },
		{ .Id = AbilityId::AshlingDive, .Name = "Ashlings", .Kind = AbilityKind::Melee, .Damages = Element::Fire, .EffectDuration = 0.35f, .Push = 6.0f, .Parent = AbilityId::Ashlings, .BrawlDamage = 3 },
		{ .Id = AbilityId::AshlingBlast, .Name = "Ashlings", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .EffectDuration = 0.5f, .ImpactRadius = 1.6f, .Push = 9.5f, .Parent = AbilityId::Ashlings, .BrawlDamage = 6 },
		{ .Id = AbilityId::Chronobreak, .Name = "Chronobreak", .Description = "Stops time. The world slows to a halt and you alone wake inside it. Spells in flight hang where they are; the spells you cast freeze as they leave you and all fly at once when time returns. Once per round.", .Kind = AbilityKind::Nova, .Spell = true, .CastTime = 0.12f, .CastMove = 0.0f, .Cooldown = 120.0f, .EffectDuration = 3.4f, .BrawlDamage = 0, .BrawlMana = 0.0f, .BrawlCooldown = 120.0f },
		{ .Id = AbilityId::EmberFlare, .Name = "Ember Bolt", .Damages = Element::Fire, .CastTime = 0.3f, .ProjectileSpeed = 12.5f, .ProjectileRadius = 0.36f, .ProjectileRange = 7.0f, .SpawnOffset = 0.5f, .EffectDuration = 0.25f, .Push = 16.0f, .Parent = AbilityId::EmberBolt, .BrawlDamage = 7, .BrawlMana = 8.0f },
		{ .Id = AbilityId::FrostRift, .Name = "Frost Rift", .Description = "Sends a wave of ice spikes racing away from you along the ground. It starts narrow and opens wide, and the tall spikes at the far end hit hardest. Everyone it catches is slowed by 20%. The spikes stand for a moment, and the next wave that runs through them shatters them.", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .Spell = true, .CastTime = 0.2f, .CastMove = 0.6f, .Cooldown = 1.2f, .Reach = 5.5f, .EffectDuration = 2.0f, .Range = 5.5f, .Shape = StrikeShape::Line, .Width = 2.6f, .Push = 4.0f, .BrawlDamage = 4, .BrawlMana = 14.0f },
		{ .Id = AbilityId::RiftShatter, .Name = "Frost Rift", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .EffectDuration = 0.4f, .Push = 3.0f, .Parent = AbilityId::FrostRift, .BrawlDamage = 2 },
		{ .Id = AbilityId::DarkBolt, .Name = "Dark Orb", .Description = "Sends an orb of void rolling forward. It never stops for anyone. The core hits hard, and everyone inside its ring is ground down and slowed as it passes.", .Spell = true, .CastTime = 0.3f, .CastMove = 0.55f, .Cooldown = 1.1f, .ProjectileSpeed = 7.0f, .ProjectileRadius = 0.4f, .ProjectileRange = 6.0f, .Pierce = 8, .SpawnOffset = 0.7f, .EffectDuration = 0.3f, .Push = 7.0f, .BrawlDamage = 8, .BrawlMana = 13.0f },
		{ .Id = AbilityId::DarkField, .Name = "Dark Orb", .EffectDuration = 0.2f, .ImpactRadius = 1.25f, .Parent = AbilityId::DarkBolt, .BrawlDamage = 2 },
		{ .Id = AbilityId::SpearPin, .Name = "Ice Spear", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .EffectDuration = 0.65f, .Parent = AbilityId::FrostSpear },
		{ .Id = AbilityId::BladeBleed, .Name = "Obsidian Blades", .EffectDuration = 0.2f, .Parent = AbilityId::ObsidianBlades },
		{ .Id = AbilityId::IcePrison, .Name = "Frost Nova", .Kind = AbilityKind::Ground, .Damages = Element::Cold, .EffectDuration = 1.5f, .Parent = AbilityId::GlacialNova },
		{ .Id = AbilityId::VioletFlame, .Name = "Purple Fireball", .Kind = AbilityKind::Ground, .Damages = Element::Fire, .EffectDuration = 1.5f, .ImpactRadius = 0.6f, .Parent = AbilityId::PurpleFireball, .BrawlDamage = 1 },
		{ .Id = AbilityId::HexBash, .Name = "Hex Shield", .Kind = AbilityKind::Melee, .Reach = 2.2f, .HalfArc = 1.0f, .EffectDuration = 0.3f, .Push = 14.0f, .Parent = AbilityId::HexShield, .BrawlDamage = 3 },
		{ .Id = AbilityId::WardBurst, .Name = "Diamond Ward", .Kind = AbilityKind::Nova, .Reach = 2.2f, .EffectDuration = 0.4f, .Push = 12.0f, .Parent = AbilityId::DiamondWard, .BrawlDamage = 6 },
	};

	constexpr bool AbilitiesMatchIds()
	{
		for (size_t i = 0; i < std::size(Abilities); i++)
			if (size_t(Abilities[i].Id) != i)
				return false;
		return std::size(Abilities) == size_t(AbilityId::Count);
	}
	static_assert(AbilitiesMatchIds());

	inline const AbilityDef& GetAbility(AbilityId id)
	{
		return Abilities[size_t(id) < std::size(Abilities) ? size_t(id) : 0];
	}

	inline AbilityId CreditOf(AbilityId id)
	{
		const AbilityId parent = GetAbility(id).Parent;
		return parent != AbilityId::Count ? parent : id;
	}

	inline float GetProjectileLifetime(const AbilityDef& ability, float speed)
	{
		return speed > 0.0f ? ability.ProjectileRange / speed : 0.0f;
	}

	inline const char* GetElementName(Element element)
	{
		constexpr const char* Names[] = { "physical", "fire", "cold", "lightning", "poison" };
		return Names[size_t(element) < std::size(Names) ? size_t(element) : 0];
	}

	enum class EnemyBehavior : uint8_t
	{
		Hunter,
		Pouncer,
		Volatile,
		Brood,
		Treasure,
		Egg,
		Fighter,
	};

	struct EnemyDef
	{
		EntityKind Kind = EntityKind::Chaser;
		const char* Name = "";
		int32_t Health = 60;
		float Radius = 0.38f;
		float Speed = 3.4f;
		AbilityId Attack = AbilityId::Bite;
		float AttackRange = 1.4f;
		float Windup = 0.5f;
		float OrbChance = 0.12f;
		bool Boss = false;
		const char* Title = "";
		EnemyBehavior Behavior = EnemyBehavior::Hunter;
		uint8_t Tier = 0;
		uint16_t Cost = 0;
		uint16_t Worth = 0;
		float Lunge = 0.0f;
		float Keep = 0.0f;
		uint8_t Volley = 0;
	};

	inline constexpr EnemyDef EnemyDefs[] = {
		{ .Kind = EntityKind::Chaser, .Name = "Ghoul" },
		{ .Kind = EntityKind::Shooter, .Name = "Spitter", .Health = 45, .Radius = 0.34f, .Speed = 2.7f, .Attack = AbilityId::Spit, .AttackRange = 6.5f, .Windup = 0.65f },
		{ .Kind = EntityKind::Brute, .Name = "Ogre", .Health = 220, .Radius = 0.6f, .Speed = 2.2f, .Attack = AbilityId::Slam, .AttackRange = 1.6f, .Windup = 1.0f, .OrbChance = 0.45f },
		{ .Kind = EntityKind::Caster, .Name = "Pyromancer", .Health = 55, .Radius = 0.36f, .Speed = 2.5f, .Attack = AbilityId::Firestrike, .AttackRange = 7.0f, .Windup = 0.8f, .OrbChance = 0.2f },
		{ .Kind = EntityKind::Archivist, .Name = "The Archivist", .Health = 6000, .Radius = 0.85f, .Speed = 2.6f, .Attack = AbilityId::TomeVolley, .AttackRange = 10.0f, .Windup = 0.7f, .OrbChance = 0.0f, .Boss = true, .Title = "Keeper of the Burned Library" },
		{ .Kind = EntityKind::Wyrm, .Name = "Crystal Wyrm", .Health = 7500, .Radius = 1.0f, .Speed = 3.0f, .Attack = AbilityId::CrystalSpike, .AttackRange = 9.0f, .Windup = 0.8f, .OrbChance = 0.0f, .Boss = true, .Title = "Devourer of the Deep Veins" },
		{ .Kind = EntityKind::QuartzCrawler, .Name = "Quartz Crawler", .Health = 7, .Radius = 0.32f, .Speed = 3.0f, .Attack = AbilityId::CrawlerBite, .AttackRange = 0.85f, .Windup = 0.55f, .OrbChance = 0.02f, .Tier = 1, .Cost = 1, .Worth = 1, .Lunge = 0.7f },
		{ .Kind = EntityKind::JadeCrawler, .Name = "Jade Crawler", .Health = 60, .Radius = 0.36f, .Speed = 2.9f, .Attack = AbilityId::Pounce, .AttackRange = 2.6f, .Windup = 0.7f, .OrbChance = 0.04f, .Behavior = EnemyBehavior::Pouncer, .Tier = 2, .Cost = 3, .Worth = 3, .Lunge = 3.0f },
		{ .Kind = EntityKind::SapphireCrawler, .Name = "Sapphire Crawler", .Health = 85, .Radius = 0.4f, .Speed = 2.4f, .Attack = AbilityId::ShardSpit, .AttackRange = 6.5f, .Windup = 0.65f, .OrbChance = 0.05f, .Tier = 3, .Cost = 5, .Worth = 8, .Keep = 4.5f },
		{ .Kind = EntityKind::RubyCrawler, .Name = "Ruby Crawler", .Health = 120, .Radius = 0.44f, .Speed = 2.7f, .Attack = AbilityId::CrawlerBite, .AttackRange = 1.0f, .Windup = 0.6f, .OrbChance = 0.07f, .Behavior = EnemyBehavior::Volatile, .Tier = 4, .Cost = 8, .Worth = 20, .Lunge = 0.8f },
		{ .Kind = EntityKind::AmethystCrawler, .Name = "Amethyst Brood Mother", .Health = 260, .Radius = 0.5f, .Speed = 1.8f, .Attack = AbilityId::ShardSpit, .AttackRange = 7.5f, .Windup = 0.8f, .OrbChance = 0.2f, .Behavior = EnemyBehavior::Brood, .Tier = 5, .Cost = 16, .Worth = 50, .Keep = 6.0f, .Volley = 2 },
		{ .Kind = EntityKind::PrismaticCrawler, .Name = "Prismatic Crawler", .Health = 160, .Radius = 0.4f, .Speed = 3.3f, .Attack = AbilityId::CrawlerBite, .AttackRange = 0.0f, .OrbChance = 0.5f, .Behavior = EnemyBehavior::Treasure, .Tier = 3, .Cost = 6, .Worth = 30 },
		{ .Kind = EntityKind::CrawlerEgg, .Name = "Crawler Egg", .Health = 18, .Radius = 0.24f, .Speed = 0.0f, .Attack = AbilityId::CrawlerBite, .AttackRange = 0.0f, .OrbChance = 0.0f, .Behavior = EnemyBehavior::Egg, .Worth = 1 },
		{ .Kind = EntityKind::CrystalDuelist, .Name = "Crystal Duelist", .Health = 230, .Radius = 0.4f, .Speed = 3.1f, .Attack = AbilityId::DuelistSlash, .AttackRange = 2.4f, .Windup = 0.42f, .OrbChance = 0.3f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 10, .Worth = 30 },
		{ .Kind = EntityKind::ShardArcher, .Name = "Shard Archer", .Health = 120, .Radius = 0.36f, .Speed = 2.9f, .Attack = AbilityId::ArcherShot, .AttackRange = 12.0f, .Windup = 0.55f, .OrbChance = 0.25f, .Behavior = EnemyBehavior::Fighter, .Tier = 3, .Cost = 7, .Worth = 22 },
		{ .Kind = EntityKind::PrismMage, .Name = "Prism Mage", .Health = 140, .Radius = 0.38f, .Speed = 2.7f, .Attack = AbilityId::Comet, .AttackRange = 11.0f, .Windup = 0.7f, .OrbChance = 0.3f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 9, .Worth = 26 },
		{ .Kind = EntityKind::GeodeBrute, .Name = "Geode Brute", .Health = 380, .Radius = 0.6f, .Speed = 2.3f, .Attack = AbilityId::BruteSlam, .AttackRange = 2.8f, .Windup = 1.0f, .OrbChance = 0.4f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 12, .Worth = 36 },
		{ .Kind = EntityKind::MirrorMoth, .Name = "Mirror Moth", .Health = 110, .Radius = 0.36f, .Speed = 3.3f, .Attack = AbilityId::MothDust, .AttackRange = 9.0f, .Windup = 0.6f, .OrbChance = 0.25f, .Behavior = EnemyBehavior::Fighter, .Tier = 3, .Cost = 7, .Worth = 22 },
		{ .Kind = EntityKind::LensWisp, .Name = "Lens Wisp", .Health = 90, .Radius = 0.34f, .Speed = 2.6f, .Attack = AbilityId::LensBeam, .AttackRange = 13.0f, .Windup = 1.3f, .OrbChance = 0.25f, .Behavior = EnemyBehavior::Fighter, .Tier = 3, .Cost = 7, .Worth = 22 },
		{ .Kind = EntityKind::ShardObelisk, .Name = "Shard Obelisk", .Health = 300, .Radius = 0.55f, .Speed = 0.0f, .Attack = AbilityId::ObeliskPulse, .AttackRange = 3.2f, .Windup = 0.9f, .OrbChance = 0.5f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 10, .Worth = 30 },
		{ .Kind = EntityKind::IceDuelist, .Name = "Ice Duelist", .Health = 250, .Radius = 0.4f, .Speed = 3.0f, .Attack = AbilityId::DuelistSlash, .AttackRange = 2.4f, .Windup = 0.42f, .OrbChance = 0.3f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 10, .Worth = 30 },
		{ .Kind = EntityKind::RimeArcher, .Name = "Rime Archer", .Health = 125, .Radius = 0.36f, .Speed = 2.9f, .Attack = AbilityId::FrostSpear, .AttackRange = 12.0f, .Windup = 0.6f, .OrbChance = 0.25f, .Behavior = EnemyBehavior::Fighter, .Tier = 3, .Cost = 7, .Worth = 22 },
		{ .Kind = EntityKind::Veyra, .Name = "Veyra", .Health = 300, .Radius = 0.38f, .Speed = 3.7f, .Attack = AbilityId::FrostSpear, .AttackRange = 12.0f, .Windup = 0.5f, .OrbChance = 0.0f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 40, .Worth = 120 },
		{ .Kind = EntityKind::Apprentice, .Name = "The Apprentice", .Health = 60, .Radius = 0.35f, .Speed = 2.6f, .Attack = AbilityId::EmberBolt, .AttackRange = 10.0f, .Windup = 0.7f, .OrbChance = 0.0f, .Behavior = EnemyBehavior::Fighter },
		{ .Kind = EntityKind::FrostHound, .Name = "Frost Hound", .Health = 80, .Radius = 0.34f, .Speed = 4.3f, .Attack = AbilityId::Pounce, .AttackRange = 3.0f, .Windup = 0.5f, .OrbChance = 0.1f, .Behavior = EnemyBehavior::Fighter, .Tier = 2, .Cost = 4, .Worth = 10 },
		{ .Kind = EntityKind::RimeMender, .Name = "Rime Mender", .Health = 140, .Radius = 0.36f, .Speed = 2.8f, .Attack = AbilityId::FrostSpear, .AttackRange = 10.0f, .Windup = 0.7f, .OrbChance = 0.25f, .Behavior = EnemyBehavior::Fighter, .Tier = 3, .Cost = 8, .Worth = 24 },
		{ .Kind = EntityKind::FrostHerald, .Name = "Frost Herald", .Health = 230, .Radius = 0.42f, .Speed = 2.9f, .Attack = AbilityId::GlacialEruption, .AttackRange = 2.8f, .Windup = 0.8f, .OrbChance = 0.3f, .Behavior = EnemyBehavior::Fighter, .Tier = 4, .Cost = 9, .Worth = 26 },
	};

	inline const EnemyDef* FindEnemyDef(EntityKind kind)
	{
		for (const EnemyDef& def : EnemyDefs)
			if (def.Kind == kind)
				return &def;
		return nullptr;
	}

	inline bool IsEnemyKind(EntityKind kind)
	{
		return FindEnemyDef(kind) != nullptr;
	}

	inline bool IsBossKind(EntityKind kind)
	{
		const EnemyDef* def = FindEnemyDef(kind);
		return def && def->Boss;
	}

	struct EnemyScaling
	{
		float Health = 1.0f;
		float Damage = 1.0f;
		float Speed = 1.0f;
		float Cooldown = 1.0f;
		bool Elite = false;
		uint32_t Level = 1;
		uint8_t ExtraProjectiles = 0;
	};

	inline constexpr float EliteSize = 1.2f;
	inline constexpr float EliteAreaScale = 1.3f;
	inline constexpr uint8_t EliteExtraProjectiles = 2;
	inline constexpr uint32_t MaxMonsterLevel = 30;
	inline constexpr float EliteHealthScale = 1.4f;
	inline constexpr float EliteHealthBonus = 200.0f;

	inline float LevelScale(uint32_t level)
	{
		return std::pow(1.075f, float(std::clamp(level, 1u, MaxMonsterLevel) - 1));
	}

	inline float MonsterDamageScale(uint32_t level)
	{
		return std::pow(LevelScale(level), 0.6f);
	}

	inline float MonsterToughness(uint32_t level)
	{
		return 1.0f + 0.025f * float(std::clamp(level, 1u, MaxMonsterLevel) - 1);
	}

	inline EnemyScaling GetMonsterScaling(EntityKind kind, uint32_t level, uint32_t players, bool elite)
	{
		const float crowd = float(players > 0 ? players - 1 : 0);
		const EnemyDef* def = FindEnemyDef(kind);
		const float base = def ? float(std::max(def->Health, 1)) : 60.0f;
		EnemyScaling scaling;
		scaling.Health = LevelScale(level) * (1.0f + 0.6f * crowd) * (elite ? MonsterToughness(level) * (base * EliteHealthScale + EliteHealthBonus) / base : 1.0f);
		scaling.Damage = MonsterDamageScale(level) * (elite ? 1.5f : 1.0f);
		scaling.Speed = elite ? 1.1f : 1.0f;
		scaling.Elite = elite;
		scaling.Level = std::clamp(level, 1u, MaxMonsterLevel);
		return scaling;
	}

	struct LootDef
	{
		LootKind Kind = LootKind::Health;
		const char* Name = "";
		const char* Effect = "";
	};

	inline constexpr LootDef LootDefs[] = {
		{ LootKind::Health, "Health orb", "heals 35" },
		{ LootKind::Mana, "Mana orb", "restores 40 mana" },
		{ LootKind::Magnet, "Shard magnet", "pulls every crystal shard to you" },
		{ LootKind::Bomb, "Shard bomb", "shatters every crawler nearby" },
		{ LootKind::Frost, "Frost clock", "freezes every crawler nearby for 4 seconds" },
		{ LootKind::Chest, "Crystal chest", "a card for everyone" },
	};
	static_assert(std::size(LootDefs) == size_t(LootKind::Count));

	inline constexpr float PlayerRadius = 0.35f;
	inline constexpr float RespawnDelay = 5.0f;
	inline constexpr int32_t BaseHealth = 120;
	inline constexpr float BaseMana = 100.0f;
	inline constexpr float BaseManaRegen = 5.0f;
	inline constexpr float BaseMoveSpeed = 4.5f;
	inline constexpr float ShadeSeconds = 0.75f;
	inline constexpr float ShadeBoostStart = 2.25f;
	inline constexpr float ShadeBoostEnd = 0.5f;
	inline constexpr float ShadeLaunchSeconds = 0.12f;
	inline constexpr float ShadeOvershoot = 0.25f;
	inline constexpr float ShadeOvershootAt = 0.1f;
	inline constexpr float ShadeOvershootWidth = 0.05f;
	inline constexpr float ShadeSettleSeconds = 0.06f;
	inline constexpr float ShadeSettleScale = 0.7f;
	inline constexpr float ShadeRampOut = 0.08f;
	inline constexpr float ShadeGrace = 0.35f;
	inline constexpr float ShadeWard = 0.05f;
	inline constexpr float LongShadowSeconds = 0.25f;
	inline constexpr int32_t HealthOrbHeal = 35;
	inline constexpr float ManaOrbRestore = 40.0f;
	inline constexpr float LootLifetime = 30.0f;
	inline constexpr float LootPickupRadius = 0.8f;

	inline int32_t ScaleDamage(int32_t damage, float scale)
	{
		return int32_t(std::lround(float(damage) * scale));
	}
}
