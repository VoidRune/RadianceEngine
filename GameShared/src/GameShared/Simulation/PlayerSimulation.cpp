#include "PlayerSimulation.h"
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/Fighters.h"
#include "GameShared/Content/Pvp.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float ReadyEpsilon = 1e-4f;
		constexpr float LungeStandoff = 0.75f;
		constexpr uint32_t CastPriority[] = { 1, 2, 3, 4, 0 };
		static_assert(std::size(CastPriority) == AbilitySlots);
		constexpr float ShoveOverVoid = 1.5f;
		constexpr float LedgeClearance = 0.8f;
		constexpr float FallDrag = 1.1f;
		constexpr float DashCarry = 0.35f;
		constexpr float FootingStep = 0.75f;
		constexpr float LiftRate = 7.5f;
		constexpr float LandingGrace = 0.4f;

		constexpr float SwallowDepth = 0.25f;
		constexpr float CrackStride = 0.6f;
		constexpr float CarryReach = 6.0f;
		constexpr float LandingProbe = 0.05f;
		constexpr float DashStretch = 1.25f;
		constexpr float RescueReach = 1.5f;

		constexpr uint32_t FullSupport = 9;

		float SlowScale(const PlayerState& state)
		{
			return state.Chill > 0.0f ? ChilledMoveScale : state.Rime > 0.0f ? RimeMoveScale : 1.0f;
		}

		void Cool(float& timer, float dt)
		{
			timer = std::max(timer - dt, 0.0f);
		}

		const CollapsePlan& PlanOf(const ArenaState& arena)
		{
			static const CollapsePlan Still{ .StartRadius = 1e9f, .Steady = true };
			return arena.Plan ? *arena.Plan : Still;
		}

		uint32_t SupportDepth(const Level& level, const ArenaState& arena, Vec2 position, float margin)
		{
			if (!IsSupported(level, arena, position))
				return 0;
			uint32_t depth = 1;
			for (int32_t i = 0; i < 8; i++)
				depth += IsSupported(level, arena, position + FromAngle(float(i) * (Pi * 0.25f)) * margin) ? 1u : 0u;
			return depth;
		}

		float GapDepth(const Level& level, const ArenaState& arena, Vec2 position)
		{
			if (IsSupported(level, arena, position))
				return 0.0f;
			const Plateau* rim = RimPlateau(level);
			const float distance = rim ? rim->RimDistance(position) : 0.0f;
			return distance < 0.0f ? -distance : 1e3f;
		}

		bool LandsOn(const Level& level, Vec2 position)
		{
			if (const Plateau* rim = RimPlateau(level))
				return rim->RimDistance(position) >= VoidLedge;
			if (level.Floating)
				return level.Map.IsWalkableAt(position) && !IsOverVoid(level, position);
			return true;
		}

		bool Carried(const Level& level, const PlayerState& state, Vec2 position)
		{
			const float speed = Length(state.Push);
			if (speed <= PushStop)
				return false;
			const float decay = PushFriction * SurfaceFriction(level, position) * (state.Slick > 0.0f ? BlackIceFriction : 1.0f);
			const float reach = std::min(speed / std::max(decay, 1e-3f), CarryReach);
			const Vec2 direction = state.Push / speed;
			const int32_t steps = int32_t(reach / LandingProbe);
			for (int32_t i = 1; i <= steps; i++)
				if (LandsOn(level, position + direction * (float(i) * LandingProbe)))
					return true;
			return false;
		}

		float SafeDash(const Level& level, Vec2 from, Vec2 direction, float distance)
		{
			if ((!level.Skyborne && !level.Floating) || distance <= 0.0f)
				return distance;
			const float footing = level.Map.GetHeight(from);
			const auto lands = [&](float travel)
			{
				const Vec2 point = from + direction * travel;
				if (!LandsOn(level, point))
					return false;
				return !level.Floating || !CrossesVoid(level, from, point) || std::abs(level.Map.GetHeight(point) - footing) <= FootingStep;
			};
			if (lands(distance))
				return distance;
			const int32_t stretch = int32_t(distance * (DashStretch - 1.0f) / LandingProbe);
			for (int32_t i = 1; i <= stretch; i++)
				if (lands(distance + float(i) * LandingProbe))
					return distance + float(i) * LandingProbe;
			for (int32_t i = int32_t(distance / LandingProbe); i > 0; i--)
				if (lands(float(i) * LandingProbe))
					return float(i) * LandingProbe;
			return 0.0f;
		}

		bool Rescue(const Level& level, Vec2& position)
		{
			if (const Plateau* rim = RimPlateau(level))
			{
				Vec2 point = position;
				for (int32_t i = 0; i < 6 && rim->RimDistance(point) < VoidLedge; i++)
				{
					const Vec2 slope = rim->Gradient(rim->Rim, point);
					if (LengthSquared(slope) < 1e-8f)
						break;
					point += Normalize(slope) * (VoidLedge + 0.02f - rim->RimDistance(point));
				}
				if (!LandsOn(level, point) || LengthSquared(point - position) > RescueReach * RescueReach)
					return false;
				position = point;
				return true;
			}
			for (int32_t ring = 1; float(ring) * LandingProbe * 2.0f <= RescueReach; ring++)
				for (int32_t i = 0; i < 16; i++)
					if (const Vec2 point = position + FromAngle(float(i) * (Pi / 8.0f)) * (float(ring) * LandingProbe * 2.0f); LandsOn(level, point))
					{
						position = point;
						return true;
					}
			return false;
		}

		Vec2 HoldRim(const Level& level, const Plateau& rim, Vec2 position, Vec2 delta, Vec2 moved, std::span<const BodyCircle> bodies)
		{
			const float before = rim.RimDistance(position);
			const float floor = std::min(before, VoidLedge) - 1e-3f;
			const float length = Length(delta);
			const Vec2 heading = length > 1e-6f ? delta / length : Vec2{};
			const auto keeps = [&](Vec2 point)
			{
				const float distance = rim.RimDistance(point);
				if (distance >= floor)
					return true;
				return -distance < SwallowDepth && length > 1e-6f && rim.RimDistance(point + heading * CrackStride) >= VoidLedge;
			};
			if (keeps(moved))
				return moved;
			Vec2 slope = rim.Gradient(rim.Rim, moved);
			if (LengthSquared(slope) < 1e-8f)
				slope = rim.Gradient(rim.Rim, position);
			if (LengthSquared(slope) < 1e-8f)
				return position;
			const Vec2 inward = Normalize(slope);
			const Vec2 along = delta - inward * std::min(Dot(delta, inward), 0.0f);
			Vec2 slid = MoveCircle(level, position, PlayerRadius, along, bodies, true);
			if (!keeps(slid))
				slid += inward * (floor + 1e-3f - rim.RimDistance(slid));
			return keeps(slid) ? slid : position;
		}

		void Strike(const ArenaState& arena, float dt, const Transform& transform, PlayerState& state)
		{
			const CollapsePlan* plan = arena.Plan ? arena.Plan : arena.Field;
			if (!arena.Deadly || !plan || plan->Shape != BrawlShape::Peak || !state.Alive || state.IsFalling() || state.Invulnerable > 0.0f)
				return;
			const LightningBolt* bolt = BoltStriking(*plan, transform.Position, arena.Clock, arena.Clock + dt);
			if (!bolt)
				return;
			Vec2 away = transform.Position - bolt->Center;
			if (LengthSquared(away) < 0.04f)
				away = FromAngle(2.0f * Pi * CollapseNoise(int32_t(bolt->Time * 64.0f), 0x7A7B, plan->Seed));
			state.Push += Normalize(away) * BoltPush;
			state.Stun = std::max(state.Stun, BoltStun);
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
		}

		float PushControl(const PlayerState& state)
		{
			return 1.0f - std::min(Length(state.Push) / PushControlSpeed, PushControlLoss);
		}

		void DecayPush(const Level& level, Vec2 position, PlayerState& state, float dt)
		{
			state.Push *= std::exp(-PushFriction * SurfaceFriction(level, position) * (state.Slick > 0.0f ? BlackIceFriction : 1.0f) * dt);
			if (LengthSquared(state.Push) < PushStop * PushStop)
				state.Push = {};
		}

		Vec2 MoveAndBrake(const Level& level, PlayerState& state, Vec2 position, Vec2 delta, std::span<const BodyCircle> bodies)
		{
			const bool shoved = level.Floating && LengthSquared(state.Push) > ShoveOverVoid * ShoveOverVoid;
			const Vec2 moved = MoveCircle(level, position, PlayerRadius, delta, bodies, shoved);
			const float wanted = LengthSquared(delta);
			if (wanted <= 1e-10f || LengthSquared(state.Push) <= 0.0f)
				return moved;
			const Vec2 blocked = position + delta - moved;
			if (level.Bouncy && state.Stun <= 0.0f && LengthSquared(blocked) > 1e-8f && LengthSquared(state.Push) > BounceSpeed * BounceSpeed)
			{
				const Vec2 normal = Normalize(blocked);
				if (const float into = Dot(state.Push, normal); into > 0.0f)
				{
					state.Push -= normal * (into * (1.0f + IceBounce));
					return moved;
				}
			}
			state.Push *= std::clamp(Dot(moved - position, delta) / wanted, 0.0f, 1.0f);
			return moved;
		}

		Vec2 MoveOnSky(const Level& level, const ArenaState& next, PlayerState& state, Vec2 position, Vec2 delta, std::span<const BodyCircle> bodies)
		{
			Vec2 moved = MoveCircle(level, position, PlayerRadius, delta, bodies, true);
			const Plateau* rim = RimPlateau(level);
			if (rim && LengthSquared(state.Push) <= ShoveOverVoid * ShoveOverVoid)
				moved = HoldRim(level, *rim, position, delta, moved, bodies);
			else if (LengthSquared(state.Push) <= ShoveOverVoid * ShoveOverVoid)
			{
				const uint32_t before = SupportDepth(level, next, position, VoidLedge);
				const auto keeps = [&](Vec2 point)
				{
					const uint32_t after = SupportDepth(level, next, point, VoidLedge);
					return after >= FullSupport || (after > 0 && after >= before);
				};
				if (before > 0 && !keeps(moved))
				{
					const Vec2 alongX = MoveCircle(level, position, PlayerRadius, Vec2(delta.x, 0.0f), bodies, true);
					const Vec2 alongY = MoveCircle(level, position, PlayerRadius, Vec2(0.0f, delta.y), bodies, true);
					const bool x = keeps(alongX);
					const bool y = keeps(alongY);
					if (x && (!y || LengthSquared(alongX - position) >= LengthSquared(alongY - position)))
						moved = alongX;
					else if (y)
						moved = alongY;
					else
						moved = position;
				}
			}
			const float wanted = LengthSquared(delta);
			if (wanted > 1e-10f && LengthSquared(state.Push) > 0.0f)
				state.Push *= std::clamp(Dot(moved - position, delta) / wanted, 0.0f, 1.0f);
			return moved;
		}

		Vec2 StayInPit(const Level& level, Vec2 from, Vec2 to)
		{
			return UsesForge(level) && !OnForgePlate(from) ? KeepInPit(to) : to;
		}

		bool ClimbsOutOfPit(const PlayerState& state)
		{
			return state.DashSpeed <= 0.0f;
		}

		Vec2 Move(const Level& level, const ArenaState& next, PlayerState& state, Vec2 position, Vec2 delta, std::span<const BodyCircle> bodies)
		{
			if (level.Skyborne)
				return MoveOnSky(level, next, state, position, delta, bodies);
			return StayInPit(level, position, MoveAndBrake(level, state, position, delta, bodies));
		}

		void DashStep(const Level& level, Transform& transform, PlayerState& state, Vec2 delta)
		{
			const Vec2 from = transform.Position;
			transform.Position = MoveCircle(level, from, PlayerRadius, delta, {}, level.Floating);
			if (!ClimbsOutOfPit(state))
				transform.Position = StayInPit(level, from, transform.Position);
			if (CrossesVoid(level, from, transform.Position))
				state.Airborne = true;
		}

		bool ShadeOverHazard(const Level& level, const ArenaState& arena, Vec2 position)
		{
			if (IsOverVoid(level, position))
				return true;
			return (level.Skyborne || arena.Plan) && !IsSupported(level, arena, position);
		}

		void StartShade(PlayerState& state, const PlayerTraits& traits)
		{
			state.Shade = traits.ShadeTime;
			state.ShadeGrace = ShadeGrace;
			state.ShadeAge = 0.0f;
			state.DashDistance = 0.0f;
			state.Push = {};
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			state.Invulnerable = std::max(state.Invulnerable, ShadeWard);
		}

		void Reform(PlayerState& state, PlayerActions& actions, const PlayerTraits& traits)
		{
			state.ShadeSettle = ShadeSettleSeconds;
			actions.Reformed = true;
			if (HasCard(traits.Cards, CardId::Ambush))
				state.Ambush = AmbushSeconds;
			if (state.RecastSlot >= 0 && AbilityId(state.RecastAbility) == AbilityId::Warp)
			{
				state.RecastTimer = RecallWindow;
				state.RecastAge = 0.0f;
			}
		}

		void StepShade(const Level& level, const ArenaState& next, Transform& transform, PlayerState& state, PlayerActions& actions, const PlayerTraits& traits, Vec2 move, float dt)
		{
			const float age = state.ShadeAge + 0.5f * dt;
			const float launch = std::clamp(age / ShadeLaunchSeconds, 0.0f, 1.0f);
			const float ease = launch * launch * (3.0f - 2.0f * launch);
			const float peak = (age - ShadeOvershootAt) / ShadeOvershootWidth;
			const float overshoot = ShadeOvershoot * std::exp(-peak * peak);
			const float land = std::clamp(state.Shade / ShadeRampOut, 0.0f, 1.0f);
			const float boost = ShadeBoostStart + (ShadeBoostEnd - ShadeBoostStart) * std::clamp(age / std::max(traits.ShadeTime, 1e-3f), 0.0f, 1.0f);
			const float burst = 1.0f + (boost * ease + overshoot) * land;
			const float speed = traits.MoveSpeed * burst * SlowScale(state);
			state.ShadeAge += dt;
			const Vec2 from = transform.Position;
			transform.Position = MoveCircle(level, from, PlayerRadius, move * (speed * dt), {}, level.Floating);
			if (CrossesVoid(level, from, transform.Position))
				state.Airborne = true;
			if (state.Shade > 0.0f)
				state.Shade = std::max(state.Shade - dt, 0.0f);
			else
				state.ShadeGrace = std::max(state.ShadeGrace - dt, 0.0f);
			if (state.Shade <= 0.0f && !ShadeOverHazard(level, next, transform.Position))
				state.ShadeGrace = 0.0f;
			if (!state.IsShaded())
			{
				Reform(state, actions, traits);
				return;
			}
			state.Invulnerable = std::max(state.Invulnerable, ShadeWard);
		}

		void Topple(PlayerState& state, PlayerActions& actions, bool dashed)
		{
			if (dashed)
				state.Push += state.DashDirection * (state.DashSpeed * DashCarry);
			state.Fall = ReadyEpsilon;
			state.DashDistance = 0.0f;
			state.Airborne = false;
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			actions.Fell = true;
		}

		void Footing(const Level& level, const ArenaState& next, Transform& transform, PlayerState& state, PlayerActions& actions, bool dashed)
		{
			if (level.Skyborne)
			{
				if (state.IsDashing())
					return;
				if (GapDepth(level, next, transform.Position) >= SwallowDepth)
				{
					if (dashed && Rescue(level, transform.Position))
						return;
					if (!Carried(level, state, transform.Position))
						Topple(state, actions, false);
				}
				else if (SupportDepth(level, next, transform.Position, LedgeClearance) >= FullSupport)
					state.Ledge = transform.Position;
				return;
			}
			if (!level.Floating)
				return;
			if (IsOverVoid(level, transform.Position))
			{
				if (state.IsDashing())
				{
					state.Airborne = true;
					return;
				}
				if (!dashed || !Rescue(level, transform.Position))
				{
					if (!Carried(level, state, transform.Position))
						Topple(state, actions, false);
					return;
				}
			}
			const float height = level.Map.GetHeight(transform.Position);
			if (state.Airborne && !dashed && std::abs(height - state.Footing) > FootingStep)
			{
				Topple(state, actions, true);
				return;
			}
			state.Airborne = false;
			state.Footing = height;
			if (!state.IsDashing() && GetVoidClearance(level, transform.Position, LedgeClearance) >= LedgeClearance)
				state.Ledge = transform.Position;
		}

		void Plunge(const Level& level, const ArenaState& arena, Transform& transform, PlayerState& state, PlayerActions& actions, float dt)
		{
			state.Fall += dt;
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			state.DashDistance = 0.0f;
			state.Shade = 0.0f;
			state.ShadeGrace = 0.0f;
			if (state.Fall < FallSeconds || (level.Skyborne && arena.Deadly))
			{
				transform.Position = FallDrift(level, transform.Position, state.Push, dt);
				state.Push *= std::exp(-FallDrag * dt);
				return;
			}
			state.Push = {};
			const Vec2 ledge = state.Ledge;
			const bool standing = level.Skyborne ? IsSupported(level, arena, ledge) : level.Map.IsWalkableAt(ledge);
			const Vec2 home = standing ? ledge : level.PlayerSpawn;
			transform.Position += (home - transform.Position) * (1.0f - std::exp(-LiftRate * dt));
			if (state.Fall < FallSeconds + LiftSeconds)
				return;
			transform.Position = home;
			state.Ledge = home;
			state.Fall = 0.0f;
			state.Invulnerable = std::max(state.Invulnerable, LandingGrace);
			actions.Landed = true;
		}

		void StartDash(PlayerState& state, const AbilityDef& ability, Vec2 direction, float distance)
		{
			state.DashDirection = direction;
			state.DashDistance = distance;
			state.DashSpeed = ability.DashDuration > 0.0f ? ability.DashDistance / ability.DashDuration : 0.0f;
			state.Invulnerable = std::max(state.Invulnerable, ability.Invulnerability);
		}

		Vec2 LungeStep(const SkillTraits& skill, Vec2 aim, float aimDistance, float before, float after)
		{
			const float lunge = GetAbility(skill.Ability).Lunge;
			if (lunge <= 0.0f || skill.CastTime <= ReadyEpsilon)
				return {};
			const float elapsed = std::clamp(before, 0.0f, skill.CastTime) - std::clamp(after, 0.0f, skill.CastTime);
			return aim * std::min(lunge * elapsed / skill.CastTime, std::max(aimDistance - LungeStandoff, 0.0f));
		}

		bool CaughtByStars(const Level& level, Vec2 origin, AbilityId spell, Vec2 aim, float aimDistance)
		{
			const Landmark* observatory = level.FindLandmark(LandmarkKind::Observatory);
			if (!observatory || LengthSquared(origin - observatory->Position) > observatory->Radius * observatory->Radius)
				return false;
			const Vec2 target = origin + aim * aimDistance;
			return std::any_of(level.Constellations.begin(), level.Constellations.end(), [&](const Constellation& constellation) { return constellation.Spell == spell && LengthSquared(target - constellation.Position) <= constellation.Radius * constellation.Radius; });
		}

		float CastPace(const PlayerState& state, const PlayerTraits& traits)
		{
			return 1.0f + traits.TempoStep * float(state.TempoStacks);
		}

		Vec2 SwordLunge(const PlayerState& state, const PlayerTraits& traits, uint32_t slot, Vec2 aim, Vec2 move, float aimDistance, float before, float after)
		{
			const float pace = Length(move);
			const float toward = pace > SwordLungeInput ? std::clamp((Dot(move / pace, aim) - SwordLungeCone) / (1.0f - SwordLungeCone), 0.0f, 1.0f) : 0.0f;
			if (toward <= 0.0f)
				return {};
			const SkillTraits& skill = traits.Skills[slot];
			const AbilityId swing = ComboStepOf(state, traits, slot);
			const float windup = ComboWindup(skill, swing) / CastPace(state, traits);
			if (windup <= ReadyEpsilon)
				return {};
			const float strike = std::min(SwordStrike, windup);
			const auto eased = [&](float timer)
			{
				const float t = 1.0f - std::clamp(timer / strike, 0.0f, 1.0f);
				return t * t * (3.0f - 2.0f * t);
			};
			return aim * (SwordLungeDistance(swing, aimDistance) * toward * (eased(after) - eased(before)));
		}

		float ComboCost(const PlayerState& state, const PlayerTraits& traits, uint32_t slot, AbilityId swing)
		{
			const float base = GetAbility(traits.Skills[slot].Ability).BrawlMana;
			return base > 0.0f ? SpellCost(state, traits, slot) * GetAbility(swing).BrawlMana / base : 0.0f;
		}

		void OpenCombo(PlayerState& state, const SkillTraits& skill, const ComboDef& combo)
		{
			const float base = combo.Hastens ? BrawlCooldownOf(skill.Ability) : 0.0f;
			const float gap = combo.Gap * (base > ReadyEpsilon ? skill.Cooldown / base : 1.0f);
			state.ComboReach = state.ComboAge + gap;
			state.ComboTimer = gap + combo.Window;
		}

		bool YieldsCombo(const PlayerState& state, const PlayerTraits& traits, const PlayerInput& input, uint32_t combo)
		{
			return std::any_of(std::begin(CastPriority), std::end(CastPriority), [&](uint32_t slot) { return slot != combo && input.IsDown(SlotButton(slot)) && !CommandsBrood(state, slot) && CanCast(state, traits, slot); });
		}

		void FollowUp(PlayerState& state, PlayerActions& actions, const PlayerTraits& traits, uint32_t slot)
		{
			const float cost = ComboCost(state, traits, slot, ComboStepOf(state, traits, slot));
			actions.ManaBefore = state.Mana;
			if (state.Mana + ReadyEpsilon < cost)
				actions.BloodCost += (cost - state.Mana) * traits.BloodRate;
			state.Mana = std::max(state.Mana - cost, 0.0f);
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			actions.FollowUps |= uint8_t(1u << slot);
			actions.FollowUpCharges = state.ComboCharges;
			state.ComboCharges = uint8_t(state.ComboCharges - 1);
			state.ComboQueued = false;
			if (state.ComboCharges > 0)
			{
				if (const ComboDef* combo = FindCombo(traits.Skills[slot].Ability))
					OpenCombo(state, traits.Skills[slot], *combo);
				return;
			}
			EndCombo(state);
			state.Cooldowns[slot] = traits.Skills[slot].Cooldown;
		}

		float RecastWindow(AbilityId ability, const PlayerTraits& traits)
		{
			if (ability == AbilityId::Warp && HasCard(traits.Cards, CardId::ShadowRecall))
				return traits.ShadeTime + ShadeGrace + RecallWindow;
			if (ability == AbilityId::PurpleFireball && HasCard(traits.Cards, CardId::Detonate))
				return DetonateWindow;
			if (ability == AbilityId::ObsidianBlades && HasCard(traits.Cards, CardId::BladeRecall))
				return BladeRecallSeconds + (HasCard(traits.Cards, CardId::GlassHalo) ? GlassHaloSeconds : 0.0f);
			return 0.0f;
		}

		void Release(const Level& level, Vec2 origin, PlayerState& state, PlayerActions& actions, const PlayerTraits& traits, uint32_t slot, Vec2 aim, float aimDistance)
		{
			const SkillTraits& skill = traits.Skills[slot];
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			if (skill.IsEmpty() || !skill.Usable)
				return;
			const bool overloaded = IsOverloaded(state, traits, slot);
			const float price = OvercastPrice(state, traits, slot);
			const float cost = (overloaded ? 0.0f : SpellCost(state, traits, slot)) + price;
			if ((state.Mana + ReadyEpsilon < cost && traits.BloodRate <= 0.0f) || state.Mana + ReadyEpsilon < price)
				return;
			if (price > 0.0f)
			{
				state.Debt = std::min(state.Debt + 1.0f, BorrowedDebtCap);
				actions.Overcast |= uint8_t(1u << slot);
			}
			actions.ManaBefore = state.Mana;
			if (state.Mana + ReadyEpsilon < cost)
				actions.BloodCost += (cost - state.Mana) * traits.BloodRate;
			state.Mana = std::max(state.Mana - cost, 0.0f);
			if (traits.OverloadEvery > 0)
				state.Overload = overloaded ? 0 : uint8_t(state.Overload + 1);
			if (overloaded)
				actions.Overloaded |= uint8_t(1u << slot);
			if (state.Resolve > 0.0f && GetAbility(skill.Ability).BrawlDamage > 0)
			{
				actions.Resolved |= uint8_t(1u << slot);
				actions.Resolve = state.Resolve;
				state.Resolve = 0.0f;
				state.ResolveHold = 0.0f;
			}
			state.Cooldowns[slot] = skill.Cooldown;
			if (traits.WeaveStacks > 0)
			{
				actions.Weave = state.Weave;
				state.Cooldowns[slot] = skill.Cooldown * std::max(1.0f - ArchmageCooldown * float(state.Weave), 0.0f);
				const bool repeated = state.WeaveSpell == uint8_t(skill.Ability);
				state.Weave = repeated ? 0 : state.Weave >= traits.WeaveStacks ? 1 : uint8_t(state.Weave + 1);
				state.WeaveSpell = uint8_t(skill.Ability);
				state.WeaveFade = ArchmageFade;
			}
			if (traits.TempoStep > 0.0f)
			{
				state.TempoStacks = std::min<uint8_t>(uint8_t(state.TempoStacks + 1), TempoMaxStacks);
				state.Tempo = TempoSeconds;
			}
			actions.Released |= uint8_t(1u << slot);
			if (state.Ambush > 0.0f && skill.Ability != AbilityId::Warp)
			{
				actions.Ambushed |= uint8_t(1u << slot);
				state.Ambush = 0.0f;
			}
			if (AimsFromPoint(skill.Ability))
			{
				actions.CastPoint = state.CastPoint;
				actions.CastAim = state.CastAim;
			}
			const AbilityDef& ability = GetAbility(skill.Ability);
			if (const ComboDef* combo = FindCombo(skill.Ability))
			{
				state.ComboSlot = int8_t(slot);
				state.ComboAge = 0.0f;
				state.ComboCharges = uint8_t(ComboFollowUps + ComboBolts(skill.Ability, traits.Cards));
				state.ComboQueued = false;
				OpenCombo(state, skill, *combo);
			}
			else if (const float window = RecastWindow(skill.Ability, traits); window > 0.0f)
			{
				state.RecastSlot = int8_t(slot);
				state.RecastAbility = uint8_t(skill.Ability);
				state.RecastAge = 0.0f;
				state.RecastOrigin = origin;
				state.RecastAim = aim;
				state.RecastReach = 0.0f;
				state.RecastTimer = window;
			}
			else if (skill.Ability == AbilityId::GlacialNova)
			{
				state.RecastSlot = int8_t(slot);
				state.RecastAbility = uint8_t(skill.Ability);
				state.RecastAge = 0.0f;
				state.RecastOrigin = origin;
				state.RecastAim = aim;
				state.RecastReach = GetAbility(AbilityId::GlacialEruption).Reach * traits.AreaScale * skill.AreaScale;
				state.RecastTimer = FrostNovaWindow;
			}
			else if (skill.Ability == AbilityId::EarthSpike && skill.Recasts > 0)
			{
				state.BarrageSlot = int8_t(slot);
				state.BarrageAge = 0.0f;
				state.BarrageOrigin = state.CastPoint;
				state.BarrageReach = BarrageGap;
				state.BarrageTimer = BarrageWindow;
				state.BarrageCharges = skill.Recasts;
			}
			if (skill.Ability == AbilityId::Warp)
			{
				if (!CaughtByStars(level, origin, skill.Ability, aim, aimDistance))
					StartShade(state, traits);
			}
			else if (ability.Kind == AbilityKind::Dash)
			{
				if (!CaughtByStars(level, origin, skill.Ability, aim, aimDistance))
				{
					StartDash(state, ability, aim, SafeDash(level, origin, aim, ability.Range > 0.0f ? std::clamp(aimDistance, 1.0f, ability.Range) : ability.DashDistance));
					state.Push = {};
				}
			}
			else if (ability.Kind == AbilityKind::Ward)
			{
				state.Ward = ability.Ward;
				state.WardLeft = skill.Durability > 0.0f ? skill.Durability : DiamondWardDurability;
				state.WardShatter = 0.0f;
			}
			else if (ability.Kind == AbilityKind::Summon)
			{
				state.BroodSlot = int8_t(slot);
				state.Brood = AshlingBrood;
			}
		}

		bool RaiseGuard(PlayerState& state, PlayerActions& actions, const PlayerTraits& traits, uint32_t slot)
		{
			const float cost = traits.Skills[slot].ManaCost;
			if (state.Mana + ReadyEpsilon < cost && traits.BloodRate <= 0.0f)
				return false;
			actions.ManaBefore = state.Mana;
			if (state.Mana + ReadyEpsilon < cost)
				actions.BloodCost += (cost - state.Mana) * traits.BloodRate;
			state.Mana = std::max(state.Mana - cost, 0.0f);
			state.CastSlot = int8_t(slot);
			state.CastTimer = 0.0f;
			state.Charge = 0.0f;
			state.GuardIdle = 0.0f;
			actions.Raised = true;
			return true;
		}

		void LowerGuard(PlayerState& state, const PlayerTraits& traits)
		{
			const size_t slot = size_t(state.CastSlot);
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			state.Cooldowns[slot] = std::max(state.Cooldowns[slot], traits.Skills[slot].Cooldown);
			state.GuardIdle = 0.0f;
			state.GuardUp = false;
		}

		void TendGuard(PlayerState& state, const PlayerTraits& traits, float dt)
		{
			const int32_t slot = GuardSlot(traits);
			if (slot < 0)
			{
				state.GuardLost = 0.0f;
				state.GuardUp = false;
				return;
			}
			const SkillTraits& skill = traits.Skills[size_t(slot)];
			const bool up = state.CastSlot == slot;
			if (state.GuardUp && !up)
			{
				state.Cooldowns[size_t(slot)] = std::max(state.Cooldowns[size_t(slot)], skill.Cooldown);
				state.GuardIdle = 0.0f;
			}
			state.GuardUp = up;
			if (IsGuardBroken(state, traits))
			{
				if (state.Cooldowns[size_t(slot)] <= ReadyEpsilon)
					state.GuardLost = 0.0f;
				return;
			}
			state.GuardAge = up ? state.GuardAge + dt : 0.0f;
			if (up)
			{
				state.GuardIdle = 0.0f;
				return;
			}
			state.GuardIdle = std::min(state.GuardIdle + dt, HexShieldMendDelay);
			if (state.GuardIdle >= HexShieldMendDelay)
				state.GuardLost = std::max(state.GuardLost - skill.Durability * HexShieldMendRate * dt, 0.0f);
		}

		bool Interrupts(const PlayerState& state, const PlayerTraits& traits, uint8_t pressed)
		{
			const int32_t slot = GuardSlot(traits);
			return slot >= 0 && state.CastSlot != slot && (pressed & uint8_t(SlotButton(uint32_t(slot)))) != 0 && CanCast(state, traits, uint32_t(slot));
		}
	}

	bool IsSupported(const Level& level, const ArenaState& arena, Vec2 position)
	{
		return !IsBrawlLava(level, PlanOf(arena), arena.Plan ? arena.Clock : -1e5f, position);
	}

	bool IsInPortalRange(const Level& level, Vec2 position, uint32_t portal)
	{
		const Portal* target = level.FindPortal(portal);
		return target && LengthSquared(position - target->Position) <= target->Radius * target->Radius;
	}

	bool CanCast(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		const SkillTraits& skill = traits.Skills[slot];
		if (skill.IsEmpty() || !skill.Usable || state.Hush > 0.0f)
			return false;
		if (state.Cooldowns[slot] > ReadyEpsilon)
		{
			if (state.Cooldowns[slot] <= BorrowedGrace || !CanOvercast(state, traits, slot))
				return false;
			const float price = OvercastPrice(state, traits, slot);
			return state.Mana + ReadyEpsilon >= SpellCost(state, traits, slot) + price || ((traits.BloodRate > 0.0f || IsOverloaded(state, traits, slot)) && state.Mana + ReadyEpsilon >= price);
		}
		return state.Mana + ReadyEpsilon >= SpellCost(state, traits, slot) || traits.BloodRate > 0.0f || IsOverloaded(state, traits, slot);
	}

	bool CanOvercast(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		if (slot >= AbilitySlots || !HasCard(traits.Cards, CardId::BorrowedTime))
			return false;
		const SkillTraits& skill = traits.Skills[slot];
		return !skill.IsEmpty() && !IsGuard(skill) && skill.Ability != AbilityId::Chronobreak && !HoldsCooldown(state, slot);
	}

	float OvercastPrice(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		return state.Cooldowns[slot] > BorrowedGrace && CanOvercast(state, traits, slot) ? BorrowedPrice(state.Debt, state.Cooldowns[slot]) : 0.0f;
	}

	float SpellCost(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		const float cost = traits.Skills[slot].ManaCost;
		return traits.WeaveStacks > 0 ? cost * std::max(1.0f - ArchmageMana * float(state.Weave), 0.0f) : cost;
	}

	bool IsCrescendo(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		return traits.WeaveStacks > 0 && slot < AbilitySlots && state.Weave >= traits.WeaveStacks && state.WeaveSpell != uint8_t(traits.Skills[slot].Ability);
	}

	bool IsOverloaded(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		return traits.OverloadEvery > 0 && slot < AbilitySlots && traits.Skills[slot].ManaCost > 0.0f && !IsGuard(traits.Skills[slot]) && state.Overload + 1u >= traits.OverloadEvery;
	}

	bool AwaitsNovaRecast(const PlayerState& state, uint32_t slot)
	{
		return state.RecastSlot == int8_t(slot) && state.RecastTimer > 0.0f && AbilityId(state.RecastAbility) == AbilityId::GlacialNova;
	}

	bool HoldsCooldown(const PlayerState& state, uint32_t slot)
	{
		return (AwaitsNovaRecast(state, slot) && !IsNovaBrittle(state.RecastAge)) || CommandsBrood(state, slot);
	}

	bool CommandsBrood(const PlayerState& state, uint32_t slot)
	{
		return state.Brood > 0 && state.BroodSlot == int8_t(slot);
	}

	bool IsCharged(const SkillTraits& skill)
	{
		return skill.ChargeTime > 0.0f;
	}

	float ChargePower(const PlayerState& state, const SkillTraits& skill)
	{
		const float span = skill.ChargeTime - skill.CastTime;
		return span > ReadyEpsilon ? std::clamp((state.Charge - skill.CastTime) / span, 0.0f, 1.0f) : 1.0f;
	}

	bool AwaitsCombo(const PlayerState& state, uint32_t slot)
	{
		return state.ComboSlot == int8_t(slot) && state.ComboTimer > 0.0f && state.ComboCharges > 0;
	}

	AbilityId ComboStepOf(const PlayerState& state, const PlayerTraits& traits, uint32_t slot)
	{
		const AbilityId ability = slot < AbilitySlots ? traits.Skills[slot].Ability : AbilityId::Count;
		return AwaitsCombo(state, slot) ? ComboStep(ability, state.ComboCharges) : ability;
	}

	float ComboWindup(const SkillTraits& skill, AbilityId swing)
	{
		const float base = GetAbility(skill.Ability).CastTime;
		const float pace = base > ReadyEpsilon ? skill.CastTime / base : 1.0f;
		return GetAbility(swing).CastTime * pace;
	}

	float SwordLungeDistance(AbilityId swing, float aimDistance)
	{
		return std::clamp(aimDistance - SwordStandoff, SwordMinLunge, GetAbility(swing).Lunge);
	}

	void EndCombo(PlayerState& state)
	{
		state.ComboTimer = 0.0f;
		state.ComboSlot = -1;
		state.ComboCharges = 0;
		state.ComboQueued = false;
	}

	bool InSwordCombo(const PlayerState& state, const PlayerTraits& traits)
	{
		const auto sword = [&](int8_t slot) { return slot >= 0 && traits.Skills[size_t(slot)].Ability == AbilityId::CrystalSword; };
		return sword(state.CastSlot) || (sword(state.ComboSlot) && state.ComboTimer > 0.0f);
	}

	void BreakSwordCombo(PlayerState& state, const PlayerTraits& traits)
	{
		if (state.CastSlot >= 0 && traits.Skills[size_t(state.CastSlot)].Ability == AbilityId::CrystalSword)
		{
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
		}
		if (state.ComboSlot >= 0 && traits.Skills[size_t(state.ComboSlot)].Ability == AbilityId::CrystalSword)
			EndCombo(state);
	}

	Vec2 GetGroundTarget(const Level& level, Vec2 origin, Vec2 direction, float aimDistance, float range)
	{
		const Vec2 target = origin + direction * std::clamp(aimDistance, 0.0f, range);
		const float travel = CastSegment(level, origin, target, Block::Projectiles);
		return travel >= 1.0f ? target : Lerp(origin, target, std::max(travel - 0.05f, 0.0f));
	}

	bool AimsFromPoint(AbilityId ability)
	{
		return ability == AbilityId::EarthSpike;
	}

	bool IsSpellGround(const Level& level, const ArenaState& arena, Vec2 position)
	{
		if (arena.Field)
			return !IsBrawlLava(level, *arena.Field, arena.Clock, position);
		return !IsOverVoid(level, position);
	}

	std::optional<Vec2> PinSpot(const Level& level, const ArenaState& arena, Vec2 position, float radius, Vec2 direction)
	{
		const float reach = SpearPinReach + radius;
		const float travel = CastSegment(level, position, position + direction * reach, Block::Projectiles);
		if (travel >= 1.0f)
			return std::nullopt;
		const Vec2 spot = position + direction * std::max(travel * reach - radius, 0.0f);
		return IsSpellGround(level, arena, spot) ? std::optional<Vec2>(spot) : std::nullopt;
	}

	bool IsPinnable(EntityKind kind)
	{
		return kind == EntityKind::Player || kind == EntityKind::Dummy || (FindEnemyDef(kind) && !IsBossKind(kind) && EnemyWeight(kind) > 0.0f);
	}

	uint8_t PackPin(float distance)
	{
		return uint8_t(std::lround(std::clamp(distance / SpearPinReach, 0.0f, 1.0f) * 255.0f));
	}

	uint8_t RiftFooting(const Level& level, const ArenaState& arena, const RiftShape& shape)
	{
		const float length = shape.GetReach() * CastSegment(level, shape.Origin, shape.Origin + shape.Axis * shape.GetReach(), Block::Projectiles);
		uint8_t rows = 0;
		for (uint32_t row = 0; row < RiftRows; row++)
			if (shape.GetRow(row) <= length + 0.05f && IsSpellGround(level, arena, shape.GetPoint(row)))
				rows |= uint8_t(1u << row);
		return rows;
	}

	Vec2 GetSpikeOrigin(const Level& level, const ArenaState& arena, Vec2 origin, Vec2 direction, float aimDistance, float range)
	{
		const Vec2 target = GetGroundTarget(level, origin, direction, aimDistance, range);
		const float reach = Length(target - origin);
		for (float back = 0.0f; back < reach; back += SpikeGroundStep)
			if (const Vec2 point = target - direction * back; IsSpellGround(level, arena, point))
				return point;
		return origin;
	}

	Vec2 BarragePoint(const Level& level, const ArenaState& arena, Vec2 previous, Vec2 origin, Vec2 direction, float aimDistance, float range)
	{
		const Vec2 point = GetSpikeOrigin(level, arena, origin, direction, aimDistance, range);
		const Vec2 away = point - previous;
		if (LengthSquared(away) >= BarrageSpacing * BarrageSpacing)
			return point;
		const Vec2 wanted = previous + (LengthSquared(away) > 1e-4f ? Normalize(away) : direction) * BarrageSpacing;
		const Vec2 offset = wanted - origin;
		const float distance = Length(offset);
		return distance > 1e-3f ? GetSpikeOrigin(level, arena, origin, offset / distance, distance, range) : point;
	}

	Vec2 SteerSpike(Vec2 point, Vec2 aim, Vec2 cursor)
	{
		const Vec2 offset = cursor - point;
		const float distance = Length(offset);
		return distance > SpikeAimDeadzone ? offset / distance : aim;
	}

	bool IsGuard(const SkillTraits& skill)
	{
		return !skill.IsEmpty() && GetAbility(skill.Ability).Kind == AbilityKind::Shield;
	}

	int32_t GuardSlot(const PlayerTraits& traits)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (IsGuard(traits.Skills[slot]))
				return int32_t(slot);
		return -1;
	}

	bool IsGuarding(const PlayerState& state, const PlayerTraits& traits)
	{
		return state.Alive && state.CastSlot >= 0 && IsGuard(traits.Skills[size_t(state.CastSlot)]);
	}

	bool IsGuardBroken(const PlayerState& state, const PlayerTraits& traits)
	{
		const int32_t slot = GuardSlot(traits);
		return slot >= 0 && state.GuardLost >= traits.Skills[size_t(slot)].Durability - ReadyEpsilon;
	}

	float GuardLeft(const PlayerState& state, const PlayerTraits& traits)
	{
		const int32_t slot = GuardSlot(traits);
		return slot >= 0 ? std::max(traits.Skills[size_t(slot)].Durability - state.GuardLost, 0.0f) : 0.0f;
	}

	float GuardBreakCooldown(const SkillTraits& skill)
	{
		const float base = GetAbility(skill.Ability).Cooldown;
		return HexShieldBreakCooldown * (base > ReadyEpsilon ? skill.Cooldown / base : 1.0f);
	}

	void BreakGuard(PlayerState& state, const PlayerTraits& traits)
	{
		const int32_t slot = GuardSlot(traits);
		if (slot < 0)
			return;
		const SkillTraits& skill = traits.Skills[size_t(slot)];
		state.GuardLost = skill.Durability;
		state.GuardIdle = 0.0f;
		state.Cooldowns[size_t(slot)] = std::max(state.Cooldowns[size_t(slot)], GuardBreakCooldown(skill));
		if (state.CastSlot == slot)
		{
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
		}
	}

	int32_t WardSlot(const PlayerTraits& traits)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (!traits.Skills[slot].IsEmpty() && GetAbility(traits.Skills[slot].Ability).Kind == AbilityKind::Ward)
				return int32_t(slot);
		return -1;
	}

	bool IsWarded(const PlayerState& state)
	{
		return state.Alive && state.Ward > 0.0f && state.WardLeft > 0.0f;
	}

	float WardDurability(const PlayerTraits& traits)
	{
		const int32_t slot = WardSlot(traits);
		return slot >= 0 && traits.Skills[size_t(slot)].Durability > 0.0f ? traits.Skills[size_t(slot)].Durability : DiamondWardDurability;
	}

	void BreakWard(PlayerState& state, const PlayerTraits& traits)
	{
		state.Ward = 0.0f;
		state.WardLeft = 0.0f;
		state.WardShatter = DiamondWardShatterSeconds;
		if (const int32_t slot = WardSlot(traits); slot >= 0)
			state.Cooldowns[size_t(slot)] = std::max(state.Cooldowns[size_t(slot)], traits.Skills[size_t(slot)].Cooldown * DiamondWardBreakCooldown);
	}

	float GuardArc(const PlayerTraits& traits)
	{
		return HasCard(traits.Cards, CardId::HexDome) ? Pi : GetAbility(AbilityId::HexShield).HalfArc;
	}

	bool GuardContact(Vec2 from, Vec2 to, Vec2 center, float facing, float radius, float& parameter, float halfArc)
	{
		const AbilityDef& shield = GetAbility(AbilityId::HexShield);
		const Vec2 travel = to - from;
		const Vec2 offset = from - center;
		const float reach = shield.Reach + radius;
		const float along = Dot(offset, travel);
		const float outside = LengthSquared(offset) - reach * reach;
		float t = 0.0f;
		if (outside > 0.0f)
		{
			const float span = LengthSquared(travel);
			const float discriminant = along * along - span * outside;
			if (span < 1e-10f || along >= 0.0f || discriminant < 0.0f)
				return false;
			t = (-along - std::sqrt(discriminant)) / span;
			if (t > 1.0f)
				return false;
		}
		else if (along >= 0.0f)
			return false;
		if (std::abs(AngleBetween(facing, AngleOf(Lerp(from, to, t) - center))) > (halfArc >= 0.0f ? halfArc : shield.HalfArc))
			return false;
		parameter = t;
		return true;
	}

	PlayerActions SimulatePlayer(const Level& level, Transform& transform, PlayerState& state, const PlayerTraits& traits, const PlayerInput& input, float dt, std::span<const BodyCircle> bodies, const ArenaState& arena)
	{
		PlayerActions actions;
		const uint8_t pressed = input.Buttons & ~state.HeldButtons;
		state.HeldButtons = input.Buttons;
		state.Pending = uint8_t((state.Pending | pressed) & input.Buttons);
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (!HoldsCooldown(state, slot))
				Cool(state.Cooldowns[slot], dt);
		Cool(state.DodgeCooldown, dt);
		Cool(state.Invulnerable, dt);
		Cool(state.ShadeSettle, dt);
		Cool(state.PortalCooldown, dt);
		Cool(state.Stun, dt);
		Cool(state.Chill, dt);
		Cool(state.Rime, dt);
		Cool(state.Slick, dt);
		Cool(state.StunGuard, dt);
		Cool(state.Ward, dt);
		if (state.Ward <= 0.0f)
			state.WardLeft = 0.0f;
		Cool(state.WardShatter, dt);
		Cool(state.Static, dt);
		Cool(state.Quake, dt);
		Cool(state.ResolveHold, dt);
		if (state.ResolveHold <= 0.0f)
			state.Resolve = std::max(state.Resolve - MindOverMatterFade * dt, 0.0f);
		state.Debt = std::max(state.Debt - BorrowedDebtFade * dt, 0.0f);
		Cool(state.Snap, dt);
		Cool(state.Breath, dt);
		Cool(state.Hush, dt);
		Cool(state.Ambush, dt);
		Cool(state.Blind, dt);
		Cool(state.GuardHit, dt);
		Cool(state.Tempo, dt);
		if (state.Tempo <= 0.0f)
			state.TempoStacks = 0;
		Cool(state.WeaveFade, dt);
		if (state.WeaveFade <= 0.0f)
		{
			state.Weave = 0;
			state.WeaveSpell = UINT8_MAX;
		}
		if (state.RecastTimer > 0.0f)
		{
			state.RecastAge += dt;
			Cool(state.RecastTimer, dt);
			if (state.RecastTimer <= 0.0f && state.Alive && state.RecastSlot >= 0 && AbilityId(state.RecastAbility) == AbilityId::GlacialNova)
			{
				actions.Recast |= uint8_t(1u << uint32_t(state.RecastSlot));
				actions.RecastAbility = AbilityId::GlacialNova;
				actions.RecastPoint = state.RecastOrigin;
				actions.RecastAge = state.RecastAge;
			}
		}
		if (state.RecastTimer <= 0.0f)
		{
			state.RecastSlot = -1;
			state.RecastAbility = UINT8_MAX;
		}
		if (state.BarrageTimer > 0.0f)
		{
			state.BarrageAge += dt;
			Cool(state.BarrageTimer, dt);
		}
		if (state.BarrageTimer <= 0.0f)
		{
			state.BarrageSlot = -1;
			state.BarrageCharges = 0;
		}
		if (state.ComboTimer > 0.0f)
		{
			state.ComboAge += dt;
			if (!state.IsDashing() && (state.CastSlot < 0 || state.CastSlot == state.ComboSlot))
				Cool(state.ComboTimer, dt);
		}
		if (state.ComboTimer <= 0.0f)
		{
			state.ComboSlot = -1;
			state.ComboQueued = false;
		}
		TendGuard(state, traits, dt);
		if (!state.Alive)
		{
			state.DashDistance = 0.0f;
			state.Shade = 0.0f;
			state.ShadeGrace = 0.0f;
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			state.Push = {};
			state.Fall = 0.0f;
			state.Weave = 0;
			state.WeaveSpell = UINT8_MAX;
			return actions;
		}
		if (state.IsFalling())
		{
			Plunge(level, arena, transform, state, actions, dt);
			return actions;
		}
		state.Mana = std::min(traits.MaxMana, state.Mana + traits.ManaRegen * (IsWarded(state) && HasCard(traits.Cards, CardId::StillMind) ? StillMindRegen : 1.0f) * dt);

		ArenaState next = arena;
		next.Clock += dt;
		const Vec2 aim = FromAngle(input.Aim);
		const Vec2 move = ClampLength(input.Move, 1.0f);
		actions.Direction = aim;
		actions.AimDistance = input.AimDistance;
		const bool dashed = state.DashDistance > 0.0f;
		if (state.IsStunned())
		{
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			if (state.IsShaded())
				StepShade(level, next, transform, state, actions, traits, move, dt);
			else if (state.DashDistance > 0.0f)
			{
				const float step = state.DashSpeed > 0.0f ? std::min(state.DashDistance, state.DashSpeed * dt) : state.DashDistance;
				state.DashDistance = state.DashDistance - step > 1e-5f ? state.DashDistance - step : 0.0f;
				DashStep(level, transform, state, state.DashDirection * step);
			}
			else
			{
				if (LengthSquared(state.Push) > 0.0f)
					transform.Position = Move(level, next, state, transform.Position, state.Push * dt, {});
			}
			DecayPush(level, transform.Position, state, dt);
			Footing(level, next, transform, state, actions, dashed);
			Strike(arena, dt, transform, state);
			return actions;
		}
		transform.Facing = input.Aim;

		if (input.Interact != 0 && state.PortalCooldown <= ReadyEpsilon && !state.IsDashing() && IsInPortalRange(level, transform.Position, input.Interact - 1u))
		{
			const Portal& portal = *level.FindPortal(input.Interact - 1u);
			transform.Position = portal.Destination;
			state.PortalCooldown = PortalCooldownSeconds;
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			actions.Portal = int32_t(input.Interact - 1u);
			return actions;
		}

		if ((pressed & uint8_t(InputButton::Dodge)) && state.DodgeCooldown <= DodgeReady(traits) && !state.IsDashing())
		{
			const AbilityDef& roll = GetAbility(traits.Dodge.Ability);
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			const float shielded = state.Invulnerable;
			const Vec2 heading = LengthSquared(move) > 0.01f ? Normalize(move) : aim;
			StartDash(state, roll, heading, SafeDash(level, transform.Position, heading, roll.DashDistance));
			if (traits.Dodge.Durability > 0.0f)
				state.Invulnerable = std::max(shielded, traits.Dodge.Durability);
			state.DodgeCooldown = traits.DodgeCharges > 1 ? std::max(state.DodgeCooldown, 0.0f) + traits.Dodge.Cooldown : traits.Dodge.Cooldown;
			state.Push *= 0.5f;
			actions.Dodged = true;
			state.Snap = traits.SnapWindow;
			state.Breath = traits.BreathTime;
		}

		if (state.BarrageSlot >= 0 && !state.IsDashing() && state.BarrageAge >= state.BarrageReach && (pressed & uint8_t(SlotButton(uint32_t(state.BarrageSlot)))) != 0)
		{
			const uint32_t slot = uint32_t(state.BarrageSlot);
			const AbilityDef& spike = GetAbility(AbilityId::EarthSpike);
			actions.Barraged |= uint8_t(1u << slot);
			actions.BarragePoint = BarragePoint(level, arena, state.BarrageOrigin, transform.Position, aim, input.AimDistance, spike.Range * traits.Skills[slot].RangeScale);
			actions.BarrageCharges = state.BarrageCharges;
			state.BarrageOrigin = actions.BarragePoint;
			state.BarrageCharges = uint8_t(state.BarrageCharges - 1);
			state.BarrageReach = state.BarrageAge + BarrageGap;
			if (state.BarrageCharges == 0)
			{
				state.BarrageTimer = 0.0f;
				state.BarrageSlot = -1;
			}
		}
		if (state.ComboSlot >= 0)
		{
			const uint32_t slot = uint32_t(state.ComboSlot);
			const uint8_t button = uint8_t(SlotButton(slot));
			if ((pressed & button) != 0)
				state.ComboQueued = true;
			if (state.CastSlot < 0 && !state.IsDashing() && state.ComboAge >= state.ComboReach && (state.ComboQueued || input.IsDown(SlotButton(slot))) && traits.Skills[slot].Usable && !YieldsCombo(state, traits, input, slot)
				&& (state.Mana + ReadyEpsilon >= ComboCost(state, traits, slot, ComboStepOf(state, traits, slot)) || traits.BloodRate > 0.0f))
			{
				state.ComboQueued = false;
				state.CastSlot = int8_t(slot);
				state.CastTimer = ComboWindup(traits.Skills[slot], ComboStepOf(state, traits, slot)) / CastPace(state, traits);
				state.CastAim = aim;
				state.Charge = 0.0f;
				state.ComboTimer = std::max(state.ComboTimer, state.CastTimer + dt * 2.0f);
			}
		}
		if (state.RecastSlot >= 0 && !state.IsDashing() && (pressed & uint8_t(SlotButton(uint32_t(state.RecastSlot)))) != 0)
		{
			const uint32_t slot = uint32_t(state.RecastSlot);
			actions.Recast |= uint8_t(1u << slot);
			actions.RecastAbility = AbilityId(state.RecastAbility);
			actions.RecastPoint = state.RecastOrigin;
			actions.RecastAge = state.RecastAge;
			state.RecastTimer = 0.0f;
			state.RecastSlot = -1;
			state.RecastAbility = UINT8_MAX;
			state.Pending = uint8_t(state.Pending & ~uint8_t(SlotButton(slot)));
			if (actions.RecastAbility == AbilityId::Warp && !ShadeOverHazard(level, next, actions.RecastPoint))
			{
				actions.RecallFrom = transform.Position;
				actions.Recalled = true;
				transform.Position = actions.RecastPoint;
				state.Push = {};
				state.CastSlot = -1;
				state.CastTimer = 0.0f;
				state.Ledge = actions.RecastPoint;
			}
		}

		if (state.BroodSlot >= 0 && CommandsBrood(state, uint32_t(state.BroodSlot)) && (pressed & uint8_t(SlotButton(uint32_t(state.BroodSlot)))) != 0)
		{
			const uint32_t slot = uint32_t(state.BroodSlot);
			actions.Command |= uint8_t(1u << slot);
			actions.CommandPoint = transform.Position + aim * std::clamp(input.AimDistance, 0.0f, GetAbility(AbilityId::Ashlings).Range * traits.Skills[slot].RangeScale);
			state.Pending = uint8_t(state.Pending & ~uint8_t(SlotButton(slot)));
		}

		if (state.Hush > 0.0f && state.CastSlot >= 0 && !IsGuard(traits.Skills[size_t(state.CastSlot)]))
		{
			state.CastSlot = -1;
			state.CastTimer = 0.0f;
			state.Overheat = 0.0f;
		}
		int32_t castingSlot = -1;
		Vec2 lunge;
		if (!state.IsDashing())
		{
			if (state.CastSlot >= 0 && Interrupts(state, traits, pressed))
				RaiseGuard(state, actions, traits, uint32_t(GuardSlot(traits)));
			if (state.CastSlot >= 0)
			{
				castingSlot = state.CastSlot;
				const SkillTraits& skill = traits.Skills[size_t(castingSlot)];
				const float before = state.CastTimer;
				if (IsGuard(skill))
				{
					if (!input.IsDown(SlotButton(uint32_t(castingSlot))))
					{
						actions.Bashed = state.GuardHit > 0.0f && HasCard(traits.Cards, CardId::ShieldBash);
						state.GuardHit = 0.0f;
						LowerGuard(state, traits);
						castingSlot = -1;
					}
				}
				else if (IsCharged(skill))
				{
					const bool breath = skill.Ability == AbilityId::FrostSpear && HasCard(traits.Cards, CardId::HeldBreath);
					const bool overheat = skill.Ability == AbilityId::PurpleFireball && HasCard(traits.Cards, CardId::Overheat);
					const float cap = skill.ChargeTime + (overheat ? OverheatSeconds : ChargeHoldSeconds);
					state.CastTimer = std::max(state.CastTimer - dt, 0.0f);
					state.Charge = std::min(state.Charge + dt * CastPace(state, traits), cap);
					bool held = state.Charge >= cap - ReadyEpsilon;
					if (breath && state.Charge >= skill.ChargeTime - ReadyEpsilon)
					{
						const float keep = std::min(SpellCost(state, traits, uint32_t(castingSlot)), state.Mana);
						state.Mana = std::max(state.Mana - HeldBreathDrain * dt, keep);
						held = state.Mana <= keep + ReadyEpsilon;
					}
					if (overheat && state.Charge > skill.ChargeTime)
					{
						state.Overheat += OverheatBurn * dt;
						const float burn = std::floor(state.Overheat);
						actions.BloodCost += burn;
						state.Overheat -= burn;
					}
					if (held || (state.CastTimer <= ReadyEpsilon && !input.IsDown(SlotButton(uint32_t(castingSlot)))))
					{
						if (overheat)
							actions.Overheat = std::clamp((state.Charge - skill.ChargeTime) / OverheatSeconds, 0.0f, 1.0f);
						state.Overheat = 0.0f;
						actions.Charge = ChargePower(state, skill);
						Release(level, transform.Position, state, actions, traits, uint32_t(castingSlot), aim, input.AimDistance);
					}
				}
				else
				{
					state.CastTimer -= dt;
					const bool blade = skill.Ability == AbilityId::CrystalSword;
					if (blade && before > SwordStrike)
						state.CastAim = aim;
					const Vec2 swingAim = blade && LengthSquared(state.CastAim) > 0.5f ? state.CastAim : aim;
					if (blade)
					{
						transform.Facing = AngleOf(swingAim);
						actions.Direction = swingAim;
					}
					lunge = blade ? SwordLunge(state, traits, uint32_t(castingSlot), swingAim, move, input.AimDistance, before, state.CastTimer) : LungeStep(skill, aim, input.AimDistance, before, state.CastTimer);
					if (AimsFromPoint(skill.Ability))
						state.CastAim = SteerSpike(state.CastPoint, state.CastAim, transform.Position + aim * input.AimDistance);
					if (state.CastTimer <= ReadyEpsilon && AwaitsCombo(state, uint32_t(castingSlot)))
						FollowUp(state, actions, traits, uint32_t(castingSlot));
					else if (state.CastTimer <= ReadyEpsilon)
						Release(level, transform.Position, state, actions, traits, uint32_t(castingSlot), swingAim, input.AimDistance);
				}
			}
			else
			{
				for (const uint32_t slot : CastPriority)
				{
					if (!input.IsDown(SlotButton(slot)) || AwaitsCombo(state, slot) || CommandsBrood(state, slot))
						continue;
					if (!CanCast(state, traits, slot))
						continue;
					if (IsGuard(traits.Skills[slot]))
					{
						if (!RaiseGuard(state, actions, traits, slot))
							continue;
						castingSlot = int32_t(slot);
						break;
					}
					if (AimsFromPoint(traits.Skills[slot].Ability))
					{
						state.CastPoint = GetSpikeOrigin(level, arena, transform.Position, aim, input.AimDistance, GetAbility(traits.Skills[slot].Ability).Range);
						const Vec2 away = state.CastPoint - transform.Position;
						state.CastAim = SteerSpike(state.CastPoint, LengthSquared(away) > 0.01f ? Normalize(away) : aim, transform.Position + aim * input.AimDistance);
					}
					const SkillTraits& starting = traits.Skills[slot];
					const bool snapped = state.Snap > 0.0f || IsCrescendo(state, traits, slot);
					state.Snap = 0.0f;
					if ((starting.CastTime <= ReadyEpsilon || snapped) && !IsCharged(starting))
						Release(level, transform.Position, state, actions, traits, slot, aim, input.AimDistance);
					else
					{
						state.CastSlot = int8_t(slot);
						state.CastTimer = snapped ? 0.0f : (starting.Ability == AbilityId::CrystalSword ? ComboWindup(starting, AbilityId::CrystalSword) : starting.CastTime) / CastPace(state, traits);
						if (starting.Ability == AbilityId::CrystalSword)
							state.CastAim = aim;
						state.Charge = snapped ? starting.ChargeTime : 0.0f;
						castingSlot = int32_t(slot);
					}
					break;
				}
				state.Pending = 0;
			}
		}

		const float speed = traits.MoveSpeed * (1.0f - (1.0f - ShadeSettleScale) * state.ShadeSettle / ShadeSettleSeconds) * (castingSlot >= 0 ? traits.Skills[size_t(castingSlot)].MoveScale : 1.0f) * SlowScale(state) * (state.Quake > 0.0f ? QuakeMoveScale : 1.0f) * (state.Breath > 0.0f ? SecondBreathSpeed : 1.0f);
		Vec2 delta = move * (speed * dt * PushControl(state)) + lunge + state.Push * dt;
		const bool dashing = state.IsDashing();
		if (state.IsShaded())
		{
			StepShade(level, next, transform, state, actions, traits, move, dt);
		}
		else if (dashing)
		{
			const float step = state.DashSpeed > 0.0f ? std::min(state.DashDistance, state.DashSpeed * dt) : state.DashDistance;
			delta = state.DashDirection * step;
			state.DashDistance = state.DashDistance - step > 1e-5f ? state.DashDistance - step : 0.0f;
			DashStep(level, transform, state, delta);
		}
		else
		{
			transform.Position = Move(level, next, state, transform.Position, delta, bodies);
		}
		DecayPush(level, transform.Position, state, dt);
		Footing(level, next, transform, state, actions, dashed || dashing);
		Strike(arena, dt, transform, state);
		return actions;
	}
}
