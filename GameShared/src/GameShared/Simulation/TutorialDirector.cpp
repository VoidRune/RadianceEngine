#include "TutorialDirector.h"
#include "GameShared/Simulation/Abilities.h"
#include "GameShared/Simulation/World.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace Game
{
	namespace
	{
		constexpr float ClearSeconds = 1.1f;
		constexpr float FirstShotDelay = 2.2f;
		constexpr float ShotDelay = 1.5f;
		constexpr float VolleyDelay = 2.4f;
		constexpr float VolleyInterval = 0.32f;
		constexpr float ChargeSeconds = 0.8f;
		constexpr float ShotSpeed = 0.5f;
		constexpr float ShotReach = 2.3f;
		constexpr int32_t DodgeDamage = 4;
		constexpr int32_t ShieldDamage = 5;
		constexpr float RollNear = 3.6f;
		constexpr float MercyHealth = 0.5f;
		constexpr float DuelDelay = 1.6f;
		constexpr uint8_t HabitMinimum = 2;

		std::optional<Vec2> NearestPlayer(World& world, Vec2 point)
		{
			std::optional<Vec2> best;
			EntityRegistry& entities = world.GetEntities();
			entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
			{
				const Transform* transform = entities.TryGet<Transform>(entity);
				if (controller.State.Alive && !controller.State.IsFalling() && transform && (!best || LengthSquared(transform->Position - point) < LengthSquared(*best - point)))
					best = transform->Position;
			});
			return best;
		}

		void ClearShots(World& world)
		{
			world.GetEntities().Each<Projectile>([&](Entity entity, Projectile& projectile)
			{
				if (projectile.Side == Team::Enemies)
					world.QueueDestroy(entity);
			});
		}
	}

	void TutorialDirector::Begin(World& world, ShoreStep step)
	{
		*this = {};
		for (uint32_t spot = 0; spot < world.GetLevel().Dummies.size() && step <= ShoreStep::Strike; spot++)
			world.SpawnDummy(spot, DummyKind::Straw, ShoreDummyHealth);
		Enter(world, step, false);
	}

	void TutorialDirector::Enter(World& world, ShoreStep step, bool crossing)
	{
		m_Status.Step = step;
		m_Status.Progress = 0;
		m_Status.Crossing = crossing;
		m_Status.Cleared = false;
		m_Status.Hint = ShoreHint::None;
		m_Status.Charge = 0;
		m_Timer = step == ShoreStep::Duel ? DuelDelay : FirstShotDelay;
		m_Rest = 0.0f;
		m_Shots = 0;
		m_InFlight = false;
		m_Rolled = false;
		m_Struck = false;
		m_Blocked = 0;
		world.RefreshAllTraits();
		Heal(world, 1.0f);
	}

	void TutorialDirector::Heal(World& world, float share) const
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (Health* health = entities.TryGet<Health>(entity); health && controller.State.Alive)
				health->Current = std::max(health->Current, int32_t(std::ceil(float(health->Max) * share)));
		});
	}

	void TutorialDirector::Score(World& world)
	{
		m_Status.Hint = ShoreHint::None;
		if (++m_Status.Progress < PocketOf(m_Status.Step).Goal)
			return;
		m_Status.Cleared = true;
		m_Status.Charge = 0;
		m_Rest = ClearSeconds;
		ClearShots(world);
		if (m_Status.Step == ShoreStep::Duel)
			PickHabit();
	}

	void TutorialDirector::NoteHit(const HitEvent& hit)
	{
		if (!hit.OnPlayer)
			return;
		if (hit.Guarded)
		{
			m_Blocked++;
			m_Guarded++;
		}
		else if (hit.Damage > 0)
			m_Struck = true;
	}

	void TutorialDirector::Shoot(World& world, Vec2 target, int32_t damage)
	{
		const Vec2 statue = PocketOf(m_Status.Step).Statue;
		AbilityContext context;
		context.Direction = Normalize(target - statue);
		context.Origin = statue + context.Direction * 0.9f;
		context.Target = target;
		context.Side = Team::Enemies;
		context.BaseDamage = damage;
		context.PushScale = 0.05f;
		context.RangeScale = ShotReach;
		context.ProjectileSpeedScale = ShotSpeed;
		ExecuteAbility(world, AbilityId::EmberBolt, context);
	}

	TutorialDirector::Verdict TutorialDirector::JudgeShots(World& world, Vec2 player) const
	{
		if (m_Struck)
			return Verdict::Struck;
		bool flying = false;
		EntityRegistry& entities = world.GetEntities();
		entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			flying = flying || (transform && projectile.Side == Team::Enemies && Dot(projectile.Velocity, player - transform->Position) > 0.0f);
		});
		return flying ? Verdict::Flying : Verdict::Clean;
	}

	void TutorialDirector::UpdateDodge(World& world, Vec2 player, float dt)
	{
		if (m_InFlight)
		{
			const Verdict verdict = JudgeShots(world, player);
			if (verdict == Verdict::Flying)
				return;
			m_InFlight = false;
			m_Timer = ShotDelay;
			if (verdict == Verdict::Struck)
				m_Status.Hint = ShoreHint::TookHit;
			else if (m_Rolled)
				Score(world);
			else
				m_Status.Hint = ShoreHint::Sidestepped;
			return;
		}
		m_Timer -= dt;
		m_Status.Charge = uint8_t(std::lround(255.0f * std::clamp(1.0f - m_Timer / ChargeSeconds, 0.0f, 1.0f)));
		if (m_Timer > 0.0f)
			return;
		m_Status.Charge = 0;
		m_Rolled = false;
		m_Struck = false;
		m_InFlight = true;
		Shoot(world, player, DodgeDamage);
	}

	void TutorialDirector::UpdateShield(World& world, Vec2 player, float dt)
	{
		m_Timer -= dt;
		if (!m_InFlight)
		{
			m_Status.Charge = uint8_t(std::lround(255.0f * std::clamp(1.0f - m_Timer / ChargeSeconds, 0.0f, 1.0f)));
			if (m_Timer > 0.0f)
				return;
			m_Status.Charge = 0;
			m_InFlight = true;
			m_Shots = 0;
			m_Blocked = 0;
			m_Struck = false;
		}
		if (m_Shots < ShoreVolley)
		{
			if (m_Timer <= 0.0f)
			{
				Shoot(world, player, ShieldDamage);
				m_Shots++;
				m_Timer = VolleyInterval;
			}
			return;
		}
		const Verdict verdict = JudgeShots(world, player);
		if (verdict == Verdict::Flying)
			return;
		m_InFlight = false;
		m_Timer = VolleyDelay;
		if (verdict == Verdict::Clean && m_Blocked > 0)
			Score(world);
		else
			m_Status.Hint = verdict == Verdict::Struck ? ShoreHint::TookHit : ShoreHint::Unshielded;
	}

	void TutorialDirector::UpdateDuel(World& world, float dt)
	{
		if (m_Downed)
		{
			m_Downed = false;
			m_Status.Hint = ShoreHint::Defeated;
			if (m_Apprentice.IsValid())
				world.QueueDestroy(m_Apprentice);
			m_Apprentice = {};
			m_Timer = DuelDelay;
			ClearShots(world);
			return;
		}
		if (m_Apprentice.IsValid())
			return;
		if (!NearestPlayer(world, ShoreDuelSpot) || (m_Timer -= dt) > 0.0f)
			return;
		m_Apprentice = world.SpawnEnemy(EntityKind::Apprentice, ShoreDuelSpot);
		if (Transform* transform = world.GetEntities().TryGet<Transform>(m_Apprentice))
			transform->Facing = -0.5f * Pi;
		if (Enemy* enemy = world.GetEntities().TryGet<Enemy>(m_Apprentice))
			enemy->AttackCooldown = DuelDelay;
	}

	void TutorialDirector::NoteRoll(const World& world, Vec2 position, Vec2 direction)
	{
		std::optional<Vec2> threat;
		if (m_Status.Step == ShoreStep::Dodge && !m_Status.Crossing)
		{
			threat = PocketOf(m_Status.Step).Statue;
			EntityRegistry& entities = const_cast<World&>(world).GetEntities();
			entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
			{
				const Transform* transform = entities.TryGet<Transform>(entity);
				m_Rolled = m_Rolled || (transform && projectile.Side == Team::Enemies && LengthSquared(transform->Position - position) <= RollNear * RollNear);
			});
		}
		else if (m_Status.Step == ShoreStep::Duel)
			if (const Transform* transform = world.GetEntities().TryGet<Transform>(m_Apprentice))
				threat = transform->Position;
		if (!threat || LengthSquared(direction) < 1e-4f || LengthSquared(*threat - position) < 1e-4f)
			return;
		const Vec2 toward = Normalize(*threat - position);
		const Vec2 heading = Normalize(direction);
		const float along = Dot(heading, toward);
		const size_t side = along > 0.75f ? 3u : along < -0.75f ? 2u : Dot(heading, Perpendicular(toward)) > 0.0f ? 0u : 1u;
		m_Rolls[side] = uint8_t(std::min(m_Rolls[side] + 1, 255));
	}

	void TutorialDirector::NoteSlain(World& world)
	{
		m_Apprentice = {};
		if (m_Status.Step == ShoreStep::Strike && !m_Status.Cleared)
			Score(world);
		else if (m_Status.Step == ShoreStep::Duel && !m_Status.Cleared)
			Score(world);
	}

	void TutorialDirector::PickHabit()
	{
		constexpr ShoreHabit Rolls[] = { ShoreHabit::RollLeft, ShoreHabit::RollRight, ShoreHabit::RollBack, ShoreHabit::RollForward };
		const size_t favourite = size_t(std::max_element(m_Rolls.begin(), m_Rolls.end()) - m_Rolls.begin());
		if (m_Rolls[favourite] >= HabitMinimum)
		{
			m_Status.Habit = Rolls[favourite];
			m_Status.HabitCount = m_Rolls[favourite];
		}
		else if (m_Guarded >= HabitMinimum)
		{
			m_Status.Habit = ShoreHabit::Shield;
			m_Status.HabitCount = uint8_t(std::min<uint32_t>(m_Guarded, 255u));
		}
		else
			m_Status.Habit = ShoreHabit::Still;
	}

	void TutorialDirector::Update(World& world, float dt)
	{
		const ShorePocket& pocket = PocketOf(m_Status.Step);
		const std::optional<Vec2> player = NearestPlayer(world, pocket.Center);
		if (m_Status.Cleared)
		{
			if ((m_Rest -= dt) <= 0.0f)
				Enter(world, ShoreStep(uint8_t(m_Status.Step) + 1), m_Status.Step != ShoreStep::Duel);
			return;
		}
		if (m_Status.Crossing)
		{
			if (player && (player->y >= pocket.Center.y || LengthSquared(*player - pocket.Center) <= pocket.Enter * pocket.Enter))
				m_Status.Crossing = false;
			return;
		}
		if (m_Status.Step != ShoreStep::Duel)
		{
			m_Downed = false;
			Heal(world, MercyHealth);
		}
		switch (m_Status.Step)
		{
		case ShoreStep::Walk:
			if (player && LengthSquared(*player - ShoreLight) <= ShoreLightReach * ShoreLightReach)
				Score(world);
			break;
		case ShoreStep::Dodge:
			if (player)
				UpdateDodge(world, *player, dt);
			break;
		case ShoreStep::Shield:
			if (player)
				UpdateShield(world, *player, dt);
			break;
		case ShoreStep::Duel:
			UpdateDuel(world, dt);
			break;
		default:
			break;
		}
	}
}
