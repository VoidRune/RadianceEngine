#include "Abilities.h"
#include "GameShared/Simulation/Combat.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/Simulation/World.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Game
{
	namespace
	{
		void RuneStrike(World& world, AbilityId id, const AbilityDef& ability, int32_t damage, const AbilityContext& context)
		{
			if (context.Runes == 0)
				return;
			if (HasRune(context.Runes, RuneId::Linger))
			{
				const bool line = ability.Shape == StrikeShape::Line;
				const bool rift = id == AbilityId::FrostRift;
				const Vec2 center = rift ? context.Origin + Normalize(context.Direction) * (RiftTip * RiftReach * context.AreaScale) : line ? context.Target + Normalize(context.Direction) * (ability.Reach * context.AreaScale * 0.5f) : context.Target;
				const float radius = (rift ? RiftWide : line ? ability.Reach * 0.55f : ability.ImpactRadius) * context.AreaScale * LingerRadius;
				world.SpawnLinger(center, ability.ImpactDelay, radius, damage, ability.Damages, context.Owner, context.Source, context.Side, context.Runes, context.Depth);
			}
			if (HasRune(context.Runes, RuneId::Encore))
			{
				AbilityContext again = context;
				again.Runes &= ~(RuneBit(RuneId::Encore) | RuneBit(RuneId::Echo));
				again.Depth = uint8_t(context.Depth + 1);
				again.DamageScale *= EncoreShare;
				again.PushScale *= EncoreShare;
				again.AreaScale *= EncoreArea;
				again.Tag = 0;
				again.Rewind = 0.0f;
				again.ExtraProjectiles = 0;
				world.QueueCast(context.Source, id, again, EncoreDelay);
			}
			if (HasRune(context.Runes, RuneId::Starfall) && context.Depth <= 1)
			{
				AbilityContext star = context;
				star.Runes &= ~(RuneBit(RuneId::Starfall) | RuneBit(RuneId::Encore) | RuneBit(RuneId::Echo));
				star.Depth = uint8_t(context.Depth + 1);
				star.DamageScale *= StarfallShare;
				star.PushScale *= StarfallShare;
				star.Tag = 0;
				star.Rewind = 0.0f;
				star.ExtraProjectiles = 0;
				const float radius = StarfallRadius * context.AreaScale;
				const float start = AngleOf(context.Direction);
				for (uint32_t i = 0; i < StarfallCount; i++)
				{
					star.Target = context.Target + FromAngle(start + 2.0f * Pi * float(i) / float(StarfallCount)) * radius;
					world.QueueCast(context.Source, id, star, StarfallDelay + StarfallStep * float(i));
				}
			}
		}

		void LaunchEclipse(World& world, const AbilityDef& ability, int32_t damage, const AbilityContext& context)
		{
			const Vec2 target = EclipseTarget(context.Origin, context.Target, context.Direction);
			const float delay = EclipseSeconds(Length(target - context.Origin));
			const Entity slam = world.SpawnPendingStrike(ability, target, damage, context);
			AbilityContext flight = context;
			flight.Runes &= TriggerRunes;
			flight.RangeScale = 1.0f;
			std::array<Entity, 2> blades{};
			for (uint32_t i = 0; i < blades.size(); i++)
			{
				const AbilityDef& blade = GetAbility(EclipseBlades[i]);
				const EclipseArc arc = GetEclipseArc(context.Origin, target, i == 0, blade.SpawnOffset);
				if (CastSegment(world.GetLevel(), context.Origin, arc.Start, Block::Projectiles) < 1.0f)
					continue;
				const int32_t cut = std::max(1, int32_t(std::lround(float(damage) * float(blade.BrawlDamage) / float(ability.BrawlDamage) * (HasCard(context.Cards, CardId::SearingArcs) ? SearingArcScale : 1.0f))));
				blades[i] = world.SpawnProjectile(blade, { .Speed = Length(arc.Velocity), .Pierce = blade.Pierce }, arc.Start, Normalize(arc.Velocity), cut, flight);
				if (Projectile* projectile = world.GetEntities().TryGet<Projectile>(blades[i]))
				{
					projectile->Turn = arc.Turn;
					if (HasCard(context.Cards, CardId::SearingArcs))
						projectile->Chill = std::max(projectile->Chill, SearingArcChill);
					projectile->Lifetime = projectile->Span = delay + EclipseOvershoot;
				}
			}
			if (PendingStrike* strike = world.GetEntities().TryGet<PendingStrike>(slam))
			{
				strike->Close = EclipseClose(Length(target - context.Origin));
				strike->Remaining = delay + strike->Close;
				strike->Lead = std::max(strike->Remaining - ability.ImpactDelay, 0.0f);
				strike->Blades = blades;
			}
		}

		void MeteorShower(World& world, const AbilityDef& ability, const AbilityContext& context)
		{
			AbilityContext meteor = context;
			meteor.DamageScale *= MeteorDamage / MeteorPush;
			const Vec2 axis = Normalize(context.Direction);
			const float reach = Length(context.Target - context.Origin);
			const float landing = ability.ImpactDelay * StrikePace(ability.Id, context.Cards);
			for (uint32_t i = 0; i < MeteorCount; i++)
			{
				const float along = std::max(reach - MeteorSpacing * float(MeteorCount - 1 - i), std::min(reach, MeteorSpacing * 0.6f));
				world.SpawnCardStrike(AbilityId::Comet, context.Origin + axis * along, AngleOf(axis), landing + MeteorStep * float(i), ability.ImpactRadius * context.AreaScale * MeteorArea, ability.Push * MeteorPush * context.PushScale, 0, true, meteor);
			}
		}

		AbilityContext CopyOf(const AbilityContext& context, RuneMask strip, float share)
		{
			AbilityContext copy = context;
			copy.Runes &= ~(strip | RuneBit(RuneId::Echo));
			copy.DamageScale *= share;
			copy.PushScale *= share;
			copy.Tag = 0;
			copy.Rewind = 0.0f;
			return copy;
		}

		void RuneShots(World& world, AbilityId id, const AbilityContext& context)
		{
			if (context.Side != Team::Players || context.Runes == 0)
				return;
			if (HasRune(context.Runes, RuneId::Volley))
			{
				const AbilityContext shot = CopyOf(context, RuneBit(RuneId::Volley) | RuneBit(RuneId::Halo), VolleyShare);
				for (uint32_t i = 1; i <= VolleyShots; i++)
					world.QueueCast(context.Source, id, shot, VolleyStep * float(i), false, true);
			}
			if (HasRune(context.Runes, RuneId::Halo))
			{
				AbilityContext ray = CopyOf(context, RuneBit(RuneId::Volley) | RuneBit(RuneId::Halo), HaloShare);
				const float facing = AngleOf(context.Direction);
				const float reach = Length(context.Target - context.Origin);
				for (uint32_t i = 1; i <= HaloRays; i++)
				{
					ray.Direction = FromAngle(facing + 2.0f * Pi * float(i) / float(HaloRays + 1));
					ray.Target = context.Origin + ray.Direction * reach;
					ExecuteAbility(world, id, ray);
				}
			}
		}

		void ExtraStrikes(World& world, AbilityId id, const AbilityDef& ability, const AbilityContext& context)
		{
			if (context.ExtraProjectiles == 0 || context.Side != Team::Players || !world.IsShardfall())
				return;
			AbilityContext extra = CopyOf(context, RuneBit(RuneId::Starfall) | RuneBit(RuneId::Encore), ExtraStrikeShare);
			extra.ExtraProjectiles = 0;
			const uint32_t count = std::min<uint32_t>(context.ExtraProjectiles, ExtraStrikeCap);
			const float facing = AngleOf(context.Direction);
			const bool line = ability.Shape == StrikeShape::Line;
			const float reach = (line ? ability.Width * 1.4f : std::max(ability.ImpactRadius, 0.8f) * ExtraStrikeSpread) * context.AreaScale;
			for (uint32_t i = 0; i < count; i++)
			{
				if (line)
					extra.Target = context.Target + FromAngle(facing + Pi * 0.5f) * (reach * float(i / 2 + 1) * (i % 2 == 0 ? 1.0f : -1.0f));
				else
					extra.Target = context.Target + FromAngle(facing + Pi / float(count) + 2.0f * Pi * float(i) / float(count)) * reach;
				world.QueueCast(context.Source, id, extra, ExtraStrikeStep * float(i + 1));
			}
		}
	}

	void ExecuteAbility(World& world, AbilityId id, const AbilityContext& context)
	{
		const AbilityDef& ability = GetAbility(id);
		const bool brawlDamage = context.Side == Team::Players;
		const int32_t damage = ScaleDamage(context.BaseDamage >= 0 ? context.BaseDamage : brawlDamage ? ability.BrawlDamage : ability.Damage, context.DamageScale);
		switch (ability.Kind)
		{
		case AbilityKind::Projectile:
		{
			const ProjectilePattern pattern = ShotPattern(ability, GetProjectilePattern(ability, context.ExtraProjectiles, context.ExtraPierce, context.ProjectileSpeedScale), context.Charge, context.ProjectileSpeedScale);
			const bool volley = id == AbilityId::FrostSpear && HasCard(context.Cards, CardId::ShardVolley) && context.Charge <= SpearVolleyTap;
			const bool halo = id == AbilityId::ObsidianBlades && HasCard(context.Cards, CardId::GlassHalo);
			const uint32_t count = volley ? SpearVolleyShards * pattern.Count : pattern.Count;
			for (uint32_t i = 0; i < count; i++)
			{
				const Vec2 direction = volley ? FromAngle(AngleOf(ProjectileDirection(pattern, context.Direction, i / SpearVolleyShards)) + SpearVolleyFan * (float(i % SpearVolleyShards) - float(SpearVolleyShards - 1) * 0.5f)) : ProjectileDirection(pattern, context.Direction, i);
				const Vec2 start = context.Origin + direction * ability.SpawnOffset;
				if (CastSegment(world.GetLevel(), context.Origin, start, Block::Projectiles) < 1.0f)
					continue;
				const Entity shot = world.SpawnProjectile(ability, pattern, start, direction, volley ? std::max(1, ScaleDamage(damage, SpearVolleyShare)) : damage, context);
				if (Projectile* blade = halo ? world.GetEntities().TryGet<Projectile>(shot) : nullptr)
				{
					blade->Hold = HoldOrbit;
					blade->HoldTimer = GlassHaloSeconds;
					blade->HoldAngle = AngleOf(context.Direction) + 2.0f * Pi * float(i) / float(std::max(count, 1u));
				}
			}
			RuneShots(world, id, context);
			break;
		}
		case AbilityKind::Melee:
		case AbilityKind::Nova:
		{
			StrikeArea(world, ability, damage, context);
			world.SpawnEffect(ability, context, context.Origin, context.Tag);
			const Vec2 axis = Normalize(context.Direction);
			if (id == AbilityId::GlacialEruption && HasCard(context.Cards, CardId::IceShrapnel))
			{
				AbilityContext shards = context;
				shards.DamageScale /= std::max(context.PushScale, 1e-3f);
				world.SpawnCardStrike(AbilityId::GlacialEruption, context.Origin, AngleOf(axis), ShrapnelDelay, ability.Reach * ShrapnelReach * context.AreaScale, ability.Push * ShrapnelScale * context.PushScale, 0, false, shards);
			}
			if (id == AbilityId::SwordCleave && HasCard(context.Cards, CardId::ShatteringFinale))
			{
				const AbilityDef& burst = GetAbility(AbilityId::SwordShatter);
				AbilityContext shards = context;
				shards.DamageScale /= std::max(context.PushScale, 1e-3f);
				world.SpawnCardStrike(AbilityId::SwordShatter, context.Origin + axis * (ability.Reach * ShatterTip * context.AreaScale), AngleOf(axis), ShatterDelay, burst.ImpactRadius * context.AreaScale, burst.Push * context.PushScale, 0, false, shards);
			}
			break;
		}
		case AbilityKind::Ground:
			if (id == AbilityId::EarthSpike)
			{
				AbilityContext thrust = context;
				thrust.Origin = context.Target;
				StrikeArea(world, ability, damage, thrust);
				const float facing = AngleOf(context.Direction);
				const float seconds = SpikeSeconds(context.Cards, ability.EffectDuration);
				const Entity spike = world.SpawnEffect(id, context.Target, facing, context.Owner, context.Tag, context.AreaScale, SpikeFlags(context.Cards));
				if (Effect* effect = world.GetEntities().TryGet<Effect>(spike))
					effect->Remaining = seconds;
				if (HasCard(context.Cards, CardId::SpikeShrapnel))
				{
					AbilityContext shards = context;
					shards.DamageScale /= std::max(context.PushScale, 1e-3f);
					const Vec2 center = context.Target + FromAngle(facing) * (ability.Reach * context.AreaScale * SpikeShrapnelCenter);
					world.SpawnCardStrike(AbilityId::EarthSpike, center, facing, seconds, SpikeShrapnelRadius * context.AreaScale, ability.Push * SpikeShrapnelScale * context.PushScale, 0, false, shards);
				}
				RuneStrike(world, id, ability, damage, context);
				ExtraStrikes(world, id, ability, context);
				if (HasCard(context.Cards, CardId::SpikeBloom))
					world.SpawnBloom(context, facing);
				break;
			}
			if (id == AbilityId::FrostRift)
			{
				LaunchRift(world, damage, context);
				const uint32_t extra = context.Side == Team::Players && world.IsShardfall() ? std::min<uint32_t>(context.ExtraProjectiles, ExtraStrikeCap) : 0u;
				for (uint32_t i = 0; i < extra; i++)
				{
					AbilityContext side = context;
					side.Tag = 0;
					side.PushScale *= ExtraStrikeShare;
					side.Direction = FromAngle(AngleOf(context.Direction) + RiftFan * float(i / 2 + 1) * (i % 2 == 0 ? 1.0f : -1.0f));
					LaunchRift(world, ScaleDamage(damage, ExtraStrikeShare), side);
				}
				RuneStrike(world, id, ability, damage, context);
				break;
			}
			if (id == AbilityId::Eclipse)
				LaunchEclipse(world, ability, damage, context);
			else if (id == AbilityId::Comet && HasCard(context.Cards, CardId::MeteorShower))
				MeteorShower(world, ability, context);
			else
				world.SpawnPendingStrike(ability, context.Target, damage, context);
			RuneStrike(world, id, ability, damage, context);
			ExtraStrikes(world, id, ability, context);
			if (id == AbilityId::Comet && HasCard(context.Cards, CardId::TwinComets))
			{
				AbilityContext twin = context;
				twin.DamageScale *= brawlDamage ? TwinDamage / TwinScale : 1.0f;
				world.SpawnCardStrike(AbilityId::Comet, context.Target, AngleOf(context.Direction), ability.ImpactDelay * StrikePace(id, context.Cards) + TwinDelay, ability.ImpactRadius * context.AreaScale * (brawlDamage ? 1.0f : TwinScale), ability.Push * TwinScale * context.PushScale, 0, true, twin);
			}
			if (id == AbilityId::Comet && HasCard(context.Cards, CardId::Aftershock))
			{
				for (uint32_t pulse = 0; pulse < MoltenPulses; pulse++)
					world.SpawnCardStrike(AbilityId::Aftershock, context.Target, AngleOf(context.Direction), ability.ImpactDelay * StrikePace(id, context.Cards) + MoltenFirstDelay + MoltenInterval * float(pulse), ability.ImpactRadius * MoltenRadius * context.AreaScale, 0.0f, 0, false, context);
			}
			if (id == AbilityId::StormStrike && HasCard(context.Cards, CardId::ForkedLightning))
				world.SpawnCardStrike(AbilityId::StormStrike, context.Target, AngleOf(context.Direction), ability.ImpactDelay * StrikePace(id, context.Cards) + ForkedDelay, ability.ImpactRadius * context.AreaScale, ability.Push * ForkedScale * context.PushScale, HasCard(context.Cards, CardId::StaticCharge) ? PerkStatic : 0, true, context);
			if (id == AbilityId::GravityWell && HasCard(context.Cards, CardId::Implosion) && !HasCard(context.Cards, CardId::WanderingEye))
			{
				AbilityContext burst = context;
				burst.DamageScale *= brawlDamage ? ImplosionDamage : 1.0f;
				world.SpawnCardStrike(AbilityId::WellBurst, context.Target, AngleOf(context.Direction), ability.ImpactDelay + ImplosionDelay, ability.ImpactRadius * context.AreaScale, ImplosionPush * context.PushScale, 0, false, burst);
			}
			break;
		case AbilityKind::Heal:
			if (Health* health = world.GetEntities().TryGet<Health>(context.Source); health && !health->IsDead())
				health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(float(health->Max) * ability.Heal)));
			world.SpawnEffect(ability, context, context.Origin, context.Tag);
			break;
		case AbilityKind::Dash:
		case AbilityKind::Ward:
			world.SpawnEffect(ability, context, id == AbilityId::Warp ? context.Departure : context.Origin, context.Tag);
			break;
		case AbilityKind::Shield:
			break;
		case AbilityKind::Summon:
		{
			const AbilityDef& dive = GetAbility(AbilityId::AshlingDive);
			SpawnAshlings(world, context, ScaleDamage(brawlDamage ? dive.BrawlDamage : dive.Damage, context.DamageScale));
			world.SpawnEffect(ability, context, context.Origin, context.Tag);
			break;
		}
		}
	}

	void EruptFrostNova(World& world, Vec2 fallback, const AbilityContext& context, bool brittle)
	{
		EntityRegistry& entities = world.GetEntities();
		std::vector<Entity> fields;
		entities.Each<Replicated>([&](Entity entity, Replicated& replicated)
		{
			if (replicated.Kind == EntityKind::Effect && replicated.Variant == uint8_t(AbilityId::GlacialNova) && replicated.Owner == context.Owner && entities.Has<Transform>(entity))
				fields.push_back(entity);
		});
		if (fields.empty())
		{
			AbilityContext eruption = context;
			eruption.Origin = fallback;
			ExecuteAbility(world, AbilityId::GlacialEruption, eruption);
			world.AddCrust(eruption.Origin, GetAbility(AbilityId::GlacialEruption).ImpactRadius * eruption.AreaScale * NovaCrustShare);
			if (brittle && HasCard(context.Cards, CardId::IcePrison))
				world.SpawnEffect(AbilityId::IcePrison, eruption.Origin, 0.0f, context.Owner, 0, eruption.AreaScale);
			return;
		}
		for (const Entity field : fields)
		{
			AbilityContext eruption = context;
			eruption.Origin = entities.TryGet<Transform>(field)->Position;
			eruption.Tag = entities.TryGet<Replicated>(field)->Tag;
			world.DestroyEntity(field);
			ExecuteAbility(world, AbilityId::GlacialEruption, eruption);
			world.AddCrust(eruption.Origin, GetAbility(AbilityId::GlacialEruption).ImpactRadius * eruption.AreaScale * NovaCrustShare);
			if (brittle && HasCard(context.Cards, CardId::IcePrison))
				world.SpawnEffect(AbilityId::IcePrison, eruption.Origin, 0.0f, context.Owner, 0, eruption.AreaScale);
		}
	}
}
