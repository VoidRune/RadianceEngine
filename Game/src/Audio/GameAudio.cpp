#include "GameAudio.h"
#include "Rendering/SpellVisuals.h"
#include <GameShared/Content/Brawl.h>
#include <GameShared/Content/Definitions.h>
#include <GameShared/Content/Terrain.h>
#include <RadianceEngine/Core/Log.h>
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float MusicLevel = 1.0f;
		constexpr float EffectsLevel = 0.32f;
		constexpr float KillWindow = 0.5f;
		constexpr float PlayerStride = 1.4f;
		constexpr float MonsterHearing = 13.0f;
		constexpr float MovingSpeed = 0.5f;
		constexpr uint32_t MaxHitSounds = 4;
		constexpr uint32_t MaxProjectileImpacts = 3;
		constexpr uint8_t BossPhaseHealth[] = { 170, 85 };
		constexpr float ShadeLoopSpeed = 12.0f;
		constexpr float ShadeEnterVolume = 0.85f;
		constexpr float ShadeExitVolume = 0.6f;
		constexpr float ShadeLoopVolume = 0.32f;
		constexpr glm::vec2 ShadeMuffleWorld{ -15.0f, 380.0f };
		constexpr glm::vec2 ShadeMuffleAmbience{ -16.0f, 320.0f };
		constexpr glm::vec2 ShadeMuffleMusic{ -10.0f, 520.0f };
		constexpr glm::vec2 ShadeMuffleReverb{ 4.0f, 700.0f };
		constexpr float ShadeUnmuffle = 0.15f;
		constexpr float ShadeCut = 0.03f;
		constexpr float ShadeDiveDip = -15.0f;
		constexpr float ShadeDiveHold = 0.06f;
		constexpr float ShadeDiveRelease = 0.35f;
		constexpr float ShadeSurfaceAt = 0.09f;
		constexpr float ShadeSurfaceCut = 0.035f;
		constexpr float ShadeSurfaceDip = -7.0f;
		constexpr float ShadeSurfaceRelease = 0.3f;
		constexpr float ShadeCorridorDecay = 2.6f;
		constexpr float ShadeCorridorDamping = 0.8f;
		constexpr float ShadeCorridorPreDelay = 0.06f;
		constexpr float ShadeEchoDelay = 0.19f;
		constexpr float ShadeEchoFeedback = 0.45f;
		constexpr float ShadeEchoWet = 0.6f;
		constexpr float ShadeEchoIn = 0.1f;
		constexpr float ShadeEchoOut = 0.6f;

		bool Rose(uint32_t before, uint32_t after, EntityFlags flag)
		{
			return !(before & uint32_t(flag)) && (after & uint32_t(flag));
		}

		bool Fell(uint32_t before, uint32_t after, EntityFlags flag)
		{
			return (before & uint32_t(flag)) && !(after & uint32_t(flag));
		}

		AbilityId AbilityOf(const EntityState& entity)
		{
			return AbilityId(std::min<uint32_t>(entity.Variant, uint32_t(AbilityId::Count) - 1));
		}

		Cue StepFor(TerrainId terrain)
		{
			switch (terrain)
			{
			case TerrainId::Grass:
				return Cue::StepGrass;
			case TerrainId::Dirt:
			case TerrainId::CaveFloor:
				return Cue::StepDirt;
			case TerrainId::Sand:
			case TerrainId::Ash:
				return Cue::StepSand;
			case TerrainId::WoodFloor:
				return Cue::StepWood;
			case TerrainId::Carpet:
				return Cue::StepCarpet;
			default:
				return Cue::StepStone;
			}
		}

		AmbienceScene SceneFor(MapKind map)
		{
			switch (map)
			{
			case MapKind::Hub:
			case MapKind::WakingShore:
				return AmbienceScene::Hub;
			case MapKind::ProvingHollow:
			case MapKind::CrystalQuarry:
			case MapKind::GlassTerrace:
			case MapKind::HollowRoom:
			case MapKind::QuarryRoom:
			case MapKind::TerraceRoom:
				return AmbienceScene::Crucible;
			case MapKind::Caldera:
				return AmbienceScene::Caldera;
			case MapKind::FrozenLake:
			case MapKind::FrostShore:
			case MapKind::RimeGorge:
			case MapKind::BlackIce:
				return AmbienceScene::FrozenLake;
			case MapKind::SkyRuins:
				return AmbienceScene::SkyRuins;
			case MapKind::StormPeak:
				return AmbienceScene::StormPeak;
			default:
				return AmbienceScene::None;
			}
		}
	}

	GameAudio::GameAudio(Timbre::AudioEngine& engine)
		: m_Engine(engine)
	{
		m_Buses.Music = engine.CreateBus("Music");
		m_Buses.Ambience = engine.CreateBus("Ambience");
		m_Buses.World = engine.CreateBus("World");
		m_Buses.Interface = engine.CreateBus("Interface");
		m_Buses.Stingers = engine.CreateBus("Stingers");
		m_Buses.Reverb = engine.CreateBus("Reverb");

		m_Reverb = std::make_shared<Timbre::Reverb>(0.7f, 0.45f, 1.0f, 1.0f);
		m_Reverb->SetDry(0.0f);
		m_Buses.Reverb.AddEffect(m_Reverb);
		m_Buses.World.AddEffect(std::make_shared<Timbre::Compressor>(-16.0f, 2.5f, 6.0f, 140.0f, 1.5f));
		m_Echo = std::make_shared<Timbre::Delay>(ShadeEchoDelay, ShadeEchoFeedback, 0.0f, 1.0f);
		m_Buses.World.AddEffect(m_Echo);
		m_Buses.Music.SetDucking({ .Trigger = m_Buses.Stingers, .VolumeDb = -9.0f, .ThresholdDb = -38.0f, .AttackSeconds = 0.05f, .ReleaseSeconds = 1.2f });
		m_Buses.Ambience.SetDucking({ .Trigger = m_Buses.World, .VolumeDb = -4.0f, .ThresholdDb = -30.0f, .AttackSeconds = 0.3f, .ReleaseSeconds = 1.8f });

		m_Bank = std::make_unique<SoundBank>(engine, m_Buses);
		m_Music = std::make_unique<MusicDirector>(engine, m_Buses.Music);
		m_Soundscape = std::make_unique<Soundscape>(engine, m_Buses.Ambience, *m_Bank);
		SetMix(1.0f, 1.0f);
		ApplyReverb(AmbienceScene::None);
	}

	void GameAudio::SetMix(float music, float effects)
	{
		m_MusicVolume = music;
		m_EffectsVolume = effects;
		m_Buses.Music.SetVolume(MusicLevel * music, 0.15f);
		for (const Timbre::Bus& bus : { m_Buses.World, m_Buses.Ambience, m_Buses.Interface, m_Buses.Stingers })
			bus.SetVolume(EffectsLevel * effects, 0.15f);
		m_Buses.Reverb.SetVolume(m_ReverbLevel * EffectsLevel * effects, 0.15f);
	}

	void GameAudio::ApplyReverb(AmbienceScene scene)
	{
		struct Space
		{
			float Decay;
			float Damping;
			float PreDelay;
			float Level;
		};
		Space space{ 1.0f, 0.5f, 0.02f, 0.0f };
		switch (scene)
		{
		case AmbienceScene::Hub:
			space = { 1.1f, 0.55f, 0.02f, 0.45f };
			break;
		case AmbienceScene::Town:
			space = { 1.5f, 0.5f, 0.025f, 0.55f };
			break;
		case AmbienceScene::Caves:
			space = { 2.8f, 0.3f, 0.04f, 1.0f };
			break;
		case AmbienceScene::Crucible:
			space = { 1.8f, 0.45f, 0.03f, 0.7f };
			break;
		case AmbienceScene::Ashlands:
			space = { 0.9f, 0.6f, 0.015f, 0.35f };
			break;
		case AmbienceScene::Menu:
			space = { 3.6f, 0.3f, 0.05f, 0.7f };
			break;
		case AmbienceScene::Caldera:
			space = { 1.7f, 0.45f, 0.03f, 0.55f };
			break;
		case AmbienceScene::FrozenLake:
			space = { 1.3f, 0.55f, 0.02f, 0.4f };
			break;
		case AmbienceScene::SkyRuins:
			space = { 0.9f, 0.6f, 0.01f, 0.25f };
			break;
		case AmbienceScene::StormPeak:
			space = { 1.6f, 0.5f, 0.03f, 0.35f };
			break;
		default:
			break;
		}
		m_ReverbDecay = space.Decay;
		m_ReverbDamping = space.Damping;
		m_ReverbPreDelay = space.PreDelay;
		if (!m_ShadeMuffle.IsActive())
		{
			m_Reverb->SetDecayTime(space.Decay);
			m_Reverb->SetDamping(space.Damping);
			m_Reverb->SetPreDelay(space.PreDelay);
		}
		m_ReverbLevel = space.Level;
		m_Buses.Reverb.SetVolume(m_ReverbLevel * EffectsLevel * m_EffectsVolume, 1.0f);
	}

	void GameAudio::EnterMenu()
	{
		Reset();
		m_Level = nullptr;
		m_Music->SetMood(MusicMood::Menu);
		m_InMenu = true;
		m_Soundscape->SetScene(AmbienceScene::Menu, nullptr);
		ApplyReverb(AmbienceScene::Menu);
		m_Overlay.Stop(0.3f);
		m_Overlaid = false;
		m_StationOpen = false;
		m_PauseOpen = false;
	}

	void GameAudio::Reset()
	{
		EndChrono();
		EndShade();
		m_Plunge.Stop(0.1f);
		m_Plunge = {};
		m_PlungeTimer = -1.0f;
		for (auto& [netId, tracked] : m_Tracked)
		{
			tracked.Loop.Stop(0.2f);
			tracked.Shade.Stop(0.1f);
		}
		m_Tracked.clear();
		m_LastSwing.clear();
		m_Eclipses.clear();
		m_Buses.World.StopAll(0.4f);
		m_Hits.clear();
		m_PreviousHits.clear();
		m_Status = {};
		m_Local = {};
		m_SceneLevel = nullptr;
		m_AnnouncedBoss = 0;
		m_Primed = false;
		m_Downed.Stop(0.6f);
		m_Danger.Stop(0.6f);
		m_Soundscape->SetHeartbeat(0.0f);
		m_Soundscape->SetStorm(0.0f);
	}

	void GameAudio::Update(float dt)
	{
		m_Time += dt;
		m_CrackCooldown = std::max(m_CrackCooldown - dt, 0.0f);
		m_ThunderCooldown = std::max(m_ThunderCooldown - dt, 0.0f);
		m_Music->Update(dt);
		m_Soundscape->Update(dt, m_Focus, m_Ground);
		if (m_SurfaceTimer >= 0.0f && (m_SurfaceTimer -= dt) < 0.0f)
		{
			Plunge(ShadeSurfaceDip, ShadeSurfaceCut, 0.0f, ShadeSurfaceRelease);
			EndShade(ShadeSurfaceCut);
		}
		if (m_PlungeTimer >= 0.0f && (m_PlungeTimer -= dt) < 0.0f)
		{
			m_Plunge.Stop(m_PlungeRelease);
			m_Plunge = {};
		}
		const float target = m_ShadeMuffle.IsActive() ? ShadeEchoWet : 0.0f;
		if (target != m_EchoWet)
		{
			const float rate = target > m_EchoWet ? ShadeEchoWet / ShadeEchoIn : ShadeEchoWet / ShadeEchoOut;
			m_EchoWet = target > m_EchoWet ? std::min(m_EchoWet + rate * dt, target) : std::max(m_EchoWet - rate * dt, target);
			m_Echo->SetWet(m_EchoWet);
		}
	}

	Timbre::Voice GameAudio::PlayAt(Cue cue, Vec2 position, float volume, float pitch, float delay, float lift)
	{
		m_Played++;
		if (m_Trace)
			RDN_LOG("Audio {:.2f}: {} at {:.1f} {:.1f} ({:.1f} away), volume {:.2f}, pitch {:.2f}, delay {:.2f}", m_Time, SoundBank::GetPath(cue), position.x, position.y, Length(position - m_Focus), volume, pitch, delay);
		return m_Bank->Play(cue, { .Volume = volume, .Pitch = pitch, .Position = Timbre::Vec3(position.x, GroundAt(position) + lift, position.y), .Delay = delay });
	}

	Timbre::Voice GameAudio::PlayFlat(Cue cue, Timbre::Bus bus, float volume, float pitch, float delay)
	{
		m_Played++;
		if (m_Trace)
			RDN_LOG("Audio {:.2f}: {} flat on {}, volume {:.2f}, pitch {:.2f}, delay {:.2f}", m_Time, SoundBank::GetPath(cue), bus.GetName(), volume, pitch, delay);
		return m_Bank->Play(cue, { .Volume = volume, .Pitch = pitch, .Bus = bus, .Delay = delay });
	}

	void GameAudio::PlayUi(Cue cue, float volume, float pitch, float delay)
	{
		PlayFlat(cue, m_Buses.Interface, volume, pitch, delay);
	}

	void GameAudio::PlayHover(int index)
	{
		static constexpr float Pentatonic[] = { 3.0f, 0.0f, -2.0f, -4.0f, -7.0f, -9.0f, -12.0f };
		static constexpr float Ladder[] = { 7.0f, 5.0f, 2.0f, 0.0f, -2.0f, -5.0f, -7.0f };
		const size_t step = size_t(std::max(index, 0));
		if (m_InMenu)
			PlayUi(Cue::MenuHover, 1.0f, std::exp2(Ladder[step % std::size(Ladder)] / 12.0f));
		else
			PlayUi(Cue::UiHover, 1.0f, std::exp2(Pentatonic[step % std::size(Pentatonic)] / 12.0f));
	}

	void GameAudio::PlayClick()
	{
		PlayUi(m_InMenu ? Cue::MenuClick : Cue::UiClick);
	}

	void GameAudio::PlayStinger(MusicStinger stinger)
	{
		if (m_Trace)
			RDN_LOG("Audio {:.2f}: music stinger {}", m_Time, int(stinger));
		m_Music->PlayStinger(stinger);
	}

	float GameAudio::GroundAt(Vec2 position) const
	{
		return m_Level ? m_Level->Map.GetHeight(position) : 0.0f;
	}

	TerrainId GameAudio::TerrainAt(Vec2 position) const
	{
		if (!m_Level)
			return TerrainId::Flagstone;
		const int32_t x = int32_t(std::floor(position.x));
		const int32_t y = int32_t(std::floor(position.y));
		if (x < 0 || y < 0 || x >= m_Level->Map.GetWidth() || y >= m_Level->Map.GetHeight())
			return TerrainId::Flagstone;
		return m_Level->Map.GetTerrain(x, y);
	}

	bool GameAudio::HitNear(Vec2 position, float radius) const
	{
		const auto near = [&](const HitEvent& hit) { return LengthSquared(hit.Position - position) <= radius * radius; };
		return std::any_of(m_Hits.begin(), m_Hits.end(), near) || std::any_of(m_PreviousHits.begin(), m_PreviousHits.end(), near);
	}

	void GameAudio::UpdateListener(const glm::vec3& focus, const glm::vec3& eye)
	{
		glm::vec3 forward = focus - eye;
		const float length = glm::length(forward);
		forward = length > 1e-4f ? forward / length : glm::vec3(0.0f, -1.0f, 0.0f);
		glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f) - forward * forward.y;
		up = glm::length(up) > 1e-4f ? glm::normalize(up) : glm::vec3(0.0f, 0.0f, 1.0f);
		m_Engine.SetListener({ .Position = focus - forward * ListenerDistance, .Forward = forward, .Up = up });
		m_Focus = Vec2(focus.x, focus.z);
		m_Ground = focus.y;
	}

	void GameAudio::Observe(const GameClient& client, float dt, const glm::vec3& focus, const glm::vec3& eye)
	{
		m_InMenu = false;
		m_Client = &client;
		m_Level = client.GetLevel();
		m_Self = client.GetPlayerNetId();
		UpdateListener(focus, eye);
		UpdateScene(client, dt);

		const bool primed = m_Primed;
		m_FrameVolleys.clear();
		m_FrameImpacts = 0;
		m_PreviousHits = std::move(m_Hits);
		m_Hits = client.GetNewHits();
		for (auto& [netId, tracked] : m_Tracked)
		{
			tracked.Seen = false;
			tracked.SinceHit += dt;
		}
		for (const HitEvent& hit : m_Hits)
			if (const auto it = m_Tracked.find(hit.Target); it != m_Tracked.end())
				it->second.SinceHit = 0.0f;

		m_Storm = client.GetSession().Map == MapKind::StormPeak || client.GetSession().Map == MapKind::SkyRuins;
		for (const EntityState& entity : client.GetEntities())
		{
			const auto [it, inserted] = m_Tracked.try_emplace(entity.NetId);
			Tracked& tracked = it->second;
			if (primed && inserted)
				OnAppear(entity, tracked, client);
			else if (primed)
				OnChange(entity, tracked, dt);
			tracked.Last = entity;
			tracked.Seen = true;
		}
		for (auto it = m_Tracked.begin(); it != m_Tracked.end();)
		{
			if (it->second.Seen)
			{
				++it;
				continue;
			}
			if (primed)
				OnVanish(it->second, client);
			it->second.Loop.Stop(0.12f);
			it->second.Shade.Stop(0.08f);
			if (it->first == m_Self)
				EndShade();
			it = m_Tracked.erase(it);
		}

		if (primed)
		{
			PlayHits();
			ObserveLocalPlayer(client);
			ObserveStatus(client);
		}
		m_Status = client.GetStatus();
		m_Local = client.GetLocalPlayer();
		m_Primed = true;
		m_Level = nullptr;
	}

	void GameAudio::UpdateScene(const GameClient& client, float dt)
	{
		const SessionInfo& session = client.GetSession();
		const GameStatus& status = client.GetStatus();
		const AmbienceScene scene = SceneFor(session.Map);
		if (m_Level && (scene != m_Soundscape->GetScene() || m_Level != m_SceneLevel))
		{
			m_SceneLevel = m_Level;
			if (m_Trace)
				RDN_LOG("Audio {:.2f}: ambience scene {}", m_Time, int(scene));
			m_Soundscape->SetScene(scene, m_Level);
			ApplyReverb(scene);
		}

		MusicMood mood = MusicMood::Hub;
		switch (session.Mode)
		{
		case GameMode::Shardfall:
			mood = MusicMood::Horde;
			break;
		case GameMode::Brawl:
			mood = MusicMood::Arena;
			break;
		default:
			break;
		}
		if (m_Trace && mood != m_Music->GetMood())
			RDN_LOG("Audio {:.2f}: music mood {}", m_Time, int(mood));
		m_Music->SetMood(mood);

		float storm = 0.0f;
		if (session.Mode == GameMode::Brawl && session.Map == MapKind::StormPeak)
		{
			const bool live = status.Brawl.Phase == BrawlPhase::Fight || status.Brawl.Phase == BrawlPhase::Over;
			const float clock = live ? client.GetArenaClock(client.GetPresentTick()) : 0.0f;
			const StormRing ring = RingAt(status.Brawl.Plan, clock);
			const float outside = ring.Active ? std::clamp((Length(m_Focus - ring.Center) - ring.Radius + 2.0f) / 4.0f, 0.0f, 1.0f) : 0.0f;
			storm = std::clamp(0.12f + 0.35f * (live ? StormBuild(status.Brawl.Plan, clock) : 0.0f) + 0.45f * outside, 0.12f, 0.85f);
		}
		m_Soundscape->SetStorm(storm);
	}

	void GameAudio::SetOverlay(bool station, bool paused)
	{
		const bool open = station || paused;
		if (open != m_Overlaid)
		{
			m_Overlaid = open;
			if (open)
				m_Overlay = m_Engine.StartSnapshot({ .Buses = { { m_Buses.World, -4.0f, 4500.0f }, { m_Buses.Ambience, -3.0f, 5000.0f } } }, 0.25f);
			else
				m_Overlay.Stop(0.35f);
		}
		if (m_StationOpen && !station)
			PlayUi(Cue::BookClose, 0.5f);
		m_StationOpen = station;
		if (paused != m_PauseOpen)
		{
			m_PauseOpen = paused;
			PlayUi(paused ? Cue::UiOpen : Cue::UiClose, 0.7f, paused ? 0.8409f : 1.0f);
		}
	}

	void GameAudio::PlayStation(StationKind kind)
	{
		switch (kind)
		{
		case StationKind::WishingVoid:
			PlayUi(Cue::Coins, 0.7f, 1.1f);
			PlayUi(Cue::WhooshLight, 0.35f, 0.7f, 0.25f);
			break;
		case StationKind::Path:
			PlayUi(Cue::GlassLight, 0.55f, 0.8f);
			PlayUi(Cue::WhooshLight, 0.4f, 0.6f, 0.08f);
			PlayUi(Cue::GlassLight, 0.45f, 1.3f, 0.16f);
			break;
		default:
			break;
		}
	}

	void GameAudio::PlayNotice(bool success, std::optional<StationKind> station)
	{
		PlayUi(success ? Cue::UiSuccess : Cue::UiError, 0.6f);
	}

	void GameAudio::PlayEvent(AudioEvent event)
	{
		switch (event)
		{
		case AudioEvent::Travel:
			PlayUi(Cue::TeleportOut, 0.7f);
			break;
		case AudioEvent::Teleport:
			PlayUi(Cue::DoorOpen, 0.6f);
			PlayUi(Cue::TeleportIn, 0.35f, 1.1f, 0.1f);
			break;
		case AudioEvent::Kill:
			PlayUi(Cue::Kill);
			break;
		case AudioEvent::Countdown:
			PlayFlat(Cue::CountdownSwell, m_Buses.Stingers);
			break;
		case AudioEvent::FightStart:
			PlayFlat(Cue::FightHit, m_Buses.Stingers);
			break;
		case AudioEvent::MatchWon:
			PlayStinger(MusicStinger::Victory);
			break;
		case AudioEvent::MatchLost:
			PlayStinger(MusicStinger::Defeat);
			break;
		case AudioEvent::StormClosing:
			PlayFlat(Cue::Thunder, m_Buses.Stingers, 0.8f);
			PlayFlat(Cue::Horn, m_Buses.Stingers, 0.4f, 0.8f, 0.3f);
			break;
		case AudioEvent::RoundWon:
			PlayFlat(Cue::RoundWon, m_Buses.Stingers);
			break;
		case AudioEvent::RoundLost:
			if (m_Time - m_DeathAt > 3.0f)
			{
				m_RoundLostVoice = PlayFlat(Cue::RoundLost, m_Buses.Stingers);
				m_RoundLostAt = m_Time;
			}
			break;
		case AudioEvent::ApexClaimed:
			PlayFlat(Cue::ApexClaim, m_Buses.Stingers);
			break;
		case AudioEvent::LevelUp:
			PlayUi(Cue::UiReward, 0.8f, 1.15f);
			break;
		}
	}

	void GameAudio::PlayLightning(Vec2 position, float distance)
	{
		if (distance < 16.0f && m_CrackCooldown <= 0.0f)
		{
			PlayAt(Cue::ShockHit, position, 0.6f, 0.5f + 0.15f * m_Random.Float());
			m_CrackCooldown = 0.12f;
		}
		if (m_ThunderCooldown > 0.0f)
			return;
		PlayAt(Cue::Thunder, position, std::clamp(1.0f - distance / 40.0f, 0.25f, 0.8f), 0.85f + 0.25f * m_Random.Float(), std::min(distance * 0.015f, 0.4f), 6.0f);
		m_ThunderCooldown = 0.7f;
	}

	void GameAudio::PlayCrumble(Vec2 position, bool ice)
	{
		if (ice)
		{
			PlayAt(Cue::Glass, position, 0.35f, 0.55f + 0.2f * m_Random.Float());
			PlayAt(Cue::IceImpact, position, 0.25f, 0.6f + 0.15f * m_Random.Float(), 0.04f);
			return;
		}
		PlayAt(Cue::Rock, position, 0.45f, 0.65f + 0.2f * m_Random.Float());
		PlayAt(Cue::FireImpact, position, 0.2f, 0.55f + 0.15f * m_Random.Float(), 0.05f);
	}

	void GameAudio::PlaySpearStick(Vec2 position)
	{
		PlayAt(Cue::HeavyHit, position, 0.5f, 0.85f);
		PlayAt(Cue::IceImpact, position, 0.6f, 0.9f);
	}

	void GameAudio::PlaySpearBurst(Vec2 position, bool pinned, bool own)
	{
		const float loud = own ? 1.0f : 0.8f;
		PlayAt(Cue::Glass, position, 0.9f * loud, 0.62f);
		PlayAt(Cue::IceImpact, position, 1.0f * loud, 0.6f);
		PlayAt(Cue::HeavyHit, position, (pinned ? 0.8f : 0.6f) * loud, 0.62f);
		PlayAt(Cue::Explosion, position, 0.3f * loud, 1.1f);
		PlayAt(Cue::Rock, position, 0.5f * loud, 0.75f, 0.03f);
	}

	void GameAudio::PlaySpearCrumble(Vec2 position)
	{
		PlayAt(Cue::Glass, position, 0.55f, 0.85f);
		PlayAt(Cue::IceImpact, position, 0.4f, 0.95f);
	}

	void GameAudio::PlaySwordShatter(Vec2 position, bool own)
	{
		const float loud = own ? 1.0f : 0.8f;
		PlayAt(Cue::Glass, position, 1.0f * loud, 0.82f);
		PlayAt(Cue::HeavyHit, position, 0.6f * loud, 0.7f);
		PlayAt(Cue::Explosion, position, 0.3f * loud, 1.55f);
		PlayAt(Cue::Rumble, position, 0.5f * loud, 0.9f);
		PlayAt(Cue::Bell, position, 0.2f * loud, 1.25f, 0.03f);
		for (int i = 0; i < 6; i++)
			PlayAt(Cue::GlassLight, position, (0.4f - 0.05f * float(i)) * loud, 1.1f + 0.14f * float(i), 0.04f + 0.05f * float(i));
	}

	void GameAudio::PlayEruption(Vec2 position, float distance, bool geyser)
	{
		if (geyser)
		{
			PlayAt(Cue::WhooshHeavy, position, 0.5f, 0.5f + 0.12f * m_Random.Float());
			PlayAt(Cue::FireBuildup, position, 0.25f, 0.45f + 0.1f * m_Random.Float(), 0.05f);
			return;
		}
		PlayAt(Cue::Explosion, position, std::clamp(1.0f - distance / 30.0f, 0.2f, 0.75f), 0.7f + 0.15f * m_Random.Float());
		PlayAt(Cue::Rock, position, 0.4f, 0.6f + 0.2f * m_Random.Float(), 0.03f);
	}

	void GameAudio::PlayHeartbeat(Vec2 position, float strength)
	{
		PlayAt(Cue::Rumble, position, 0.18f + 0.32f * strength, 0.42f + 0.08f * strength, 0.0f, 4.0f);
	}

	void GameAudio::PlayGate(Vec2 position, bool entering)
	{
		if (entering)
		{
			PlayAt(Cue::ShadeExit, position, 0.5f, 0.8f);
			return;
		}
		PlayAt(Cue::ShadeEnter, position, 0.45f, 0.62f + 0.06f * m_Random.Float());
		PlayAt(Cue::Rumble, position, 0.3f, 0.45f, 0.15f, 4.0f);
	}

	void GameAudio::PlayPour(Vec2 position, float distance)
	{
		PlayAt(Cue::FireLaunch, position, std::clamp(1.0f - distance / 30.0f, 0.25f, 0.7f), 0.45f + 0.08f * m_Random.Float());
		PlayAt(Cue::Rumble, position, 0.45f, 0.5f + 0.1f * m_Random.Float(), 0.05f, 4.0f);
		PlayAt(Cue::Explosion, position, 0.25f, 0.55f + 0.1f * m_Random.Float(), 0.1f);
	}

	void GameAudio::PlaySizzle(Vec2 position, float strength)
	{
		PlayAt(Cue::FireImpact, position, 0.12f + 0.2f * strength, 1.35f + 0.3f * m_Random.Float());
		PlayAt(Cue::WhooshLight, position, 0.08f + 0.1f * strength, 1.6f + 0.3f * m_Random.Float(), 0.04f);
	}

	void GameAudio::StartChrono(Vec2 position, bool own)
	{
		EndChrono();
		m_Chrono = m_Engine.StartSnapshot({ .Buses = { { m_Buses.World, -28.0f, 380.0f }, { m_Buses.Ambience, -32.0f, 300.0f }, { m_Buses.Music, -26.0f, 450.0f } } }, 0.0f, 0.0f);
		m_ChronoOn = true;
		m_ChronoNear = own ? 1.0f : 0.8f;
		m_ChronoWind = m_Bank->Play(Cue::GatewayHum, { .Volume = 0.42f * m_ChronoNear, .Pitch = 1.1f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.1f });
		PlayFlat(Cue::WhooshHeavy, m_Buses.Stingers, 0.38f * m_ChronoNear, 0.45f);
		PlayFlat(Cue::Chant, m_Buses.Stingers, 0.14f * m_ChronoNear, 0.7f);
		for (uint32_t i = 0; i < 9; i++)
			PlayFlat(Cue::GlassLight, m_Buses.Stingers, (0.04f + 0.014f * float(i)) * m_ChronoNear, 1.4f + 0.13f * float(i) + 0.1f * m_Random.Float(), 0.05f + 0.12f * float(i));
		PlayAt(Cue::Bell, position, 0.12f, 1.5f, 0.4f);
	}

	void GameAudio::StopChrono()
	{
		if (!m_ChronoOn)
			return;
		m_Chrono.SetIntensity(1.0f);
		m_ChronoWind.Stop(0.03f);
		const float near = m_ChronoNear;
		PlayFlat(Cue::Glass, m_Buses.Stingers, 0.85f * near, 0.7f);
		PlayFlat(Cue::Glass, m_Buses.Stingers, 0.5f * near, 0.52f, 0.03f);
		PlayFlat(Cue::GlassLight, m_Buses.Stingers, 0.4f * near, 1.35f, 0.02f);
		PlayFlat(Cue::UiShatter, m_Buses.Stingers, 0.45f * near, 0.65f);
		PlayFlat(Cue::WhooshHeavy, m_Buses.Stingers, 0.5f * near, 0.4f);
		PlayFlat(Cue::Rumble, m_Buses.Stingers, 0.55f * near, 0.35f);
		PlayFlat(Cue::Gong, m_Buses.Stingers, 0.38f * near, 0.28f, 0.02f);
		for (uint32_t i = 0; i < 8; i++)
			PlayFlat(Cue::GlassLight, m_Buses.Stingers, (0.06f + 0.05f * m_Random.Float()) * near, 1.5f + m_Random.Float(), 0.2f + 0.7f * m_Random.Float());
		PlayFlat(Cue::Heartbeat, m_Buses.Stingers, 0.5f * near, 0.8f, 0.42f);
		m_ChronoDrones.push_back(m_Bank->Play(Cue::GatewayHum, { .Volume = 0.2f * near, .Pitch = 0.3f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.6f, .Delay = 0.35f }));
	}

	void GameAudio::SlamChrono()
	{
		if (!m_ChronoOn)
			return;
		const float near = m_ChronoNear;
		PlayFlat(Cue::Glass, m_Buses.Stingers, 0.6f * near, 0.85f);
		PlayFlat(Cue::Rumble, m_Buses.Stingers, 0.55f * near, 0.45f);
		PlayFlat(Cue::Gong, m_Buses.Stingers, 0.3f * near, 0.42f);
		PlayFlat(Cue::Anvil, m_Buses.Stingers, 0.22f * near, 0.5f);
		PlayFlat(Cue::Bell, m_Buses.Stingers, 0.1f * near, 2.95f, 0.04f);
	}

	void GameAudio::WakeChrono()
	{
		if (!m_ChronoOn)
			return;
		PlayFlat(Cue::WhooshLight, m_Buses.Stingers, 0.2f * m_ChronoNear, 0.7f);
		m_ChronoDrones.push_back(m_Bank->Play(Cue::Heartbeat, { .Volume = 0.42f * m_ChronoNear, .Pitch = 0.78f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.3f }));
		m_ChronoDrones.push_back(m_Bank->Play(Cue::Chant, { .Volume = 0.1f * m_ChronoNear, .Pitch = 0.55f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.8f }));
	}

	void GameAudio::StepChrono(Vec2 position)
	{
		PlayFlat(Cue::StepStone, m_Buses.Stingers, 0.5f * m_ChronoNear, 0.6f + 0.08f * m_Random.Float());
		PlayFlat(Cue::Rumble, m_Buses.Stingers, 0.16f * m_ChronoNear, 1.3f);
		PlayAt(Cue::GlassLight, position, 0.12f, 0.9f + 0.3f * m_Random.Float(), 0.03f);
	}

	void GameAudio::StrainChrono(float strain)
	{
		if (!m_ChronoOn)
			return;
		PlayFlat(Cue::Creak, m_Buses.Stingers, (0.08f + 0.22f * strain) * m_ChronoNear, 0.45f + 0.25f * m_Random.Float());
		if (m_Random.Float() < 0.5f + 0.5f * strain)
			PlayFlat(Cue::GlassLight, m_Buses.Stingers, (0.04f + 0.08f * strain) * m_ChronoNear, 0.7f + 0.5f * m_Random.Float(), 0.05f);
	}

	void GameAudio::FlakeChrono(Vec2 position)
	{
		PlayAt(Cue::GlassLight, position, 0.4f, 1.05f + 0.3f * m_Random.Float());
		PlayAt(Cue::GlassLight, position, 0.22f, 1.6f + 0.3f * m_Random.Float(), 0.04f);
	}

	void GameAudio::SwellChrono()
	{
		if (!m_ChronoOn)
			return;
		m_ChronoSwell = m_Bank->Play(Cue::GatewayHum, { .Volume = 0.45f * m_ChronoNear, .Pitch = 0.4f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.42f });
		PlayFlat(Cue::UiRift, m_Buses.Stingers, 0.22f * m_ChronoNear, 0.6f);
		for (Timbre::Voice& drone : m_ChronoDrones)
			drone.Stop(0.4f);
		m_ChronoDrones.clear();
	}

	void GameAudio::ReleaseChrono(Vec2 position)
	{
		if (!m_ChronoOn)
			return;
		m_Chrono.Stop(0.15f);
		m_ChronoSwell.Stop(0.06f);
		for (Timbre::Voice& drone : m_ChronoDrones)
			drone.Stop(0.1f);
		m_ChronoDrones.clear();
		PlayFlat(Cue::WhooshHeavy, m_Buses.Stingers, 0.5f * m_ChronoNear, 0.75f);
		PlayFlat(Cue::Glass, m_Buses.Stingers, 0.5f * m_ChronoNear, 0.75f);
		PlayFlat(Cue::GlassLight, m_Buses.Stingers, 0.3f * m_ChronoNear, 1.2f, 0.04f);
		PlayFlat(Cue::Rumble, m_Buses.Stingers, 0.45f * m_ChronoNear, 0.55f);
		PlayFlat(Cue::Gong, m_Buses.Stingers, 0.28f * m_ChronoNear, 0.55f);
		PlayFlat(Cue::Bell, m_Buses.Stingers, 0.13f * m_ChronoNear, 1.0f, 0.03f);
		PlayAt(Cue::Rumble, position, 0.3f, 0.7f, 0.0f, 4.0f);
		m_ChronoOn = false;
	}

	void GameAudio::TickChrono(float world, float swell)
	{
		if (!m_ChronoOn)
			return;
		m_Chrono.SetIntensity(1.0f - world);
		m_ChronoWind.SetPitch(0.22f + 0.88f * world);
		m_ChronoSwell.SetPitch(0.4f + 0.95f * swell * swell);
	}

	void GameAudio::EndChrono()
	{
		m_ChronoWind.Stop(0.1f);
		m_ChronoSwell.Stop(0.1f);
		for (Timbre::Voice& drone : m_ChronoDrones)
			drone.Stop(0.3f);
		m_ChronoDrones.clear();
		if (!m_ChronoOn)
			return;
		m_ChronoOn = false;
		m_Chrono.Stop(0.4f);
	}

	void GameAudio::PlayLeviathan(Vec2 position)
	{
		PlayAt(Cue::Thunder, position, 0.32f, 0.3f + 0.05f * m_Random.Float());
		PlayAt(Cue::GlassLight, position, 0.42f, 0.24f + 0.05f * m_Random.Float(), 0.35f);
		PlayAt(Cue::Glass, position, 0.2f, 0.34f + 0.06f * m_Random.Float(), 1.1f);
	}

	void GameAudio::PlayNovaRipe(Vec2 position, bool own)
	{
		const float loud = own ? 1.0f : 0.7f;
		PlayAt(Cue::GlassLight, position, 0.45f * loud, 1.5f);
		PlayAt(Cue::GlassLight, position, 0.35f * loud, 1.9f, 0.05f);
		PlayAt(Cue::IceImpact, position, 0.22f * loud, 1.35f, 0.02f);
	}

	void GameAudio::PlayOvercast(Vec2 position, bool own, float debt)
	{
		const float loud = own ? 1.0f : 0.7f;
		const float deeper = 0.03f * std::min(debt, 6.0f);
		PlayAt(Cue::ManaStart, position, 0.45f * loud, 0.62f - deeper);
		PlayAt(Cue::TeleportIn, position, 0.28f * loud, 0.6f - deeper, 0.03f);
	}

	void GameAudio::PlayHorizonEnter()
	{
		PlayUi(Cue::ShadeEnter, 0.2f, 0.6f);
		Plunge(0.78f, 0.12f, 0.25f, 0.7f);
	}

	void GameAudio::OnAppear(const EntityState& entity, Tracked& tracked, const GameClient& client)
	{
		switch (entity.Kind)
		{
		case EntityKind::Projectile:
			if (m_FrameVolleys.insert({ entity.Owner, entity.Owner != NoPlayer ? entity.Tag : uint16_t(entity.Variant) }).second)
				PlayLaunch(entity, client);
			break;
		case EntityKind::Effect:
			if (entity.Has(EntityFlags::Pending))
				StartTelegraph(entity, tracked);
			else
				PlayStrike(entity);
			break;
		case EntityKind::Chaser:
		case EntityKind::Shooter:
		case EntityKind::Brute:
		case EntityKind::Caster:
			PlayAt(Cue::Rattle, entity.Position, 0.55f);
			if (entity.Kind == EntityKind::Brute || entity.Has(EntityFlags::Elite))
				PlayAt(Cue::Growl, entity.Position, 0.6f, 0.75f, 0.2f);
			break;
		case EntityKind::Archivist:
		case EntityKind::Wyrm:
			break;
		default:
			break;
		}
	}

	void GameAudio::OnChange(const EntityState& entity, Tracked& tracked, float dt)
	{
		const EntityState& before = tracked.Last;
		const float moved = Length(entity.Position - before.Position);
		if (entity.Kind == EntityKind::Effect && AbilityOf(entity) == AbilityId::FrostRift)
		{
			const PlayerInfo* caster = m_Client ? m_Client->FindPlayer(entity.Owner) : nullptr;
			const RiftShape shape = CardRift(entity.Position, FromAngle(entity.Facing), entity.GetScale(), caster ? caster->Cards : CardMask{});
			const uint8_t broken = uint8_t(before.Charge & ~entity.Charge);
			for (uint32_t row = 0; row < RiftRows; row++)
			{
				if ((broken & (1u << row)) == 0)
					continue;
				const float t = float(row) / float(RiftRows - 1);
				PlayAt(Cue::Glass, shape.GetPoint(row), 0.12f + 0.2f * t, 0.78f - 0.16f * t + 0.05f * m_Random.Float());
				PlayAt(Cue::IceImpact, shape.GetPoint(row), 0.12f + 0.16f * t, 0.85f - 0.2f * t, 0.005f);
			}
			return;
		}
		if (entity.Kind == EntityKind::Player)
		{
			const bool self = entity.NetId == m_Self;
			const bool dead = entity.Has(EntityFlags::Dead);
			const bool revived = Fell(before.Flags, entity.Flags, EntityFlags::Dead);
			if (Rose(before.Flags, entity.Flags, EntityFlags::Dead))
			{
				PlayAt(Cue::Soft, entity.Position, 0.85f, 0.8f);
				PlayAt(Cue::Plate, entity.Position, 0.6f, 0.9f, 0.12f);
				if (self)
				{
					PlayFlat(Cue::Death, m_Buses.Stingers);
					m_DeathAt = m_Time;
					if (m_Time - m_RoundLostAt < 0.5f)
						m_RoundLostVoice.Stop(0.15f);
				}
			}
			else if (revived)
			{
				PlayAt(Cue::TeleportIn, entity.Position, 0.7f);
				PlayAt(Cue::Heal, entity.Position, 0.45f, 1.0f, 0.2f);
			}
			if (Rose(before.Flags, entity.Flags, EntityFlags::Burning) && !dead)
			{
				if (m_Storm)
					PlayAt(Cue::ShockHit, entity.Position, self ? 0.6f : 0.4f, 1.2f);
				else
					PlayAt(Cue::FireImpact, entity.Position, self ? 0.6f : 0.4f, 1.35f);
				PlayAt(Cue::Soft, entity.Position, self ? 0.5f : 0.3f, 0.7f);
			}
			WardSounds(entity, before, self);
			if (Rose(before.Flags, entity.Flags, EntityFlags::Falling))
				PlayAt(Cue::WhooshHeavy, entity.Position, self ? 0.8f : 0.5f, 0.7f);
			if (Fell(before.Flags, entity.Flags, EntityFlags::Lifted))
			{
				PlayAt(Cue::WhooshLight, entity.Position, self ? 0.7f : 0.45f, 1.1f);
				PlayAt(Cue::Soft, entity.Position, self ? 0.6f : 0.4f, 0.8f, 0.12f);
			}
			if (Rose(before.Flags, entity.Flags, EntityFlags::Attacking) || (entity.Has(EntityFlags::Attacking) && entity.Variant != before.Variant))
				StartCast(entity, tracked, self);
			else if (Fell(before.Flags, entity.Flags, EntityFlags::Attacking))
			{
				tracked.Loop.Stop(0.08f);
				tracked.Loop = {};
			}
			if ((before.Has(EntityFlags::Attacking) && before.Variant == uint8_t(AbilityId::FrostSpear)) || (entity.Has(EntityFlags::Attacking) && entity.Variant == uint8_t(AbilityId::FrostSpear)))
				ChargeSpear(entity, before, tracked, self);
			if ((before.Has(EntityFlags::Attacking) && before.Variant == uint8_t(AbilityId::PurpleFireball)) || (entity.Has(EntityFlags::Attacking) && entity.Variant == uint8_t(AbilityId::PurpleFireball)))
				ChargeFireball(entity, before, tracked, self);
			if (Fell(before.Flags, entity.Flags, EntityFlags::Attacking) && before.Variant == uint8_t(AbilityId::ObsidianBlades))
				CancelObsidian(entity, self);
			GuardSounds(entity, before, self);
			ShadeSounds(entity, before, tracked, self, dt);
			if (!dead && !revived && moved > 3.0f)
				PlayAt(Cue::TeleportIn, entity.Position, 0.6f);
			else if (!dead && !entity.Has(EntityFlags::Dashing) && !entity.Has(EntityFlags::Shade))
				PlayFootstep(entity, tracked, moved, self ? 0.9f : 0.6f);
			return;
		}

		if (entity.Kind == EntityKind::Effect)
		{
			if (before.Has(EntityFlags::Pending) && !entity.Has(EntityFlags::Pending))
			{
				tracked.Loop.Stop(0.1f);
				tracked.Loop = {};
				PlayStrike(entity);
			}
			return;
		}

		if (entity.Kind == EntityKind::Dummy)
		{
			if (!Rose(before.Flags, entity.Flags, EntityFlags::Falling))
				return;
			if (DummyKind(entity.Variant) == DummyKind::Balloon)
			{
				PlayAt(Cue::GlassLight, entity.Position, 0.7f, 1.9f);
				PlayAt(Cue::Crow, entity.Position, 0.45f, 1.7f, 0.12f);
			}
			else
				PlayAt(Cue::WhooshLight, entity.Position, 0.6f, 0.8f);
			return;
		}
		if (entity.Kind == EntityKind::Ashling)
		{
			const float loud = 0.9f;
			if (Rose(before.Flags, entity.Flags, EntityFlags::Dead))
			{
				if (entity.Has(EntityFlags::Shattered))
				{
					PlayAt(Cue::FireImpact, entity.Position, 0.45f * loud, 1.7f + 0.2f * m_Random.Float());
					PlayAt(Cue::Soft, entity.Position, 0.3f * loud, 1.4f, 0.02f);
				}
				else
					PlayAt(Cue::Soft, entity.Position, 0.25f * loud, 1.5f);
			}
			else if (Rose(before.Flags, entity.Flags, EntityFlags::Dashing))
			{
				PlayAt(Cue::WhooshLight, entity.Position, 0.42f * loud, 1.45f + 0.15f * m_Random.Float());
				PlayAt(Cue::FireLaunch, entity.Position, 0.22f * loud, 1.7f);
			}
			else if (Rose(before.Flags, entity.Flags, EntityFlags::Attacking))
				PlayAt(Cue::FireBuildup, entity.Position, 0.16f * loud, 2.0f);
			return;
		}
		if (!IsEnemyKind(entity.Kind))
			return;
		if (Rose(before.Flags, entity.Flags, EntityFlags::Attacking))
			StartWindup(entity, tracked);
		else if (Fell(before.Flags, entity.Flags, EntityFlags::Attacking))
		{
			tracked.Loop.Stop(0.25f);
			tracked.Loop = {};
		}
		if (Rose(before.Flags, entity.Flags, EntityFlags::Chilled))
			PlayAt(Cue::IceImpact, entity.Position, 0.3f, 1.5f);
		if (Rose(before.Flags, entity.Flags, EntityFlags::Staggered))
		{
			PlayAt(Cue::HeavyHit, entity.Position, 0.85f, 0.7f);
			PlayAt(Cue::Gong, entity.Position, 0.32f, 0.55f, 0.02f);
			PlayAt(Cue::Rumble, entity.Position, 0.45f, 0.8f);
			PlayAt(Cue::Glass, entity.Position, 0.4f, 0.7f, 0.03f);
		}
		else if (Rose(before.Flags, entity.Flags, EntityFlags::Stunned))
			PlayAt(Cue::Bell, entity.Position, 0.45f, 1.5f);
		if (entity.Kind == EntityKind::Veyra)
			WardSounds(entity, before, false);
		if (IsBossKind(entity.Kind))
		{
			PlayBossChange(entity, before);
			return;
		}
		if (moved > MovingSpeed * dt)
		{
			if (tracked.Idle > 1.5f)
				PlayAggro(entity);
			tracked.Idle = 0.0f;
		}
		else
			tracked.Idle += dt;
		PlayMonsterStep(entity, tracked, moved);
	}

	void GameAudio::ShadeSounds(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self, float dt)
	{
		const bool dead = entity.Has(EntityFlags::Dead);
		const bool unseen = !self && entity.Has(EntityFlags::Unseen);
		const float loud = self ? 1.0f : unseen ? 0.4f : 0.7f;
		const Timbre::Vec3 at(entity.Position.x, GroundAt(entity.Position) + 1.0f, entity.Position.y);
		if (Rose(before.Flags, entity.Flags, EntityFlags::Shade) && !dead)
		{
			tracked.ShadeSpeed = 1.0f;
			if (self)
			{
				PlayFlat(Cue::ShadeEnter, m_Buses.Stingers, ShadeEnterVolume);
				tracked.Shade = m_Bank->Play(Cue::ShadeLoop, { .Volume = 0.0f, .Looping = true, .Bus = m_Buses.Stingers, .FadeIn = 0.15f, .Delay = 0.08f });
				m_SurfaceTimer = -1.0f;
				m_ShadeMuffle.Stop();
				Plunge(ShadeDiveDip, ShadeCut, ShadeDiveHold, ShadeDiveRelease);
				m_ShadeMuffle = m_Engine.StartSnapshot({ .Buses = {
					{ m_Buses.World, ShadeMuffleWorld.x, ShadeMuffleWorld.y },
					{ m_Buses.Ambience, ShadeMuffleAmbience.x, ShadeMuffleAmbience.y },
					{ m_Buses.Music, ShadeMuffleMusic.x, ShadeMuffleMusic.y },
					{ m_Buses.Reverb, ShadeMuffleReverb.x, ShadeMuffleReverb.y } } }, ShadeCut);
				m_Reverb->SetDecayTime(std::max(m_ReverbDecay, ShadeCorridorDecay));
				m_Reverb->SetDamping(ShadeCorridorDamping);
				m_Reverb->SetPreDelay(ShadeCorridorPreDelay);
			}
			else
			{
				PlayAt(Cue::ShadeEnter, entity.Position, 0.6f * loud);
				if (!unseen)
					tracked.Shade = m_Bank->Play(Cue::ShadeLoop, { .Volume = 0.0f, .Looping = true, .Position = at, .FadeIn = 0.15f, .Delay = 0.08f });
			}
		}
		else if (Fell(before.Flags, entity.Flags, EntityFlags::Shade))
		{
			tracked.Shade.Stop(dead ? 0.05f : 0.08f);
			tracked.Shade = {};
			if (self && dead)
				EndShade();
			else if (self && m_ShadeMuffle.IsActive())
				m_SurfaceTimer = ShadeSurfaceAt;
			if (!dead)
			{
				if (self)
					PlayFlat(Cue::ShadeExit, m_Buses.Stingers, ShadeExitVolume);
				else
					PlayAt(Cue::ShadeExit, entity.Position, 0.6f * loud);
			}
		}
		if (!tracked.Shade.IsPlaying() || dt <= 0.0f)
			return;
		const float speed = std::clamp(Length(entity.Position - before.Position) / (dt * ShadeLoopSpeed), 0.0f, 1.0f);
		tracked.ShadeSpeed += (speed - tracked.ShadeSpeed) * (1.0f - std::exp(-dt / 0.06f));
		const float drive = tracked.ShadeSpeed;
		tracked.Shade.SetVolume((self ? ShadeLoopVolume : 0.5f * ShadeLoopVolume) * (0.7f + 0.3f * drive), 0.05f);
		tracked.Shade.SetPitch(0.96f + 0.06f * drive);
		if (!self)
			tracked.Shade.SetPosition(at);
	}

	void GameAudio::Plunge(float dip, float cut, float hold, float release)
	{
		m_Plunge.Stop();
		m_Plunge = m_Engine.StartSnapshot({ .Buses = {
			{ m_Buses.World, dip, 0.0f },
			{ m_Buses.Ambience, dip, 0.0f },
			{ m_Buses.Music, 0.5f * dip, 0.0f } } }, cut);
		m_PlungeTimer = cut + hold;
		m_PlungeRelease = release;
	}

	void GameAudio::EndShade(float fade)
	{
		m_SurfaceTimer = -1.0f;
		if (!m_ShadeMuffle.IsActive())
			return;
		m_ShadeMuffle.Stop(fade);
		m_ShadeMuffle = {};
		m_Reverb->SetDecayTime(m_ReverbDecay);
		m_Reverb->SetDamping(m_ReverbDamping);
		m_Reverb->SetPreDelay(m_ReverbPreDelay);
	}

	void GameAudio::OnVanish(const Tracked& tracked, const GameClient& client)
	{
		const EntityState& last = tracked.Last;
		if (IsEnemyKind(last.Kind))
		{
			if (tracked.SinceHit < KillWindow)
				PlayEnemyDeath(last);
			return;
		}
		switch (last.Kind)
		{
		case EntityKind::Projectile:
			if (CreditOf(AbilityOf(last)) == AbilityId::Eclipse && std::any_of(client.GetEntities().begin(), client.GetEntities().end(), [&](const EntityState& other) { return other.Kind == EntityKind::Effect && other.Owner == last.Owner && AbilityOf(other) == AbilityId::Eclipse && LengthSquared(other.Position - last.Position) < 0.8f * 0.8f; }))
				break;
			PlayProjectileImpact(last);
			break;
		case EntityKind::Loot:
			if (const EntityState* self = client.FindEntity(m_Self); self && LengthSquared(self->Position - last.Position) < 2.6f)
				PlayLootTaken(last);
			break;
		case EntityKind::Effect:
		{
			const auto erupted = [&](const EntityState& entity) { return entity.Kind == EntityKind::Effect && AbilityOf(entity) == AbilityId::GlacialEruption && entity.Owner == last.Owner; };
			if (AbilityOf(last) == AbilityId::GlacialNova && std::none_of(client.GetEntities().begin(), client.GetEntities().end(), erupted))
			{
				PlayAt(Cue::GlassLight, last.Position, 0.3f, 0.75f);
				PlayAt(Cue::GlassLight, last.Position, 0.2f, 0.95f, 0.07f);
				PlayAt(Cue::IceImpact, last.Position, 0.18f, 1.6f, 0.04f);
			}
			break;
		}
		default:
			break;
		}
	}

	void GameAudio::PlayLaunch(const EntityState& entity, const GameClient& client)
	{
		const Vec2 at = entity.Position;
		const bool own = entity.Owner != NoPlayer && entity.Owner == client.GetPlayerId();
		const float loud = own ? 1.0f : 0.8f;
		switch (AbilityOf(entity))
		{
		case AbilityId::Spit:
			PlayAt(Cue::Spit, at, 0.6f);
			PlayAt(Cue::WhooshLight, at, 0.3f, 1.4f);
			break;
		case AbilityId::TomeVolley:
			PlayAt(Cue::ShockLaunch, at, 0.55f, 0.7f);
			PlayAt(Cue::BookFlip, at, 0.5f);
			break;
		case AbilityId::InkSpiral:
			PlayAt(Cue::ManaStart, at, 0.45f, 0.75f);
			break;
		case AbilityId::ShardBurst:
			PlayAt(Cue::IceLaunch, at, 0.5f, 1.35f);
			break;
		case AbilityId::EmberBolt:
			PlayAt(Cue::FireLaunch, at, 0.6f * loud, 1.22f + 0.08f * m_Random.Float());
			break;
		case AbilityId::EmberFlare:
			PlayAt(Cue::FireLaunch, at, 0.8f * loud, 0.95f);
			PlayAt(Cue::WhooshHeavy, at, 0.35f * loud, 1.1f);
			break;
		case AbilityId::DarkBolt:
			PlayAt(Cue::WhooshHeavy, at, 0.8f * loud, 0.5f);
			PlayAt(Cue::FireLaunch, at, 0.6f * loud, 0.5f);
			PlayAt(Cue::Soft, at, 0.45f * loud, 0.5f, 0.01f);
			PlayAt(Cue::Explosion, at, 0.16f * loud, 0.5f, 0.01f);
			break;
		case AbilityId::ArcLightning:
			PlayAt(Cue::ShockLaunch, at, 0.75f * loud, 1.1f);
			break;
		case AbilityId::FrostSpear:
		{
			const float power = std::clamp((entity.GetScale() - 1.0f) / (SpearFullSize - 1.0f), 0.0f, 1.0f);
			PlayAt(Cue::IceLaunch, at, (0.6f + 0.35f * power) * loud, 1.3f - 0.4f * power);
			if (power > 0.4f)
				PlayAt(Cue::WhooshHeavy, at, 0.65f * power * loud, 1.15f);
			if (power >= 0.999f)
				PlayAt(Cue::Glass, at, 0.45f * loud, 1.25f);
			break;
		}
		case AbilityId::PurpleFireball:
		{
			const float power = entity.GetChargePower();
			PlayAt(Cue::FireLaunch, at, (0.65f + 0.3f * power) * loud, 1.2f - 0.45f * power);
			if (power > 0.4f)
				PlayAt(Cue::WhooshHeavy, at, 0.7f * power * loud, 0.85f);
			if (power > 0.8f)
				PlayAt(Cue::Explosion, at, 0.35f * power * loud, 0.6f);
			break;
		}
		case AbilityId::EclipseSun:
		case AbilityId::EclipseMoon:
			PlayAt(Cue::EclipseArc, at, loud);
			break;
		case AbilityId::SwordThrow:
			PlayAt(Cue::HeavySwing, at, 0.8f * loud, 0.9f);
			PlayAt(Cue::WhooshHeavy, at, 0.6f * loud, 0.8f, 0.02f);
			PlayAt(Cue::WhooshHeavy, at, 0.4f * loud, 1.1f, 0.12f);
			PlayAt(Cue::GlassLight, at, 0.3f * loud, 1.5f, 0.01f);
			break;
		case AbilityId::ObsidianBlades:
			PlayAt(Cue::DaggerSwing, at, 0.75f * loud, 0.95f);
			PlayAt(Cue::WhooshHeavy, at, 0.45f * loud, 1.5f);
			PlayAt(Cue::SwordSwing, at, 0.35f * loud, 1.25f, 0.02f);
			PlayAt(Cue::GlassLight, at, 0.2f * loud, 1.2f, 0.01f);
			break;
		default:
			PlayAt(Cue::WhooshLight, at, 0.5f);
			break;
		}
	}

	void GameAudio::PlayProjectileImpact(const EntityState& entity)
	{
		const AbilityId ability = AbilityOf(entity);
		if (GetAbility(ability).ImpactRadius > 0.0f || m_FrameImpacts >= MaxProjectileImpacts)
			return;
		m_FrameImpacts++;
		const Vec2 at = entity.Position;
		switch (ability)
		{
		case AbilityId::ObsidianBlades:
		{
			const float order = float(m_FrameImpacts - 1);
			if (HitNear(at, 1.0f))
			{
				PlayAt(Cue::DaggerHit, at, 0.55f, 1.05f + 0.08f * order + 0.1f * m_Random.Float(), 0.03f * order);
				PlayAt(Cue::GlassLight, at, 0.3f, 1.35f + 0.12f * order, 0.03f * order + 0.005f);
				PlayAt(Cue::ShockHit, at, 0.1f, 1.8f + 0.2f * m_Random.Float(), 0.03f * order + 0.01f);
			}
			else
			{
				PlayAt(Cue::GlassLight, at, 0.26f, 1.5f + 0.3f * m_Random.Float());
				PlayAt(Cue::Rock, at, 0.14f, 1.8f + 0.3f * m_Random.Float(), 0.01f);
			}
			break;
		}
		case AbilityId::EclipseSun:
		case AbilityId::EclipseMoon:
			PlayAt(Cue::EclipseBreak, at);
			break;
		case AbilityId::DarkBolt:
			PlayAt(Cue::Soft, at, 0.4f, 0.55f, 0.18f);
			PlayAt(Cue::FireImpact, at, 0.2f, 0.6f, 0.2f);
			break;
		case AbilityId::Spit:
			PlayAt(Cue::Soft, at, 0.45f, 1.5f);
			break;
		case AbilityId::TomeVolley:
			PlayAt(Cue::ShockHit, at, 0.55f, 0.75f);
			break;
		case AbilityId::InkSpiral:
			PlayAt(Cue::Soft, at, 0.4f, 1.3f);
			break;
		case AbilityId::ShardBurst:
			PlayAt(Cue::GlassLight, at, 0.6f);
			PlayAt(Cue::IceImpact, at, 0.35f, 1.3f);
			break;
		case AbilityId::EmberBolt:
			PlayAt(Cue::FireImpact, at, 0.45f, 1.35f);
			break;
		case AbilityId::EmberFlare:
			PlayAt(Cue::FireImpact, at, 0.7f, 0.95f);
			PlayAt(Cue::Explosion, at, 0.28f, 1.3f);
			break;
		case AbilityId::ArcLightning:
			PlayAt(Cue::ShockHit, at, 0.55f, 1.1f);
			break;
		case AbilityId::FrostSpear:
		{
			const float power = std::clamp((entity.GetScale() - 1.0f) / (SpearFullSize - 1.0f), 0.0f, 1.0f);
			if (power >= 0.97f)
				break;
			PlayAt(Cue::IceImpact, at, 0.55f + 0.35f * power, 1.25f - 0.4f * power);
			PlayAt(Cue::Glass, at, 0.3f + 0.4f * power, 1.3f - 0.35f * power);
			break;
		}
		default:
			break;
		}
	}

	void GameAudio::PlayStrike(const EntityState& entity)
	{
		const AbilityId ability = AbilityOf(entity);
		const AbilityDef& def = GetAbility(ability);
		const Vec2 at = entity.Position;
		const Vec2 forward = FromAngle(entity.Facing);
		const float scale = entity.GetScale();
		const auto alongLine = [&](Cue cue, int points, float volume, float pitch, float spacing)
		{
			for (int i = 0; i < points; i++)
				PlayAt(cue, at + forward * (def.Reach * scale * (float(i) + 0.5f) / float(points)), volume, pitch * (1.0f + 0.04f * float(i)), spacing * float(i));
		};
		switch (ability)
		{
		case AbilityId::Ashlings:
			if (scale < AshlingCallScale)
			{
				PlayAt(Cue::FireImpact, at, 0.2f, 2.1f);
				PlayAt(Cue::Soft, at, 0.22f, 1.8f, 0.02f);
				break;
			}
			PlayAt(Cue::FireLaunch, at, 0.55f, 0.95f);
			PlayAt(Cue::Soft, at, 0.3f, 0.9f, 0.03f);
			for (uint32_t k = 0; k < AshlingBrood; k++)
				PlayAt(Cue::FireImpact, at, 0.22f, 1.65f + 0.18f * float(k), 0.08f + 0.07f * float(k));
			break;
		case AbilityId::AshlingBlast:
			PlayAt(Cue::Explosion, at, 0.55f, 1.35f);
			PlayAt(Cue::FireImpact, at, 0.5f, 1.1f, 0.01f);
			break;
		case AbilityId::AshlingDive:
			PlayAt(Cue::FireImpact, at, 0.6f, 1.25f + 0.15f * m_Random.Float());
			PlayAt(Cue::Soft, at, 0.35f, 1.1f, 0.01f);
			break;
		case AbilityId::Ascension:
			PlayAt(Cue::Bell, at, 0.55f, 1.35f);
			PlayAt(Cue::GlassLight, at, 0.45f, 1.1f, 0.05f);
			PlayAt(Cue::WhooshHeavy, at, 0.4f, 1.3f);
			break;
		case AbilityId::ShardBomb:
			PlayAt(Cue::Explosion, at, 0.85f, 0.85f);
			PlayAt(Cue::Glass, at, 0.7f, 0.9f, 0.06f);
			PlayAt(Cue::Rumble, at, 0.6f, 1.0f, 0.1f);
			break;
		case AbilityId::FrostClock:
			PlayAt(Cue::IceImpact, at, 0.75f, 0.8f);
			PlayAt(Cue::GlassLight, at, 0.6f, 0.7f, 0.08f);
			PlayAt(Cue::Bell, at, 0.4f, 0.8f, 0.15f);
			break;
		case AbilityId::Aftershock:
			PlayAt(Cue::FireImpact, at, 0.25f, 0.8f);
			break;
		case AbilityId::Resonance:
			PlayAt(Cue::ShockHit, at, 0.5f, 0.6f);
			PlayAt(Cue::Bell, at, 0.35f, 0.8f, 0.02f);
			break;
		case AbilityId::Bite:
			PlayAt(Cue::DaggerSwing, at, 0.5f, 0.7f);
			break;
		case AbilityId::Slam:
			PlayAt(Cue::Rock, at, 1.0f, 0.75f);
			PlayAt(Cue::Body, at, 0.8f, 0.6f);
			PlayAt(Cue::Rumble, at, 0.45f);
			PlayAt(Cue::Bone, at, 0.4f);
			break;
		case AbilityId::PurpleFireball:
		{
			const float power = entity.GetChargePower();
			PlayAt(Cue::Explosion, at, 0.6f + 0.4f * power, 1.25f - 0.5f * power);
			PlayAt(Cue::FireImpact, at, 0.6f + 0.3f * power, 1.1f - 0.3f * power);
			if (power > 0.5f)
				PlayAt(Cue::Rumble, at, 0.7f * power, 0.75f);
			if (power > 0.9f)
			{
				PlayAt(Cue::Thunder, at, 0.5f, 0.7f, 0.02f);
				PlayAt(Cue::Collapse, at, 0.35f, 0.9f, 0.15f);
			}
			break;
		}
		case AbilityId::FrostRift:
		{
			const PlayerInfo* caster = m_Client ? m_Client->FindPlayer(entity.Owner) : nullptr;
			const RiftShape shape = CardRift(entity.Position, FromAngle(entity.Facing), entity.GetScale(), caster ? caster->Cards : CardMask{});
			PlayAt(Cue::HeavySwing, at, 0.3f, 0.75f);
			for (uint32_t row = 0; row < RiftRows; row++)
			{
				if ((entity.Charge & (1u << row)) == 0)
					continue;
				const float t = float(row) / float(RiftRows - 1);
				const float delay = shape.GetRow(row) / RiftSpeed;
				PlayAt(Cue::IceImpact, shape.GetPoint(row), 0.2f + 0.2f * t, 1.0f - 0.36f * t + 0.06f * m_Random.Float(), delay);
				if (row % 3 == 1)
					PlayAt(Cue::Rock, shape.GetPoint(row), 0.14f + 0.14f * t, 0.95f - 0.2f * t, delay);
			}
			if ((entity.Charge & (1u << (RiftRows - 1))) != 0)
			{
				PlayAt(Cue::IceLaunch, shape.GetPoint(RiftRows - 1), 0.4f, 0.6f, shape.GetReach() / RiftSpeed);
				PlayAt(Cue::HeavyHit, shape.GetPoint(RiftRows - 1), 0.3f, 0.6f, shape.GetReach() / RiftSpeed);
			}
			break;
		}
		case AbilityId::Eclipse:
			PlayAt(Cue::EclipseBurst, at);
			m_Eclipses[entity.Owner] = { at, GetAbility(AbilityId::Eclipse).ImpactRadius * entity.GetScale() * EclipseCore, m_Time };
			break;
		case AbilityId::RuneBlast:
			PlayAt(Cue::Explosion, at, 0.45f, 1.45f);
			break;
		case AbilityId::RuneZone:
			if (Element(entity.Tag & 0xFu) == Element::Fire)
				PlayAt(Cue::FireImpact, at, 0.22f, 0.8f);
			else
				PlayAt(Cue::ManaStart, at, 0.12f, 0.8f);
			break;
		case AbilityId::StormStrike:
			PlayAt(Cue::ShockHit, at, 0.85f, 0.75f);
			PlayAt(Cue::Thunder, at, 1.0f, 1.05f);
			PlayAt(Cue::Rumble, at, 0.4f, 1.2f, 0.05f);
			break;
		case AbilityId::StormJump:
			PlayAt(Cue::ShockHit, at, 0.65f, 1.3f);
			break;
		case AbilityId::EarthSpike:
		{
			const float standing = (entity.Charge & SpikeWallFlag) != 0 ? BulwarkSeconds : def.EffectDuration;
			const float small = std::clamp(1.0f - scale, 0.0f, 0.5f);
			PlayAt(Cue::EarthCrack, at, 1.0f - 0.5f * small, (0.97f + 0.06f * m_Random.Float()) * (1.0f + 0.6f * small));
			PlayAt(Cue::WhooshHeavy, at + forward * (def.Reach * scale * 0.5f), 0.3f, 0.9f, 0.01f);
			PlayAt(Cue::Rumble, at, 0.35f, 0.95f);
			alongLine(Cue::Rock, 2, 0.32f, 1.25f, 0.025f);
			PlayAt(Cue::EarthCrumble, at, 0.8f, 0.95f + 0.1f * m_Random.Float(), standing);
			if ((entity.Charge & SpikeShrapnelFlag) != 0)
			{
				PlayAt(Cue::EarthCrack, at + forward * (def.Reach * scale * SpikeShrapnelCenter), 0.75f, 1.2f + 0.1f * m_Random.Float(), standing);
				PlayAt(Cue::WhooshHeavy, at, 0.35f, 1.3f, standing + 0.02f);
			}
			break;
		}
		case AbilityId::CrystalSword:
		case AbilityId::SwordSweep:
		{
			const float pitch = (ability == AbilityId::SwordSweep ? 1.08f : 0.98f) + 0.06f * m_Random.Float();
			PlayAt(Cue::SwordSwing, at, 0.85f, pitch);
			PlayAt(Cue::WhooshHeavy, at + forward * 1.2f, 0.45f, 1.35f * pitch, 0.01f);
			PlayAt(Cue::GlassLight, at + forward * 1.5f, 0.32f, 1.5f * pitch, 0.03f);
			break;
		}
		case AbilityId::SwordCleave:
			PlayAt(Cue::HeavySwing, at, 0.85f, 1.05f + 0.05f * m_Random.Float());
			PlayAt(Cue::HeavyHit, at + forward * (def.Reach * scale * 0.9f), 0.55f, 0.6f, 0.02f);
			PlayAt(Cue::Rumble, at, 0.3f, 1.2f, 0.02f);
			PlayAt(Cue::WhooshHeavy, at + forward * 1.5f, 0.6f, 0.95f);
			PlayAt(Cue::Glass, at + forward * (def.Reach * scale * 0.9f), 0.4f, 1.35f, 0.04f);
			alongLine(Cue::GlassLight, 3, 0.25f, 1.45f, 0.02f);
			PlayAt(Cue::Bell, at, 0.12f, 2.4f, 0.05f);
			break;
		case AbilityId::SwordShatter:
			if (scale < 0.5f)
			{
				PlayAt(Cue::MetalHit, at, 0.75f, 1.45f);
				PlayAt(Cue::GlassLight, at, 0.5f, 1.7f, 0.01f);
				PlayAt(Cue::ShockHit, at, 0.2f, 1.9f);
				break;
			}
			PlayAt(Cue::Glass, at, 0.8f, 1.1f);
			for (int i = 0; i < 4; i++)
				PlayAt(Cue::GlassLight, at, 0.3f - 0.05f * float(i), 1.3f + 0.15f * float(i), 0.03f + 0.04f * float(i));
			PlayAt(Cue::WhooshHeavy, at, 0.45f, 1.2f);
			break;
		case AbilityId::Firestrike:
			PlayAt(Cue::FireImpact, at, 0.85f, 1.05f);
			break;
		case AbilityId::PageStorm:
			PlayAt(Cue::ShockHit, at, 0.7f, 0.9f);
			PlayAt(Cue::BookFlip, at, 0.6f);
			PlayAt(Cue::BookFlip, at, 0.5f, 1.1f, 0.12f);
			break;
		case AbilityId::ShelfCrush:
			alongLine(Cue::Wood, 3, 0.9f, 0.9f, 0.05f);
			PlayAt(Cue::Plank, at + forward * (def.Reach * scale * 0.5f), 0.8f, 1.0f, 0.05f);
			PlayAt(Cue::Rumble, at, 0.35f);
			break;
		case AbilityId::ArcaneRing:
			for (int i = 0; i < 4; i++)
				PlayAt(Cue::ShockHit, at + FromAngle(1.5707963f * float(i)) * (def.ImpactRadius * scale), 0.55f, 0.7f, 0.03f * float(i));
			PlayAt(Cue::Thunder, at, 0.4f, 1.2f);
			break;
		case AbilityId::ArcaneBurst:
			PlayAt(Cue::ShockHit, at, 1.0f, 0.6f);
			PlayAt(Cue::Explosion, at, 0.6f, 0.7f);
			PlayAt(Cue::Thunder, at, 0.5f);
			break;
		case AbilityId::CrystalSpike:
			alongLine(Cue::Glass, 4, 0.7f, 0.85f, 0.05f);
			PlayAt(Cue::IceImpact, at, 0.6f, 0.75f);
			PlayAt(Cue::Rock, at, 0.5f, 0.8f);
			break;
		case AbilityId::TailSweep:
			PlayAt(Cue::WhooshHeavy, at, 1.0f, 0.55f);
			PlayAt(Cue::Body, at, 0.6f, 0.6f, 0.1f);
			break;
		case AbilityId::Eruption:
			PlayAt(Cue::Explosion, at, 1.0f, 0.75f);
			PlayAt(Cue::Rock, at, 1.0f, 0.6f);
			PlayAt(Cue::Rock, at, 0.8f, 0.7f, 0.08f);
			PlayAt(Cue::Rumble, at, 0.7f);
			break;
		case AbilityId::CrystalRain:
			PlayAt(Cue::IceImpact, at, 0.75f, 1.1f);
			PlayAt(Cue::GlassLight, at, 0.6f);
			break;
		case AbilityId::Roll:
			PlayAt(Cue::WhooshLight, at, 0.6f);
			PlayAt(Cue::Cloth, at, 0.55f);
			break;
		case AbilityId::Warp:
			if (entity.Owner == NoPlayer)
				PlayAt(Cue::TeleportOut, at, 0.75f);
			break;
		case AbilityId::Comet:
			PlayAt(Cue::Explosion, at, 0.9f, 0.95f);
			PlayAt(Cue::FireImpact, at, 0.9f, 0.85f);
			PlayAt(Cue::Rock, at, 0.7f, 0.75f, 0.04f);
			break;
		case AbilityId::Gust:
			PlayAt(Cue::WhooshHeavy, at, 0.95f, 1.05f);
			PlayAt(Cue::WhooshLight, at, 0.6f, 0.8f, 0.05f);
			break;
		case AbilityId::GlacialNova:
			PlayAt(Cue::IceImpact, at, 0.75f, 0.7f);
			PlayAt(Cue::WhooshLight, at, 0.5f, 0.65f);
			for (int i = 0; i < 4; i++)
				PlayAt(Cue::GlassLight, at, 0.28f - 0.04f * float(i), 1.25f + 0.12f * float(i), 0.05f + 0.06f * float(i));
			break;
		case AbilityId::GlacialEruption:
			PlayAt(Cue::IceImpact, at, 1.0f, 0.55f);
			PlayAt(Cue::Rock, at, 0.7f, 1.15f);
			PlayAt(Cue::Glass, at, 0.75f, 0.8f, 0.02f);
			PlayAt(Cue::HeavyHit, at, 0.5f, 0.7f);
			PlayAt(Cue::WhooshHeavy, at, 0.6f, 0.85f);
			PlayAt(Cue::Glass, at, 0.85f, 1.05f, 0.5f);
			PlayAt(Cue::Glass, at, 0.55f, 1.4f, 0.56f);
			PlayAt(Cue::IceImpact, at, 0.4f, 1.4f, 0.52f);
			for (int i = 0; i < 4; i++)
				PlayAt(Cue::GlassLight, at, 0.3f - 0.05f * float(i), 1.5f + 0.15f * float(i), 0.65f + 0.08f * float(i));
			break;
		case AbilityId::GravityWell:
		{
			const PlayerInfo* owner = m_Client ? m_Client->FindPlayer(entity.Owner) : nullptr;
			const float tempo = owner && HasCard(owner->Cards, CardId::Implosion) ? ImplosionDelay / 0.68f : 1.0f;
			const float collapse = 0.4f * tempo;
			const float blast = 0.68f * tempo;
			PlayAt(Cue::WhooshHeavy, at, 0.85f, 0.5f);
			PlayAt(Cue::ShockLaunch, at, 0.55f, 0.72f);
			PlayAt(Cue::HeavyHit, at, 0.42f, 1.4f);
			PlayAt(Cue::ManaEnd, at, 0.5f, 0.45f, 0.05f);
			PlayAt(Cue::Rumble, at, 0.6f, 0.75f, collapse);
			PlayAt(Cue::WhooshLight, at, 0.35f, 0.42f, collapse + 0.03f);
			PlayAt(Cue::Explosion, at, 0.85f, 0.6f, blast);
			PlayAt(Cue::HeavyHit, at, 0.55f, 0.55f, blast);
			PlayAt(Cue::ShockHit, at, 0.4f, 1.15f, blast + 0.01f);
			PlayAt(Cue::Glass, at, 0.42f, 1.25f, blast + 0.02f);
			for (int i = 0; i < 3; i++)
				PlayAt(Cue::GlassLight, at, 0.22f - 0.05f * float(i), 1.6f + 0.2f * float(i), blast + 0.06f + 0.07f * float(i));
			break;
		}
		default:
			break;
		}
	}

	void GameAudio::StartTelegraph(const EntityState& entity, Tracked& tracked)
	{
		const Vec2 at = entity.Position;
		const float lead = UnpackLead(entity.Charge);
		switch (AbilityOf(entity))
		{
		case AbilityId::Comet:
			PlayAt(Cue::FireLaunch, at, 1.0f, 0.6f, lead);
			break;
		case AbilityId::Eclipse:
		{
			const float span = GetAbility(AbilityId::Eclipse).ImpactDelay + lead;
			const bool close = span < 0.3f;
			const bool far = span > 0.48f;
			tracked.Loop = PlayAt(close ? Cue::EclipseRiseShort : far ? Cue::EclipseRiseLong : Cue::EclipseRiseMid, at, 1.0f, (close ? 0.24f : far ? 0.6f : 0.38f) / span);
			break;
		}
		case AbilityId::EarthSpike:
			PlayAt(Cue::EarthRise, at, 0.5f, 1.2f + 0.1f * m_Random.Float());
			break;
		case AbilityId::GravityWell:
			PlayAt(Cue::Rumble, at, 0.75f, 0.55f);
			PlayAt(Cue::ManaStart, at, 0.45f, 0.5f);
			tracked.Loop = PlayAt(Cue::ShockLoop, at, 0.32f, 0.42f);
			PlayAt(Cue::Wraith, at, 0.16f, 1.35f, 0.15f);
			PlayAt(Cue::Bell, at, 0.32f, 0.47f, 0.16f);
			PlayAt(Cue::GlassLight, at, 0.22f, 1.9f, 0.19f);
			break;
		case AbilityId::StormStrike:
			PlayAt(Cue::ShockLaunch, at, 0.5f, 0.7f, lead);
			break;
		case AbilityId::Aftershock:
			PlayAt(Cue::Rumble, at, 0.7f, 0.7f, lead);
			break;
		case AbilityId::Resonance:
			PlayAt(Cue::Bell, at, 0.3f, 0.6f, lead);
			PlayAt(Cue::ManaStart, at, 0.3f, 0.7f, lead);
			break;
		case AbilityId::Firestrike:
			tracked.Loop = PlayAt(Cue::FireLoop, at, 0.5f);
			break;
		case AbilityId::PageStorm:
			tracked.Loop = PlayAt(Cue::ShockLoop, at, 0.45f);
			PlayAt(Cue::BookFlip, at, 0.5f);
			break;
		case AbilityId::ShelfCrush:
			PlayAt(Cue::Creak, at, 0.9f, 0.75f);
			PlayAt(Cue::Rumble, at, 0.3f);
			break;
		case AbilityId::ArcaneRing:
		case AbilityId::ArcaneBurst:
			tracked.Loop = PlayAt(Cue::ShockLoop, at, 0.55f, 0.8f);
			break;
		case AbilityId::CrystalSpike:
			tracked.Loop = PlayAt(Cue::IceLoop, at, 0.45f, 0.8f);
			PlayAt(Cue::Rumble, at, 0.25f);
			break;
		case AbilityId::TailSweep:
			PlayAt(Cue::Growl, at, 0.7f, 0.5f);
			break;
		case AbilityId::Eruption:
			tracked.Loop = PlayAt(Cue::Rumble, at, 0.7f);
			break;
		case AbilityId::CrystalRain:
			tracked.Loop = PlayAt(Cue::IceLoop, at, 0.45f);
			break;
		default:
			break;
		}
	}

	void GameAudio::StartCast(const EntityState& entity, Tracked& tracked, bool self)
	{
		tracked.Loop.Stop(0.05f);
		tracked.Loop = {};
		if (entity.Variant >= uint8_t(AbilityId::Count))
			return;
		const AbilityId ability = AbilityId(entity.Variant);
		const float cast = GetAbility(ability).CastTime;
		const Vec2 at = entity.Position;
		const float loud = self ? 1.0f : 0.75f;
		const auto swing = [&](Cue cue, float pitch, float lead)
		{
			PlayAt(cue, at, loud, pitch, std::max(0.0f, cast - lead));
			m_LastSwing[entity.Owner] = m_Time;
		};
		switch (ability)
		{
		case AbilityId::EmberBolt:
			tracked.Loop = PlayAt(Cue::FireBuildup, at, 0.45f * loud, 1.35f);
			break;
		case AbilityId::EmberFlare:
			tracked.Loop = PlayAt(Cue::FireBuildup, at, 0.6f * loud, 1.1f);
			break;
		case AbilityId::FrostRift:
			PlayAt(Cue::WhooshLight, at, 0.3f * loud, 0.75f);
			break;
		case AbilityId::DarkBolt:
			tracked.Loop = PlayAt(Cue::FireBuildup, at, 0.4f * loud, 0.55f);
			break;
		case AbilityId::Comet:
			tracked.Loop = PlayAt(Cue::FireBuildup, at, loud, 0.85f);
			break;
		case AbilityId::GlacialNova:
			tracked.Loop = PlayAt(Cue::IceBuildup, at, 0.8f * loud, 1.2f);
			break;
		case AbilityId::ArcLightning:
			tracked.Loop = PlayAt(Cue::ShockBuildup, at, 0.8f * loud, 1.1f);
			break;
		case AbilityId::FrostSpear:
			PlayAt(Cue::IceBuildup, at, 0.55f * loud, 1.15f);
			tracked.Loop = PlayAt(Cue::IceLoop, at, 0.3f * loud, 0.8f);
			break;
		case AbilityId::PurpleFireball:
			PlayAt(Cue::FireBuildup, at, 0.6f * loud, 0.9f);
			tracked.Loop = PlayAt(Cue::FireLoop, at, 0.3f * loud, 0.75f);
			break;
		case AbilityId::ObsidianBlades:
			PlayAt(Cue::ShockHit, at, 0.22f * loud, 1.9f);
			PlayAt(Cue::WhooshLight, at, 0.25f * loud, 1.6f);
			for (uint32_t k = 0; k < 3; k++)
				PlayAt(Cue::GlassLight, at, 0.22f * loud, 1.5f + 0.2f * float(k), 0.02f + 0.025f * float(k));
			break;
		case AbilityId::HexShield:
			PlayAt(Cue::Shield, at, 0.7f * loud, 1.35f);
			PlayAt(Cue::GlassLight, at, 0.35f * loud, 1.6f, 0.02f);
			PlayAt(Cue::Bell, at, 0.12f * loud, 2.2f, 0.04f);
			tracked.Loop = PlayAt(Cue::IceLoop, at, 0.16f * loud, 1.5f);
			break;
		case AbilityId::GravityWell:
			tracked.Loop = PlayAt(Cue::ManaStart, at, 0.8f * loud, 0.75f);
			break;
		case AbilityId::Eclipse:
			PlayAt(Cue::EclipseForm, at, loud);
			break;
		case AbilityId::Ashlings:
			tracked.Loop = PlayAt(Cue::FireBuildup, at, 0.55f * loud, 1.1f);
			break;
		case AbilityId::CrystalSword:
			if (m_Time - m_LastSwing[entity.Owner] > 1.0f)
			{
				PlayAt(Cue::GlassLight, at, 0.4f * loud, 1.7f);
				PlayAt(Cue::Bell, at, 0.14f * loud, 2.6f, 0.12f);
			}
			PlayAt(Cue::WhooshLight, at, 0.3f * loud, 0.7f, 0.04f);
			m_LastSwing[entity.Owner] = m_Time;
			break;
		case AbilityId::SwordSweep:
			PlayAt(Cue::WhooshLight, at, 0.3f * loud, 0.75f);
			m_LastSwing[entity.Owner] = m_Time;
			break;
		case AbilityId::SwordCleave:
			PlayAt(Cue::WhooshLight, at, 0.35f * loud, 0.6f);
			PlayAt(Cue::Bell, at, 0.1f * loud, 1.9f, 0.08f);
			m_LastSwing[entity.Owner] = m_Time;
			break;
		case AbilityId::EarthSpike:
		{
			const Vec2 point = entity.AimsFromPoint() ? entity.CastPoint : at;
			PlayAt(Cue::EarthRise, point, 0.85f * loud);
			PlayAt(Cue::Rumble, point, 0.3f * loud, 0.85f);
			break;
		}
		default:
			break;
		}
	}

	void GameAudio::ChargeSpear(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self)
	{
		const float loud = self ? 1.0f : 0.75f;
		const Vec2 at = entity.Position;
		const bool held = before.Has(EntityFlags::Attacking) && before.Variant == uint8_t(AbilityId::FrostSpear);
		if (!entity.Has(EntityFlags::Attacking) || entity.Variant != uint8_t(AbilityId::FrostSpear) || entity.Has(EntityFlags::Dead))
		{
			if (entity.Has(EntityFlags::Dashing) || entity.Has(EntityFlags::Stunned) || entity.Has(EntityFlags::Falling))
				PlayAt(Cue::GlassLight, at, 0.5f * loud, 0.9f);
			return;
		}
		const float power = entity.GetChargePower();
		tracked.Loop.SetPitch(0.8f + 0.55f * power);
		tracked.Loop.SetVolume((0.3f + 0.45f * power) * loud, 0.05f);
		if (!held)
			return;
		const float was = before.GetChargePower();
		if (was < 1.0f && power >= 1.0f)
		{
			PlayAt(Cue::Bell, at, 0.4f * loud, 1.9f);
			PlayAt(Cue::GlassLight, at, 0.5f * loud, 1.7f);
		}
		else
			for (size_t i = 0; i < std::size(SpearCrownSteps); i++)
				if (was < SpearCrownSteps[i] && power >= SpearCrownSteps[i])
					PlayAt(Cue::GlassLight, at, 0.35f * loud, 1.15f + 0.18f * float(i));
	}

	void GameAudio::ChargeFireball(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self)
	{
		const float loud = self ? 1.0f : 0.75f;
		const Vec2 at = entity.Position;
		const bool held = before.Has(EntityFlags::Attacking) && before.Variant == uint8_t(AbilityId::PurpleFireball);
		if (!entity.Has(EntityFlags::Attacking) || entity.Variant != uint8_t(AbilityId::PurpleFireball) || entity.Has(EntityFlags::Dead))
		{
			if (entity.Has(EntityFlags::Dashing) || entity.Has(EntityFlags::Stunned) || entity.Has(EntityFlags::Falling))
				PlayAt(Cue::FireImpact, at, 0.45f * loud, 1.2f);
			return;
		}
		const float power = entity.GetChargePower();
		tracked.Loop.SetPitch(0.75f + 0.35f * power);
		tracked.Loop.SetVolume((0.3f + 0.55f * power) * loud, 0.05f);
		if (!held)
			return;
		const float was = before.GetChargePower();
		if (was < 1.0f && power >= 1.0f)
		{
			PlayAt(Cue::Rumble, at, 0.6f * loud, 0.8f);
			PlayAt(Cue::Bell, at, 0.35f * loud, 0.55f);
			PlayAt(Cue::FireImpact, at, 0.5f * loud, 0.7f);
		}
		else
			for (size_t i = 0; i < std::size(FireballSteps); i++)
				if (was < FireballSteps[i] && power >= FireballSteps[i])
					PlayAt(Cue::FireImpact, at, 0.35f * loud, 1.3f - 0.2f * float(i));
	}

	void GameAudio::CancelObsidian(const EntityState& entity, bool self)
	{
		if (entity.Has(EntityFlags::Dashing) || entity.Has(EntityFlags::Stunned) || entity.Has(EntityFlags::Falling))
			PlayAt(Cue::Glass, entity.Position, self ? 0.4f : 0.3f, 0.75f);
	}

	void GameAudio::GuardSounds(const EntityState& entity, const EntityState& before, bool self)
	{
		const float loud = self ? 1.0f : 0.75f;
		const Vec2 at = entity.Position;
		const bool shattered = entity.Has(EntityFlags::Shattered) && !before.Has(EntityFlags::Shattered);
		if (shattered)
		{
			PlayAt(Cue::Glass, at, 1.0f * loud, 0.85f);
			PlayAt(Cue::Glass, at, 0.7f * loud, 1.3f, 0.03f);
			PlayAt(Cue::IceImpact, at, 0.55f * loud, 0.6f);
			PlayAt(Cue::Bell, at, 0.45f * loud, 0.7f, 0.02f);
			PlayAt(Cue::WhooshHeavy, at, 0.45f * loud, 1.4f);
			PlayAt(Cue::Shield, at, 0.5f * loud, 0.65f, 0.05f);
			for (uint32_t i = 0; i < 4; i++)
				PlayAt(Cue::GlassLight, at, (0.32f - 0.06f * float(i)) * loud, 1.7f + 0.18f * float(i), 0.12f + 0.11f * float(i));
			return;
		}
		if (!entity.Has(EntityFlags::Shattered) && before.Has(EntityFlags::Shattered) && self && !entity.Has(EntityFlags::Dead))
		{
			PlayAt(Cue::Bell, at, 0.22f, 2.0f);
			PlayAt(Cue::GlassLight, at, 0.25f, 2.1f, 0.05f);
		}
		if (before.Guarding() && !entity.Guarding() && !entity.Has(EntityFlags::Dead))
		{
			PlayAt(Cue::GlassLight, at, 0.22f * loud, 1.9f);
			PlayAt(Cue::WhooshLight, at, 0.18f * loud, 1.6f);
			return;
		}
		if (!before.Guarding() || !entity.Guarding())
			return;
		for (const float step : HexShieldCracks)
			if (before.GetGuard() > step && entity.GetGuard() <= step)
			{
				PlayAt(Cue::Glass, at, 0.45f * loud, 1.5f);
				PlayAt(Cue::IceImpact, at, 0.3f * loud, 1.3f, 0.02f);
			}
	}

	void GameAudio::PlayGuardHit(const HitEvent& hit)
	{
		const bool self = hit.Target == m_Self;
		const float loud = self ? 1.0f : 0.7f;
		const float strength = std::clamp(float(hit.Damage) / 22.0f, 0.2f, 1.0f);
		const Vec2 at = hit.Position;
		PlayAt(Cue::GlassLight, at, (0.45f + 0.35f * strength) * loud, 1.25f - 0.3f * strength);
		PlayAt(Cue::Bell, at, (0.14f + 0.14f * strength) * loud, 1.9f - 0.5f * strength, 0.01f);
		PlayAt(Cue::Shield, at, (0.2f + 0.2f * strength) * loud, 1.7f - 0.4f * strength);
		if (strength > 0.55f)
			PlayAt(Cue::Glass, at, 0.45f * strength * loud, 1.15f, 0.02f);
	}

	void GameAudio::WardSounds(const EntityState& entity, const EntityState& before, bool self)
	{
		const float loud = self ? 1.0f : 0.7f;
		const Vec2 at = entity.Position;
		if (entity.Has(EntityFlags::Dead))
			return;
		if (Rose(before.Flags, entity.Flags, EntityFlags::Warded))
		{
			PlayAt(Cue::GlassLight, at, 0.7f * loud, 1.9f);
			PlayAt(Cue::GlassLight, at, 0.45f * loud, 2.45f, 0.05f);
			PlayAt(Cue::Bell, at, 0.32f * loud, 2.0f, 0.02f);
			PlayAt(Cue::Shield, at, 0.45f * loud, 1.5f);
			PlayAt(Cue::IceLaunch, at, 0.35f * loud, 1.6f);
			PlayAt(Cue::WhooshLight, at, 0.3f * loud, 1.8f);
			return;
		}
		if (Rose(before.Flags, entity.Flags, EntityFlags::WardShattered))
		{
			PlayAt(Cue::Glass, at, 0.95f * loud, 0.85f);
			PlayAt(Cue::Glass, at, 0.7f * loud, 1.15f, 0.02f);
			PlayAt(Cue::IceImpact, at, 0.6f * loud, 0.75f);
			PlayAt(Cue::Explosion, at, 0.25f * loud, 1.8f);
			PlayAt(Cue::Bell, at, 0.35f * loud, 1.2f, 0.01f);
			PlayAt(Cue::WhooshHeavy, at, 0.4f * loud, 1.3f);
			for (uint32_t i = 0; i < 5; i++)
				PlayAt(Cue::GlassLight, at, (0.38f - 0.06f * float(i)) * loud, 2.6f - 0.16f * float(i), 0.12f + 0.11f * float(i));
			return;
		}
		if (Fell(before.Flags, entity.Flags, EntityFlags::Warded))
		{
			PlayAt(Cue::GlassLight, at, 0.25f * loud, 2.2f);
			PlayAt(Cue::Bell, at, 0.12f * loud, 2.6f, 0.03f);
			return;
		}
		if (!before.Warded() || !entity.Warded())
			return;
		for (const float step : DiamondCracks)
			if (before.GetWard() > step && entity.GetWard() <= step)
			{
				PlayAt(Cue::Glass, at, 0.5f * loud, 1.3f);
				PlayAt(Cue::IceImpact, at, 0.35f * loud, 1.4f, 0.02f);
			}
	}

	void GameAudio::PlayWardHit(const HitEvent& hit)
	{
		const bool self = hit.Target == m_Self;
		const float loud = self ? 1.0f : 0.7f;
		const float strength = std::clamp(float(hit.Damage) / 20.0f, 0.25f, 1.0f);
		const Vec2 at = hit.Position;
		PlayAt(Cue::GlassLight, at, (0.55f + 0.3f * strength) * loud, 1.55f - 0.25f * strength);
		PlayAt(Cue::Bell, at, (0.16f + 0.1f * strength) * loud, 2.4f - 0.4f * strength, 0.01f);
		PlayAt(Cue::Glass, at, 0.3f * strength * loud, 1.7f, 0.01f);
		PlayAt(Cue::WhooshLight, at, 0.25f * loud, 1.6f, 0.02f);
	}

	void GameAudio::StartWindup(const EntityState& entity, Tracked& tracked)
	{
		const Vec2 at = entity.Position;
		const bool elite = entity.Has(EntityFlags::Elite);
		const float pitch = elite ? 0.9f : 1.0f;
		const float loud = elite ? 1.15f : 1.0f;
		switch (entity.Kind)
		{
		case EntityKind::Chaser:
			PlayAt(Cue::GhoulSnarl, at, 0.75f * loud, pitch);
			break;
		case EntityKind::Shooter:
			PlayAt(Cue::SkeletonHiss, at, 0.5f * loud, 1.15f * pitch);
			break;
		case EntityKind::Brute:
			PlayAt(Cue::OgreRoar, at, 0.85f * loud, 0.95f * pitch);
			PlayAt(Cue::HeavySwing, at, 0.6f, 0.6f, 0.7f);
			break;
		case EntityKind::Caster:
			tracked.Loop = PlayAt(Cue::Chant, at, 0.6f * loud, pitch);
			PlayAt(Cue::FireBuildup, at, 0.35f, 0.9f);
			break;
		case EntityKind::Archivist:
			if (m_Time - m_LastBossVoice > 4.0f)
			{
				PlayAt(Cue::Wraith, at, 0.7f);
				m_LastBossVoice = m_Time;
			}
			break;
		case EntityKind::Wyrm:
			if (m_Time - m_LastBossVoice > 4.0f)
			{
				PlayAt(Cue::Growl, at, 0.8f, 0.55f);
				m_LastBossVoice = m_Time;
			}
			break;
		default:
			break;
		}
	}

	void GameAudio::PlayAggro(const EntityState& entity)
	{
		if (m_Time - m_LastGrowl < 0.35f || LengthSquared(entity.Position - m_Focus) > 22.0f * 22.0f)
			return;
		m_LastGrowl = m_Time;
		switch (entity.Kind)
		{
		case EntityKind::Chaser:
			PlayAt(Cue::GhoulGrowl, entity.Position, 0.6f);
			break;
		case EntityKind::Brute:
			PlayAt(Cue::Growl, entity.Position, 0.8f, 0.75f);
			break;
		default:
			PlayAt(Cue::SkeletonHiss, entity.Position, 0.5f);
			break;
		}
	}

	void GameAudio::PlayFootstep(const EntityState& entity, Tracked& tracked, float moved, float volume)
	{
		if (moved > 1.5f)
		{
			tracked.Stride = 0.0f;
			return;
		}
		tracked.Stride += moved;
		if (tracked.Stride < PlayerStride)
			return;
		tracked.Stride -= PlayerStride;
		tracked.LeftFoot = !tracked.LeftFoot;
		PlayAt(StepFor(TerrainAt(entity.Position)), entity.Position, volume, tracked.LeftFoot ? 1.0f : 0.95f, 0.0f, 0.1f);
	}

	void GameAudio::PlayMonsterStep(const EntityState& entity, Tracked& tracked, float moved)
	{
		if (moved > 1.5f || LengthSquared(entity.Position - m_Focus) > MonsterHearing * MonsterHearing)
		{
			tracked.Stride = 0.0f;
			return;
		}
		const float stride = entity.Kind == EntityKind::Brute ? 1.6f : 1.3f;
		tracked.Stride += moved;
		if (tracked.Stride < stride)
			return;
		tracked.Stride -= stride;
		if (entity.Kind == EntityKind::Brute)
		{
			PlayAt(Cue::Rock, entity.Position, 0.35f, 0.55f, 0.0f, 0.1f);
			PlayAt(Cue::Bone, entity.Position, 0.4f, 0.8f);
		}
		else
			PlayAt(Cue::Bone, entity.Position, entity.Kind == EntityKind::Chaser ? 0.5f : 0.4f);
	}

	void GameAudio::PlayBossChange(const EntityState& entity, const EntityState& before)
	{
		const Vec2 at = entity.Position;
		for (const uint8_t threshold : BossPhaseHealth)
			if (before.Health > threshold && entity.Health <= threshold && entity.Health > 0)
			{
				if (entity.Kind == EntityKind::Wyrm)
					PlayAt(Cue::WyrmRoar, at, 0.9f, 1.12f);
				else
				{
					PlayAt(Cue::SpiritShout, at, 1.0f);
					PlayAt(Cue::Wraith, at, 0.7f, 0.9f, 0.4f);
				}
				m_LastBossVoice = m_Time;
			}
		if (entity.Kind != EntityKind::Wyrm || entity.Variant == before.Variant)
			return;
		if (entity.Variant == 1)
		{
			PlayAt(Cue::Rumble, at, 0.9f);
			PlayAt(Cue::Rock, at, 0.9f, 0.6f);
			PlayAt(Cue::Rock, at, 0.7f, 0.7f, 0.15f);
		}
		else
		{
			PlayAt(Cue::Explosion, at, 0.8f, 0.7f);
			PlayAt(Cue::Rock, at, 1.0f, 0.65f);
			PlayAt(Cue::WyrmRoar, at, 0.8f, 1.1f, 0.25f);
		}
	}

	void GameAudio::AnnounceBoss(const EntityState& boss)
	{
		if (boss.NetId == m_AnnouncedBoss)
			return;
		m_AnnouncedBoss = boss.NetId;
		m_LastBossVoice = m_Time;
		const Vec2 offset = boss.Position - m_Focus;
		const float distance = Length(offset);
		const Vec2 at = distance > 16.0f ? m_Focus + offset * (16.0f / distance) : boss.Position;
		if (boss.Kind == EntityKind::Wyrm)
		{
			PlayAt(Cue::WyrmRoar, at, 1.0f);
			PlayAt(Cue::Rumble, at, 0.6f, 1.0f, 0.3f);
		}
		else
		{
			PlayAt(Cue::DemonCall, at, 1.0f);
			PlayAt(Cue::Wraith, at, 0.8f, 1.0f, 0.6f);
		}
	}

	void GameAudio::PlayEnemyDeath(const EntityState& last)
	{
		const Vec2 at = last.Position;
		switch (last.Kind)
		{
		case EntityKind::Archivist:
			PlayAt(Cue::Wraith, at, 1.0f, 0.8f);
			PlayAt(Cue::Collapse, at, 1.0f, 0.7f, 0.3f);
			PlayAt(Cue::Explosion, at, 0.5f, 0.8f);
			PlayAt(Cue::Shield, at, 0.6f, 0.8f, 0.5f);
			return;
		case EntityKind::Wyrm:
			PlayAt(Cue::WyrmRoar, at, 1.0f, 0.8f);
			PlayAt(Cue::Rumble, at, 0.8f, 1.0f, 0.4f);
			PlayAt(Cue::Glass, at, 0.8f, 0.8f, 0.6f);
			PlayAt(Cue::Glass, at, 0.7f, 1.0f, 0.75f);
			PlayAt(Cue::Explosion, at, 0.7f, 0.7f, 0.6f);
			return;
		case EntityKind::Brute:
			PlayAt(Cue::Collapse, at, 1.0f, 0.8f);
			PlayAt(Cue::Body, at, 0.9f, 0.6f, 0.15f);
			PlayAt(Cue::Growl, at, 0.6f, 0.6f);
			break;
		case EntityKind::Chaser:
			PlayAt(Cue::Collapse, at, 0.8f);
			PlayAt(Cue::Bone, at, 0.5f);
			if (m_Random.Below(3) == 0)
				PlayAt(Cue::GhoulSnarl, at, 0.4f, 0.8f);
			break;
		default:
			PlayAt(Cue::Collapse, at, 0.8f, 1.05f);
			break;
		}
		if (last.Has(EntityFlags::Elite))
			PlayAt(Cue::BeastDeath, at, 0.5f);
	}

	void GameAudio::PlayLootTaken(const EntityState& last)
	{
		switch (LootKind(last.Variant))
		{
		case LootKind::Health:
			PlayUi(Cue::Heal, 0.55f, 1.1f);
			break;
		case LootKind::Mana:
			PlayUi(Cue::ManaStart, 0.6f, 1.1f);
			break;
		case LootKind::Magnet:
			PlayUi(Cue::ManaStart, 0.6f, 1.4f);
			PlayUi(Cue::Coins, 0.5f, 1.2f, 0.05f);
			break;
		case LootKind::Chest:
			PlayUi(Cue::Coins, 0.7f, 1.0f);
			PlayUi(Cue::UiRare, 0.6f, 1.0f, 0.08f);
			break;
		case LootKind::Bomb:
		case LootKind::Frost:
			break;
		default:
			PlayUi(Cue::Shield, 0.6f, 1.1f);
			PlayUi(Cue::UiNotify, 0.5f, 1.0f, 0.1f);
			break;
		}
	}

	void GameAudio::PlayHits()
	{
		uint32_t played = 0;
		for (const HitEvent& hit : m_Hits)
		{
			if (played++ >= MaxHitSounds)
				break;
			if (hit.Warded)
			{
				PlayWardHit(hit);
				continue;
			}
			if (hit.Guarded)
			{
				PlayGuardHit(hit);
				continue;
			}
			const auto it = m_Tracked.find(hit.Target);
			const EntityKind kind = it != m_Tracked.end() ? it->second.Last.Kind : hit.OnPlayer ? EntityKind::Player : EntityKind::Chaser;
			const Vec2 at = hit.Position;
			if (hit.Absorbed > 0)
			{
				const float strength = std::clamp(float(hit.Absorbed) / 8.0f, 0.3f, 1.0f);
				const float loud = hit.Target == m_Self ? 1.0f : 0.75f;
				PlayAt(Cue::Glass, at, (0.25f + 0.3f * strength) * loud, 0.72f - 0.1f * strength + 0.05f * m_Random.Float());
				PlayAt(Cue::Shield, at, (0.2f + 0.2f * strength) * loud, 0.7f - 0.08f * strength, 0.01f);
				PlayAt(Cue::ManaEnd, at, 0.22f * strength * loud, 0.85f, 0.02f);
			}
			if (const auto eclipse = m_Eclipses.find(hit.Attacker); hit.Ability == uint8_t(AbilityId::Eclipse) && eclipse != m_Eclipses.end() && m_Time - eclipse->second.Time < 1.0f && Length(at - eclipse->second.At) <= eclipse->second.Core + PlayerRadius + 0.15f)
				PlayAt(Cue::EclipseCore, at);
			if (hit.Ability == uint8_t(AbilityId::EarthSpike))
				PlayAt(Cue::EarthSkewer, at, hit.Target == m_Self ? 1.0f : 0.75f);
			if (hit.Ability < uint8_t(AbilityId::Count) && CreditOf(AbilityId(hit.Ability)) == AbilityId::CrystalSword)
			{
				const bool heavy = hit.Ability == uint8_t(AbilityId::SwordCleave);
				const float loud = hit.Target == m_Self ? 1.0f : 0.75f;
				PlayAt(Cue::DaggerHit, at, 0.7f * loud, (heavy ? 0.85f : 1.05f) + 0.08f * m_Random.Float());
				PlayAt(Cue::GlassLight, at, 0.4f * loud, 1.4f + 0.2f * m_Random.Float(), 0.01f);
				if (heavy)
					PlayAt(Cue::HeavyHit, at, 0.45f * loud, 1.1f);
			}
			if ((hit.OnPlayer || kind == EntityKind::Player) && m_Status.Mode == GameMode::Brawl)
			{
				if (hit.Damage == 0)
				{
					const bool self = hit.Target == m_Self;
					PlayAt(Cue::Body, at, self ? 0.85f : 0.6f, 1.1f);
					PlayAt(Cue::WhooshHeavy, at, self ? 0.6f : 0.4f, 1.25f);
				}
				continue;
			}
			if (hit.OnPlayer || kind == EntityKind::Player)
			{
				const bool self = hit.Target == m_Self;
				PlayAt(Cue::Body, at, self ? 0.9f : 0.55f);
				PlayAt(Cue::PlateLight, at, self ? 0.55f : 0.35f);
				if (hit.Critical)
					PlayAt(Cue::HeavyHit, at, 0.5f);
				continue;
			}
			if (kind == EntityKind::Wyrm)
			{
				PlayAt(Cue::Rock, at, 0.6f, 1.2f);
				PlayAt(Cue::GlassLight, at, 0.5f);
			}
			else
				switch (hit.Damages)
				{
				case Element::Physical:
					PlayAt(Cue::Body, at, 0.6f);
					PlayAt(Cue::Bone, at, 0.55f);
					break;
				case Element::Fire:
					PlayAt(Cue::BodyLight, at, 0.45f);
					PlayAt(Cue::Bone, at, 0.3f);
					break;
				case Element::Cold:
					PlayAt(Cue::BodyLight, at, 0.45f);
					if (hit.Ability >= uint8_t(AbilityId::Count) || CreditOf(AbilityId(hit.Ability)) != AbilityId::FrostRift)
						PlayAt(Cue::GlassLight, at, 0.45f, 1.2f);
					break;
				case Element::Lightning:
					PlayAt(Cue::BodyLight, at, 0.45f);
					PlayAt(Cue::Bone, at, 0.35f, 1.2f);
					break;
				default:
					PlayAt(Cue::Soft, at, 0.45f, 1.3f);
					break;
				}
			if (hit.Critical)
				PlayAt(Cue::HeavyHit, at, 0.55f, 1.1f);
		}
	}

	void GameAudio::ObserveLocalPlayer(const GameClient& client)
	{
		const LocalPlayerState& local = client.GetLocalPlayer();
		if (!local.Valid)
		{
			m_Soundscape->SetHeartbeat(0.0f);
			return;
		}
		const bool alive = local.State.Alive;
		if (!alive && !m_Downed.IsActive())
			m_Downed = m_Engine.StartSnapshot({ .Buses = { { m_Buses.World, -6.0f, 700.0f }, { m_Buses.Ambience, -4.0f, 900.0f }, { m_Buses.Music, -6.0f, 1600.0f } } }, 0.6f);
		else if (alive && m_Downed.IsActive())
			m_Downed.Stop(1.2f);

		const float fraction = local.MaxHealth > 0 ? float(local.Health) / float(local.MaxHealth) : 1.0f;
		const float danger = alive ? std::clamp((0.35f - fraction) / 0.25f, 0.0f, 1.0f) : 0.0f;
		m_Soundscape->SetHeartbeat(danger);
		if (danger > 0.01f)
		{
			if (!m_Danger.IsActive())
				m_Danger = m_Engine.StartSnapshot({ .Buses = { { m_Buses.World, 0.0f, 3000.0f }, { m_Buses.Ambience, -6.0f, 0.0f }, { m_Buses.Music, -4.0f, 0.0f } } }, 0.5f, danger);
			else
				m_Danger.SetIntensity(danger, 0.3f);
		}
		else if (m_Danger.IsActive())
			m_Danger.Stop(0.8f);
	}

	void GameAudio::ObserveStatus(const GameClient& client)
	{
		const GameStatus& status = client.GetStatus();
		if (status.Mode == GameMode::Shardfall && status.Run.Rooms > m_Status.Run.Rooms && m_Status.Mode == GameMode::Shardfall)
			PlayUi(Cue::UiReward, 0.7f);
	}
}
