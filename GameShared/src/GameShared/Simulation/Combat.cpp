#include "Combat.h"
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/Pvp.h"
#include "GameShared/Simulation/FighterAI.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/Simulation/World.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace Game
{
	namespace
	{
		constexpr float ChainRange = 5.5f;

		constexpr float BossChillScale = 0.5f;

		bool IsVulnerable(const EntityRegistry& entities, Entity entity, const Health& health)
		{
			if (health.IsDead())
				return false;
			if (const Ashling* ashling = entities.TryGet<Ashling>(entity))
				return ashling->Mode != AshlingMode::Dying;
			if (const Boss* boss = entities.TryGet<Boss>(entity))
				return !boss->Burrowed;
			if (const Dummy* dummy = entities.TryGet<Dummy>(entity))
				return dummy->Fall <= 0.0f;
			if (const Enemy* enemy = entities.TryGet<Enemy>(entity))
				return enemy->Sprout <= 0.0f && enemy->Evade <= 0.0f;
			const PlayerController* controller = entities.TryGet<PlayerController>(entity);
			return !controller || (controller->State.Alive && controller->State.Invulnerable <= 0.0f);
		}

		bool IsEvading(const EntityRegistry& entities, Entity entity, const Health& health)
		{
			const PlayerController* controller = entities.TryGet<PlayerController>(entity);
			return controller && controller->State.Alive && controller->State.Invulnerable > 0.0f && !controller->State.IsShaded() && !health.IsDead();
		}

		bool StrikeTouches(const PendingStrike& strike, Vec2 center, float facing, Vec2 position, float radius, Vec2& from)
		{
			const Vec2 offset = position - center;
			from = center;
			switch (strike.Shape)
			{
			case StrikeShape::Line:
			{
				const Vec2 axis = FromAngle(facing);
				const float along = Dot(offset, axis);
				from = center + axis * std::clamp(along, 0.0f, strike.Length);
				return along >= -radius && along <= strike.Length + radius && std::abs(Dot(offset, Perpendicular(axis))) <= strike.Width * 0.5f + radius;
			}
			case StrikeShape::Ring:
			{
				const float distance = Length(offset);
				return distance <= strike.Radius + radius && distance >= strike.Inner - radius;
			}
			case StrikeShape::Cone:
			{
				const float distance = Length(offset);
				return distance <= strike.Length + radius && (distance <= radius + 0.2f || std::abs(AngleBetween(facing, AngleOf(offset))) <= strike.HalfArc);
			}
			default:
				return LengthSquared(offset) <= (strike.Radius + radius) * (strike.Radius + radius);
			}
		}

		float StrikeScale(const AbilityDef& ability, const PendingStrike& strike)
		{
			if (strike.Shape == StrikeShape::Line || strike.Shape == StrikeShape::Cone)
				return ability.Reach > 0.0f ? strike.Length / ability.Reach : 1.0f;
			if (ability.ImpactRadius > 0.0f)
				return strike.Radius / ability.ImpactRadius;
			return ability.Reach > 0.0f ? strike.Radius / ability.Reach : 1.0f;
		}

		struct Target
		{
			Entity Handle;
			Vec2 Position;
			float Radius = 0.0f;
			Team Side = Team::Players;
			uint32_t PlayerId = NoPlayer;
			float Facing = 0.0f;
			bool Guarded = false;
			bool Warded = false;
			bool Mirrored = false;
			float GuardArc = 0.0f;
		};

		bool MakeTarget(EntityRegistry& entities, Entity entity, const Health& health, Target& target, bool evasion)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			const Collider* collider = entities.TryGet<Collider>(entity);
			const PlayerController* controller = entities.TryGet<PlayerController>(entity);
			if (!transform || !collider || !(IsVulnerable(entities, entity, health) || (evasion && IsEvading(entities, entity, health))))
				return false;
			const Enemy* enemy = controller ? nullptr : entities.TryGet<Enemy>(entity);
			const Ashling* ashling = controller || enemy ? nullptr : entities.TryGet<Ashling>(entity);
			target = { entity, transform->Position, collider->Radius, health.Side, controller ? controller->PlayerId : ashling ? ashling->Owner : NoPlayer, transform->Facing, controller ? IsGuarding(controller->State, controller->Traits) : enemy && enemy->GuardUp, controller && IsWarded(controller->State) && !controller->State.IsFalling(), enemy && IsMirrored(*enemy), controller ? GuardArc(controller->Traits) : GetAbility(AbilityId::HexShield).HalfArc };
			return true;
		}

		std::vector<Target> CollectTargets(EntityRegistry& entities, bool evasion)
		{
			std::vector<Target> targets;
			entities.Each<Health>([&](Entity entity, Health& health)
			{
				if (Target target; MakeTarget(entities, entity, health, target, evasion))
					targets.push_back(target);
			});
			return targets;
		}

		std::vector<Target> CollectTargets(World& world, Vec2 center, float reach)
		{
			thread_local std::vector<Entity> nearby;
			EntityRegistry& entities = world.GetEntities();
			world.GatherTargets(center - Vec2(reach, reach), center + Vec2(reach, reach), nearby);
			std::vector<Target> targets;
			for (const Entity entity : nearby)
				if (const Health* health = entities.TryGet<Health>(entity))
					if (Target target; MakeTarget(entities, entity, *health, target, world.IsShardfall()))
						targets.push_back(target);
			return targets;
		}

		class TargetSweep
		{
		public:
			void Build(const World& world, const std::vector<Target>& targets)
			{
				const float guard = GetAbility(AbilityId::HexShield).Reach;
				m_Grid.Begin(world.GetMap().GetWidth(), world.GetMap().GetHeight());
				for (const Target& target : targets)
				{
					Vec2 low;
					Vec2 high;
					world.GetTargetBounds(target.Handle, target.Position, std::max(target.Radius, target.Warded ? DiamondWardReach : target.Guarded ? guard : 0.0f), low, high);
					m_Grid.Add(low, high);
				}
				m_Grid.Finish();
			}

			const std::vector<uint32_t>& Near(Vec2 low, Vec2 high)
			{
				m_Grid.Gather(low, high, m_Found);
				return m_Found;
			}

			const std::vector<Target>& Pick(const std::vector<Target>& targets, Vec2 center, float reach)
			{
				m_Grid.Gather(center - Vec2(reach, reach), center + Vec2(reach, reach), m_Picked);
				m_Subset.clear();
				for (const uint32_t index : m_Picked)
					m_Subset.push_back(targets[index]);
				return m_Subset;
			}

		private:
			TargetGrid m_Grid;
			std::vector<uint32_t> m_Found;
			std::vector<uint32_t> m_Picked;
			std::vector<Target> m_Subset;
		};

		void BurstRuby(World& world, Vec2 center, float facing, const PendingStrike& strike)
		{
			const AbilityDef& shard = GetAbility(AbilityId::RubyShard);
			const ProjectilePattern pattern = GetProjectilePattern(shard, 0, 0, 1.0f);
			AbilityContext context;
			context.Side = Team::Enemies;
			context.Origin = center;
			for (uint32_t i = 0; i < RubyShards; i++)
			{
				context.Direction = FromAngle(facing + 2.0f * Pi * float(i) / float(RubyShards));
				world.SpawnProjectile(shard, pattern, center + context.Direction * 0.25f, context.Direction, strike.Damage, context);
			}
		}

		float StrikeExtent(const PendingStrike& strike)
		{
			float extent = std::max(strike.Radius, strike.Length + strike.Width * 0.5f);
			if (strike.Ability == uint8_t(AbilityId::StormStrike))
				extent += GetAbility(AbilityId::StormJump).Range;
			return extent;
		}

		bool IsHostile(const World& world, Team side, uint32_t owner, const Target& target)
		{
			return target.Side != side || world.AreRivals(owner, target.PlayerId);
		}

		bool TargetPosition(const World& world, const Target& target, float rewind, Vec2& position)
		{
			position = target.Position;
			if (target.PlayerId != NoPlayer)
				rewind = std::min(rewind, MaxPlayerRewindTicks);
			return rewind <= 0.5f || world.GetPastPosition(target.Handle, double(world.GetTick()) - double(rewind), position);
		}

		HitInfo MakeHit(int32_t damage, const AbilityDef& ability, const AbilityContext& context)
		{
			HitInfo hit{ damage, context.Owner, context.Source, context.CritChance, context.CritMultiplier, context.LifeSteal, ability.Damages, ability.Chill, ability.Stun, context.PvpScale, uint8_t(ability.Id) };
			hit.Push = ability.Push * context.PushScale;
			hit.PushOrigin = context.Origin;
			hit.PushDirection = context.Direction;
			hit.PushReach = ability.Reach * context.AreaScale;
			hit.Mode = ability.Kind == AbilityKind::Nova ? PushMode::Radial : ability.Shape == StrikeShape::Line ? PushMode::Along : PushMode::Cone;
			hit.Runes = context.Runes;
			hit.Depth = context.Depth;
			return hit;
		}

		HitInfo MakeHit(const Projectile& projectile, uint32_t owner)
		{
			HitInfo hit{ projectile.Damage, owner, projectile.Source, projectile.CritChance, projectile.CritMultiplier, projectile.LifeSteal, projectile.Damages, projectile.Chill, projectile.Stun, projectile.PvpScale, projectile.Ability };
			hit.Push = projectile.Push;
			hit.PushDirection = projectile.Velocity;
			hit.Slick = (projectile.Perks & PerkSlick) != 0;
			hit.Returned = projectile.Returned;
			hit.Runes = projectile.Runes;
			hit.Depth = projectile.Depth;
			return hit;
		}

		void Explode(World& world, const Projectile& projectile, Vec2 position, uint32_t owner, uint16_t tag)
		{
			HitInfo hit = MakeHit(projectile, owner);
			hit.Mode = PushMode::Radial;
			hit.PushOrigin = position;
			hit.PushReach = projectile.ImpactRadius;
			StrikeCircle(world, position, projectile.ImpactRadius, hit, projectile.Side, projectile.Rewind);
			const AbilityDef& ability = GetAbility(AbilityId(projectile.Ability));
			world.SpawnEffect(ability.Id, position, AngleOf(projectile.Velocity), owner, tag, ability.ImpactRadius > 0.0f ? projectile.ImpactRadius / ability.ImpactRadius : 1.0f, projectile.Charge);
			if (HasRune(projectile.Runes, RuneId::Linger))
				world.SpawnLinger(position, 0.0f, projectile.ImpactRadius * LingerRadius, projectile.Damage, projectile.Damages, owner, projectile.Source, projectile.Side, projectile.Runes, projectile.Depth);
			if (projectile.Side == Team::Players)
				world.NoteRunImpact(AbilityId(projectile.Ability), position, projectile.ImpactRadius, projectile.Damage, owner, projectile.Source, projectile.Depth);
			if ((projectile.Perks & PerkCluster) == 0)
				return;
			AbilityContext embers;
			embers.Side = projectile.Side;
			embers.Owner = owner;
			embers.Source = projectile.Source;
			embers.PvpScale = projectile.PvpScale;
			const float heading = AngleOf(projectile.Velocity);
			for (uint32_t i = 0; i < ClusterEmbers; i++)
			{
				const float angle = heading + ClusterSpread * (float(i) - float(ClusterEmbers - 1) * 0.5f);
				const Vec2 spot = position + FromAngle(angle) * ClusterReach;
				if (CastSegment(world.GetLevel(), position, spot, Block::Projectiles) < 1.0f)
					continue;
				const Entity ember = world.SpawnCardStrike(AbilityId::PurpleFireball, spot, angle, ClusterDelay + 0.08f * float(i), ClusterRadius, projectile.Push * ClusterShare, 0, false, embers);
				if (PendingStrike* strike = world.GetEntities().TryGet<PendingStrike>(ember))
					strike->Damage = std::max(1, ScaleDamage(projectile.Damage, ClusterShare));
			}
		}

		void SpawnFlame(World& world, const Projectile& projectile, Vec2 position, uint32_t owner)
		{
			world.SpawnEffect(AbilityId::VioletFlame, position, AngleOf(projectile.Velocity), owner, 0, 1.0f);
			AbilityContext flame;
			flame.Side = projectile.Side;
			flame.Owner = owner;
			flame.Source = projectile.Source;
			flame.PvpScale = projectile.PvpScale;
			for (uint32_t pulse = 1; float(pulse) * VioletTrailPulse <= VioletTrailSeconds + 1e-3f; pulse++)
				world.SpawnCardStrike(AbilityId::VioletFlame, position, 0.0f, VioletTrailPulse * float(pulse), VioletTrailRadius, 0.0f, PerkSilent, false, flame);
		}

		void Collapse(World& world, const Projectile& projectile, Vec2 position, uint32_t owner)
		{
			HitInfo hit = MakeHit(projectile, owner);
			hit.Damage = std::max(1, ScaleDamage(projectile.Damage, CollapseDamage / float(GetAbility(AbilityId::DarkBolt).BrawlDamage)));
			hit.Push = CollapsePush;
			hit.Mode = PushMode::Radial;
			hit.PushOrigin = position;
			hit.PushReach = CollapseRadius;
			StrikeCircle(world, position, CollapseRadius, hit, projectile.Side, projectile.Rewind);
			world.SpawnEffect(AbilityId::DarkBolt, position, AngleOf(projectile.Velocity), owner, 0, CollapseRadius / GetAbility(AbilityId::DarkField).ImpactRadius);
		}

		std::optional<Vec2> PinTarget(World& world, Entity target, const Projectile& projectile, HitInfo& hit)
		{
			EntityRegistry& entities = world.GetEntities();
			const Transform* transform = entities.TryGet<Transform>(target);
			const Replicated* replicated = entities.TryGet<Replicated>(target);
			if ((projectile.Perks & PerkBurst) == 0 || !transform || !replicated || !IsPinnable(replicated->Kind))
				return std::nullopt;
			const Collider* collider = entities.TryGet<Collider>(target);
			if (const Enemy* enemy = entities.TryGet<Enemy>(target); enemy && (entities.Has<Boss>(target) || enemy->Champion || enemy->Heart > 0.0f || enemy->Sprout > 0.0f))
				return std::nullopt;
			const std::optional<Vec2> spot = PinSpot(world.GetLevel(), world.GetArena(), transform->Position, collider ? collider->Radius : PlayerRadius, Normalize(projectile.Velocity));
			const bool enemy = entities.Has<Enemy>(target);
			const bool impale = (projectile.Perks & PerkImpale) != 0;
			if (spot)
				hit.Stun = std::max(hit.Stun, (enemy ? SpearPinEnemySeconds : SpearPinSeconds / PvpStunScale) + (impale ? (enemy ? ImpalerSeconds : ImpalerSeconds / PvpStunScale) : 0.0f));
			if (spot && impale)
				hit.Damage = ScaleDamage(hit.Damage, ImpalerScale);
			return spot;
		}

		bool Pin(World& world, Entity target, const Projectile& projectile, Vec2 spot, uint32_t owner, uint16_t tag)
		{
			EntityRegistry& entities = world.GetEntities();
			const Transform* transform = entities.TryGet<Transform>(target);
			if (const Health* health = entities.TryGet<Health>(target); !transform || (health && health->IsDead()))
				return false;
			const Vec2 drive = spot - transform->Position;
			const Vec2 shove = ClampLength(drive * (1.25f / SpearPinCarry), MaxPush);
			if (PlayerController* controller = entities.TryGet<PlayerController>(target))
			{
				if (!controller->State.Alive || controller->State.Stun <= 0.0f || controller->State.IsFalling())
					return false;
				controller->State.Push = shove;
			}
			else if (Enemy* enemy = entities.TryGet<Enemy>(target))
			{
				if (enemy->Stun <= 0.0f)
					return false;
				enemy->Push = shove;
			}
			else if (Dummy* dummy = entities.TryGet<Dummy>(target))
			{
				if (dummy->Kind == DummyKind::Balloon || dummy->Fall > 0.0f)
					return false;
				dummy->Push = shove;
			}
			world.SpawnEffect(AbilityId::SpearPin, spot, AngleOf(projectile.Velocity), owner, tag, 1.0f, PackPin(Length(drive)));
			return true;
		}

		void SpearBurst(World& world, const Projectile& projectile, Vec2 position, uint32_t owner)
		{
			HitInfo hit = MakeHit(projectile, owner);
			hit.Damage = ScaleDamage(projectile.Damage, float(SpearBurstDamage) / float(SpearFullDamage));
			hit.Push = projectile.Push * (SpearBurstPush / SpearFullPush);
			hit.Chill = SpearBurstChill;
			hit.Mode = PushMode::Radial;
			hit.PushOrigin = position;
			hit.PushReach = SpearBurstRadius;
			StrikeCircle(world, position, SpearBurstRadius, hit, projectile.Side, projectile.Rewind, { projectile.Hits.data(), projectile.HitCount });
		}

		void Zap(World& world, const Projectile& projectile, Vec2 position, uint32_t owner, const HitInfo& hit)
		{
			for (const Target& target : CollectTargets(world, position, projectile.Field))
			{
				Vec2 spot;
				if (!IsHostile(world, projectile.Side, owner, target) || !TargetPosition(world, target, projectile.Rewind, spot) || LengthSquared(spot - position) > (projectile.Field + target.Radius) * (projectile.Field + target.Radius) || !HasLineOfFire(world.GetLevel(), position, spot))
					continue;
				if (DealDamage(world, target.Handle, hit))
					world.SpawnEffect(AbilityId::StormJump, spot, AngleOf(spot - position), owner, 0, Length(spot - position));
			}
		}

		void Grind(World& world, Projectile& projectile, Vec2 position, uint32_t owner, float dt)
		{
			projectile.FieldTimer -= dt;
			if (projectile.FieldTimer > 0.0f)
				return;
			const bool ball = (projectile.Perks & PerkBall) != 0;
			projectile.FieldTimer += ball ? BallStep : DarkFieldStep;
			HitInfo hit = MakeHit(projectile, owner);
			hit.Damage = projectile.FieldDamage;
			hit.Ability = uint8_t(ball ? AbilityId::ArcLightning : AbilityId::DarkField);
			hit.Push = 0.0f;
			hit.Mode = PushMode::Radial;
			hit.PushOrigin = position;
			hit.PushReach = projectile.Field;
			hit.Rime = ball ? 0.0f : DarkFieldRime;
			hit.Runes = 0;
			if (projectile.Perks & PerkGravitic)
			{
				hit.Push = GraviticPull;
				hit.Mode = PushMode::Pull;
			}
			if (ball)
			{
				Zap(world, projectile, position, owner, hit);
				return;
			}
			const uint32_t ground = StrikeCircle(world, position, projectile.Field, hit, projectile.Side, projectile.Rewind);
			if (ground > 0 && (projectile.Perks & PerkSiphon))
				if (PlayerController* caster = world.GetEntities().TryGet<PlayerController>(projectile.Source); caster && caster->State.Alive)
					caster->State.Mana = std::min(caster->Traits.MaxMana, caster->State.Mana + VoidSiphonMana);
		}

		Vec2 PushImpulse(const HitInfo& hit, Vec2 position)
		{
			const Vec2 offset = position - hit.PushOrigin;
			const float distance = Length(offset);
			const Vec2 radial = distance > 1e-4f ? offset / distance : Normalize(hit.PushDirection);
			switch (hit.Mode)
			{
			case PushMode::Pull:
				return radial * -(distance * PushFriction * (hit.Push > 0.0f ? hit.Push : 0.95f * std::max(-hit.Push, 1.0f)));
			case PushMode::Radial:
				return radial * (hit.Push * (hit.PushReach > 0.0f ? 1.0f - 0.4f * std::clamp(distance / hit.PushReach, 0.0f, 1.0f) : 1.0f));
			case PushMode::Cone:
				return Normalize(Normalize(hit.PushDirection) * 0.65f + radial * 0.35f) * hit.Push;
			default:
				return Normalize(hit.PushDirection) * hit.Push;
			}
		}

		bool ShoveDummy(World& world, Entity target, Dummy& dummy, const HitInfo& hit, bool record)
		{
			EntityRegistry& entities = world.GetEntities();
			const Transform* transform = entities.TryGet<Transform>(target);
			const Health* health = entities.TryGet<Health>(target);
			if (!transform || !health || dummy.Fall > 0.0f)
				return false;
			if (const Replicated* replicated = entities.TryGet<Replicated>(target); replicated && record)
				world.RecordHit({ .Target = replicated->NetId, .Position = transform->Position, .Damages = hit.Damages, .Ability = hit.Ability });
			if (dummy.Kind == DummyKind::Balloon)
			{
				world.PopBalloon(dummy, hit.Attacker);
				return true;
			}
			if (hit.Push == 0.0f)
				return true;
			const bool pull = hit.Mode == PushMode::Pull;
			const float fling = pull ? DamagePullScale : DamagePushScale;
			dummy.Push = ClampLength(dummy.Push + PushImpulse(hit, transform->Position) * fling, MaxPush);
			dummy.LastAttacker = hit.Attacker;
			dummy.Idle = 0.0f;
			world.OnDummyShoved(dummy, hit.Attacker);
			return true;
		}

		bool KnockEnemy(World& world, Entity target, Enemy& enemy, const HitInfo& hit)
		{
			if (!world.IsShardfall() || hit.Push == 0.0f || hit.Attacker >= MaxPlayers)
				return true;
			const Transform* transform = world.GetEntities().TryGet<Transform>(target);
			const float weight = EnemyWeight(enemy.Type) * (enemy.Champion ? ChampionWeight : enemy.Elite ? EliteWeight : 1.0f);
			if (!transform || weight <= 0.0f || enemy.Sprout > 0.0f)
				return true;
			Vec2 impulse = PushImpulse(hit, transform->Position) * (EnemyPushScale / weight);
			if (enemy.Stagger > 0.0f || enemy.Stun > 0.0f)
				impulse *= 1.4f;
			enemy.Push = ClampLength(enemy.Push + impulse, EnemyMaxPush);
			enemy.PushBy = hit.Attacker;
			if (Length(impulse) >= EnemyPushInterrupt && !enemy.Champion && enemy.Move >= 0)
			{
				enemy.Move = -1;
				enemy.Windup = 0.0f;
				enemy.DashLeft = 0.0f;
			}
			return true;
		}

		bool ApplyKnockback(World& world, Entity target, const HitInfo& hit, bool record)
		{
			EntityRegistry& entities = world.GetEntities();
			if (Dummy* dummy = entities.TryGet<Dummy>(target))
				return ShoveDummy(world, target, *dummy, hit, record);
			if (Enemy* enemy = entities.TryGet<Enemy>(target))
				return KnockEnemy(world, target, *enemy, hit);
			PlayerController* controller = entities.TryGet<PlayerController>(target);
			const Transform* transform = entities.TryGet<Transform>(target);
			const Health* health = entities.TryGet<Health>(target);
			if (!controller || !transform || !health || !controller->State.Alive || controller->State.Invulnerable > 0.0f || controller->State.IsFalling())
				return false;
			if (hit.Attacker != NoPlayer && hit.Attacker != controller->PlayerId)
			{
				controller->LastAttacker = hit.Attacker;
				controller->LastAttackAge = 0.0f;
				controller->LastAbility = uint8_t(CreditOf(AbilityId(hit.Ability)));
			}
			if (const Replicated* replicated = entities.TryGet<Replicated>(target); replicated && record)
				world.RecordHit({ .Target = replicated->NetId, .Position = transform->Position, .OnPlayer = true, .Damages = hit.Damages, .Ability = hit.Ability });
			if (hit.Push == 0.0f || IsWarded(controller->State))
				return true;
			Vec2 impulse = PushImpulse(hit, transform->Position);
			impulse *= world.GetMatch().GetKnockbackScale(hit.Mode == PushMode::Pull);
			PlayerState& state = controller->State;
			state.Push = ClampLength(state.Push + impulse, MaxPush);
			if (hit.Mode != PushMode::Pull)
				world.NoteFling(controller->PlayerId, hit.Attacker, hit.Ability);
			if (Length(impulse) >= PushStagger)
			{
				state.CastSlot = -1;
				state.CastTimer = 0.0f;
			}
			if (Length(impulse) >= SwordBreakPush && InSwordCombo(state, controller->Traits))
				BreakSwordCombo(state, controller->Traits);
			return true;
		}

		enum class GuardOutcome : uint8_t
		{
			Open,
			Held,
			Broke,
		};

		bool FacesGuard(const HitInfo& hit, Vec2 position, float facing, Vec2& point, float halfArc)
		{
			const AbilityDef& shield = GetAbility(AbilityId::HexShield);
			point = hit.GuardPoint;
			if (hit.AtGuard)
				return true;
			const Vec2 incoming = hit.Mode == PushMode::Along ? hit.PushDirection * -1.0f : hit.PushOrigin - position;
			const float distance = Length(incoming);
			if (distance < 1e-4f || (hit.Mode != PushMode::Along && distance < HexShieldOverhead) || std::abs(AngleBetween(facing, AngleOf(incoming))) > halfArc)
				return false;
			point = position + incoming * (shield.Reach / distance);
			return true;
		}

		GuardOutcome GuardEnemy(World& world, Entity target, Enemy& enemy, const Transform& transform, const HitInfo& hit, int32_t& damage, HitInfo& through)
		{
			Vec2 point;
			if (!FacesGuard(hit, transform.Position, transform.Facing, point, GetAbility(AbilityId::HexShield).HalfArc))
				return GuardOutcome::Open;
			const float wear = std::max(float(damage), 1.0f);
			const float left = enemy.GuardLeft;
			if (const Replicated* replicated = world.GetEntities().TryGet<Replicated>(target))
				world.RecordHit({ .Target = replicated->NetId, .Position = point, .Damage = uint16_t(std::lround(std::min(wear, left))), .Damages = hit.Damages, .Attacker = hit.Attacker, .Guarded = true, .Ability = hit.Ability });
			if (wear < left)
			{
				enemy.GuardLeft = left - wear;
				return GuardOutcome::Held;
			}
			BreakFighterGuard(enemy);
			through = hit;
			through.AtGuard = false;
			damage = damage > 0 ? std::max(1, int32_t(std::lround(float(damage) * (wear - left) / wear))) : 0;
			return GuardOutcome::Broke;
		}

		GuardOutcome Guard(World& world, Entity target, const HitInfo& hit, int32_t& damage, HitInfo& through)
		{
			EntityRegistry& entities = world.GetEntities();
			PlayerController* controller = entities.TryGet<PlayerController>(target);
			const Transform* transform = entities.TryGet<Transform>(target);
			if (Enemy* enemy = controller ? nullptr : entities.TryGet<Enemy>(target); enemy && enemy->GuardUp && transform)
				return GuardEnemy(world, target, *enemy, *transform, hit, damage, through);
			if (!controller || !transform || !IsGuarding(controller->State, controller->Traits) || controller->State.Invulnerable > 0.0f || controller->State.IsFalling())
				return GuardOutcome::Open;
			const Vec2 position = transform->Position;
			Vec2 point;
			if (!FacesGuard(hit, position, transform->Facing, point, GuardArc(controller->Traits)))
				return GuardOutcome::Open;
			PlayerState& state = controller->State;
			const PlayerTraits& traits = controller->Traits;
			const float wear = std::max(float(damage), 1.0f);
			const float left = GuardLeft(state, traits);
			const float absorbed = std::min(wear, left);
			state.GuardLost += absorbed;
			state.GuardHit = ShieldBashWindow;
			if (HasCard(traits.Cards, CardId::Absorption))
				state.Mana = std::min(traits.MaxMana, state.Mana + absorbed * AbsorptionMana);
			else if (!world.IsShardfall())
				state.Mana = std::max(state.Mana - absorbed * HexShieldManaPerPoint, 0.0f);
			if (const Replicated* replicated = entities.TryGet<Replicated>(target))
				world.RecordHit({ replicated->NetId, point, uint16_t(std::lround(absorbed)), false, true, hit.Damages, hit.Attacker, true, false, hit.Ability });
			if (wear <= left)
			{
				if (hit.Push != 0.0f && hit.Mode != PushMode::Pull)
				{
					HitInfo brace = hit;
					brace.Push *= HexShieldBrace;
					ApplyKnockback(world, target, brace, false);
				}
				return GuardOutcome::Held;
			}
			BreakGuard(state, traits);
			const float share = (wear - left) / wear;
			through = hit;
			through.Push *= share;
			through.AtGuard = false;
			damage = damage > 0 ? std::max(1, int32_t(std::lround(float(damage) * share))) : 0;
			return GuardOutcome::Broke;
		}

		int32_t StruckDamage(World& world, Entity target, const HitInfo& struck, float crit)
		{
			const EntityRegistry& entities = world.GetEntities();
			const bool pvp = struck.Attacker != NoPlayer && world.IsPvp() && entities.Has<PlayerController>(target);
			const Dummy* dummy = entities.TryGet<Dummy>(target);
			const bool unharmed = dummy && (dummy->Kind == DummyKind::Duck || dummy->Kind == DummyKind::Balloon);
			return struck.Damage > 0 && !unharmed ? std::max(1, ScaleDamage(struck.Damage, crit * (pvp ? struck.PvpScale : 1.0f))) : 0;
		}

		float WardWear(int32_t damage)
		{
			return std::max(float(damage), 1.0f);
		}

		Vec2 WardPoint(const HitInfo& hit, Vec2 position)
		{
			if (hit.AtWard)
				return hit.GuardPoint;
			const Vec2 incoming = hit.Mode == PushMode::Along ? hit.PushDirection * -1.0f : hit.PushOrigin - position;
			const float distance = Length(incoming);
			return distance > 1e-4f ? position + incoming * (DiamondWardReach / distance) : position;
		}

		GuardOutcome Soak(World& world, Entity target, PlayerController& controller, float wear, Vec2 point, Element damages, uint32_t attacker, float& share)
		{
			PlayerState& state = controller.State;
			const float left = state.WardLeft;
			if (const Replicated* replicated = world.GetEntities().TryGet<Replicated>(target))
				world.RecordHit({ .Target = replicated->NetId, .Position = point, .Damage = uint16_t(std::lround(std::min(wear, left))), .OnPlayer = true, .Damages = damages, .Attacker = attacker, .Warded = true });
			if (wear <= left)
			{
				state.WardLeft = left - wear;
				if (state.WardLeft <= 1e-4f)
					BreakWard(state, controller.Traits);
				return GuardOutcome::Held;
			}
			BreakWard(state, controller.Traits);
			share = (wear - left) / wear;
			return GuardOutcome::Broke;
		}

		GuardOutcome Ward(World& world, Entity target, const HitInfo& hit, int32_t& damage, HitInfo& through)
		{
			EntityRegistry& entities = world.GetEntities();
			PlayerController* controller = entities.TryGet<PlayerController>(target);
			const Transform* transform = entities.TryGet<Transform>(target);
			if (!controller || !transform || !IsWarded(controller->State) || controller->State.Invulnerable > 0.0f || controller->State.IsFalling())
				return GuardOutcome::Open;
			const Vec2 position = transform->Position;
			float share = 0.0f;
			if (Soak(world, target, *controller, WardWear(damage), WardPoint(hit, position), hit.Damages, hit.Attacker, share) == GuardOutcome::Held)
				return GuardOutcome::Held;
			through = hit;
			through.Push *= share;
			through.AtWard = false;
			damage = damage > 0 ? std::max(1, int32_t(std::lround(float(damage) * share))) : 0;
			return GuardOutcome::Broke;
		}

		void Redirect(World& world, Entity entity, Projectile& projectile, Transform& transform, Entity target, Vec2 point, uint32_t player);

		bool Reflect(World& world, Entity entity, Projectile& projectile, Transform& transform, Entity target, Vec2 point, const HitInfo& hit)
		{
			EntityRegistry& entities = world.GetEntities();
			PlayerController* controller = entities.TryGet<PlayerController>(target);
			const Transform* body = entities.TryGet<Transform>(target);
			if (!controller || !body || !IsWarded(controller->State) || controller->State.IsFalling() || projectile.Reflections >= DiamondWardReflects)
				return false;
			const float wear = WardWear(StruckDamage(world, target, hit, 1.0f));
			if (wear > controller->State.WardLeft)
				return false;
			float share = 0.0f;
			Soak(world, target, *controller, wear, point, projectile.Damages, hit.Attacker, share);
			if (HasCard(controller->Traits.Cards, CardId::PrismaticRefund))
				if (const int32_t slot = WardSlot(controller->Traits); slot >= 0)
					controller->State.Cooldowns[size_t(slot)] = std::max(controller->State.Cooldowns[size_t(slot)] - PrismaticRefundSeconds, 0.0f);
			if (HasCard(world.GetCards(controller->PlayerId), CardId::ThornedMirror))
			{
				projectile.Push *= ThornScale;
				projectile.Damage = ScaleDamage(projectile.Damage, ThornScale);
			}
			Redirect(world, entity, projectile, transform, target, point, controller->PlayerId);
			return true;
		}

		void Redirect(World& world, Entity entity, Projectile& projectile, Transform& transform, Entity target, Vec2 point, uint32_t player)
		{
			EntityRegistry& entities = world.GetEntities();
			const float speed = Length(projectile.Velocity);
			Vec2 heading = Normalize(projectile.Velocity) * -1.0f;
			if (const Transform* caster = entities.TryGet<Transform>(projectile.Source); caster && entities.Has<PlayerController>(projectile.Source) && projectile.Source != target)
				if (const Vec2 toward = caster->Position - point; LengthSquared(toward) > 0.25f)
					heading = Normalize(toward);
			CancelRecast(world, projectile.Source, AbilityId(projectile.Ability));
			if (const PlayerController* sender = entities.TryGet<PlayerController>(projectile.Source); sender && projectile.Source != target)
				projectile.Returned = sender->PlayerId;
			projectile.Velocity = heading * speed;
			projectile.Turn = 0.0f;
			projectile.Lifetime = projectile.Span > 0.0f ? projectile.Span : GetProjectileLifetime(GetAbility(AbilityId(projectile.Ability)), speed);
			projectile.Source = target;
			projectile.Rewind = 0.0f;
			projectile.Floor = LaunchFloor(world.GetLevel(), point, projectile.Floor);
			projectile.Hits = {};
			projectile.Hits[0] = target;
			projectile.HitCount = 1;
			projectile.Reflections++;
			transform.Position = point;
			transform.Facing = AngleOf(heading);
			if (Replicated* replicated = entities.TryGet<Replicated>(entity))
			{
				replicated->Owner = player;
				replicated->Tag = 0;
			}
		}

		bool PerfectBlock(World& world, Entity entity, Projectile& projectile, Transform& transform, Entity target, Vec2 point, const HitInfo& hit)
		{
			PlayerController* controller = world.GetEntities().TryGet<PlayerController>(target);
			if (!controller || !IsGuarding(controller->State, controller->Traits) || controller->State.GuardAge > PerfectBlockWindow || !HasCard(controller->Traits.Cards, CardId::PerfectBlock) || projectile.Reflections >= DiamondWardReflects)
				return false;
			if (const Replicated* replicated = world.GetEntities().TryGet<Replicated>(target))
				world.RecordHit({ .Target = replicated->NetId, .Position = point, .OnPlayer = true, .Damages = projectile.Damages, .Attacker = hit.Attacker, .Guarded = true, .Ability = projectile.Ability });
			controller->State.GuardHit = ShieldBashWindow;
			Redirect(world, entity, projectile, transform, target, point, controller->PlayerId);
			return true;
		}

		bool MirrorProjectile(World& world, Entity entity, Projectile& projectile, Transform& transform, Entity target, Vec2 point)
		{
			EntityRegistry& entities = world.GetEntities();
			if (projectile.Reflections >= MirrorReflects)
				return false;
			const float speed = Length(projectile.Velocity);
			Vec2 heading = Normalize(projectile.Velocity) * -1.0f;
			if (const Transform* caster = entities.TryGet<Transform>(projectile.Source); caster && entities.Has<PlayerController>(projectile.Source))
				if (const Vec2 toward = caster->Position - point; LengthSquared(toward) > 0.25f)
					heading = Normalize(toward);
			CancelRecast(world, projectile.Source, AbilityId(projectile.Ability));
			if (const Replicated* mirror = entities.TryGet<Replicated>(target))
				world.RecordHit({ .Target = mirror->NetId, .Position = point, .Damages = projectile.Damages, .Guarded = true, .Ability = projectile.Ability });
			projectile.Side = Team::Enemies;
			const Enemy* mirror = entities.TryGet<Enemy>(target);
			projectile.Damage = std::clamp(ScaleDamage(projectile.Damage, MirrorDamage), 1, std::max(1, ScaleDamage(MirrorMaxDamage, mirror ? mirror->DamageScale : 1.0f)));
			projectile.Velocity = heading * speed;
			projectile.Turn = 0.0f;
			projectile.Lifetime = projectile.Span > 0.0f ? projectile.Span : GetProjectileLifetime(GetAbility(AbilityId(projectile.Ability)), speed);
			projectile.Source = target;
			projectile.CritChance = 0.0f;
			projectile.LifeSteal = 0.0f;
			projectile.Chain = 0;
			projectile.Pierce = 0;
			projectile.Perks = 0;
			projectile.Returned = NoPlayer;
			projectile.Rewind = 0.0f;
			projectile.Floor = LaunchFloor(world.GetLevel(), point, projectile.Floor);
			projectile.Hits = {};
			projectile.Hits[0] = target;
			projectile.HitCount = 1;
			projectile.Reflections++;
			transform.Position = point;
			transform.Facing = AngleOf(heading);
			if (Replicated* replicated = entities.TryGet<Replicated>(entity))
			{
				replicated->Owner = NoPlayer;
				replicated->Tag = 0;
			}
			return true;
		}

		float ChainReach(const Projectile& projectile)
		{
			return ChainRange * ((projectile.Perks & PerkReach) ? OverchargeReach : 1.0f);
		}

		bool Chain(World& world, const std::vector<Target>& targets, const Projectile& projectile, Entity hit, Vec2 from, uint32_t owner)
		{
			const Target* best = nullptr;
			float bestDistance = ChainReach(projectile) * ChainReach(projectile);
			const auto already = [&](Entity entity) { return entity == hit || std::find(projectile.Hits.begin(), projectile.Hits.begin() + projectile.HitCount, entity) != projectile.Hits.begin() + projectile.HitCount; };
			for (const Target& target : targets)
			{
				const float distance = LengthSquared(target.Position - from);
				if (!IsHostile(world, projectile.Side, owner, target) || already(target.Handle) || distance >= bestDistance || !HasLineOfFire(world.GetLevel(), from, target.Position))
					continue;
				best = &target;
				bestDistance = distance;
			}
			if (!best)
				return false;
			Projectile next = projectile;
			next.Chain--;
			next.Pierce = 0;
			if (projectile.Perks & PerkPinball)
			{
				next.Push = projectile.Push * PinballGrowth;
				next.Damage = ScaleDamage(projectile.Damage, PinballGrowth);
			}
			if (next.HitCount < next.Hits.size())
				next.Hits[next.HitCount++] = hit;
			const Vec2 direction = Normalize(best->Position - from);
			const float speed = Length(projectile.Velocity);
			next.Velocity = direction * speed;
			next.Lifetime = ChainReach(projectile) / std::max(speed, 1e-3f);
			world.SpawnProjectileCopy(next, from + direction * 0.3f, owner);
			return true;
		}

		bool Ground(World& world, const Projectile& projectile, Vec2 from, uint32_t owner)
		{
			EntityRegistry& entities = world.GetEntities();
			const Transform* home = entities.TryGet<Transform>(projectile.Source);
			const PlayerController* caster = entities.TryGet<PlayerController>(projectile.Source);
			if (!home || !caster || !caster->State.Alive || LengthSquared(home->Position - from) > ChainReach(projectile) * ChainReach(projectile) * 4.0f)
				return false;
			Projectile back = projectile;
			back.Perks |= PerkHome;
			back.Pierce = 0;
			back.Velocity = Normalize(home->Position - from) * Length(projectile.Velocity);
			back.Lifetime = 2.0f;
			world.SpawnProjectileCopy(back, from, owner);
			return true;
		}

		void Relaunch(World& world, const std::vector<Target>& targets, const Projectile& projectile, Vec2 from, uint32_t owner)
		{
			const Target* best = nullptr;
			float bestDistance = ChainReach(projectile) * ChainReach(projectile);
			for (const Target& target : targets)
			{
				const float distance = LengthSquared(target.Position - from);
				if (!IsHostile(world, projectile.Side, owner, target) || distance >= bestDistance || !HasLineOfFire(world.GetLevel(), from, target.Position))
					continue;
				best = &target;
				bestDistance = distance;
			}
			if (!best || projectile.Chain == 0)
				return;
			Projectile next = projectile;
			next.Perks &= ~uint32_t(PerkHome);
			next.Chain--;
			next.Hits = {};
			next.HitCount = 0;
			const Vec2 direction = Normalize(best->Position - from);
			const float speed = Length(projectile.Velocity);
			next.Velocity = direction * speed;
			next.Lifetime = ChainReach(projectile) / std::max(speed, 1e-3f);
			world.SpawnProjectileCopy(next, from + direction * 0.3f, owner);
		}

		void Jolt(World& world, Entity target, float seconds)
		{
			EntityRegistry& entities = world.GetEntities();
			if (Enemy* enemy = entities.TryGet<Enemy>(target); enemy && !entities.Has<Boss>(target))
				enemy->Stun = std::max(enemy->Stun, seconds);
			else if (PlayerController* controller = entities.TryGet<PlayerController>(target); controller && controller->State.Alive && controller->State.StunGuard <= 0.0f && !IsWarded(controller->State))
			{
				controller->State.Stun = std::max(controller->State.Stun, seconds);
				controller->State.StunGuard = controller->State.Stun + PvpStunGuard;
				controller->State.CastSlot = -1;
				controller->State.CastTimer = 0.0f;
			}
		}

		bool StormJump(World& world, const std::vector<Target>& targets, const PendingStrike& strike, Vec2& center, const HitInfo& base, std::vector<Entity>& struck, float power);

		void StormJumps(World& world, const std::vector<Target>& targets, const PendingStrike& strike, Vec2 center, const HitInfo& base, std::vector<Entity>& struck, uint32_t jumps, float fade)
		{
			float power = 1.0f;
			for (uint32_t i = 0; i < jumps; i++, power *= fade)
				if (!StormJump(world, targets, strike, center, base, struck, power))
					return;
		}

		bool StormJump(World& world, const std::vector<Target>& targets, const PendingStrike& strike, Vec2& center, const HitInfo& base, std::vector<Entity>& struck, float power)
		{
			const AbilityDef& jump = GetAbility(AbilityId::StormJump);
			const float scale = strike.Push / std::max(GetAbility(AbilityId::StormStrike).Push, 1e-3f) * power;
			const Target* best = nullptr;
			float bestDistance = jump.Range * jump.Range;
			for (const Target& target : targets)
			{
				const float distance = LengthSquared(target.Position - center);
				if (distance >= bestDistance || !IsHostile(world, strike.Side, strike.Owner, target) || std::find(struck.begin(), struck.end(), target.Handle) != struck.end() || !HasLineOfFire(world.GetLevel(), center, target.Position))
					continue;
				best = &target;
				bestDistance = distance;
			}
			if (!best)
				return false;
			HitInfo hit = base;
			hit.Ability = uint8_t(AbilityId::StormJump);
			hit.Damage = std::max(1, int32_t(std::lround(float(base.Damage) * float(jump.BrawlDamage) / float(std::max(GetAbility(AbilityId::StormStrike).BrawlDamage, 1)) * power)));
			hit.Push = jump.Push * scale;
			hit.Mode = PushMode::Along;
			hit.PushDirection = best->Position - center;
			DealDamage(world, best->Handle, hit);
			struck.push_back(best->Handle);
			world.SpawnEffect(AbilityId::StormJump, best->Position, AngleOf(best->Position - center), strike.Owner, 0, std::sqrt(bestDistance));
			center = best->Position;
			return true;
		}

		template <typename AlreadyHit>
		void Seek(const World& world, const std::vector<Target>& targets, Projectile& projectile, Vec2 position, uint32_t owner, const AlreadyHit& alreadyHit, float dt)
		{
			const float speed = Length(projectile.Velocity);
			if (speed <= 0.0f)
				return;
			const Vec2 heading = projectile.Velocity / speed;
			const Target* best = nullptr;
			float bestDistance = SeekRange * SeekRange;
			for (const Target& target : targets)
			{
				const Vec2 offset = target.Position - position;
				const float distance = LengthSquared(offset);
				if (distance >= bestDistance || Dot(offset, heading) <= 0.0f || !IsHostile(world, projectile.Side, owner, target) || alreadyHit(target.Handle))
					continue;
				best = &target;
				bestDistance = distance;
			}
			if (!best)
				return;
			const float current = AngleOf(heading);
			const float turn = std::clamp(AngleBetween(current, AngleOf(best->Position - position)), -SeekTurnRate * dt, SeekTurnRate * dt);
			projectile.Velocity = FromAngle(current + turn) * speed;
		}

		template <typename AlreadyHit>
		void Hunt(const World& world, const std::vector<Target>& targets, Projectile& projectile, Vec2 position, uint32_t owner, const AlreadyHit& alreadyHit, float dt)
		{
			projectile.Arming -= dt;
			if (projectile.Arming <= 0.0f && projectile.HitCount > 0)
			{
				projectile.Hits = {};
				projectile.HitCount = 0;
			}
			const float speed = Length(projectile.Velocity);
			if (speed <= 0.0f)
				return;
			const Target* best = nullptr;
			float bestDistance = HuntRange * HuntRange;
			for (const Target& target : targets)
			{
				const float distance = LengthSquared(target.Position - position);
				if (distance >= bestDistance || !IsHostile(world, projectile.Side, owner, target) || alreadyHit(target.Handle))
					continue;
				best = &target;
				bestDistance = distance;
			}
			if (!best)
				return;
			const float current = AngleOf(projectile.Velocity);
			const float turn = std::clamp(AngleBetween(current, AngleOf(best->Position - position)), -HuntTurnRate * dt, HuntTurnRate * dt);
			projectile.Velocity = FromAngle(current + turn) * speed;
		}

		void Split(World& world, const Projectile& projectile, Vec2 position, uint32_t owner)
		{
			const float speed = Length(projectile.Velocity);
			if (speed <= 0.0f)
				return;
			const float heading = AngleOf(projectile.Velocity);
			for (uint32_t i = 0; i < SplitShards; i++)
			{
				Projectile shard = projectile;
				shard.Velocity = FromAngle(heading + SplitSpread * (float(i) - float(SplitShards - 1) * 0.5f)) * speed;
				shard.Lifetime = SplitRange / speed;
				shard.Push = projectile.Push * SplitPushScale;
				shard.Damage = ScaleDamage(projectile.Damage, SplitPushScale);
				shard.Radius = projectile.Radius * SplitRadiusScale;
				shard.Perks = 0;
				shard.Hits = {};
				shard.HitCount = 0;
				shard.Rewind = 0.0f;
				world.SpawnProjectileCopy(shard, position, owner, SplitRadiusScale);
			}
		}

		void Shatter(World& world, const Projectile& projectile, Vec2 position, uint32_t owner, Entity struck, bool blocked)
		{
			const float speed = Length(projectile.Velocity);
			if (speed <= 0.0f)
				return;
			const float heading = AngleOf(projectile.Velocity) + (blocked ? Pi : 0.0f);
			const Vec2 origin = blocked ? position - projectile.Velocity * (0.25f / speed) : position;
			for (uint32_t i = 0; i < SplitShards; i++)
			{
				Projectile shard = projectile;
				shard.Velocity = FromAngle(heading + HuntSpread * (float(i) - float(SplitShards - 1) * 0.5f)) * speed;
				shard.Lifetime = HuntSeconds;
				shard.Span = shard.Lifetime;
				shard.Push = projectile.Push * RuneSplitShare;
				shard.Damage = std::max(1, ScaleDamage(projectile.Damage, RuneSplitShare));
				shard.Radius = projectile.Radius * SplitRadiusScale;
				shard.ImpactRadius = projectile.ImpactRadius * 0.6f;
				shard.Perks = 0;
				shard.Hunts = true;
				shard.Arming = HuntArming;
				shard.Runes = projectile.Runes & (TriggerRunes | RuneBit(RuneId::Homing));
				shard.Pierce = 0;
				shard.Chain = 0;
				shard.Bounces = 0;
				shard.Hits = {};
				shard.HitCount = 0;
				if (struck.IsValid())
					shard.Hits[shard.HitCount++] = struck;
				shard.Rewind = 0.0f;
				world.SpawnProjectileCopy(shard, origin, owner, SplitRadiusScale);
			}
		}

		bool Rebound(const Level& level, Projectile& projectile, Vec2 start, Vec2 end, float travel)
		{
			const Vec2 step = end - start;
			const Vec2 from = Lerp(start, end, std::max(travel - 0.1f, 0.0f));
			float floor = projectile.Floor;
			const bool wallX = CastSegment(level, from, from + Vec2(step.x, 0.0f), Block::Projectiles, &floor) < 1.0f;
			floor = projectile.Floor;
			const bool wallY = CastSegment(level, from, from + Vec2(0.0f, step.y), Block::Projectiles, &floor) < 1.0f;
			if (wallX || !wallY)
				projectile.Velocity.x = -projectile.Velocity.x;
			if (wallY || !wallX)
				projectile.Velocity.y = -projectile.Velocity.y;
			projectile.Bounces--;
			projectile.Lifetime = std::max(projectile.Lifetime, projectile.Span * 0.6f);
			projectile.HitCount = 0;
			return true;
		}

		bool SnuffAshling(World& world, Entity target, Ashling& ashling, uint32_t attacker, uint8_t ability, bool killed)
		{
			if (ashling.Mode == AshlingMode::Dying)
				return false;
			EntityRegistry& entities = world.GetEntities();
			ashling.Mode = AshlingMode::Dying;
			ashling.Timer = AshlingDyingSeconds;
			ashling.Killed = killed;
			if (Health* health = entities.TryGet<Health>(target))
				health->Current = 0;
			if (Replicated* replicated = entities.TryGet<Replicated>(target))
			{
				replicated->Variant = uint8_t(AshlingMode::Dying);
				if (const Transform* transform = entities.TryGet<Transform>(target); transform && killed)
					world.RecordHit({ .Target = replicated->NetId, .Position = transform->Position, .Damages = Element::Fire, .Attacker = attacker, .Ability = ability, .Killed = true });
			}
			world.MarkTargetsMoved();
			return true;
		}

		bool HurtAshling(World& world, Entity target, Ashling& ashling, int32_t amount, bool area, uint32_t attacker, uint8_t ability)
		{
			if (ashling.Mode == AshlingMode::Dying)
				return false;
			amount = std::max(amount, 1);
			if (area)
				amount = std::max(1, int32_t(std::lround(float(amount) * AshlingAreaTaken)));
			Health* health = world.GetEntities().TryGet<Health>(target);
			if (!health || health->Current <= amount)
				return SnuffAshling(world, target, ashling, attacker, ability, true);
			health->Current -= amount;
			return true;
		}

		void FeedAshlings(World& world, const HitInfo& hit, Vec2 center, float radius)
		{
			if (hit.Damages != Element::Fire || hit.Attacker >= MaxPlayers || CreditOf(AbilityId(hit.Ability)) == AbilityId::Ashlings)
				return;
			EntityRegistry& entities = world.GetEntities();
			const float reach = std::max(radius + AshlingRadius, AshlingFeedReach);
			entities.Each<Ashling>([&](Entity entity, Ashling& ashling)
			{
				if (ashling.Owner != hit.Attacker || ashling.Mode == AshlingMode::Dying)
					return;
				const Transform* transform = entities.TryGet<Transform>(entity);
				Health* health = entities.TryGet<Health>(entity);
				if (!transform || !health || LengthSquared(transform->Position - center) > reach * reach)
					return;
				health->Current = std::min(health->Max, health->Current + AshlingFeedHeal);
				ashling.Rest = 0.0f;
			});
		}

		void RallyAshlings(World& world, uint32_t owner, Entity prey, Vec2 from, bool retaliate)
		{
			EntityRegistry& entities = world.GetEntities();
			const Transform* body = entities.TryGet<Transform>(prey);
			if (owner >= MaxPlayers || !body || LengthSquared(body->Position - from) > AshlingAggroRange * AshlingAggroRange)
				return;
			uint32_t rank = 0;
			entities.Each<Ashling>([&](Entity, Ashling& ashling)
			{
				if (ashling.Owner != owner || ashling.Mode == AshlingMode::Dying)
					return;
				const bool hunting = ashling.Mode == AshlingMode::Hunt || ashling.Mode == AshlingMode::Windup || ashling.Mode == AshlingMode::Pounce;
				if (hunting && ashling.Prey == prey)
				{
					ashling.Chase = std::max(ashling.Chase, AshlingFocusSeconds);
					return;
				}
				if (ashling.Ordered || (retaliate && hunting))
					return;
				ashling.Prey = prey;
				ashling.Chase = AshlingFocusSeconds;
				if (ashling.Mode == AshlingMode::Pounce)
				{
					ashling.Queued = AshlingMode::Hunt;
					return;
				}
				if (ashling.Mode == AshlingMode::Rise)
					return;
				ashling.Mode = AshlingMode::Hunt;
				ashling.Wait = std::min(ashling.Wait, 0.06f * float(rank++));
				ashling.Stuck = 0.0f;
			});
		}

		void RouseAshlings(World& world, Entity target, const HitInfo& hit)
		{
			EntityRegistry& entities = world.GetEntities();
			if (hit.Attacker >= MaxPlayers || entities.Has<Ashling>(target) || !hit.Source.IsValid() || hit.Source == target)
				return;
			const Transform* victim = entities.TryGet<Transform>(target);
			const Transform* caster = entities.TryGet<Transform>(hit.Source);
			if (!victim || !caster)
				return;
			if (CreditOf(AbilityId(hit.Ability)) != AbilityId::Ashlings)
				RallyAshlings(world, hit.Attacker, target, caster->Position, false);
			if (const PlayerController* struck = entities.TryGet<PlayerController>(target); struck && struck->PlayerId != hit.Attacker && entities.Has<PlayerController>(hit.Source))
				RallyAshlings(world, struck->PlayerId, hit.Source, victim->Position, true);
		}
	}

	bool ApplyDamage(World& world, Entity target, const DamageEvent& damage)
	{
		EntityRegistry& entities = world.GetEntities();
		Health* health = entities.TryGet<Health>(target);
		PlayerController* controller = entities.TryGet<PlayerController>(target);
		if (!health || damage.Amount <= 0)
			return false;
		if (Ashling* ashling = entities.TryGet<Ashling>(target))
			return HurtAshling(world, target, *ashling, damage.Amount, true, damage.Attacker, damage.Ability);
		if (damage.Unmitigated && controller ? !controller->State.Alive || health->IsDead() : !IsVulnerable(entities, target, *health))
			return false;
		int32_t amount = damage.Amount;
		if (controller && !damage.Unmitigated && IsWarded(controller->State) && !controller->State.IsFalling())
		{
			const Transform* body = entities.TryGet<Transform>(target);
			float share = 0.0f;
			if (Soak(world, target, *controller, float(amount), body ? body->Position : Vec2{}, damage.Damages, damage.Attacker, share) == GuardOutcome::Held)
				return true;
			amount = std::max(1, int32_t(std::lround(float(amount) * share)));
		}
		if (controller && !damage.Unmitigated)
			amount = std::max(1, int32_t(std::lround(float(amount) * DamageTakenScale(controller->Traits, damage.Damages, damage.Pvp ? PvpMaxArmorReduction : MaxArmorReduction))));
		if (controller && damage.Pvp)
			amount = std::min(amount, std::max(1, int32_t(float(controller->Traits.MaxHealth) * PvpMaxHitFraction)));
		int32_t absorbed = 0;
		if (controller && world.IsPvp())
		{
			amount = world.ShapeBrawlDamage(controller->State, controller->PlayerId, damage.Attacker, damage.Ability, damage.Unmitigated, controller->State.Chill > 0.0f || controller->State.Rime > 0.0f, amount, absorbed);
			if (amount <= 0)
			{
				const Transform* body = entities.TryGet<Transform>(target);
				const Replicated* replicated = entities.TryGet<Replicated>(target);
				if (body && replicated)
					world.RecordHit({ .Target = replicated->NetId, .Position = body->Position, .Damage = 0, .OnPlayer = true, .Guarded = true });
				return true;
			}
		}
		if (world.IsShardfall())
		{
			if (controller)
			{
				amount = world.ShapeRunTaken(target, *controller, damage.Unmitigated, amount);
				if (amount <= 0)
					return true;
			}
			else if (Enemy* struck = entities.TryGet<Enemy>(target); struck && damage.Attacker < MaxPlayers)
			{
				amount = ShieldEnemy(world, target, *struck, world.ShapeRunDealt(target, *struck, damage.Attacker, damage.Ability, amount), damage.Damages, damage.Attacker, damage.Ability);
				if (amount <= 0)
					return true;
			}
		}
		if (const Enemy* shielded = entities.TryGet<Enemy>(target); shielded && shielded->Shielded)
			amount = std::max(1, int32_t(std::lround(float(amount) * ShieldScale)));
		if (controller && damage.Attacker != NoPlayer && damage.Attacker != controller->PlayerId)
		{
			controller->LastAttacker = damage.Attacker;
			controller->LastAttackAge = 0.0f;
			controller->LastAbility = uint8_t(CreditOf(AbilityId(damage.Ability)));
		}
		const Transform* transform = entities.TryGet<Transform>(target);
		const Replicated* replicated = entities.TryGet<Replicated>(target);
		if (transform && replicated)
			world.RecordHit({ .Target = replicated->NetId, .Position = transform->Position, .Damage = uint16_t(std::min(amount, 65535)), .Critical = damage.Critical, .OnPlayer = controller != nullptr, .Damages = damage.Damages, .Attacker = damage.Attacker, .Ability = damage.Ability, .Killed = entities.Has<Enemy>(target) && amount >= health->Current, .Absorbed = uint16_t(std::min(absorbed, 65535)) });
		if (controller)
			world.RecordDamage(controller->PlayerId, damage.Attacker, std::min(amount, std::max(health->Current, 0)), damage.Ability);

		const int32_t dealt = std::min(amount, std::max(health->Current, 0));
		if (!controller)
			world.NoteRunDamage(damage.Attacker, damage.Ability, dealt);
		health->Current -= amount;
		if (!controller && damage.Attacker < MaxPlayers)
			world.AfterRunDamage(target, damage, dealt, health->Current <= 0);
		if (controller && world.IsShardfall() && world.GetSettings().Run.Immortal)
			health->Current = std::max(health->Current, 1);
		if (controller && world.IsPvp())
			world.AfterBrawlDamage(target, controller->PlayerId, damage.Attacker, damage.Ability, amount);
		if (Dummy* dummy = entities.TryGet<Dummy>(target))
		{
			dummy->SinceHurt = 0.0f;
			dummy->LastAttacker = damage.Attacker;
			health->Current = std::max(health->Current, 0);
			return true;
		}
		if (Enemy* enemy = entities.TryGet<Enemy>(target); enemy && !enemy->Awake)
		{
			enemy->Awake = true;
			world.WakePack(enemy->Pack);
		}
		if (health->Current > 0)
			return true;
		health->Current = 0;
		if (controller)
		{
			world.KillPlayer(target, damage.Attacker, damage.Ability);
			return true;
		}
		const uint32_t attacker = damage.Attacker;
		const Enemy* found = entities.TryGet<Enemy>(target);
		world.Emit({ WorldEventType::EnemyKilled, attacker, uint8_t(found ? found->Type : EntityKind::Chaser) });
		if (const EnemyDef* def = found ? FindEnemyDef(found->Type) : nullptr; def && transform)
		{
			const Enemy enemy = *found;
			const Vec2 position = transform->Position;
			world.OnEnemyKilled(target, enemy, position, attacker);
		}
		world.QueueDestroy(target);
		return true;
	}

	bool DealDamage(World& world, Entity target, const HitInfo& struck)
	{
		EntityRegistry& entities = world.GetEntities();
		if (Ashling* ashling = entities.TryGet<Ashling>(target))
			return HurtAshling(world, target, *ashling, struck.Damage, struck.Area, struck.Attacker, struck.Ability);
		RouseAshlings(world, target, struck);
		if (const PlayerController* dodger = entities.TryGet<PlayerController>(target); dodger && dodger->State.Invulnerable > 0.0f && world.IsShardfall())
			return false;
		const bool pvp = struck.Attacker != NoPlayer && world.IsPvp() && entities.Has<PlayerController>(target);
		const bool critical = struck.CritChance > 0.0f && world.GetRandom().Float() < struck.CritChance;
		const float crit = critical ? struck.CritMultiplier : 1.0f;
		int32_t damage = StruckDamage(world, target, struck, crit);
		HitInfo hit = struck;
		if (Ward(world, target, struck, damage, hit) == GuardOutcome::Held)
			return true;
		const HitInfo warded = hit;
		if (Guard(world, target, warded, damage, hit) == GuardOutcome::Held)
			return true;
		if (const PlayerController* crystal = entities.TryGet<PlayerController>(target); crystal && crystal->State.Alive && crystal->State.Invulnerable <= 0.0f && hit.Attacker != NoPlayer && hit.Attacker != crystal->PlayerId && world.BreakCrystalWard(target, crystal->PlayerId))
			return true;
		if (const PlayerController* victim = entities.TryGet<PlayerController>(target); victim && victim->State.Alive && victim->State.Invulnerable <= 0.0f)
			world.NoteBlow(victim->PlayerId, hit.Attacker, hit.Ability, hit.Returned);
		if (damage <= 0)
		{
			if (!ApplyKnockback(world, target, hit, true))
				return false;
		}
		else if (!ApplyDamage(world, target, { .Amount = damage, .Attacker = hit.Attacker, .Damages = hit.Damages, .Ability = hit.Ability, .Critical = critical, .Pvp = pvp, .Runes = hit.Runes, .Depth = hit.Depth }))
			return false;
		else
			ApplyKnockback(world, target, hit, false);
		if (Enemy* enemy = entities.TryGet<Enemy>(target))
		{
			const bool boss = entities.Has<Boss>(target);
			enemy->Chill = std::max(enemy->Chill, hit.Chill * (boss ? BossChillScale : 1.0f) * world.RunChillScale(hit.Attacker));
			enemy->Rime = std::max(enemy->Rime, hit.Rime);
			if (hit.Stun > 0.0f && !boss && enemy->Heart <= 0.0f)
			{
				enemy->Stun = std::max(enemy->Stun, hit.Stun);
				enemy->Windup = 0.0f;
			}
			StrikeFighter(world, target, *enemy, hit, damage);
		}
		else if (PlayerController* controller = entities.TryGet<PlayerController>(target); controller && controller->State.Alive)
		{
			PlayerState& state = controller->State;
			state.Rime = std::max(state.Rime, hit.Rime);
			if (hit.Chill > 0.0f)
				state.Chill = std::max(state.Chill, PvpChillDuration(hit.Chill) * (world.IsPvp() && world.GetMatch().HasPlayerCard(hit.Attacker, CardId::Brittle) ? BrittleChill : 1.0f));
			if (hit.Attacker != NoPlayer && hit.Attacker != controller->PlayerId)
				world.NoteSpellHit(hit.Attacker, hit.Ability);
			if (damage > 0 && world.IsShardfall())
				FeedVampire(world, hit.Source);
			if (hit.Slick)
				state.Slick = std::max(state.Slick, BlackIceSeconds);
			if (hit.Static)
			{
				state.DodgeCooldown = std::max(state.DodgeCooldown, StaticSeconds);
				state.Static = StaticSeconds;
			}
			if (hit.Area && hit.Attacker != NoPlayer && hit.Attacker != controller->PlayerId && world.IsPvp() && world.GetMatch().HasPlayerCard(hit.Attacker, CardId::ResonantGround) && Quakes(AbilityId(hit.Ability)))
				state.Quake = QuakeSeconds;
			if (hit.Stun > 0.0f && state.StunGuard <= 0.0f)
			{
				state.Stun = PvpStunDuration(hit.Stun);
				state.StunGuard = state.Stun + PvpStunGuard;
				state.CastSlot = -1;
				state.CastTimer = 0.0f;
			}
		}
		if (hit.LifeSteal > 0.0f)
		{
			Health* health = entities.TryGet<Health>(hit.Source);
			const PlayerController* controller = entities.TryGet<PlayerController>(hit.Source);
			if (health && controller && controller->State.Alive)
				health->Current = std::min(health->Max, health->Current + std::max(1, ScaleDamage(damage, hit.LifeSteal * (pvp ? PvpLifeStealScale : 1.0f))));
		}
		return true;
	}

	uint32_t StrikeCircle(World& world, Vec2 center, float radius, const HitInfo& struck, Team side, float rewind, std::span<const Entity> spared)
	{
		HitInfo hit = struck;
		hit.Area = true;
		uint32_t struckCount = 0;
		for (const Target& target : CollectTargets(world, center, radius))
		{
			Vec2 position;
			if (!IsHostile(world, side, hit.Attacker, target) || std::find(spared.begin(), spared.end(), target.Handle) != spared.end() || !TargetPosition(world, target, rewind, position))
				continue;
			if (LengthSquared(position - center) > (radius + target.Radius) * (radius + target.Radius))
				continue;
			if (HasLineOfFire(world.GetLevel(), center, position) && DealDamage(world, target.Handle, hit) && target.PlayerId != NoPlayer)
				struckCount++;
		}
		FeedAshlings(world, hit, center, radius);
		return struckCount;
	}

	void StrikeArea(World& world, const AbilityDef& ability, int32_t damage, const AbilityContext& context)
	{
		const bool nova = ability.Kind == AbilityKind::Nova;
		const bool line = !nova && ability.Shape == StrikeShape::Line;
		const float facing = AngleOf(context.Direction);
		const Vec2 axis = FromAngle(facing);
		const float reach = ability.Reach * context.AreaScale;
		const float halfWidth = ability.Width * context.AreaScale * 0.5f;
		HitInfo hit = MakeHit(damage, ability, context);
		hit.Area = ability.Kind != AbilityKind::Melee;
		hit.Slick = ability.Id == AbilityId::GlacialEruption && HasCard(context.Cards, CardId::BlackFrost);
		if (ability.Id == AbilityId::GlacialNova && HasCard(context.Cards, CardId::DeepFreeze))
			hit.Stun = std::max(hit.Stun, DeepFreezeSeconds / PvpStunScale);
		const bool sword = CreditOf(ability.Id) == AbilityId::CrystalSword;
		bool blocked = false;
		for (const Target& target : CollectTargets(world, context.Origin, reach))
		{
			Vec2 position;
			if (!IsHostile(world, context.Side, context.Owner, target) || !TargetPosition(world, target, context.Rewind, position))
				continue;
			const Vec2 offset = position - context.Origin;
			const float distance = Length(offset);
			if (distance > reach + target.Radius)
				continue;
			if (line)
			{
				const float along = Dot(offset, axis);
				if (along < -target.Radius || std::abs(Dot(offset, Perpendicular(axis))) > halfWidth + target.Radius)
					continue;
			}
			else if (!nova && distance > target.Radius + 0.2f && std::abs(AngleBetween(facing, AngleOf(offset))) > ability.HalfArc)
				continue;
			if (!HasLineOfFire(world.GetLevel(), context.Origin, position))
				continue;
			if (const PlayerController* victim = sword ? world.GetEntities().TryGet<PlayerController>(target.Handle) : nullptr)
				blocked = blocked || IsWarded(victim->State) || (IsGuarding(victim->State, victim->Traits) && std::abs(AngleBetween(target.Facing, AngleOf(context.Origin - position))) <= target.GuardArc);
			DealDamage(world, target.Handle, hit);
		}
		if (hit.Area)
			FeedAshlings(world, hit, context.Origin, reach);
		if (blocked)
			if (PlayerController* caster = world.GetEntities().TryGet<PlayerController>(context.Source))
				BreakSwordCombo(caster->State, caster->Traits);
	}

	namespace
	{
		void ShatterThrow(World& world, const Projectile& projectile, Vec2 position, uint32_t owner, uint16_t tag)
		{
			const AbilityDef& shatter = GetAbility(AbilityId::SwordShatter);
			if ((projectile.Perks & PerkShatter) == 0)
			{
				world.SpawnEffect(AbilityId::SwordShatter, position, AngleOf(projectile.Velocity), owner, tag, 1.0f);
				return;
			}
			AbilityContext shards;
			shards.Side = projectile.Side;
			shards.Owner = owner;
			shards.Source = projectile.Source;
			shards.PvpScale = projectile.PvpScale;
			world.SpawnCardStrike(AbilityId::SwordShatter, position, AngleOf(projectile.Velocity), 0.0f, shatter.ImpactRadius, shatter.Push, 0, false, shards);
		}
	}

	void UpdateProjectiles(World& world, float tick)
	{
		EntityRegistry& entities = world.GetEntities();
		const ChronoStatus& chrono = world.GetChrono();
		const std::vector<Target> targets = CollectTargets(entities, world.IsShardfall());
		thread_local TargetSweep sweep;
		sweep.Build(world, targets);
		struct Contact
		{
			Entity Handle;
			float Parameter = 0.0f;
			bool Guarded = false;
			bool Warded = false;
			bool Mirrored = false;
		};
		std::vector<Contact> contacts;
		struct Burst
		{
			Projectile Source;
			Vec2 Position;
			uint32_t Owner = NoPlayer;
			bool Rune = false;
			Entity Struck;
			bool Blocked = false;
		};
		std::vector<Burst> bursts;

		struct Parry
		{
			Vec2 Center;
			float Facing = 0.0f;
			float Reach = 0.0f;
			uint32_t Owner = NoPlayer;
			float Arc = RiposteArc;
		};
		std::vector<Parry> parries;
		entities.Each<Projectile>([&](Entity, Projectile& blade)
		{
			const Transform* home = blade.Hold == HoldOrbit ? entities.TryGet<Transform>(blade.Source) : nullptr;
			const PlayerController* caster = home ? entities.TryGet<PlayerController>(blade.Source) : nullptr;
			if (caster && std::none_of(parries.begin(), parries.end(), [&](const Parry& parry) { return parry.Owner == caster->PlayerId; }))
				parries.push_back({ home->Position, 0.0f, GlassHaloRadius + 0.2f, caster->PlayerId, Pi });
		});
		entities.Each<PlayerController>([&](Entity player, PlayerController& controller)
		{
			const Transform* place = entities.TryGet<Transform>(player);
			const PlayerState& state = controller.State;
			if (!place || !state.Alive || state.CastSlot < 0 || state.CastTimer > RiposteWindow || controller.Traits.Skills[size_t(state.CastSlot)].Ability != AbilityId::CrystalSword || !HasCard(world.GetCards(controller.PlayerId), CardId::Riposte))
				return;
			parries.push_back({ place->Position, place->Facing, RiposteReach * controller.Traits.Skills[size_t(state.CastSlot)].AreaScale, controller.PlayerId });
		});
		std::vector<BodyCircle> walls;
		world.CollectWalls(walls);
		entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
		{
			Transform* transform = entities.TryGet<Transform>(entity);
			if (!transform)
				return;
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			const uint32_t owner = replicated ? replicated->Owner : NoPlayer;
			const uint16_t tag = replicated ? replicated->Tag : 0;
			const float dt = tick * chrono.ShotScale(owner) * HorizonShotScale(world.HorizonScale(transform->Position, owner));
			if (dt <= 0.0f)
				return;
			const auto alreadyHit = [&](Entity target)
			{
				return std::find(projectile.Hits.begin(), projectile.Hits.begin() + projectile.HitCount, target) != projectile.Hits.begin() + projectile.HitCount;
			};
			if (projectile.Hold == HoldParked)
			{
				projectile.Lifetime -= dt;
				if (projectile.Lifetime <= 0.0f)
					world.QueueDestroy(entity);
				return;
			}
			if (projectile.Hold == HoldOrbit)
			{
				const Transform* home = entities.TryGet<Transform>(projectile.Source);
				if (!home)
				{
					world.QueueDestroy(entity);
					return;
				}
				projectile.HoldAngle += GlassHaloSpin * dt;
				projectile.HoldTimer -= dt;
				transform->Position = home->Position + FromAngle(projectile.HoldAngle) * GlassHaloRadius;
				transform->Facing = projectile.HoldAngle + Pi * 0.5f;
				if (projectile.HoldTimer > 0.0f)
					return;
				const Vec2 aim = world.GetCursor(owner) - transform->Position;
				projectile.Velocity = (LengthSquared(aim) > 0.01f ? Normalize(aim) : FromAngle(projectile.HoldAngle)) * Length(projectile.Velocity);
				projectile.Hold = HoldNone;
				projectile.Lifetime = projectile.Span;
				projectile.Floor = LaunchFloor(world.GetLevel(), transform->Position, projectile.Floor);
				transform->Facing = AngleOf(projectile.Velocity);
				return;
			}
			if (projectile.Perks & PerkHome)
			{
				const Transform* home = entities.TryGet<Transform>(projectile.Source);
				const PlayerController* caster = entities.TryGet<PlayerController>(projectile.Source);
				const float speed = Length(projectile.Velocity);
				if (!home || !caster || !caster->State.Alive)
				{
					world.QueueDestroy(entity);
					return;
				}
				const Vec2 to = home->Position - transform->Position;
				const float arrive = std::max(speed * dt, 0.45f);
				if (LengthSquared(to) <= arrive * arrive)
				{
					if (projectile.Ability == uint8_t(AbilityId::ArcLightning))
						Relaunch(world, sweep.Pick(targets, home->Position, ChainReach(projectile)), projectile, home->Position, owner);
					world.QueueDestroy(entity);
					return;
				}
				projectile.Velocity = Normalize(to) * speed;
				projectile.Lifetime = std::max(projectile.Lifetime, 0.5f);
			}
			if (projectile.Hunts)
				Hunt(world, sweep.Pick(targets, transform->Position, HuntRange), projectile, transform->Position, owner, alreadyHit, dt);
			else if (projectile.Perks & PerkSeek)
				Seek(world, sweep.Pick(targets, transform->Position, SeekRange), projectile, transform->Position, owner, alreadyHit, dt);
			if (projectile.Turn != 0.0f)
				projectile.Velocity = Rotate(projectile.Velocity, FromAngle(projectile.Turn * dt * 0.5f));
			const Vec2 start = transform->Position;
			const Vec2 end = start + projectile.Velocity * dt;
			if (projectile.Turn != 0.0f)
				projectile.Velocity = Rotate(projectile.Velocity, FromAngle(projectile.Turn * dt * 0.5f));
			float travel = CastSegment(world.GetLevel(), start, end, Block::Projectiles, &projectile.Floor);
			const float barrier = walls.empty() ? 1.0f : CastBodies(start, end, projectile.Radius, walls);
			const bool barred = barrier < travel;
			travel = std::min(travel, barrier);
			const Vec2 reached = Lerp(start, end, travel);
			transform->Position = reached;
			transform->Facing = AngleOf(projectile.Velocity);
			const bool walled = travel < 1.0f;
			const bool clear = !walled || (!barred && projectile.Bounces > 0 && Rebound(world.GetLevel(), projectile, start, end, travel));
			projectile.Lifetime -= dt;
			bool parried = false;
			for (const Parry& parry : parries)
			{
				float parameter = 0.0f;
				if (parry.Owner == owner || (projectile.Side == Team::Players && !world.AreRivals(owner, parry.Owner)) || !SegmentTouchesCircle(start, reached, parry.Center, parry.Reach + projectile.Radius, parameter))
					continue;
				const Vec2 point = Lerp(start, reached, parameter);
				if (std::abs(AngleBetween(parry.Facing, AngleOf(point - parry.Center))) > parry.Arc)
					continue;
				world.SpawnEffect(AbilityId::SwordShatter, point, AngleOf(projectile.Velocity), parry.Owner, 0, 0.3f);
				world.QueueDestroy(entity);
				parried = true;
				break;
			}
			if (parried)
				return;
			if (projectile.Field > 0.0f)
				Grind(world, projectile, reached, owner, dt);
			if (projectile.Perks & PerkTrail)
				for (projectile.TrailBank += dt; projectile.TrailBank >= VioletTrailStep; projectile.TrailBank -= VioletTrailStep)
					SpawnFlame(world, projectile, reached, owner);
			const bool passive = (projectile.Perks & PerkBall) != 0 || ((projectile.Perks & PerkHome) != 0 && projectile.Ability == uint8_t(AbilityId::ArcLightning));

			contacts.clear();
			const Vec2 low = { std::min(start.x, reached.x) - projectile.Radius, std::min(start.y, reached.y) - projectile.Radius };
			const Vec2 high = { std::max(start.x, reached.x) + projectile.Radius, std::max(start.y, reached.y) + projectile.Radius };
			for (const uint32_t index : sweep.Near(low, high))
			{
				const Target& target = targets[index];
				Vec2 position;
				float parameter = 0.0f;
				if (passive || !IsHostile(world, projectile.Side, owner, target) || alreadyHit(target.Handle) || !TargetPosition(world, target, projectile.Rewind, position))
					continue;
				if (target.Mirrored && SegmentTouchesCircle(start, reached, position, target.Radius + projectile.Radius, parameter))
					contacts.push_back({ target.Handle, parameter, false, false, true });
				else if (target.Warded && SegmentTouchesCircle(start, reached, position, std::max(target.Radius, DiamondWardReach) + projectile.Radius, parameter))
					contacts.push_back({ target.Handle, parameter, false, true });
				else if (target.Guarded && GuardContact(start, reached, position, target.Facing, projectile.Radius, parameter, target.GuardArc))
					contacts.push_back({ target.Handle, parameter, true });
				else if (SegmentTouchesCircle(start, reached, position, target.Radius + projectile.Radius, parameter))
					contacts.push_back({ target.Handle, parameter });
			}
			std::sort(contacts.begin(), contacts.end(), [](const Contact& a, const Contact& b) { return a.Parameter < b.Parameter; });

			const HitInfo hit = MakeHit(projectile, owner);
			bool spent = false;
			bool reflected = false;
			Vec2 last = reached;
			Entity victim;
			for (const Contact& contact : contacts)
			{
				const Vec2 point = Lerp(start, reached, contact.Parameter);
				HitInfo struck = hit;
				struck.AtGuard = contact.Guarded;
				struck.AtWard = contact.Warded;
				struck.GuardPoint = point;
				if (contact.Warded && Reflect(world, entity, projectile, *transform, contact.Handle, point, struck))
				{
					reflected = true;
					break;
				}
				if (contact.Guarded && PerfectBlock(world, entity, projectile, *transform, contact.Handle, point, struck))
				{
					reflected = true;
					break;
				}
				if (contact.Mirrored && MirrorProjectile(world, entity, projectile, *transform, contact.Handle, point))
				{
					reflected = true;
					break;
				}
				if (projectile.ImpactRadius > 0.0f)
				{
					Explode(world, projectile, point, owner, tag);
					spent = true;
					last = point;
					victim = contact.Handle;
					break;
				}
				const std::optional<Vec2> spot = contact.Guarded || contact.Warded ? std::nullopt : PinTarget(world, contact.Handle, projectile, struck);
				if (!DealDamage(world, contact.Handle, struck))
					continue;
				if (projectile.Side == Team::Players)
					world.GetStats().PlayerProjectileHits++;
				if (contact.Guarded || contact.Warded)
				{
					if (projectile.HitCount < projectile.Hits.size())
						projectile.Hits[projectile.HitCount++] = contact.Handle;
					spent = true;
					last = point;
					break;
				}
				if (projectile.Chain > 0 && Chain(world, sweep.Pick(targets, point, ChainReach(projectile)), projectile, contact.Handle, point, owner))
				{
					spent = true;
					break;
				}
				if (projectile.Chain > 0 && (projectile.Perks & PerkGrounded) && Ground(world, projectile, point, owner))
				{
					spent = true;
					break;
				}
				if (projectile.Perks & PerkJolt)
					Jolt(world, contact.Handle, FinalJoltSeconds);
				if (projectile.HitCount < projectile.Hits.size())
					projectile.Hits[projectile.HitCount++] = contact.Handle;
				const bool pinned = spot && Pin(world, contact.Handle, projectile, *spot, owner, tag);
				if (pinned || projectile.Pierce == 0)
				{
					spent = true;
					last = pinned ? *spot : point;
					victim = contact.Handle;
					break;
				}
				projectile.Pierce--;
			}
			if (reflected)
				return;
			if ((projectile.Perks & PerkBurst) && (spent || !clear || projectile.Lifetime <= 0.0f))
				SpearBurst(world, projectile, last, owner);
			if (!spent && projectile.ImpactRadius > 0.0f && (!clear || projectile.Lifetime <= 0.0f))
				Explode(world, projectile, reached, owner, tag);
			else if (!spent && clear && projectile.Lifetime <= 0.0f && (projectile.Perks & PerkSplit))
				bursts.push_back({ projectile, reached, owner });
			if (HasRune(projectile.Runes, RuneId::Split) && (spent || !clear || projectile.Lifetime <= 0.0f))
				bursts.push_back({ projectile, spent ? last : reached, owner, true, victim, !spent && !clear });
			if (projectile.Ability == uint8_t(AbilityId::SwordThrow) && (spent || !clear || projectile.Lifetime <= 0.0f))
				ShatterThrow(world, projectile, spent ? last : reached, owner, tag);
			if (projectile.Ability == uint8_t(AbilityId::FrostSpear) && (spent || !clear || projectile.Lifetime <= 0.0f))
				world.AddCrust(last, projectile.Pierce > 0 || projectile.Radius > GetAbility(AbilityId::FrostSpear).ProjectileRadius + 0.05f ? SpearCrustCharged : SpearCrustRadius);
			if ((projectile.Perks & PerkCollapse) && !spent && (!clear || projectile.Lifetime <= 0.0f))
				Collapse(world, projectile, reached, owner);
			if ((projectile.Perks & PerkRecall) && (projectile.Perks & PerkHome) == 0 && !spent && (!clear || projectile.Lifetime <= 0.0f))
			{
				projectile.Hold = HoldParked;
				projectile.Lifetime = BladeRecallSeconds;
				return;
			}
			if (spent || !clear || projectile.Lifetime <= 0.0f)
				world.QueueDestroy(entity);
		});
		for (const Burst& burst : bursts)
			if (burst.Rune)
				Shatter(world, burst.Source, burst.Position, burst.Owner, burst.Struck, burst.Blocked);
			else
				Split(world, burst.Source, burst.Position, burst.Owner);
	}

	void DetonateFireballs(World& world, uint32_t owner)
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
		{
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (!replicated || !transform || replicated->Owner != owner || projectile.Ability != uint8_t(AbilityId::PurpleFireball) || projectile.Returned != NoPlayer || projectile.Reflections > 0)
				return;
			Explode(world, projectile, transform->Position, owner, replicated->Tag);
			world.QueueDestroy(entity);
		});
	}

	void RecallBlades(World& world, uint32_t owner)
	{
		EntityRegistry& entities = world.GetEntities();
		const Transform* home = entities.TryGet<Transform>(world.FindPlayer(owner));
		if (!home)
			return;
		entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
		{
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (!replicated || !transform || replicated->Owner != owner || (projectile.Perks & PerkRecall) == 0 || (projectile.Perks & PerkHome) != 0 || projectile.Hold == HoldOrbit)
				return;
			projectile.Hold = HoldNone;
			projectile.Perks |= PerkHome;
			projectile.Velocity = Normalize(home->Position - transform->Position) * BladeRecallSpeed;
			projectile.Hits = {};
			projectile.HitCount = 0;
			projectile.Pierce = uint8_t(projectile.Hits.size());
			projectile.Lifetime = 2.0f;
			projectile.Rewind = 0.0f;
		});
	}

	void LaunchRift(World& world, int32_t damage, const AbilityContext& context)
	{
		const AbilityDef& ability = GetAbility(AbilityId::FrostRift);
		RiftWave wave;
		wave.Shape = CardRift(context.Origin, Normalize(context.Direction), context.AreaScale, context.Cards);
		wave.Hit = MakeHit(HasCard(context.Cards, CardId::NarrowRift) ? ScaleDamage(damage, NarrowRiftDamage) : damage, ability, context);
		wave.Hit.Mode = PushMode::Along;
		wave.Hit.PushDirection = wave.Shape.Axis;
		wave.Hit.Area = true;
		wave.Hit.Rime = HasCard(context.Cards, CardId::Rimebite) ? 0.0f : RiftRime;
		if (HasCard(context.Cards, CardId::Rimebite))
			wave.Hit.Chill = std::max(wave.Hit.Chill, RimebiteChill);
		wave.Side = context.Side;
		wave.Rewind = context.Rewind;
		wave.Footing = RiftFooting(world.GetLevel(), world.GetArena(), wave.Shape);
		const Entity entity = world.SpawnEffect(ability.Id, context.Origin, AngleOf(wave.Shape.Axis), context.Owner, context.Tag, context.AreaScale, wave.Footing);
		EntityRegistry& entities = world.GetEntities();
		if (Effect* effect = entities.TryGet<Effect>(entity))
			effect->Remaining = RiftSeconds(wave.Shape, context.Cards);
		entities.Add<RiftWave>(entity, std::move(wave));
	}

	namespace
	{
		void ShatterRow(World& world, RiftWave& wave, const RiftShape& standing, uint32_t row)
		{
			const AbilityDef& source = GetAbility(AbilityId::FrostRift);
			const AbilityDef& shatter = GetAbility(AbilityId::RiftShatter);
			const Vec2 center = standing.GetPoint(row);
			const float radius = standing.GetHalfWidth(standing.GetRow(row)) + RiftSplash * standing.Area;
			HitInfo hit = wave.Hit;
			hit.Damage = std::max(1, ScaleDamage(wave.Hit.Damage, float(shatter.BrawlDamage) / float(source.BrawlDamage) * (HasCard(world.GetCards(hit.Attacker), CardId::ShatterLine) ? ShatterLineScale : 1.0f)));
			hit.Ability = uint8_t(AbilityId::RiftShatter);
			hit.Push = wave.Hit.Push * shatter.Push / source.Push;
			hit.Mode = PushMode::Radial;
			hit.PushOrigin = center;
			hit.PushReach = radius;
			for (const Target& target : CollectTargets(world, center, radius))
			{
				Vec2 position;
				if (!IsHostile(world, wave.Side, hit.Attacker, target) || std::find(wave.Burst.begin(), wave.Burst.end(), target.Handle) != wave.Burst.end() || !TargetPosition(world, target, wave.Rewind, position))
					continue;
				if (LengthSquared(position - center) > (radius + target.Radius) * (radius + target.Radius) || !HasLineOfFire(world.GetLevel(), center, position))
					continue;
				if (DealDamage(world, target.Handle, hit))
					wave.Burst.push_back(target.Handle);
			}
		}

		void SweepRift(World& world, RiftWave& wave, float before)
		{
			const RiftShape& shape = wave.Shape;
			const float front = std::min(wave.Front, shape.GetReach());
			for (const Target& target : CollectTargets(world, shape.Origin + shape.Axis * front, shape.GetHalfWidth(front) + 1.0f))
			{
				Vec2 position;
				if (!IsHostile(world, wave.Side, wave.Hit.Attacker, target) || std::find(wave.Struck.begin(), wave.Struck.end(), target.Handle) != wave.Struck.end() || !TargetPosition(world, target, wave.Rewind, position))
					continue;
				const Vec2 offset = position - shape.Origin;
				const float along = Dot(offset, shape.Axis);
				if (along < before - target.Radius || along > front + target.Radius || along < 0.0f || std::abs(Dot(offset, Perpendicular(shape.Axis))) > shape.GetHalfWidth(along) + target.Radius)
					continue;
				const uint32_t row = shape.RowNear(along);
				if ((wave.Footing & (1u << row)) == 0 || !HasLineOfFire(world.GetLevel(), shape.Origin + shape.Axis * std::min(along, front), position))
					continue;
				HitInfo hit = wave.Hit;
				hit.PushOrigin = shape.Origin;
				if (along >= RiftTip * shape.GetReach())
					hit.Damage = ScaleDamage(hit.Damage, RiftTipScale);
				if (DealDamage(world, target.Handle, hit))
					wave.Struck.push_back(target.Handle);
			}
		}
	}

	void UpdateRifts(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		std::vector<Entity> waves;
		entities.Each<RiftWave>([&](Entity entity, RiftWave&) { waves.push_back(entity); });
		for (const Entity entity : waves)
		{
			RiftWave* found = entities.TryGet<RiftWave>(entity);
			if (!found)
				continue;
			const float before = found->Front;
			found->Front += RiftSpeed * dt * world.GetChrono().ShotScale(found->Hit.Attacker);
			if (found->Front <= before || before >= found->Shape.GetReach())
				continue;
			RiftWave wave = *found;
			SweepRift(world, wave, before);
			for (const Entity other : waves)
			{
				const RiftWave* standing = other != entity ? entities.TryGet<RiftWave>(other) : nullptr;
				Replicated* replicated = standing ? entities.TryGet<Replicated>(other) : nullptr;
				if (!replicated || standing->Hit.Attacker != wave.Hit.Attacker || standing->Side != wave.Side)
					continue;
				const RiftShape shape = standing->Shape;
				const uint8_t crossed = CrossedRows(wave.Shape, before, wave.Front, shape, standing->Front, replicated->Charge);
				replicated->Charge &= uint8_t(~crossed);
				for (uint32_t row = 0; row < RiftRows; row++)
					if (crossed & (1u << row))
						ShatterRow(world, wave, shape, row);
			}
			if (RiftWave* live = entities.TryGet<RiftWave>(entity))
				*live = std::move(wave);
		}
	}

	void CancelRecast(World& world, Entity caster, AbilityId ability)
	{
		PlayerController* controller = world.GetEntities().TryGet<PlayerController>(caster);
		if (!controller || controller->State.RecastSlot < 0 || controller->Traits.Skills[size_t(controller->State.RecastSlot)].Ability != ability)
			return;
		controller->State.RecastTimer = 0.0f;
		controller->State.RecastSlot = -1;
	}

	namespace
	{
		bool BladesMeet(World& world, const PendingStrike& strike, Vec2 center)
		{
			EntityRegistry& entities = world.GetEntities();
			return std::all_of(strike.Blades.begin(), strike.Blades.end(), [&](Entity blade)
			{
				const Projectile* projectile = entities.TryGet<Projectile>(blade);
				const Transform* place = entities.TryGet<Transform>(blade);
				return projectile && place && projectile->Reflections == 0 && projectile->Turn != 0.0f && LengthSquared(place->Position - center) <= EclipseMeet * EclipseMeet;
			});
		}

		bool LockEclipse(World& world, PendingStrike& strike, Vec2 center)
		{
			if (!BladesMeet(world, strike, center))
				return false;
			for (size_t i = 0; i < strike.Blades.size(); i++)
			{
				strike.Returning[i] = *world.GetEntities().TryGet<Projectile>(strike.Blades[i]);
				world.QueueDestroy(strike.Blades[i]);
			}
			strike.Locked = true;
			if (strike.Owner != NoPlayer && HasCard(world.GetCards(strike.Owner), CardId::LunarPull))
			{
				HitInfo pull{ 0, strike.Owner, strike.Source };
				pull.Ability = strike.Ability;
				pull.PvpScale = strike.PvpScale;
				pull.Push = LunarPullForce;
				pull.Mode = PushMode::Pull;
				pull.PushOrigin = center;
				pull.PushReach = strike.Radius;
				StrikeCircle(world, center, strike.Radius, pull, strike.Side, 0.0f);
			}
			return true;
		}

		void FinishEclipse(World& world, const PendingStrike& strike, Vec2 center, float scale, std::span<const Entity> struck)
		{
			EntityRegistry& entities = world.GetEntities();
			const CardMask cards = strike.Owner != NoPlayer ? world.GetCards(strike.Owner) : CardMask{};
			PlayerController* caster = entities.TryGet<PlayerController>(strike.Source);
			const Transform* home = entities.TryGet<Transform>(strike.Source);
			if (HasCard(cards, CardId::HarvestMoon) && caster && !struck.empty())
				for (uint32_t slot = 0; slot < AbilitySlots; slot++)
					if (caster->Traits.Skills[slot].Ability == AbilityId::Eclipse)
						caster->State.Cooldowns[slot] *= 1.0f - HarvestRefund;
			if (!HasCard(cards, CardId::ReturnOrbit) || !caster || !caster->State.Alive || !home || LengthSquared(home->Position - center) <= 1.0f)
				return;
			for (size_t i = 0; i < strike.Returning.size(); i++)
			{
				const EclipseArc arc = GetEclipseArc(center, home->Position, i == 1, 0.0f);
				Projectile blade = strike.Returning[i];
				blade.Velocity = arc.Velocity;
				blade.Turn = arc.Turn;
				blade.Lifetime = blade.Span = arc.Seconds;
				blade.Rewind = 0.0f;
				blade.Pierce = GetAbility(AbilityId::EclipseSun).Pierce;
				blade.Hits = {};
				blade.HitCount = uint8_t(std::min(struck.size(), blade.Hits.size()));
				std::copy_n(struck.begin(), blade.HitCount, blade.Hits.begin());
				world.SpawnProjectileCopy(blade, center, strike.Owner, scale, 0);
			}
		}
	}

	namespace
	{
		void RideBolt(World& world, const PendingStrike& strike, Vec2 center)
		{
			EntityRegistry& entities = world.GetEntities();
			PlayerController* rider = entities.TryGet<PlayerController>(strike.Source);
			Transform* body = entities.TryGet<Transform>(strike.Source);
			if (!rider || !body || !rider->State.Alive || rider->State.IsFalling() || rider->State.IsShaded() || !IsSpellGround(world.GetLevel(), world.GetArena(), center))
				return;
			const Vec2 landing = ResolveCircle(world.GetLevel(), center, PlayerRadius);
			world.SpawnEffect(AbilityId::StormJump, landing, AngleOf(landing - body->Position), strike.Owner, 0, Length(landing - body->Position));
			body->Position = landing;
			rider->State.Push = {};
			rider->State.Ledge = landing;
			world.MarkTargetsMoved();
		}

		void CloseEye(World& world, const PendingStrike& strike, Vec2 center, float facing, CardMask cards)
		{
			AbilityContext gaze;
			gaze.Side = strike.Side;
			gaze.Owner = strike.Owner;
			gaze.Source = strike.Source;
			gaze.PvpScale = strike.PvpScale;
			const AbilityDef& well = GetAbility(AbilityId::GravityWell);
			if (HasCard(cards, CardId::Expulsion))
				if (PendingStrike* hurl = world.GetEntities().TryGet<PendingStrike>(world.SpawnCardStrike(AbilityId::GravityWell, center, facing, ExpulsionDelay, strike.Radius, ExpulsionPush, uint8_t(PerkAlong | PerkSilent), false, gaze)))
					hurl->Damage = 0;
			if (HasCard(cards, CardId::Implosion) && HasCard(cards, CardId::WanderingEye))
			{
				const AbilityDef& burst = GetAbility(AbilityId::WellBurst);
				const float push = std::abs(well.Push) > 1e-3f ? strike.Push / well.Push : 1.0f;
				if (PendingStrike* implode = world.GetEntities().TryGet<PendingStrike>(world.SpawnCardStrike(AbilityId::WellBurst, center, facing, ImplosionDelay, strike.Radius, ImplosionPush * push, 0, false, gaze)))
					implode->Damage = std::max(1, int32_t(std::lround(float(burst.BrawlDamage) * ImplosionDamage * float(strike.Damage) / float(std::max(well.BrawlDamage, 1)))));
			}
		}
	}

	void UpdateStrikes(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<PendingStrike>([&](Entity entity, PendingStrike& strike)
		{
			strike.Remaining -= dt * world.GetChrono().ShotScale(strike.Owner);
			if ((strike.Perks & PerkSteer) && strike.Remaining > 0.0f && strike.Owner < MaxPlayers)
				if (Transform* transform = entities.TryGet<Transform>(entity))
				{
					const bool eye = strike.Ability == uint8_t(AbilityId::GravityWell);
					const Vec2 step = ClampLength(world.GetCursor(strike.Owner) - transform->Position, (eye ? WanderSpeed : SteerSpeed) * dt);
					transform->Position = strike.Anchor + ClampLength(transform->Position + step - strike.Anchor, eye ? WanderReach : SteerReach);
				}
			const bool eclipse = strike.Ability == uint8_t(AbilityId::Eclipse);
			if (eclipse && !strike.Locked && strike.Remaining <= strike.Close)
				if (const Transform* transform = entities.TryGet<Transform>(entity); !transform || !LockEclipse(world, strike, transform->Position))
				{
					world.QueueDestroy(entity);
					return;
				}
			if (strike.Remaining > 0.0f)
				return;
			if (const Transform* transform = entities.TryGet<Transform>(entity))
			{
				const Vec2 center = transform->Position;
				const float facing = transform->Facing;
				const PendingStrike landed = strike;
				if (landed.Ability == uint8_t(AbilityId::RuneZone) && (landed.Perks & PerkZone))
				{
					const uint16_t look = uint16_t(uint8_t(landed.Damages) | (landed.Inner > landed.Radius + 1e-3f ? 0x10u : 0u));
					const Entity zone = world.SpawnEffect(AbilityId::RuneZone, center, 0.0f, landed.Owner, look, landed.Radius, uint8_t(std::clamp(landed.Length / 0.05f, 1.0f, 255.0f)));
					if (Effect* effect = entities.TryGet<Effect>(zone))
						effect->Remaining = landed.Length;
					world.QueueDestroy(entity);
					return;
				}
				if (landed.Ability == uint8_t(AbilityId::RubyBurst))
				{
					BurstRuby(world, center, facing, landed);
					world.SpawnEffect(AbilityId::RubyBurst, center, facing, NoPlayer, 0, 1.0f);
					world.QueueDestroy(entity);
					return;
				}
				HitInfo hit{ landed.Damage, landed.Owner, landed.Source, landed.CritChance, landed.CritMultiplier, landed.LifeSteal, landed.Damages, landed.Chill, landed.Stun, landed.PvpScale, landed.Ability };
				hit.Push = landed.Push;
				hit.Mode = landed.Push < 0.0f ? PushMode::Pull : (landed.Perks & PerkAlong) ? PushMode::Along : PushMode::Radial;
				hit.PushOrigin = center;
				hit.PushDirection = FromAngle(facing);
				hit.PushReach = landed.Radius;
				hit.Static = (landed.Perks & PerkStatic) != 0;
				hit.Runes = landed.Runes;
				hit.Depth = landed.Depth;
				hit.Area = true;
				const std::vector<Target> targets = CollectTargets(world, center, StrikeExtent(landed));
				std::vector<Entity> struck;
				const CardMask owned = landed.Owner != NoPlayer ? world.GetCards(landed.Owner) : CardMask{};
				const bool totality = eclipse && HasCard(owned, CardId::Totality);
				for (const Target& target : targets)
				{
					Vec2 from;
					if (!IsHostile(world, landed.Side, landed.Owner, target) || !StrikeTouches(landed, center, facing, target.Position, target.Radius, from) || !HasLineOfFire(world.GetLevel(), from, target.Position))
						continue;
					if (eclipse)
					{
						const float core = landed.Radius * EclipseCore * (totality ? TotalityCore : 1.0f) + target.Radius;
						const bool inside = LengthSquared(target.Position - center) <= core * core;
						hit.Damage = inside ? landed.Damage : totality ? 0 : std::max(1, int32_t(std::lround(float(landed.Damage) * EclipseOuterDamage)));
						hit.Push = landed.Push * (inside ? 1.0f : EclipseOuterPush);
						hit.Stun = !inside ? 0.0f : entities.Has<Enemy>(target.Handle) ? EclipseEnemyStun : landed.Stun + (totality ? TotalityStun / PvpStunScale : 0.0f);
					}
					if (!DealDamage(world, target.Handle, hit))
						continue;
					struck.push_back(target.Handle);
					if (PlayerController* victim = entities.TryGet<PlayerController>(target.Handle); victim && victim->State.Alive)
					{
						if (landed.Perks & PerkHush)
							victim->State.Hush = std::max(victim->State.Hush, GazeHushSeconds);
						if (eclipse && hit.Stun > 0.0f && victim->State.Stun > 0.0f && HasCard(owned, CardId::Blackout))
							victim->State.Blind = BlackoutSeconds;
					}
				}
				if (eclipse)
					FinishEclipse(world, landed, center, 1.0f, struck);
				FeedAshlings(world, hit, center, StrikeExtent(landed));
				if (landed.Ability == uint8_t(AbilityId::StormStrike) && (landed.Perks & PerkNoJump) == 0)
					StormJumps(world, targets, landed, center, hit, struck, HasCard(owned, CardId::Supercell) ? SupercellJumps : 1u, SupercellFade);
				if (landed.Perks & PerkRide)
					RideBolt(world, landed, center);
				if (landed.Ability == uint8_t(AbilityId::GravityWell) && (landed.Perks & PerkSilent) == 0)
					CloseEye(world, landed, center, facing, owned);
				const AbilityDef& ability = GetAbility(AbilityId(landed.Ability));
				const Replicated* replicated = entities.TryGet<Replicated>(entity);
				if (ability.Id != AbilityId::RuneZone && (landed.Perks & PerkSilent) == 0)
					world.SpawnEffect(ability.Id, center, facing, landed.Owner, replicated ? replicated->Tag : 0, StrikeScale(ability, landed));
				if (landed.Side == Team::Players && landed.Ability != uint8_t(AbilityId::RuneZone))
					world.NoteRunImpact(AbilityId(landed.Ability), center, landed.Radius, landed.Damage, landed.Owner, landed.Source, landed.Depth);
			}
			world.QueueDestroy(entity);
		});
	}

	void UpdateEffects(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<Effect>([&](Entity entity, Effect& effect)
		{
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			effect.Remaining -= dt * world.GetChrono().ShotScale(replicated ? replicated->Owner : NoPlayer);
			if (replicated && replicated->Variant == uint8_t(AbilityId::GlacialNova) && replicated->Owner != NoPlayer && HasCard(world.GetCards(replicated->Owner), CardId::MobileBloom))
				if (const Transform* owner = entities.TryGet<Transform>(world.FindPlayer(replicated->Owner)))
					if (Transform* transform = entities.TryGet<Transform>(entity))
						transform->Position = owner->Position;
			if (effect.Remaining <= 0.0f)
				world.QueueDestroy(entity);
		});
	}

	void UpdateLoot(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		struct Picker
		{
			Entity Handle;
			Vec2 Position;
			uint32_t PlayerId = 0;
		};
		std::vector<Picker> players;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.State.Alive)
				if (const Transform* transform = entities.TryGet<Transform>(entity))
					players.push_back({ entity, transform->Position, controller.PlayerId });
		});
		entities.Each<Loot>([&](Entity entity, Loot& loot)
		{
			loot.Lifetime -= dt;
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (loot.Lifetime <= 0.0f || !transform)
			{
				world.QueueDestroy(entity);
				return;
			}
			for (const Picker& player : players)
			{
				if (LengthSquared(player.Position - transform->Position) > LootPickupRadius * LootPickupRadius || !world.ApplyLoot(player.Handle, loot))
					continue;
				loot.Lifetime = 0.0f;
				world.QueueDestroy(entity);
				return;
			}
		});
	}

	void UpdateRespawns(World& world, float dt)
	{
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.State.Alive)
				return;
			controller.RespawnTimer = std::max(controller.RespawnTimer - dt, 0.0f);
			if (controller.RespawnTimer <= 0.0f && world.ConsumeRevive(controller.PlayerId))
				world.RespawnPlayer(entity);
		});
	}

	void UpdateRegeneration(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			controller.LastAttackAge += dt;
			Health* health = entities.TryGet<Health>(entity);
			if (!health || !controller.State.Alive || controller.Traits.Regeneration <= 0.0f || health->Current >= health->Max)
			{
				controller.RegenBank = 0.0f;
				return;
			}
			controller.RegenBank += controller.Traits.Regeneration * dt;
			const int32_t heal = int32_t(controller.RegenBank);
			if (heal <= 0)
				return;
			controller.RegenBank -= float(heal);
			health->Current = std::min(health->Max, health->Current + heal);
		});
	}

	namespace
	{
		struct BroodOwner
		{
			Entity Handle;
			Vec2 Position;
			bool Valid = false;
		};

		struct PounceHit
		{
			Entity Target;
			Entity Self;
			Vec2 Point;
			Vec2 Heading;
			Ashling Source;
		};

		const Transform* LivePrey(EntityRegistry& entities, Entity prey)
		{
			const Health* health = prey.IsValid() ? entities.TryGet<Health>(prey) : nullptr;
			if (!health || health->IsDead())
				return nullptr;
			if (const PlayerController* controller = entities.TryGet<PlayerController>(prey); controller && (!controller->State.Alive || controller->State.IsFalling()))
				return nullptr;
			return entities.TryGet<Transform>(prey);
		}

		void StartHop(const Level& level, Ashling& ashling, Vec2 from, Vec2 goal, float reach, float seconds)
		{
			Vec2 step = goal - from;
			const float length = Length(step);
			if (length > reach)
				step *= reach / length;
			const float open = CastSegment(level, from, from + step, Block::Movement);
			ashling.From = from;
			ashling.To = from + step * (open >= 1.0f ? 1.0f : std::max(open - 0.05f, 0.0f));
			ashling.Hop = 0.0f;
			ashling.HopSeconds = seconds;
			if (LengthSquared(step) > 1e-4f)
				ashling.Heading = Normalize(step);
		}

		void StartTravelHop(const Level& level, Ashling& ashling, Vec2 from, Vec2 goal, float reach, float seconds)
		{
			const float length = Length(goal - from);
			if (length < 1e-3f)
			{
				StartHop(level, ashling, from, goal, reach, seconds);
				return;
			}
			const float hop = std::min(length, reach);
			const float toward = AngleOf(goal - from);
			Vec2 best = from;
			float progress = -1e9f;
			for (const float turn : { 0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f })
			{
				const Vec2 step = FromAngle(toward + turn) * hop;
				const float open = CastSegment(level, from, from + step, Block::Movement);
				const Vec2 land = from + step * (open >= 1.0f ? 1.0f : std::max(open - 0.05f, 0.0f));
				const float gained = length - Length(goal - land);
				if (gained > progress + 1e-3f)
				{
					progress = gained;
					best = land;
				}
				if (open >= 1.0f && gained > 0.3f * hop)
					break;
			}
			ashling.Stuck = progress < 0.1f * hop ? ashling.Stuck + seconds : 0.0f;
			StartHop(level, ashling, from, best, reach, seconds);
		}

		Vec2 WanderSpot(World& world, const Ashling& ashling, Vec2 center, float near, float far)
		{
			Random& random = world.GetRandom();
			const Level& level = world.GetLevel();
			const ArenaState arena = world.GetArena();
			const float base = 2.0f * Pi * float(ashling.Index) / float(ashling.Count);
			for (int32_t attempt = 0; attempt < 5; attempt++)
			{
				const Vec2 spot = center + FromAngle(base + (random.Float() - 0.5f) * 2.4f) * (near + (far - near) * random.Float());
				if (IsSpellGround(level, arena, spot) && level.Map.IsWalkableAt(spot))
					return spot;
			}
			return center + FromAngle(base) * near;
		}
	}

	void SpawnAshlings(World& world, const AbilityContext& context, int32_t damage)
	{
		EntityRegistry& entities = world.GetEntities();
		uint32_t taken = 0;
		entities.Each<Ashling>([&](Entity, Ashling& ashling)
		{
			if (ashling.Owner == context.Owner && ashling.Mode != AshlingMode::Dying)
				taken |= 1u << ashling.Index;
		});
		const AbilityDef& dive = GetAbility(AbilityId::AshlingDive);
		const AbilityDef& blast = GetAbility(AbilityId::AshlingBlast);
		const uint8_t count = AshlingCount(context.Cards);
		const bool stoked = HasCard(context.Cards, CardId::Stoked);
		const bool fused = HasCard(context.Cards, CardId::Cinderfuse);
		const float turn = AngleOf(context.Direction);
		for (uint32_t index = 0; index < count; index++)
		{
			if (taken & (1u << index))
				continue;
			const float angle = turn + 2.0f * Pi * (float(index) + 0.5f) / float(count);
			Vec2 spot = context.Origin + FromAngle(angle) * (0.9f + 0.25f * world.GetRandom().Float());
			if (CastSegment(world.GetLevel(), context.Origin, spot, Block::Movement) < 1.0f)
				spot = context.Origin + FromAngle(angle) * 0.4f;
			Ashling ashling;
			ashling.Owner = context.Owner;
			ashling.Caster = context.Source;
			ashling.Index = uint8_t(index);
			ashling.Life = AshlingLife;
			ashling.Count = count;
			ashling.Volatile = fused;
			ashling.Damage = fused && dive.BrawlDamage > 0 ? ScaleDamage(damage, float(blast.BrawlDamage) / float(dive.BrawlDamage)) : damage;
			ashling.Push = (fused ? blast.Push : dive.Push) * context.PushScale;
			ashling.PvpScale = context.PvpScale;
			ashling.Side = context.Side;
			ashling.Heading = FromAngle(angle);
			ashling.Wait = 0.1f * float(index);
			world.SpawnAshling(ashling, spot, angle, stoked ? AshlingStokedHealth : AshlingHealth, stoked ? AshlingStokedSize : 1.0f);
		}
	}

	void CommandAshlings(World& world, uint32_t owner, Vec2 point)
	{
		EntityRegistry& entities = world.GetEntities();
		Entity prey;
		float nearest = 1e9f;
		for (const Target& target : CollectTargets(world, point, AshlingSeekRadius + WideBodyRadius))
		{
			if (entities.Has<Ashling>(target.Handle) || !IsHostile(world, Team::Players, owner, target))
				continue;
			const float gap = Length(target.Position - point) - target.Radius;
			if (gap < AshlingSeekRadius && gap < nearest)
			{
				nearest = gap;
				prey = target.Handle;
			}
		}
		uint32_t rank = 0;
		entities.Each<Ashling>([&](Entity, Ashling& ashling)
		{
			if (ashling.Owner != owner || ashling.Mode == AshlingMode::Dying)
				return;
			ashling.Ordered = true;
			ashling.Stuck = 0.0f;
			ashling.Prey = prey;
			ashling.Chase = prey.IsValid() ? AshlingHuntSeconds : 0.0f;
			ashling.Post = point;
			const AshlingMode order = prey.IsValid() ? AshlingMode::Hunt : AshlingMode::Post;
			if (ashling.Mode == AshlingMode::Pounce || ashling.Mode == AshlingMode::Rise)
			{
				ashling.Queued = order;
				return;
			}
			ashling.Mode = order;
			if (order == AshlingMode::Post)
				ashling.Timer = AshlingPostSeconds;
			ashling.Wait = 0.06f * float(rank++);
		});
		const Transform* marked = prey.IsValid() ? entities.TryGet<Transform>(prey) : nullptr;
		world.SpawnEffect(AbilityId::Ashlings, marked ? marked->Position : point, 0.0f, owner, 0, AshlingPingScale);
	}

	void DismissAshlings(World& world, uint32_t owner)
	{
		world.GetEntities().Each<Ashling>([&](Entity entity, Ashling& ashling)
		{
			if (ashling.Owner == owner)
				SnuffAshling(world, entity, ashling, NoPlayer, uint8_t(AbilityId::Count), false);
		});
	}

	void UpdateAshlings(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		std::array<BroodOwner, MaxPlayers> owners{};
		bool any = false;
		entities.Each<Ashling>([&](Entity, Ashling&) { any = true; });
		if (any)
			entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
			{
				const Transform* transform = entities.TryGet<Transform>(entity);
				if (controller.PlayerId >= MaxPlayers || !transform)
					return;
				const int8_t slot = controller.State.BroodSlot;
				const bool keeps = slot >= 0 && slot < int8_t(AbilitySlots) && controller.Traits.Skills[size_t(slot)].Ability == AbilityId::Ashlings;
				owners[controller.PlayerId] = { entity, transform->Position, controller.State.Alive && !controller.State.IsFalling() && keeps };
			});
		const Level& level = world.GetLevel();
		Random& random = world.GetRandom();
		const Vec2 low(0.5f, 0.5f);
		const Vec2 high(float(level.Map.GetWidth()) - 0.5f, float(level.Map.GetHeight()) - 0.5f);
		std::array<uint8_t, MaxPlayers> brood{};
		std::vector<PounceHit> strikes;
		const auto settle = [&](Ashling& ashling)
		{
			const AshlingMode queued = ashling.Queued;
			ashling.Queued = AshlingMode::Rise;
			if (queued == AshlingMode::Post)
			{
				ashling.Mode = AshlingMode::Post;
				ashling.Timer = AshlingPostSeconds;
				return;
			}
			if (ashling.Chase > 0.0f && LivePrey(entities, ashling.Prey))
			{
				ashling.Mode = AshlingMode::Hunt;
				return;
			}
			ashling.Mode = AshlingMode::Idle;
			ashling.Ordered = false;
			ashling.Prey = {};
		};
		entities.Each<Ashling>([&](Entity entity, Ashling& ashling)
		{
			Transform* transform = entities.TryGet<Transform>(entity);
			Replicated* replicated = entities.TryGet<Replicated>(entity);
			if (!transform || !replicated)
			{
				world.QueueDestroy(entity);
				return;
			}
			const BroodOwner* owner = ashling.Owner < MaxPlayers ? &owners[ashling.Owner] : nullptr;
			const bool tethered = owner && owner->Valid && owner->Handle == ashling.Caster;
			if (ashling.Mode != AshlingMode::Dying)
			{
				ashling.Life -= dt;
				ashling.Rest = std::max(ashling.Rest - dt, 0.0f);
				if (!tethered || ashling.Life <= 0.0f)
					SnuffAshling(world, entity, ashling, NoPlayer, uint8_t(AbilityId::Count), false);
			}
			const Vec2 position = transform->Position;
			const Vec2 home = tethered ? owner->Position : position;
			Vec2 next = position;
			if (ashling.Hop >= 0.0f)
			{
				ashling.Hop += dt;
				const float t = std::min(ashling.Hop / ashling.HopSeconds, 1.0f);
				next = Lerp(ashling.From, ashling.To, t);
				Entity struck;
				float first = 2.0f;
				if (ashling.Mode == AshlingMode::Pounce && !ashling.Struck)
					for (const Target& target : CollectTargets(world, Lerp(position, next, 0.5f), Length(next - position) + AshlingRadius + WideBodyRadius))
					{
						float parameter = 0.0f;
						const float radius = (target.Warded ? std::max(target.Radius, DiamondWardReach) : target.Radius) + AshlingRadius;
						if (IsHostile(world, ashling.Side, ashling.Owner, target) && SegmentTouchesCircle(position, next, target.Position, radius, parameter) && parameter < first)
						{
							first = parameter;
							struck = target.Handle;
						}
					}
				if (struck.IsValid())
				{
					const Vec2 point = Lerp(position, next, first);
					const Vec2 aim = ashling.Heading;
					strikes.push_back({ struck, entity, point, aim, ashling });
					ashling.Struck = true;
					if (ashling.Volatile)
						ashling.Hop = -1.0f;
					else
						StartHop(level, ashling, point, point - aim * 0.9f, 0.9f, AshlingBounceSeconds);
					ashling.Heading = aim;
					next = point;
				}
				else if (t >= 1.0f)
				{
					ashling.Hop = -1.0f;
					if (ashling.Mode == AshlingMode::Pounce)
					{
						ashling.Rest = AshlingRekindle;
						ashling.Wait = 0.2f;
						settle(ashling);
					}
					else if (ashling.Mode == AshlingMode::Idle)
						ashling.Wait = AshlingIdleRest + AshlingIdleRestSpread * random.Float();
					else if (ashling.Mode == AshlingMode::Post)
						ashling.Wait = Length(next - ashling.Post) > AshlingPostRadius + 0.3f ? AshlingRushRest : 0.25f + 0.55f * random.Float();
					else if (ashling.Mode == AshlingMode::Hunt && ashling.Rest > 0.0f)
						ashling.Wait = 0.1f + 0.25f * random.Float();
					else
						ashling.Wait = AshlingRushRest;
				}
			}
			if (ashling.Mode == AshlingMode::Post)
			{
				ashling.Timer -= dt;
				if (ashling.Timer <= 0.0f)
					settle(ashling);
			}
			if (ashling.Mode == AshlingMode::Hunt || ashling.Mode == AshlingMode::Windup || ashling.Mode == AshlingMode::Pounce)
				ashling.Chase = std::max(ashling.Chase - dt, 0.0f);
			if (ashling.Mode == AshlingMode::Dying)
			{
				ashling.Timer -= dt;
				if (ashling.Timer <= 0.0f)
					world.QueueDestroy(entity);
			}
			else if (ashling.Hop < 0.0f)
			{
				ashling.Wait -= dt;
				const bool roams = ashling.Mode == AshlingMode::Idle || ashling.Mode == AshlingMode::Post || ashling.Mode == AshlingMode::Hunt;
				if (tethered && roams && (ashling.Stuck >= AshlingStuckSeconds || (ashling.Mode == AshlingMode::Idle && Length(next - home) > AshlingBlinkRange)))
				{
					const Vec2 spot = WanderSpot(world, ashling, home, AshlingNear, AshlingNear + 0.6f);
					next = CastSegment(level, home, spot, Block::Movement) >= 1.0f ? spot : home;
					ashling.Stuck = 0.0f;
					if (ashling.Mode == AshlingMode::Post)
					{
						ashling.Ordered = false;
						ashling.Prey = {};
						ashling.Chase = 0.0f;
					}
					ashling.Mode = AshlingMode::Rise;
					ashling.Timer = 0.0f;
				}
				if (ashling.Mode == AshlingMode::Post && ashling.Rest <= 0.0f)
				{
					Entity ambush;
					float nearest = AshlingAmbushRange;
					for (const Target& target : CollectTargets(world, next, AshlingAmbushRange + WideBodyRadius))
					{
						if (entities.Has<Ashling>(target.Handle) || !IsHostile(world, ashling.Side, ashling.Owner, target) || !LivePrey(entities, target.Handle))
							continue;
						const float gap = Length(target.Position - next) - target.Radius;
						if (gap < nearest)
						{
							nearest = gap;
							ambush = target.Handle;
						}
					}
					if (ambush.IsValid())
					{
						ashling.Mode = AshlingMode::Hunt;
						ashling.Prey = ambush;
						ashling.Chase = AshlingFocusSeconds;
					}
				}
				switch (ashling.Mode)
				{
				case AshlingMode::Rise:
					ashling.Timer += dt;
					if (ashling.Timer >= AshlingRiseSeconds)
						settle(ashling);
					break;
				case AshlingMode::Idle:
					if (Length(next - home) > AshlingLeash)
						ashling.Wait = std::min(ashling.Wait, AshlingRushRest);
					if (ashling.Wait > 0.0f)
						break;
					if (Length(next - home) > AshlingLeash)
						StartTravelHop(level, ashling, next, WanderSpot(world, ashling, home, AshlingNear, AshlingNear + 0.6f), AshlingRushReach, AshlingRushSeconds);
					else
						StartHop(level, ashling, next, WanderSpot(world, ashling, home, AshlingNear, AshlingFar), AshlingHopReach, AshlingHopSeconds);
					break;
				case AshlingMode::Post:
					if (ashling.Wait > 0.0f)
						break;
					if (Length(next - ashling.Post) > AshlingPostRadius + 0.3f)
						StartTravelHop(level, ashling, next, ashling.Post + FromAngle(2.0f * Pi * float(ashling.Index) / float(ashling.Count)) * 0.5f, AshlingRushReach, AshlingRushSeconds);
					else
						StartHop(level, ashling, next, WanderSpot(world, ashling, ashling.Post, 0.3f, AshlingPostRadius), 0.9f, AshlingHopSeconds);
					break;
				case AshlingMode::Hunt:
				{
					const Transform* prey = LivePrey(entities, ashling.Prey);
					if (!prey || ashling.Chase <= 0.0f || (tethered && Length(prey->Position - home) > AshlingChaseLeash))
					{
						ashling.Chase = 0.0f;
						settle(ashling);
						break;
					}
					const Vec2 toward = prey->Position - next;
					const float distance = Length(toward);
					if (distance <= AshlingPounceRange && ashling.Rest <= 0.0f)
					{
						ashling.Mode = AshlingMode::Windup;
						ashling.Timer = AshlingWindup + AshlingWindupStagger * float(ashling.Index);
						if (distance > 1e-3f)
							ashling.Heading = toward / distance;
						break;
					}
					if (ashling.Wait > 0.0f)
						break;
					if (distance <= AshlingPounceRange)
						StartHop(level, ashling, next, WanderSpot(world, ashling, prey->Position, AshlingCircleNear, AshlingCircleFar), AshlingHopReach, AshlingHopSeconds);
					else
						StartTravelHop(level, ashling, next, prey->Position - toward / distance * (AshlingPounceRange * 0.7f), AshlingRushReach, AshlingRushSeconds);
					break;
				}
				case AshlingMode::Windup:
				{
					ashling.Timer -= dt;
					const Transform* prey = LivePrey(entities, ashling.Prey);
					if (prey && LengthSquared(prey->Position - next) > 1e-4f)
						ashling.Heading = Normalize(prey->Position - next);
					if (ashling.Timer > 0.0f)
						break;
					if (!prey)
					{
						settle(ashling);
						break;
					}
					const float reach = std::min(Length(prey->Position - next) + 0.5f, AshlingPounceReach);
					ashling.Mode = AshlingMode::Pounce;
					ashling.Struck = false;
					StartHop(level, ashling, next, next + ashling.Heading * reach, reach, AshlingPounceSeconds);
					break;
				}
				default:
					break;
				}
			}
			next = { std::clamp(next.x, low.x, high.x), std::clamp(next.y, low.y, high.y) };
			transform->Position = next;
			if (LengthSquared(ashling.Heading) > 1e-4f)
				transform->Facing = AngleOf(ashling.Heading);
			replicated->Variant = uint8_t(ashling.Mode);
			replicated->Charge = ashling.Hop >= 0.0f ? uint8_t(1 + std::lround(std::clamp(ashling.Hop / ashling.HopSeconds, 0.0f, 1.0f) * 254.0f)) : uint8_t(0);
			if (ashling.Mode != AshlingMode::Dying && ashling.Owner < MaxPlayers)
				brood[ashling.Owner]++;
		});
		if (any)
			world.MarkTargetsMoved();
		for (const PounceHit& strike : strikes)
		{
			if (!entities.Has<Health>(strike.Target))
				continue;
			const Ashling& source = strike.Source;
			if (source.Volatile)
			{
				const AbilityDef& blast = GetAbility(AbilityId::AshlingBlast);
				HitInfo burst{ source.Damage, source.Owner, source.Caster, 0.0f, 1.5f, 0.0f, Element::Fire, 0.0f, 0.0f, source.PvpScale, uint8_t(AbilityId::AshlingBlast) };
				burst.Push = source.Push;
				burst.Mode = PushMode::Radial;
				burst.PushOrigin = strike.Point - strike.Heading * 0.4f;
				burst.PushDirection = strike.Heading;
				burst.PushReach = blast.ImpactRadius;
				StrikeCircle(world, strike.Point, blast.ImpactRadius, burst, source.Side, 0.0f, { &strike.Self, 1 });
				world.SpawnEffect(AbilityId::AshlingBlast, strike.Point, AngleOf(strike.Heading), source.Owner, 0, 1.0f);
				if (Ashling* spent = entities.TryGet<Ashling>(strike.Self))
					SnuffAshling(world, strike.Self, *spent, source.Owner, uint8_t(AbilityId::AshlingBlast), true);
				continue;
			}
			HitInfo hit{ source.Damage, source.Owner, source.Caster, 0.0f, 1.5f, 0.0f, Element::Fire, 0.0f, 0.0f, source.PvpScale, uint8_t(AbilityId::AshlingDive) };
			hit.Push = source.Push;
			hit.Mode = PushMode::Along;
			hit.PushOrigin = strike.Point;
			hit.PushDirection = strike.Heading;
			DealDamage(world, strike.Target, hit);
			world.SpawnEffect(AbilityId::AshlingDive, strike.Point, AngleOf(strike.Heading), source.Owner, 0, 1.0f);
		}
		entities.Each<PlayerController>([&](Entity, PlayerController& controller)
		{
			if (controller.PlayerId < MaxPlayers)
				controller.State.Brood = brood[controller.PlayerId];
		});
	}
}
