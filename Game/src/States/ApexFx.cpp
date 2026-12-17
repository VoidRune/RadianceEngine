#include "SessionState.h"
#include "App/GameApp.h"
#include "Audio/GameAudio.h"
#include "Rendering/Distortion.h"
#include "Rendering/WorldRenderer.h"
#include <GameShared/Content/Cards.h>
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float HorizonFadeIn = 0.6f;
		constexpr float HorizonFadeOut = 0.45f;
		constexpr float HorizonFollow = 5.0f;
		constexpr float HorizonBox = 1.2f;
		constexpr float HorizonOwnDim = 0.7f;
		constexpr float HorizonAllyDim = 0.5f;
		constexpr float HorizonLens = 0.2f;
		constexpr glm::vec3 HorizonGlow{ 0.15f, 0.24f, 0.66f };
		constexpr glm::vec3 HorizonShade{ 0.03f, 0.035f, 0.1f };
		constexpr uint32_t HorizonMotes = 18;
		constexpr float MoteCycle = 9.0f;
		constexpr glm::vec3 MoteColor{ 0.42f, 0.62f, 1.5f };
		constexpr float HorizonCueRest = 1.5f;
		constexpr float OvercastSeconds = 0.6f;
		constexpr float OvercastGather = 0.22f;
		constexpr float DebtJump = 0.5f;
		constexpr glm::vec3 OvercastTint{ 0.5f, 0.72f, 1.45f };
		constexpr glm::vec3 OvercastLight{ 0.3f, 0.5f, 1.5f };
		constexpr uint64_t OvercastKey = 41ull << 40;
		constexpr glm::vec3 Up{ 0.0f, 1.0f, 0.0f };
		constexpr uint32_t StageHorizonId = 0xFFFFFF00u;
		constexpr float StageHorizonOffset = 4.0f;
		constexpr float StageManaCycle = 8.0f;
		constexpr float StageOvercastEvery = 2.5f;

		float Smooth(float x)
		{
			x = std::clamp(x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		float Hash(uint32_t n)
		{
			n ^= n >> 16;
			n *= 0x7FEB352Du;
			n ^= n >> 15;
			n *= 0x846CA68Bu;
			n ^= n >> 16;
			return float(n & 0xFFFFu) / 65535.0f;
		}
	}

	void SessionState::UpdateApexFx(float dt)
	{
		const GameStatus& status = m_Client.GetStatus();
		const bool fighting = status.Mode == GameMode::Brawl && status.Match != MatchPhase::Ended && status.Brawl.Phase == BrawlPhase::Fight;
		const PlayerState& predicted = m_Client.GetPredictedState();
		const uint32_t self = m_Client.GetPlayerNetId();
		for (auto& [netId, view] : m_Horizons)
			view.Seen = false;
		for (auto& [netId, debt] : m_SeenDebt)
			debt = -debt - 1.0f;
		glm::vec3 own{ 0.0f };
		for (const EntityState& entity : m_Client.GetEntities())
		{
			if (entity.Kind != EntityKind::Player)
				continue;
			const bool mine = entity.NetId == self;
			if (mine)
				own = Ground(entity.Position);
			const PlayerInfo* info = m_Client.FindPlayer(entity.Owner);
			if (!info)
				continue;
			if (HasCard(info->Cards, CardId::EventHorizon))
			{
				float radius = 0.0f;
				if (mine && fighting && predicted.Alive && !predicted.IsFalling())
					radius = UnpackHorizon(PackHorizon(predicted.Mana));
				else if (!mine && entity.Poise > 0 && !entity.Has(EntityFlags::Dead))
					radius = UnpackHorizon(entity.Poise);
				HorizonView& view = m_Horizons[entity.NetId];
				view.Seen = true;
				view.Own = mine;
				view.Hostile = !mine && m_Client.IsHostile(entity);
				view.Feet = Ground(entity.Position);
				view.Seed = entity.NetId * 2654435761u;
				if (radius > 0.0f)
				{
					view.Radius = view.Radius > 0.0f ? view.Radius + (radius - view.Radius) * (1.0f - std::exp(-HorizonFollow * dt)) : radius;
					view.Power = std::min(view.Power + dt / HorizonFadeIn, 1.0f);
				}
				else
					view.Power = std::max(view.Power - dt / HorizonFadeOut, 0.0f);
			}
			if (HasCard(info->Cards, CardId::BorrowedTime))
			{
				const float debt = mine ? predicted.Debt : float(entity.Poise) / BorrowedPack;
				const auto [it, fresh] = m_SeenDebt.try_emplace(entity.NetId, debt);
				const float before = fresh ? debt : -it->second - 1.0f;
				if (!fresh && debt > before + DebtJump && !entity.Has(EntityFlags::Dead))
				{
					const glm::vec3 chest = BodyBase(entity, 1.0f);
					m_Overcasts.push_back({ entity.NetId, chest, 0.0f });
					m_Effects->Burst(Fx::CastArcane, chest, Up, 0.8f, OvercastTint);
					m_Effects->AirShockwave(chest, 1.5f, 0.32f, -0.07f, 0.22f);
					m_App.GetGameAudio().PlayOvercast(entity.Position, mine, debt);
				}
				it->second = debt;
			}
		}
		std::erase_if(m_SeenDebt, [](const auto& entry) { return entry.second < 0.0f; });
		if (m_App.GetSettings().ApexStage)
			if (const EntityState* me = m_Client.FindEntity(self))
			{
				HorizonView& view = m_Horizons[StageHorizonId];
				const float mana = 95.0f + 55.0f * std::sin(m_Time * 6.2832f / StageManaCycle);
				view.Seen = true;
				view.Hostile = true;
				view.Feet = Ground(me->Position + Vec2{ StageHorizonOffset, 0.0f });
				view.Seed = 0x51ED27u;
				view.Radius = UnpackHorizon(PackHorizon(mana));
				view.Power = std::min(view.Power + dt / HorizonFadeIn, 1.0f);
				const float previous = m_Time - dt;
				if (std::floor(m_Time / StageOvercastEvery) != std::floor(previous / StageOvercastEvery))
				{
					const glm::vec3 chest = BodyBase(*me, 1.0f);
					m_Overcasts.push_back({ self, chest, 0.0f });
					m_Effects->Burst(Fx::CastArcane, chest, Up, 0.8f, OvercastTint);
					m_Effects->AirShockwave(chest, 1.5f, 0.32f, -0.07f, 0.22f);
					m_App.GetGameAudio().PlayOvercast(me->Position, true, 1.0f);
				}
			}
		for (auto it = m_Horizons.begin(); it != m_Horizons.end();)
		{
			if (!it->second.Seen)
				it->second.Power = std::max(it->second.Power - dt / HorizonFadeOut, 0.0f);
			it = !it->second.Seen && it->second.Power <= 0.0f ? m_Horizons.erase(it) : std::next(it);
		}

		for (OvercastFlare& flare : m_Overcasts)
		{
			if (const EntityState* entity = m_Client.FindEntity(flare.NetId))
				flare.Chest = BodyBase(*entity, 1.0f);
			if (flare.Age < OvercastGather)
				m_Effects->Converge(OvercastKey | flare.NetId, flare.Chest, 1.4f, 110.0f, 0.2f, dt, 0.7f, ParticleKind::Mote, OvercastTint, 2.2f);
			flare.Age += dt;
		}
		std::erase_if(m_Overcasts, [](const OvercastFlare& flare) { return flare.Age >= OvercastSeconds; });

		bool inside = false;
		for (const auto& [netId, view] : m_Horizons)
			if (view.Hostile && view.Power > 0.5f && glm::length(glm::vec2(own.x - view.Feet.x, own.z - view.Feet.z)) < view.Radius)
				inside = true;
		m_HorizonCue = std::max(m_HorizonCue - dt, 0.0f);
		if (inside && !m_InHorizon && m_HorizonCue <= 0.0f && predicted.Alive)
		{
			m_App.GetGameAudio().PlayHorizonEnter();
			m_HorizonCue = HorizonCueRest;
		}
		m_InHorizon = inside;
	}

	void SessionState::DrawApexFx(WorldRenderer& renderer) const
	{
		for (const auto& [netId, view] : m_Horizons)
		{
			const float fade = Smooth(view.Power) * (view.Own ? HorizonOwnDim : view.Hostile ? 1.0f : HorizonAllyDim);
			if (fade <= 0.01f || view.Radius <= 0.0f)
				continue;
			const float radius = view.Radius;
			GroundDecal decal;
			decal.Center = view.Feet;
			decal.Extent = glm::vec2(radius * HorizonBox);
			decal.Depth = 1.2f;
			decal.Shape = DecalShape::Horizon;
			decal.Color = glm::vec4(HorizonGlow, 1.0f);
			decal.Tint = glm::vec4(HorizonShade, 1.0f);
			decal.Params = glm::vec4(1.0f / HorizonBox, fade, 0.0f, 0.0f);
			decal.Seed = view.Seed;
			renderer.DrawDecal(decal);

			Distorter lens;
			lens.Center = view.Feet + Up * 0.05f;
			lens.Shape = DistortionShape::Implosion;
			lens.Align = DistortionAlign::Ground;
			lens.Extent = glm::vec2(radius);
			lens.Strength = HorizonLens * fade * (0.85f + 0.15f * std::sin(m_Time * 0.7f + float(view.Seed % 97u)));
			lens.Soft = 0.3f;
			lens.Params = glm::vec4(radius, 0.0f, 0.0f, 0.0f);
			renderer.DrawDistortion(lens);

			for (uint32_t i = 0; i < HorizonMotes; i++)
			{
				const uint32_t key = view.Seed + i * 7919u;
				const float phase = std::fmod(m_Time / MoteCycle + Hash(key), 1.0f);
				const float reach = std::pow(1.0f - phase, 0.6f);
				const float angle = Hash(key + 1u) * 6.2832f + 1.4f * (1.0f - reach) * (1.0f - reach);
				const float lift = 0.12f + 1.1f * Hash(key + 2u) * reach;
				const float alpha = Smooth(phase / 0.15f) * Smooth((1.0f - phase) / 0.3f) * fade;
				if (alpha <= 0.01f)
					continue;
				ParticleSprite mote;
				mote.Shape = ParticleShape::Glow;
				mote.Position = view.Feet + glm::vec3(std::cos(angle) * reach * radius * 0.95f, lift, std::sin(angle) * reach * radius * 0.95f);
				mote.Size = 0.045f + 0.035f * Hash(key + 3u);
				mote.Color = glm::vec4(MoteColor * (0.9f * alpha), 1.0f);
				mote.Softness = 1.0f;
				renderer.DrawSprite(mote);
			}
		}

		for (const OvercastFlare& flare : m_Overcasts)
		{
			const float t = flare.Age / OvercastSeconds;
			const float flash = (1.0f - t) * (1.0f - t);
			renderer.DrawLight({ .Position = flare.Chest, .Radius = 3.5f, .Color = OvercastLight * (2.2f * flash) });
			ParticleSprite core;
			core.Shape = ParticleShape::Glow;
			core.Position = flare.Chest;
			core.Size = 0.3f + 0.4f * Smooth(flare.Age / OvercastGather) * (1.0f - t);
			core.Color = glm::vec4(OvercastTint * (1.3f * flash), 1.0f);
			core.Softness = 1.0f;
			renderer.DrawSprite(core);
		}
	}
}
