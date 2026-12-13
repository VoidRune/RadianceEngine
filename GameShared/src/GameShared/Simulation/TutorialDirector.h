#pragma once
#include "GameShared/Content/WakingShore.h"
#include "GameShared/Entity/EntityRegistry.h"
#include "GameShared/Simulation/HitEvent.h"
#include <array>
#include <cstdint>

namespace Game
{
	class World;

	class TutorialDirector
	{
	public:
		void Begin(World& world, ShoreStep step);
		void Update(World& world, float dt);
		void NoteRoll(const World& world, Vec2 position, Vec2 direction);
		void NoteHit(const HitEvent& hit);
		void NoteSlain(World& world);
		void NoteDowned() { m_Downed = true; }

		const ShoreStatus& GetStatus() const { return m_Status; }
		Vec2 GetRespawn() const { return PocketOf(m_Status.Step).Respawn; }

	private:
		enum class Verdict : uint8_t
		{
			Flying,
			Clean,
			Struck,
		};

		void Enter(World& world, ShoreStep step, bool crossing);
		void Score(World& world);
		void Shoot(World& world, Vec2 target, int32_t damage);
		Verdict JudgeShots(World& world, Vec2 player) const;
		void UpdateDodge(World& world, Vec2 player, float dt);
		void UpdateShield(World& world, Vec2 player, float dt);
		void UpdateDuel(World& world, float dt);
		void PickHabit();
		void Heal(World& world, float share) const;

		ShoreStatus m_Status;
		float m_Timer = 0.0f;
		float m_Rest = 0.0f;
		uint32_t m_Shots = 0;
		bool m_InFlight = false;
		bool m_Rolled = false;
		bool m_Struck = false;
		bool m_Downed = false;
		uint32_t m_Blocked = 0;
		uint32_t m_Guarded = 0;
		std::array<uint8_t, 4> m_Rolls{};
		Entity m_Apprentice;
	};
}
