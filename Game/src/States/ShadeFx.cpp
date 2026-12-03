#include "SessionState.h"
#include "App/GameApp.h"
#include "Rendering/Trails.h"
#include "Rendering/WorldRenderer.h"
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float ShadeIn = 0.2f;
		constexpr float ShadeOut = 0.3f;
		constexpr float EnvelopSeconds = 0.26f;
		constexpr float UnwindSeconds = 0.3f;
		constexpr float UnseenFade = 0.22f;
		constexpr float ReformSeconds = 0.3f;
		constexpr float VanishSweep = -1.9f;
		constexpr glm::vec3 VanishEdge{ 0.9f, 1.7f, 5.5f };
		constexpr uint32_t Tendrils = 4;
		constexpr float TendrilSpin = 7.0f;
		constexpr float TendrilTop = 1.9f;
		constexpr uint64_t TendrilKey = 30ull << 40;
		constexpr float UnseenEdge = 0.5f;
		constexpr float FollowLag = 0.015f;
		constexpr float ChestHeight = 0.9f;
		constexpr float StainRadius = 1.7f;
		constexpr float StainStrength = 0.75f;
		constexpr float SmearSpacing = 0.35f;
		constexpr float SmearSeconds = 0.8f;
		constexpr float AuraHalo = 1.2f;
		constexpr float AuraLightGain = 0.6f;
		constexpr float AuraLightRadius = 3.0f;
		constexpr uint64_t LowerKey = 25ull << 40;
		constexpr uint64_t UpperKey = 26ull << 40;
		constexpr uint64_t OrbitKey = 27ull << 40;
		constexpr uint64_t LashKey = 28ull << 40;
		constexpr uint64_t FlameKey = 29ull << 40;
		constexpr float LashSeconds = 0.14f;
		constexpr float LashReach = 1.8f;
		constexpr float LashSpread = 0.45f;
		constexpr glm::vec3 SilkBase{ 0.008f, 0.008f, 0.032f };
		constexpr glm::vec3 SilkTail{ 0.004f, 0.004f, 0.017f };
		constexpr glm::vec3 SilkGlow{ 0.28f, 0.24f, 1.3f };
		constexpr glm::vec3 AuraColor{ 0.12f, 0.26f, 0.95f };
		constexpr glm::vec3 SightRim{ 0.5f, 0.8f, 2.2f };
		constexpr float SightBlend = 0.55f;
		constexpr float SightGain = 2.2f;

		struct SilkLayer
		{
			float Height = 0.3f;
			float Width = 1.25f;
			float Ripple = 0.16f;
			float Life = 0.7f;
			float Glow = 0.9f;
			float Taper = 0.6f;
		};

		constexpr SilkLayer Lower{ .Height = 0.3f, .Width = 1.6f, .Ripple = 0.16f, .Life = 0.55f, .Glow = 0.9f, .Taper = 0.0f };
		constexpr SilkLayer Upper{ .Height = 0.85f, .Width = 0.75f, .Ripple = 0.2f, .Life = 0.4f, .Glow = 0.7f, .Taper = 0.0f };
		constexpr SilkLayer Lash{ .Width = 0.55f, .Ripple = 0.12f, .Life = 0.3f, .Glow = 1.0f, .Taper = 0.2f };
		constexpr SilkLayer Tendril{ .Width = 0.34f, .Ripple = 0.1f, .Life = 0.22f, .Glow = 1.0f, .Taper = 0.35f };

		struct Orbit
		{
			SilkLayer Layer;
			float Radius = 0.5f;
			float Speed = 9.0f;
			float Phase = 0.0f;
			float Height = 0.5f;
		};

		constexpr Orbit Orbits[] = {
			{ .Layer = { .Width = 0.6f, .Ripple = 0.1f, .Life = 0.35f, .Glow = 0.8f, .Taper = 0.3f }, .Radius = 0.55f, .Speed = 7.0f, .Phase = 0.0f, .Height = 0.35f },
			{ .Layer = { .Width = 0.5f, .Ripple = 0.1f, .Life = 0.32f, .Glow = 0.8f, .Taper = 0.3f }, .Radius = 0.5f, .Speed = -8.0f, .Phase = 2.1f, .Height = 0.8f },
			{ .Layer = { .Width = 0.4f, .Ripple = 0.1f, .Life = 0.3f, .Glow = 0.7f, .Taper = 0.3f }, .Radius = 0.42f, .Speed = 9.5f, .Phase = 4.2f, .Height = 1.25f },
		};

		float Smooth(float x)
		{
			x = std::clamp(x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		TrailStyle SilkStyle(const SilkLayer& layer, float shade)
		{
			TrailStyle style;
			style.Look = TrailLook::Shade;
			style.Head = SilkBase;
			style.Tail = SilkTail;
			style.Core = glm::vec4(SilkGlow, layer.Glow * shade);
			style.Width = layer.Width;
			style.WidthCurve = { 1.0f, 0.85f, 0.5f, 0.0f };
			style.AlphaCurve = { 1.0f, 0.95f, 0.8f, 0.5f };
			style.Life = layer.Life;
			style.Emission = 0.5f;
			style.Additive = 0.0f;
			style.Tiling = 1.0f;
			style.Scroll = 0.0f;
			style.Soft = 0.05f;
			style.Taper = layer.Taper;
			style.Ripple = layer.Ripple;
			return style;
		}
	}

	glm::vec4 SessionState::ShadeSight(const EntityState& entity, const glm::vec4& accent) const
	{
		if (m_ShadeView <= 0.0f || entity.Has(EntityFlags::Dead))
			return accent;
		if (entity.Kind == EntityKind::Player ? !m_Client.IsHostile(entity) : !IsEnemyKind(entity.Kind))
			return accent;
		const float sight = m_ShadeView * (2.0f - m_ShadeView);
		const glm::vec3 color = accent.a > 0.0f ? glm::mix(glm::vec3(accent), SightRim, SightBlend) : SightRim;
		return glm::mix(accent, glm::vec4(color, SightGain), sight);
	}

	bool SessionState::IsUnseen(const EntityState& entity) const
	{
		if (m_App.GetSettings().ShadeStageUnseen && entity.NetId == m_Client.GetPlayerNetId())
			return entity.Has(EntityFlags::Shade);
		return entity.Has(EntityFlags::Shade) && entity.Has(EntityFlags::Unseen) && entity.NetId != m_Client.GetPlayerNetId() && m_Client.IsHostile(entity);
	}

	float SessionState::ShadeOf(const EntityState& entity) const
	{
		const auto it = m_Fx.find(entity.NetId);
		return it != m_Fx.end() ? Smooth(it->second.Shade) : 0.0f;
	}

	void SessionState::ShadeMoments(EntityFx& fx, const EntityState& entity, bool inserted, float dt)
	{
		const bool dead = entity.Has(EntityFlags::Dead);
		const bool shaded = entity.Has(EntityFlags::Shade) && !dead;
		const Vec2 moved = entity.Position - fx.Last.Position;
		if (!inserted && LengthSquared(moved) > 1e-6f && LengthSquared(moved) < 4.0f)
			fx.ShadeHeading = Normalize(moved);
		fx.ShadeFollow = LengthSquared(entity.Position - fx.ShadeFollow) > 16.0f ? entity.Position : fx.ShadeFollow + (entity.Position - fx.ShadeFollow) * (1.0f - std::exp(-dt / FollowLag));
		if (shaded)
		{
			if (fx.ShadeAge < 0.0f && !inserted)
			{
				m_Effects->Burst(Fx::ShadeMelt, Ground(fx.Last.Position, 0.25f));
				m_Effects->AirShockwave(Ground(fx.Last.Position, ChestHeight), 1.5f, 0.22f, 0.07f, 0.25f);
				if (entity.NetId == m_Client.GetPlayerNetId())
					m_ShadePunch = 1.0f;
				fx.ShadeStain = fx.Last.Position;
				fx.ShadeOrigin = Ground(fx.Last.Position);
				fx.ShadeOriginFacing = fx.Last.Facing;
			}
			if (fx.ShadeAge < 0.0f)
			{
				fx.ShadeUnseen = false;
				fx.ShadeFromOrigin = !inserted;
			}
			fx.ShadeAge = std::max(fx.ShadeAge, 0.0f) + dt;
			fx.ShadeLeft = 1e9f;
			fx.Shade = std::min(fx.Shade + dt / ShadeIn, 1.0f);
			if (IsUnseen(entity))
			{
				fx.ShadeUnseen = true;
				return;
			}
			m_Effects->Trail(Fx::ShadeSparks, entity.NetId, Ground(entity.Position, ChestHeight), dt);
			while (LengthSquared(entity.Position - fx.ShadeStain) > SmearSpacing * SmearSpacing)
			{
				fx.ShadeStain += Normalize(entity.Position - fx.ShadeStain) * SmearSpacing;
				GroundDecal smear;
				smear.Center = Ground(fx.ShadeStain);
				smear.Extent = glm::vec2(0.8f);
				smear.Depth = 0.3f;
				smear.Shape = DecalShape::Contact;
				smear.Color = glm::vec4(0.0f);
				smear.Tint = glm::vec4(0.0f, 0.0f, 0.0f, 0.5f);
				m_Effects->Mark(smear, SmearSeconds, 0.06f);
			}
			return;
		}
		if (fx.ShadeAge >= 0.0f && !inserted && !dead)
		{
			const glm::vec3 heading = glm::vec3(fx.ShadeHeading.x, 0.2f, fx.ShadeHeading.y);
			m_Effects->Burst(Fx::ShadeReform, Ground(entity.Position, 0.6f), glm::length(heading) > 0.3f ? glm::normalize(heading) : glm::vec3(0.0f, 1.0f, 0.0f));
			fx.ShadeLeft = 0.0f;
		}
		else if (fx.ShadeLeft < 1e8f)
			fx.ShadeLeft += dt;
		if (dead || inserted)
			fx.ShadeUnseen = false;
		fx.ShadeAge = -1.0f;
		fx.Shade = std::max(fx.Shade - dt / ShadeOut, 0.0f);
	}

	ModelDissolve SessionState::ShadeVanish(const EntityState& entity) const
	{
		const auto it = m_Fx.find(entity.NetId);
		if (it == m_Fx.end() || entity.Has(EntityFlags::Dead))
			return {};
		const EntityFx& fx = it->second;
		if (entity.Has(EntityFlags::Shade) || !fx.ShadeUnseen || fx.ShadeLeft >= ReformSeconds)
			return {};
		const float amount = 1.0f - Smooth(fx.ShadeLeft / ReformSeconds);
		return { .Amount = amount, .Edge = VanishEdge, .Width = 0.09f, .Scale = 4.5f, .Sweep = VanishSweep, .Seed = float(entity.NetId % 251u) };
	}

	void SessionState::ShadeBody(const EntityState& entity, float shade, glm::vec4& flash, const ModelDissolve& dissolve, uint32_t& flags) const
	{
		if (shade <= 0.0f || dissolve.Amount > 0.0f)
			return;
		const bool unseen = entity.Has(EntityFlags::Unseen) && entity.Has(EntityFlags::Shade);
		flash = glm::vec4(shade, unseen ? UnseenEdge : 1.0f, 0.0f, 0.0f);
		flags |= MeshShade;
	}

	void SessionState::DrawShade(WorldRenderer& renderer, const EntityState& entity, const CharacterLook& look, const CharacterPose& pose, const glm::vec3& base, float shade) const
	{
		DrawContactShadow(renderer, base, StainRadius * look.Scale, StainStrength * shade);
		const glm::vec3 chest = base + glm::vec3(0.0f, ChestHeight * look.Scale, 0.0f);
		DrawGlow(renderer, chest, AuraHalo * look.Scale, AuraColor * (0.1f * shade), 0.6f);
		renderer.DrawLight({ .Position = chest, .Radius = AuraLightRadius, .Color = AuraColor * (AuraLightGain * shade) });
		DrawHeatHaze(renderer, chest, 0.75f * look.Scale, 0.012f * shade, 3.0f, 1.3f, entity.NetId * 2654435761u);
		const CharacterRig& rig = m_Characters->GetRig(look.Skeleton);
		const glm::vec3 up(0.0f, 1.0f, 0.0f);
		const glm::vec3 hips = rig.Hips ? pose.JointPosition(*rig.Hips) : base + up * (0.95f * look.Scale);
		const glm::vec3 torso = rig.Chest ? pose.JointPosition(*rig.Chest) : base + up * (1.25f * look.Scale);
		const glm::vec3 head = pose.JointPosition(rig.Head);
		std::array<std::pair<glm::vec3, glm::vec3>, 9> bones{};
		uint32_t count = 0;
		bones[count++] = { hips, torso };
		bones[count++] = { torso, head };
		bones[count++] = { head, head + up * (0.22f * look.Scale) };
		bones[count++] = { torso, pose.JointPosition(rig.RightHand) };
		bones[count++] = { torso, pose.JointPosition(rig.LeftHand) };
		if (rig.HasLegs)
			for (const LegJoints& leg : rig.Legs)
			{
				bones[count++] = { pose.JointPosition(leg.Upper), pose.JointPosition(leg.Lower) };
				bones[count++] = { pose.JointPosition(leg.Lower), pose.JointPosition(leg.Foot) };
			}
		for (uint32_t i = 0; i < count; i++)
			m_Effects->Along(Fx::ShadeFlame, (uint64_t(entity.NetId) << 4) | i | FlameKey, bones[i].first, bones[i].second, m_RealDt, look.Scale, glm::vec3(shade));
		const auto fx = m_Fx.find(entity.NetId);
		const Vec2 follow = fx != m_Fx.end() ? fx->second.ShadeFollow : entity.Position;
		renderer.DrawTrail(uint64_t(entity.NetId) | LowerKey, Ground(follow, Lower.Height * look.Scale), SilkStyle(Lower, shade), shade);
		renderer.DrawTrail(uint64_t(entity.NetId) | UpperKey, Ground(follow, Upper.Height * look.Scale), SilkStyle(Upper, shade), shade);
		for (uint32_t i = 0; i < std::size(Orbits); i++)
		{
			const Orbit& orbit = Orbits[i];
			const float angle = m_Time * orbit.Speed + orbit.Phase + float(entity.NetId);
			const float radius = orbit.Radius * (1.0f + 0.4f * std::sin(angle * 1.7f + m_Time * 2.3f + orbit.Phase));
			const glm::vec3 offset(std::cos(angle) * radius, orbit.Height + 0.18f * std::sin(angle * 2.3f + orbit.Phase), std::sin(angle) * radius);
			renderer.DrawTrail(uint64_t(entity.NetId) | OrbitKey | (uint64_t(i) << 32), Ground(follow) + offset * look.Scale, SilkStyle(orbit.Layer, shade), shade);
		}
		if (fx != m_Fx.end() && entity.Has(EntityFlags::Shade) && fx->second.ShadeAge >= 0.0f && fx->second.ShadeAge < LashSeconds + 0.05f)
		{
			const Vec2 heading = LengthSquared(fx->second.ShadeHeading) > 0.5f ? fx->second.ShadeHeading : Vec2(std::cos(entity.Facing), std::sin(entity.Facing));
			const float t = std::clamp(fx->second.ShadeAge / LashSeconds, 0.0f, 1.0f);
			const float reach = LashReach * (1.0f - (1.0f - t) * (1.0f - t)) * look.Scale;
			for (uint32_t i = 0; i < 2; i++)
			{
				const Vec2 back = Rotate(-heading, FromAngle(i == 0 ? LashSpread : -LashSpread));
				renderer.DrawTrail(uint64_t(entity.NetId) | LashKey | (uint64_t(i) << 32), Ground(entity.Position, (0.55f + 0.4f * float(i)) * look.Scale) + glm::vec3(back.x, 0.0f, back.y) * reach, SilkStyle(Lash, shade), shade);
			}
		}
		if (fx == m_Fx.end())
			return;
		const bool entering = entity.Has(EntityFlags::Shade) && fx->second.ShadeAge >= 0.0f && fx->second.ShadeAge < EnvelopSeconds;
		const bool leaving = !entity.Has(EntityFlags::Shade) && fx->second.ShadeLeft < UnwindSeconds;
		if (!entering && !leaving)
			return;
		DrawTendrils(renderer, entity.NetId, base, look.Scale, entering ? fx->second.ShadeAge / EnvelopSeconds : fx->second.ShadeLeft / UnwindSeconds, entering);
	}

	void SessionState::DrawTendrils(WorldRenderer& renderer, uint32_t netId, const glm::vec3& base, float scale, float t, bool entering) const
	{
		const float eased = t * (2.0f - t);
		const float rise = entering ? eased : 1.0f - eased;
		const float radius = (entering ? 0.85f - 0.55f * eased : 0.32f + 0.65f * eased) * scale;
		const float spin = (entering ? 1.0f : -1.0f) * TendrilSpin * eased;
		for (uint32_t i = 0; i < Tendrils; i++)
		{
			const float angle = float(i) * (2.0f * Pi / float(Tendrils)) + spin + float(netId);
			const float lift = (0.08f + TendrilTop * rise) * (0.85f + 0.15f * float(i % 2)) * scale;
			const glm::vec3 offset(std::cos(angle) * radius, lift, std::sin(angle) * radius);
			renderer.DrawTrail(uint64_t(netId) | TendrilKey | (uint64_t(i) << 32), base + offset, SilkStyle(Tendril, 1.0f), 1.0f);
		}
	}

	void SessionState::DrawUnseen(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& base) const
	{
		DrawHeatHaze(renderer, base + glm::vec3(0.0f, 0.9f, 0.0f), 0.6f, 0.014f, 3.2f, 1.3f, entity.NetId * 2654435761u);
		const auto it = m_Fx.find(entity.NetId);
		if (it == m_Fx.end() || !it->second.ShadeFromOrigin || it->second.ShadeAge < 0.0f)
			return;
		const EntityFx& fx = it->second;
		const CharacterLook& look = m_Characters->ForPlayer(LookOf(entity));
		if (fx.ShadeAge < EnvelopSeconds)
			DrawTendrils(renderer, entity.NetId, fx.ShadeOrigin, look.Scale, fx.ShadeAge / EnvelopSeconds, true);
		const CharacterAnimator* animator = AnimatorOf(entity.NetId);
		const float t = fx.ShadeAge / UnseenFade;
		if (!animator || t >= 1.0f)
			return;
		const ModelDissolve dissolve{ .Amount = t * (2.0f - t), .Edge = VanishEdge, .Width = 0.09f, .Scale = 4.5f, .Sweep = VanishSweep, .Seed = float(entity.NetId % 251u) };
		const glm::vec4 accent(glm::pow(ColorOf(entity.Owner), glm::vec3(2.2f)), 1.0f);
		const glm::vec4 ink(Smooth(fx.Shade), UnseenEdge, 0.0f, 0.0f);
		DrawCharacterModel(renderer, *m_Characters, look, *animator, fx.ShadeOrigin, fx.ShadeOriginFacing, look.Scale, CharacterTint(entity), 0.0f, accent, ink, dissolve, MeshHero | MeshShade);
	}
}
