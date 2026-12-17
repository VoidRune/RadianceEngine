#pragma once
#include "GameShared/Content/Rift.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Entity/Components.h"
#include "GameShared/Simulation/PlayerInput.h"
#include "GameShared/World/Collision.h"
#include "GameShared/World/Level.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace Game
{
	inline float DodgeReady(const PlayerTraits& traits)
	{
		return float(std::max<uint8_t>(traits.DodgeCharges, 1) - 1) * traits.Dodge.Cooldown + 1e-4f;
	}

	inline uint32_t DodgesReady(const PlayerState& state, const PlayerTraits& traits)
	{
		const uint32_t charges = std::max<uint8_t>(traits.DodgeCharges, 1);
		if (traits.Dodge.Cooldown <= 0.0f)
			return charges;
		const uint32_t spent = uint32_t(std::ceil(std::max(state.DodgeCooldown - 1e-4f, 0.0f) / traits.Dodge.Cooldown));
		return spent >= charges ? 0u : charges - spent;
	}

	inline constexpr float PortalCooldownSeconds = 0.75f;
	inline constexpr float FallSeconds = 1.2f;
	inline constexpr float LiftSeconds = 0.8f;

	struct CollapsePlan;

	struct ArenaState
	{
		const CollapsePlan* Plan = nullptr;
		float Clock = -1e5f;
		bool Deadly = false;
		const CollapsePlan* Field = nullptr;
	};

	struct PlayerActions
	{
		uint8_t Released = 0;
		uint8_t Recast = 0;
		uint8_t Overloaded = 0;
		uint8_t Overcast = 0;
		uint8_t Weave = 0;
		uint8_t Resolved = 0;
		float Resolve = 0.0f;
		float BloodCost = 0.0f;
		float ManaBefore = 0.0f;
		float Charge = 0.0f;
		AbilityId RecastAbility = AbilityId::Count;
		Vec2 RecastPoint;
		float RecastAge = 0.0f;
		uint8_t Barraged = 0;
		Vec2 BarragePoint;
		uint8_t BarrageCharges = 0;
		uint8_t FollowUps = 0;
		uint8_t FollowUpCharges = 0;
		uint8_t Command = 0;
		Vec2 CommandPoint;
		Vec2 Direction;
		float AimDistance = 0.0f;
		Vec2 CastPoint;
		Vec2 CastAim;
		int32_t Portal = -1;
		uint8_t Ambushed = 0;
		float Overheat = 0.0f;
		Vec2 RecallFrom;
		bool Recalled = false;
		bool Reformed = false;
		bool Bashed = false;
		bool Dodged = false;
		bool Fell = false;
		bool Landed = false;
		bool Raised = false;

		bool HasReleased(uint32_t slot) const { return (Released & (1u << slot)) != 0; }
		bool HasRecast(uint32_t slot) const { return (Recast & (1u << slot)) != 0; }
		bool HasFollowUp(uint32_t slot) const { return (FollowUps & (1u << slot)) != 0; }
		bool HasBarraged(uint32_t slot) const { return (Barraged & (1u << slot)) != 0; }
		bool HasCommand(uint32_t slot) const { return (Command & (1u << slot)) != 0; }
		bool Teleported() const { return Portal >= 0; }
	};

	bool IsInPortalRange(const Level& level, Vec2 position, uint32_t portal);
	bool CanCast(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	float SpellCost(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	bool CanOvercast(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	float OvercastPrice(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	bool IsCrescendo(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	bool IsOverloaded(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	bool AwaitsNovaRecast(const PlayerState& state, uint32_t slot);
	bool HoldsCooldown(const PlayerState& state, uint32_t slot);
	bool CommandsBrood(const PlayerState& state, uint32_t slot);
	bool IsCharged(const SkillTraits& skill);
	float ChargePower(const PlayerState& state, const SkillTraits& skill);
	bool AwaitsCombo(const PlayerState& state, uint32_t slot);
	AbilityId ComboStepOf(const PlayerState& state, const PlayerTraits& traits, uint32_t slot);
	float ComboWindup(const SkillTraits& skill, AbilityId swing);
	float SwordLungeDistance(AbilityId swing, float aimDistance);
	bool InSwordCombo(const PlayerState& state, const PlayerTraits& traits);
	void BreakSwordCombo(PlayerState& state, const PlayerTraits& traits);
	void EndCombo(PlayerState& state);
	Vec2 GetGroundTarget(const Level& level, Vec2 origin, Vec2 direction, float aimDistance, float range);
	bool AimsFromPoint(AbilityId ability);
	bool IsSpellGround(const Level& level, const ArenaState& arena, Vec2 position);
	std::optional<Vec2> PinSpot(const Level& level, const ArenaState& arena, Vec2 position, float radius, Vec2 direction);
	bool IsPinnable(EntityKind kind);
	uint8_t PackPin(float distance);
	uint8_t RiftFooting(const Level& level, const ArenaState& arena, const RiftShape& shape);
	Vec2 GetSpikeOrigin(const Level& level, const ArenaState& arena, Vec2 origin, Vec2 direction, float aimDistance, float range);
	Vec2 BarragePoint(const Level& level, const ArenaState& arena, Vec2 previous, Vec2 origin, Vec2 direction, float aimDistance, float range);
	Vec2 SteerSpike(Vec2 point, Vec2 aim, Vec2 cursor);
	bool IsGuard(const SkillTraits& skill);
	int32_t GuardSlot(const PlayerTraits& traits);
	bool IsGuarding(const PlayerState& state, const PlayerTraits& traits);
	bool IsGuardBroken(const PlayerState& state, const PlayerTraits& traits);
	float GuardLeft(const PlayerState& state, const PlayerTraits& traits);
	float GuardBreakCooldown(const SkillTraits& skill);
	void BreakGuard(PlayerState& state, const PlayerTraits& traits);
	bool GuardContact(Vec2 from, Vec2 to, Vec2 center, float facing, float radius, float& parameter, float halfArc = -1.0f);
	float GuardArc(const PlayerTraits& traits);
	int32_t WardSlot(const PlayerTraits& traits);
	bool IsWarded(const PlayerState& state);
	float WardDurability(const PlayerTraits& traits);
	void BreakWard(PlayerState& state, const PlayerTraits& traits);
	bool IsSupported(const Level& level, const ArenaState& arena, Vec2 position);
	PlayerActions SimulatePlayer(const Level& level, Transform& transform, PlayerState& state, const PlayerTraits& traits, const PlayerInput& input, float dt, std::span<const BodyCircle> bodies = {}, const ArenaState& arena = {});
}
