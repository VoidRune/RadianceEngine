#include "SessionState.h"
#include "App/GameApp.h"
#include "Audio/GameAudio.h"
#include "Rendering/Models.h"
#include "Rendering/WorldRenderer.h"
#include "UI/Ui.h"
#include <GameShared/Content/Chrono.h>
#include <GameShared/World/Collision.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float FadeSeconds = 0.25f;
		constexpr float WindupGrey = 0.3f;
		constexpr float FrozenGrey = 0.85f;
		constexpr float BubbleRadius = 1.9f;
		constexpr float CasterHeight = 1.7f;
		constexpr float ChestHeight = 1.15f;
		constexpr float StillUntil = 0.7f;
		constexpr float ReformAt = 1.0f;
		constexpr float FractureUntil = 1.8f;
		constexpr float ShardInvert = 0.3f;
		constexpr glm::vec4 CasterRim{ 2.4f, 1.3f, 0.38f, 1.0f };
		constexpr glm::vec4 GlassRim{ 1.4f, 1.7f, 2.1f, 1.0f };
		constexpr glm::vec3 GlassFilm{ 0.3f, 0.36f, 0.44f };
		constexpr glm::vec3 GlassCrack{ 1.0f, 1.05f, 1.15f };
		constexpr glm::vec3 CrackGlow{ 1.5f, 1.3f, 0.95f };
		constexpr float CrackSeal = 0.22f;
		constexpr float CrackRipple = 0.035f;
		constexpr float StreakSeconds = 0.2f;
		constexpr uint32_t AirSpecks = 18;
		constexpr float BurstDelay = 0.02f;
		constexpr float SphereStart = 0.12f;
		constexpr float SphereFull = 0.4f;
		constexpr float SphereHold = 0.6f;
		constexpr float ExplosionSplit = 0.08f;
		constexpr float ExplosionFlash = 0.85f;
		constexpr float FrameOut = 0.6f;
		constexpr float LetterboxShare = 0.095f;
		constexpr float StepStride = 0.75f;
		constexpr float SwellLead = 0.45f;
		constexpr uint32_t MoteCount = 56;
		constexpr glm::vec3 Up{ 0.0f, 1.0f, 0.0f };
		constexpr glm::vec3 Gold{ 1.0f, 0.6f, 0.18f };
		constexpr glm::vec3 Cyan{ 0.45f, 0.85f, 1.0f };
		constexpr glm::vec4 FrozenTint{ 0.9f, 0.95f, 1.07f, 0.0f };
		constexpr float StageCycle = 12.0f;
		constexpr float StageStop = 1.0f;
		constexpr float StageShots[] = { 0.85f, 3.9f, 5.4f };

		float Smooth(float x)
		{
			x = std::clamp(x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		float Pulse(float age, float hold, float fall)
		{
			if (age < 0.0f)
				return 0.0f;
			return age < hold ? 1.0f : 1.0f - Smooth((age - hold) / fall);
		}

		float Hash(uint32_t n)
		{
			n = (n ^ 61u) ^ (n >> 16);
			n *= 9u;
			n ^= n >> 4;
			n *= 0x27D4EB2Du;
			n ^= n >> 15;
			return float(n & 0xFFFFFFu) / float(0x1000000);
		}

		float Fade(float age, float span)
		{
			return age >= 0.0f && age < span ? (1.0f - age / span) * (1.0f - age / span) : 0.0f;
		}

		ParticleSprite Glint(const glm::vec3& position, float size, const glm::vec3& color, ParticleShape shape)
		{
			ParticleSprite sprite;
			sprite.Shape = shape;
			sprite.Position = position;
			sprite.Size = size;
			sprite.Color = glm::vec4(color, 1.0f);
			sprite.Softness = 1.0f;
			return sprite;
		}

		ParticleSprite Strand(const glm::vec3& from, const glm::vec3& to, float width, const glm::vec3& color)
		{
			const glm::vec3 span = from - to;
			const float length = glm::length(span);
			ParticleSprite sprite = Glint((from + to) * 0.5f, width, color, ParticleShape::Beam);
			sprite.Align = ParticleAlign::Velocity;
			sprite.Axis = length > 1e-4f ? span / length : Up;
			sprite.Stretch = std::max(length * 0.5f - width, 0.0f);
			sprite.Softness = 0.2f;
			return sprite;
		}
	}

	float SessionState::ChronoStep(const EntityState& entity, float flow) const
	{
		if (!m_Chrono.Active || entity.Owner != m_Chrono.CasterId)
			return flow;
		if (entity.Kind == EntityKind::Player)
			return m_RealDt * m_Chrono.Pose;
		if (entity.Kind == EntityKind::Projectile || entity.Kind == EntityKind::Effect)
			return std::max(flow, m_RealDt * m_Chrono.Caster);
		return flow;
	}

	glm::vec3 SessionState::ChronoCasterFeet() const
	{
		for (const EntityState& entity : m_Client.GetEntities())
			if (entity.Kind == EntityKind::Player && entity.Owner == m_Chrono.CasterId && !entity.Has(EntityFlags::Dead))
				return BodyBase(entity);
		return m_Chrono.Origin;
	}

	float SessionState::ChronoFraming() const
	{
		if (!m_Chrono.Active)
			return 0.0f;
		const float t = m_Chrono.Clock;
		if (t < ChronoStill)
			return Smooth(t / ChronoStill);
		if (t < ChronoWake)
			return 1.0f;
		return 1.0f - Smooth((t - ChronoWake) / FrameOut);
	}

	bool SessionState::ChronoVictim(const EntityState& entity) const
	{
		if (!m_Chrono.Active || m_Chrono.StopAt < 0.0f || entity.Has(EntityFlags::Dead))
			return false;
		if (entity.Kind == EntityKind::Player)
			return entity.Owner != m_Chrono.CasterId;
		return entity.Kind == EntityKind::Dummy || IsEnemyKind(entity.Kind);
	}

	float SessionState::ChronoGlass(const EntityState& entity) const
	{
		const bool shot = entity.Kind == EntityKind::Projectile && entity.Owner != m_Chrono.CasterId && m_Chrono.Active && m_Chrono.StopAt >= 0.0f;
		if (!shot && !ChronoVictim(entity))
			return 0.0f;
		const float releaseAge = m_Chrono.ReleaseAt >= 0.0f ? m_Chrono.Real - m_Chrono.ReleaseAt : -1.0f;
		if (releaseAge >= (shot ? 0.0f : m_Chrono.Lag))
			return 0.0f;
		return Smooth((m_Chrono.Real - m_Chrono.StopAt - BurstDelay - 0.05f) / 0.25f);
	}

	glm::vec4 SessionState::ChronoAccent(const EntityState& entity, const glm::vec4& accent) const
	{
		if (!m_Chrono.Active)
			return accent;
		if (entity.Kind == EntityKind::Player && entity.Owner == m_Chrono.CasterId)
		{
			const float t = m_Chrono.Clock;
			const float glow = t < ChronoWake ? 0.7f * Smooth(t / ChronoStill) : 1.0f - Smooth((t - m_Chrono.Release) / 0.4f);
			return glm::mix(accent, CasterRim, glow);
		}
		return glm::mix(accent, GlassRim, ChronoGlass(entity));
	}

	void SessionState::DrawLetterbox()
	{
		const float w = ChronoFraming();
		if (w <= 0.0f)
			return;
		Ui& ui = m_App.GetUi();
		UiDrawList& draw = ui.Draw();
		const glm::vec2 size = ui.GetSize();
		const float bar = size.y * LetterboxShare * w;
		draw.Rect({ 0.0f, 0.0f, size.x, bar }, { .Fill = Rgba(0.0f, 0.0f, 0.0f, 1.0f) });
		draw.Rect({ 0.0f, size.y - bar, size.x, bar }, { .Fill = Rgba(0.0f, 0.0f, 0.0f, 1.0f) });
	}

	void SessionState::UpdateChrono(float dt)
	{
		const bool brawl = m_Client.GetSession().Mode == GameMode::Brawl;
		if (World* world = m_Server ? m_Server->GetWorld() : nullptr; world && brawl && m_App.GetSettings().ChronoStage != 0 && !HasCard(world->GetCards(m_Client.GetPlayerId()), CardId::Chronobreak))
			world->GrantCard(world->FindPlayer(m_Client.GetPlayerId()), CardId::Chronobreak);
		if (m_App.GetSettings().ChronoStage == 1 && m_Server)
		{
			const float before = std::fmod(m_ChronoStageClock, StageCycle);
			m_ChronoStageClock += dt;
			if (World* world = m_Server->GetWorld(); world && before < StageStop && std::fmod(m_ChronoStageClock, StageCycle) >= StageStop)
				world->StartChrono(world->FindPlayer(m_Client.GetPlayerId()), m_Client.GetPlayerId());
		}
		const ChronoStatus latest = m_Client.GetStatus().Chrono;
		if (latest.Active() && !m_Chrono.Active)
			BeginChrono(latest.Caster);
		else if (!latest.Active() && m_Chrono.Active)
			EndChrono();
		m_Chrono.Swirl += dt;
		if (!m_Chrono.Active)
		{
			m_Chrono.World = 1.0f;
			m_Chrono.Caster = 1.0f;
			m_Chrono.Pose = 1.0f;
			m_Chrono.Fade = std::max(m_Chrono.Fade - dt / FadeSeconds, 0.0f);
			return;
		}
		GameAudio& audio = m_App.GetGameAudio();
		m_Chrono.Real += dt;
		const ChronoStatus clock = m_Client.GetChrono(m_Client.GetRenderTick());
		m_Chrono.Release = clock.Release();
		m_Chrono.Lag = clock.Lag();
		const float t = std::max(clock.Clock, 0.0f);
		m_Chrono.Clock = t;
		m_Chrono.World = clock.WorldScale();
		m_Chrono.Caster = clock.CasterScale();
		m_Chrono.Pose = t < ChronoStill ? 1.0f : t < ChronoWake ? 0.0f : m_Chrono.Caster;
		m_Chrono.Spin += dt * (t < ChronoStill ? 1.0f : t < ChronoWake ? 0.15f : 0.7f);
		m_Chrono.Grey = t < ChronoStill ? WindupGrey * Smooth(t / ChronoStill) : FrozenGrey * (1.0f - m_Chrono.World);
		m_Chrono.Fade = 1.0f;
		for (glm::vec4& crack : m_Chrono.Cracks)
			if (crack.w >= 0.0f)
				crack.w += dt;

		const glm::vec3 feet = ChronoCasterFeet();
		const bool own = m_Chrono.CasterId == m_Client.GetPlayerId();
		if (m_Chrono.StopAt < 0.0f && t >= ChronoStill)
		{
			m_Chrono.StopAt = m_Chrono.Real;
			audio.StopChrono();
			m_BannerTitle = "Chronobreak";
			m_BannerText = own ? std::string("You have stopped time") : PlayerName(m_Chrono.CasterId) + " has stopped time";
			m_BannerColor = Hex(0xFFC867);
			m_BannerTime = 4.0f;
			m_Effects->Burst(Fx::ChronoAir, m_CameraTarget + Up * 1.2f);
		}
		const float age = m_Chrono.StopAt >= 0.0f ? m_Chrono.Real - m_Chrono.StopAt : -1.0f;
		if (!m_Chrono.Burst && age >= 0.0f)
		{
			m_Chrono.Burst = true;
			AddTrauma(0.4f);
		}
		if (!m_Chrono.Slammed && age >= ReformAt + BurstDelay)
		{
			m_Chrono.Slammed = true;
			AddTrauma(0.45f);
			audio.SlamChrono();
		}
		if (!m_Chrono.Woke && t >= ChronoWake)
		{
			m_Chrono.Woke = true;
			m_Chrono.Feet = feet;
			m_Chrono.Stride = 0.0f;
			m_Chrono.Creak = 0.4f;
			audio.WakeChrono();
		}
		if (m_Chrono.Woke && t < m_Chrono.Release)
		{
			const glm::vec3 moved = feet - m_Chrono.Feet;
			const float distance = std::sqrt(moved.x * moved.x + moved.z * moved.z);
			m_Chrono.Feet = feet;
			if (distance < 2.0f && (m_Chrono.Stride += distance) >= StepStride)
			{
				m_Chrono.Stride = 0.0f;
				const glm::vec3 across = distance > 1e-4f ? glm::vec3(-moved.z, 0.0f, moved.x) / distance : glm::vec3(1.0f, 0.0f, 0.0f);
				const glm::vec3 print = feet + across * (m_Chrono.StepCount % 2 == 0 ? 0.12f : -0.12f);
				m_Chrono.Cracks[m_Chrono.StepCount++ % m_Chrono.Cracks.size()] = glm::vec4(print, 0.0f);
				m_Effects->Burst(Fx::ChronoStep, print + Up * 0.05f);
				AddTrauma(0.08f);
				audio.StepChrono(Vec2(print.x, print.z));
			}
			const float strain = Smooth((t - ChronoWake) / (m_Chrono.Release - ChronoWake));
			if ((m_Chrono.Creak -= dt) <= 0.0f)
			{
				audio.StrainChrono(strain);
				m_Chrono.Creak = 0.9f - 0.6f * strain + 0.3f * Hash(m_Chrono.Seed + m_Chrono.StepCount * 31u + uint32_t(m_Chrono.Real * 10.0f));
			}
		}
		if (!m_Chrono.Swelled && t >= m_Chrono.Release - SwellLead)
		{
			m_Chrono.Swelled = true;
			audio.SwellChrono();
		}
		if (m_Chrono.ReleaseAt < 0.0f && t >= m_Chrono.Release)
		{
			m_Chrono.ReleaseAt = m_Chrono.Real;
			const glm::vec3 chest = feet + Up * ChestHeight;
			m_Effects->Burst(Fx::ChronoRelease, chest);
			m_Effects->AirShockwave(chest, 3.2f, 0.35f, 0.07f, 0.25f, true);
			AddTrauma(0.3f);
			audio.ReleaseChrono(Vec2(feet.x, feet.z));
		}
		const float releaseAge = m_Chrono.ReleaseAt >= 0.0f ? m_Chrono.Real - m_Chrono.ReleaseAt : -1.0f;
		if (!m_Chrono.Popped && releaseAge >= 0.0f)
		{
			m_Chrono.Popped = true;
			for (const EntityState& entity : m_Client.GetEntities())
				if (entity.Kind == EntityKind::Projectile && entity.Owner != m_Chrono.CasterId)
					m_Effects->Burst(Fx::ChronoFlake, ProjectilePoint(entity), Up, 0.45f);
		}
		if (!m_Chrono.Flaked && releaseAge >= m_Chrono.Lag)
		{
			m_Chrono.Flaked = true;
			AddTrauma(0.15f);
			for (const EntityState& entity : m_Client.GetEntities())
				if (ChronoVictim(entity))
				{
					const glm::vec3 chest = entity.Kind == EntityKind::Player ? BodyBase(entity, 1.0f) : Ground(entity.Position, BarHeight(entity) * 0.5f);
					m_Effects->Burst(Fx::ChronoFlake, chest, Up, entity.Kind == EntityKind::Player ? 1.0f : 0.8f);
					audio.FlakeChrono(entity.Position);
				}
		}
		audio.TickChrono(m_Chrono.World, Smooth((t - m_Chrono.Release + SwellLead) / SwellLead));
	}

	void SessionState::BeginChrono(uint32_t caster)
	{
		const float swirl = m_Chrono.Swirl;
		m_Chrono = {};
		m_Chrono.Active = true;
		m_Chrono.CasterId = caster;
		m_Chrono.Swirl = swirl;
		m_Chrono.Seed = (uint32_t(swirl * 977.0f) + 1u) * 2654435761u + caster;
		m_Chrono.Fade = 1.0f;
		m_Chrono.Origin = m_CameraTarget;
		m_Chrono.Origin = ChronoCasterFeet();
		for (glm::vec4& crack : m_Chrono.Cracks)
			crack.w = -1.0f;
		const bool own = caster == m_Client.GetPlayerId();
		AddTrauma(own ? 0.06f : 0.08f);
		m_App.GetGameAudio().StartChrono(Vec2(m_Chrono.Origin.x, m_Chrono.Origin.z), own);
	}

	void SessionState::EndChrono()
	{
		m_Chrono.Active = false;
		m_Chrono.World = 1.0f;
		m_Chrono.Caster = 1.0f;
		m_Chrono.Pose = 1.0f;
		m_App.GetGameAudio().EndChrono();
	}

	ChronoView SessionState::ChronoLook() const
	{
		ChronoView view;
		view.Active = true;
		view.InverseViewProjection = glm::inverse(m_Camera.ViewProjection);
		const glm::vec3 feet = ChronoCasterFeet();
		const bool live = m_Chrono.Active;
		const float t = live ? m_Chrono.Clock : 1e3f;
		const float stopAge = live && m_Chrono.StopAt >= 0.0f ? m_Chrono.Real - m_Chrono.StopAt : -1.0f;
		const float releaseAge = live && m_Chrono.ReleaseAt >= 0.0f ? m_Chrono.Real - m_Chrono.ReleaseAt : -1.0f;
		const float flash = 0.55f * Pulse(releaseAge, 0.03f, 0.1f);
		const float ritual = live && t < ChronoStill ? 1.0f : 0.0f;
		const float build = ritual * std::clamp(t / ChronoStill, 0.0f, 1.0f);
		const float split = ritual * (0.005f + 0.035f * build * build) + ExplosionSplit * Pulse(stopAge, 0.05f, 0.3f) + 0.018f * Pulse(releaseAge, 0.04f, 0.18f);
		const float grow = std::clamp((t - SphereStart) / (SphereFull - SphereStart), 0.0f, 1.0f);
		const float shrink = std::clamp((t - SphereHold) / (ChronoStill - SphereHold), 0.0f, 1.0f);
		const float sphere = ritual * (t < SphereStart ? 0.0f : t < SphereHold ? 1.0f - std::pow(1.0f - grow, 3.0f) : 1.0f - std::pow(shrink, 2.2f));
		const float warm = live ? Smooth((t - ChronoWake) / 0.35f) * (1.0f - Smooth((t - m_Chrono.Release) / 0.12f)) : 0.0f;
		const float strain = live && t >= ChronoWake ? Smooth((t - ChronoWake) / (m_Chrono.Release - ChronoWake)) * (1.0f - Smooth(releaseAge / 0.12f)) : 0.0f;
		const float grey = m_Chrono.Grey * m_Chrono.Fade;
		glm::vec2 center(0.5f);
		const glm::vec4 clip = m_Camera.ViewProjection * glm::vec4(feet + Up * ChestHeight, 1.0f);
		if (clip.w > 1e-3f)
			center = glm::clamp(glm::vec2(clip) / clip.w * 0.5f + 0.5f, glm::vec2(0.05f), glm::vec2(0.95f));
		const float aspect = m_Extent.Height > 0 ? float(m_Extent.Width) / float(m_Extent.Height) : 16.0f / 9.0f;
		float reach = 0.0f;
		for (const glm::vec2 corner : { glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(0.0f, 1.0f), glm::vec2(1.0f) })
			reach = std::max(reach, glm::length((corner - center) * glm::vec2(aspect, 1.0f)));
		const float radius = (reach + 0.03f) * sphere;
		view.Feet = glm::vec4(feet, warm > 0.0f ? BubbleRadius * (0.35f + 0.65f * warm) : 0.0f);
		view.Caster = glm::vec4(feet + Up * CasterHeight, warm);
		view.Grade = glm::vec4(std::min(flash, 1.0f), grey, split, 0.3f * grey / FrozenGrey);
		view.Rift = glm::vec4(center, m_Chrono.Swirl, aspect);
		view.Tint = glm::vec4(glm::vec3(FrozenTint), ExplosionFlash * Pulse(stopAge, 0.03f, 0.14f));
		view.Release = glm::vec4(Pulse(releaseAge, 0.03f, StreakSeconds), 0.0f, 0.0f, 0.0f);
		view.Pull = glm::vec4(radius, sphere > 0.0f ? 0.9f : 0.0f, strain, strain * strain * (0.7f + 0.3f * std::sin(m_Chrono.Real * 5.0f)));

		FractureView& fracture = view.Fracture;
		if (const float t2 = stopAge - BurstDelay; stopAge >= 0.0f && t2 >= 0.0f && t2 < FractureUntil)
		{
			const auto spring = [](float age) { return 1.0f - std::exp(-age / 0.07f) * std::cos(age * 14.0f) + 0.05f * Smooth((age - 0.4f) / 0.6f); };
			const float settle = t2 - ReformAt;
			fracture.Active = true;
			fracture.Seed = m_Chrono.Seed;
			fracture.Center = center;
			fracture.Time = t2;
			fracture.Separate = t2 < StillUntil ? spring(t2) : t2 < ReformAt ? spring(StillUntil) : 0.035f * std::exp(-settle / 0.05f) * std::abs(std::sin(settle * 55.0f));
			fracture.Settle = std::clamp((t2 - StillUntil) / (ReformAt - StillUntil), 0.0f, 1.0f);
			fracture.Invert = ShardInvert * Smooth(t2 / 0.06f) * (1.0f - Smooth((t2 - StillUntil - 0.05f) / 0.4f));
			fracture.Flash = 0.35f * Fade(t2, 0.25f) + 0.6f * Fade(t2 - ReformAt, 0.3f);
			fracture.Aberration = 0.6f * Fade(t2, 0.4f) + 0.5f * Fade(t2 - ReformAt, 0.3f);
			fracture.Implode = t2 >= StillUntil && t2 < ReformAt ? std::pow((t2 - StillUntil) / (ReformAt - StillUntil), 1.6f) : 0.0f;
			fracture.Core = 0.8f * Smooth(t2 / 0.2f) * (1.0f - Smooth((t2 - StillUntil) / 0.3f));
			fracture.Residue = t2 >= ReformAt ? 1.0f - Smooth((t2 - ReformAt) / (FractureUntil - ReformAt)) : 0.0f;
		}
		return view;
	}

	void SessionState::DrawChrono(WorldRenderer& renderer) const
	{
		const float t = m_Chrono.Clock;
		const float real = m_Chrono.Real;
		const float releaseAge = m_Chrono.ReleaseAt >= 0.0f ? real - m_Chrono.ReleaseAt : -1.0f;
		const glm::vec3 feet = ChronoCasterFeet();
		for (size_t i = 0; i < m_Chrono.Cracks.size(); i++)
		{
			const glm::vec4& crack = m_Chrono.Cracks[i];
			if (crack.w < 0.0f)
				continue;
			const float local = releaseAge - CrackRipple * std::sqrt((crack.x - feet.x) * (crack.x - feet.x) + (crack.z - feet.z) * (crack.z - feet.z));
			const float seal = releaseAge < 0.0f ? 0.0f : Smooth(local / CrackSeal);
			const float flare = releaseAge < 0.0f ? 0.0f : Pulse(local, 0.03f, CrackSeal);
			const float alpha = Smooth(crack.w / 0.06f) * (1.0f - seal);
			if (alpha <= 0.0f)
				continue;
			GroundDecal decal;
			decal.Center = glm::vec3(crack);
			decal.Yaw = Hash(m_Chrono.Seed + uint32_t(i) * 101u) * 6.2832f;
			decal.Extent = glm::vec2((0.35f + 0.25f * Smooth(crack.w / 0.12f)) * (1.0f - 0.85f * seal));
			decal.Depth = 0.5f;
			decal.Shape = DecalShape::Cracks;
			decal.Color = glm::vec4(CrackGlow * (1.0f + 1.5f * flare), alpha);
			decal.Tint = glm::vec4(0.03f, 0.025f, 0.02f, 0.85f * alpha);
			decal.Roughness = 0.9f;
			decal.Params = glm::vec4(0.15f, 0.0f, 0.0f, 0.0f);
			decal.Seed = m_Chrono.Seed + uint32_t(i) * 7u;
			renderer.DrawDecal(decal);
		}
		const float stress = releaseAge < 0.0f ? 0.0f : Smooth(releaseAge / m_Chrono.Lag);
		const auto encase = [&](const glm::vec3& center, float radius, float amount, uint32_t seed, uint32_t cracks, float strain)
		{
			const glm::vec3 toward = glm::normalize(m_Camera.Eye - center);
			const glm::vec3 right = glm::normalize(glm::cross(Up, toward) + glm::vec3(1e-4f, 0.0f, 0.0f));
			const glm::vec3 up = glm::cross(toward, right);
			ParticleSprite shell = Glint(center + toward * (radius * 0.3f), radius * (1.0f + 0.04f * strain), GlassFilm * (amount * (1.0f + 1.5f * strain)), ParticleShape::Bubble);
			shell.Emission = 0.6f;
			renderer.DrawSprite(shell);
			const uint32_t lines = cracks + uint32_t(10.0f * strain);
			const float bright = amount * (1.1f + 2.0f * strain);
			for (uint32_t c = 0; c < lines; c++)
			{
				const float start = Hash(seed + c * 17u) * 6.2832f;
				glm::vec3 point = center + toward * (radius * 0.85f) + (right * std::cos(start) + up * std::sin(start)) * (radius * (0.2f + 0.5f * Hash(seed + c * 31u)));
				float heading = start + 1.2f + 2.0f * Hash(seed + c * 43u);
				for (uint32_t s = 0; s < 3; s++)
				{
					heading += (Hash(seed + c * 59u + s) - 0.5f) * 1.2f;
					const glm::vec3 next = point + (right * std::cos(heading) + up * std::sin(heading)) * (radius * 0.17f);
					ParticleSprite line = Strand(point, next, 0.006f, GlassCrack * bright);
					line.Emission = 1.0f;
					renderer.DrawSprite(line);
					point = next;
				}
			}
		};
		for (const EntityState& entity : m_Client.GetEntities())
		{
			const float glass = ChronoGlass(entity);
			if (glass <= 0.0f)
				continue;
			if (entity.Kind == EntityKind::Projectile)
				encase(ProjectilePoint(entity), 0.32f * std::max(entity.GetScale(), 0.6f), glass, entity.NetId, 2, 0.0f);
			else if (entity.Kind == EntityKind::Player)
				encase(BodyBase(entity, 1.0f), 0.8f, glass, entity.NetId, 4, stress);
			else
				encase(Ground(entity.Position, BarHeight(entity) * 0.5f), std::max(BarHeight(entity) * 0.55f, 0.5f), glass, entity.NetId, 4, stress);
		}
		if (t >= m_Chrono.Release)
			return;
		const glm::vec3 chest = feet + Up * ChestHeight;
		const float gather = Smooth(t / ChronoStill);
		const float collapse = Smooth((t - m_Chrono.Release + SwellLead) / SwellLead);
		const float stopAge = m_Chrono.StopAt >= 0.0f ? real - m_Chrono.StopAt : -1.0f;
		const float warm = Smooth((t - ChronoWake) / 0.35f);

		const float fadeOut = t < ChronoWake ? 1.0f : 1.0f - Smooth((t - ChronoWake) / 0.4f);
		const float core = t < ChronoStill ? gather : t < ChronoWake ? 0.25f + 0.75f * (1.0f - Smooth((t - ChronoStill) / 0.5f)) : 0.25f * fadeOut;
		ParticleSprite glow = Glint(chest, 0.2f + 0.55f * core, Gold * (2.4f * core), ParticleShape::Glow);
		glow.Emission = 1.0f;
		renderer.DrawSprite(glow);
		renderer.DrawLight({ .Position = chest, .Radius = 5.0f, .Color = Gold * (2.5f * core + 1.6f * warm) });
		if (const float burst = Pulse(stopAge, 0.03f, 0.2f); burst > 0.0f)
		{
			ParticleSprite flare = Glint(chest, 0.9f * (0.5f + 0.5f * burst), glm::mix(Cyan, Gold, 0.75f) * (1.4f * burst), ParticleShape::Glow);
			flare.Emission = 1.0f;
			renderer.DrawSprite(flare);
		}

		for (uint32_t i = 0; i < MoteCount; i++)
		{
			const uint32_t key = m_Chrono.Seed + i * 7919u;
			const float h1 = Hash(key), h2 = Hash(key + 1u), h3 = Hash(key + 2u), h4 = Hash(key + 3u), h5 = Hash(key + 4u);
			const float radius = 0.45f + 0.5f * h1;
			const float speed = (0.9f + 1.6f * h4) * (h1 > 0.5f ? 1.0f : -1.0f);
			const float angle = h2 * 6.2832f + speed * m_Chrono.Spin;
			const float yaw = h5 * 6.2832f;
			const glm::vec3 ellipse(std::cos(angle) * radius, 0.12f * std::sin(angle * 1.7f + h3 * 5.0f) + (h2 - 0.5f) * 0.45f * std::sin(angle) * radius, std::sin(angle) * radius * 0.75f);
			const glm::vec3 orbit = feet + Up * (0.35f + 1.4f * h3) + glm::vec3(ellipse.x * std::cos(yaw) - ellipse.z * std::sin(yaw), ellipse.y, ellipse.x * std::sin(yaw) + ellipse.z * std::cos(yaw));
			const glm::vec3 near = chest + (orbit - chest) * 0.4f;
			const float lat = (h3 - 0.5f) * 2.4f;
			const glm::vec3 far = chest + glm::vec3(std::cos(h2 * 6.2832f) * std::cos(lat), 0.4f + 0.5f * std::sin(lat), std::sin(h2 * 6.2832f) * std::cos(lat)) * (2.5f + 2.0f * h4);
			glm::vec3 position;
			if (t < ChronoStill)
				position = glm::mix(far, near, std::pow(gather, 1.5f));
			else if (t < ChronoWake)
				position = glm::mix(near, orbit, Smooth((t - ChronoStill) / (ChronoWake - ChronoStill)));
			else
				position = glm::mix(orbit, chest, collapse * collapse);
			const float twinkle = 0.6f + 0.4f * std::sin(real * (5.0f + 6.0f * h4) + h1 * 20.0f);
			const float alpha = Smooth(t / 0.15f) * twinkle * fadeOut;
			if (alpha <= 0.0f)
				continue;
			ParticleSprite mote = Glint(position, (0.035f + 0.035f * h3) * (t < ChronoStill ? 0.8f + 0.4f * gather : 1.0f), (h5 < 0.2f ? Cyan : Gold) * (1.9f * alpha), ParticleShape::Star);
			mote.Emission = 1.0f;
			mote.Rotation = real * (1.0f + h2);
			renderer.DrawSprite(mote);
		}

		if (warm > 0.0f)
		{
			DrawHeatHaze(renderer, chest, 0.75f, 0.012f * warm * (1.0f - collapse), 3.0f, 1.2f, m_Chrono.Seed);
			for (uint32_t i = 0; i < AirSpecks; i++)
			{
				const uint32_t key = m_Chrono.Seed * 3u + i * 4099u;
				const float h1 = Hash(key), h2 = Hash(key + 1u), h3 = Hash(key + 2u), h4 = Hash(key + 3u);
				const float rise = std::fmod(h1 * 1.8f + real * (0.08f + 0.1f * h4), 1.8f);
				const float angle = h3 * 6.2832f + real * 0.15f * (h4 - 0.5f);
				const glm::vec3 position = feet + Up * (0.15f + rise) + glm::vec3(std::cos(angle), 0.0f, std::sin(angle)) * (0.35f + 1.1f * h2);
				const float edge = Smooth(rise / 0.3f) * (1.0f - Smooth((rise - 1.4f) / 0.4f));
				ParticleSprite speck = Glint(position, 0.012f + 0.01f * h4, glm::vec3(0.62f, 0.56f, 0.46f) * (warm * edge * (1.0f - collapse)), ParticleShape::Glow);
				speck.Emission = 0.5f;
				renderer.DrawSprite(speck);
			}
		}
	}

	void SessionState::ChronoStageInput(PlayerInput& input)
	{
		if (m_App.GetSettings().ChronoStage == 3)
		{
			const EntityState* self = m_Client.FindEntity(m_Client.GetPlayerNetId());
			const EntityState* target = nullptr;
			for (const EntityState& entity : m_Client.GetEntities())
				if (self && entity.Kind == EntityKind::Player && entity.NetId != self->NetId && !entity.Has(EntityFlags::Dead) && (!target || LengthSquared(entity.Position - self->Position) < LengthSquared(target->Position - self->Position)))
					target = &entity;
			if (!target)
				return;
			const Vec2 toward = target->Position - self->Position;
			input.Aim = AngleOf(toward);
			input.AimDistance = std::min(Length(toward), 12.0f);
			input.Buttons |= uint8_t(InputButton::Primary);
			if (Length(toward) > 6.0f)
				input.Move = Normalize(toward);
			return;
		}
		const float t = std::fmod(m_ChronoStageClock, StageCycle);
		input.Aim = Pi;
		input.AimDistance = 8.0f;
		for (const float shot : StageShots)
			if (t >= shot && t < shot + 0.1f)
				input.Buttons |= uint8_t(InputButton::Primary);
		if (t >= 4.6f && t < 4.7f)
			input.Buttons |= uint8_t(InputButton::Skill2);
		if (t >= 3.4f && t < 6.1f)
			input.Move = Vec2(1.0f, 0.0f);
	}

	void SessionState::DrawChronoCards()
	{
		const glm::vec2 size = m_App.GetUi().GetSize();
		constexpr float Width = 264.0f;
		constexpr float Height = 330.0f;
		constexpr float Gap = 70.0f;
		const float left = size.x * 0.5f - (3.0f * Width + 2.0f * Gap) * 0.5f;
		const float top = size.y * 0.5f - Height * 0.5f - 30.0f;
		DrawCardFace({ left, top, Width, Height }, CardId::Chronobreak, 0.0f, 1.0f, std::nullopt, false, 1.0f, 0.0f);
		DrawCardFace({ left + Width + Gap, top, Width, Height }, CardId::LongerSilence, 1.0f, 1.0f, std::nullopt, false, 1.0f, 0.0f);
		DrawCardFace({ left + 2.0f * (Width + Gap), top, Width, Height }, CardId::Shatterpoint, 0.0f, 1.0f, std::nullopt, false, 1.0f, 0.0f);
	}
}
