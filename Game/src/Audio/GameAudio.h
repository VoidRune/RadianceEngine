#pragma once
#include "Audio/MusicDirector.h"
#include "Audio/SoundBank.h"
#include "Audio/Soundscape.h"
#include <GameShared/Client/GameClient.h>
#include <GameShared/Core/Random.h>
#include <TimbreAudio/AudioEngine.h>
#include <glm/glm.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Game
{
	enum class AudioEvent : uint8_t
	{
		Travel,
		Teleport,
		Kill,
		Countdown,
		FightStart,
		MatchWon,
		MatchLost,
		StormClosing,
		RoundWon,
		RoundLost,
		ApexClaimed,
		LevelUp,
	};

	class GameAudio
	{
	public:
		static constexpr float FightHitLead = 0.7f;

		explicit GameAudio(Timbre::AudioEngine& engine);
		GameAudio(const GameAudio&) = delete;
		GameAudio& operator=(const GameAudio&) = delete;

		void SetMix(float music, float effects);
		void EnterMenu();
		void Reset();
		void Update(float dt);
		void Observe(const GameClient& client, float dt, const glm::vec3& focus, const glm::vec3& eye);
		void SetOverlay(bool station, bool paused);
		void PlayStation(StationKind kind);
		void PlayNotice(bool success, std::optional<StationKind> station);
		void PlayEvent(AudioEvent event);
		void PlayUi(Cue cue, float volume = 1.0f, float pitch = 1.0f, float delay = 0.0f);
		void PlayHover(int index);
		void PlayClick();
		void PlayCrumble(Vec2 position, bool ice = false);
		void PlaySwordShatter(Vec2 position, bool own);
		void PlaySpearStick(Vec2 position);
		void PlaySpearBurst(Vec2 position, bool pinned, bool own);
		void PlaySpearCrumble(Vec2 position);
		void PlayLeviathan(Vec2 position);
		void PlayNovaRipe(Vec2 position, bool own);
		void PlayOvercast(Vec2 position, bool own, float debt);
		void PlayHorizonEnter();
		void PlayLightning(Vec2 position, float distance);
		void PlayEruption(Vec2 position, float distance, bool geyser);
		void PlayHeartbeat(Vec2 position, float strength);
		void PlayGate(Vec2 position, bool entering);
		void PlayPour(Vec2 position, float distance);
		void PlaySizzle(Vec2 position, float strength);
		void StartChrono(Vec2 position, bool own);
		void StopChrono();
		void SlamChrono();
		void WakeChrono();
		void StepChrono(Vec2 position);
		void StrainChrono(float strain);
		void FlakeChrono(Vec2 position);
		void SwellChrono();
		void ReleaseChrono(Vec2 position);
		void TickChrono(float world, float swell);
		void EndChrono();
		uint32_t GetPlayedCount() const { return m_Played; }
		void SetTrace(bool trace) { m_Trace = trace; }

	private:
		struct Tracked
		{
			EntityState Last;
			float Stride = 0.0f;
			float Idle = 0.0f;
			float SinceHit = 1e9f;
			Timbre::Voice Loop;
			Timbre::Voice Shade;
			float ShadeSpeed = 0.0f;
			bool Seen = false;
			bool LeftFoot = false;
		};

		struct EclipseMark
		{
			Vec2 At;
			float Core = 0.0f;
			float Time = -10.0f;
		};

		Timbre::Voice PlayAt(Cue cue, Vec2 position, float volume = 1.0f, float pitch = 1.0f, float delay = 0.0f, float lift = 1.0f);
		Timbre::Voice PlayFlat(Cue cue, Timbre::Bus bus, float volume = 1.0f, float pitch = 1.0f, float delay = 0.0f);
		void PlayStinger(MusicStinger stinger);
		float GroundAt(Vec2 position) const;
		TerrainId TerrainAt(Vec2 position) const;
		bool HitNear(Vec2 position, float radius) const;

		void UpdateListener(const glm::vec3& focus, const glm::vec3& eye);
		void UpdateScene(const GameClient& client, float dt);
		void ApplyReverb(AmbienceScene scene);
		void OnAppear(const EntityState& entity, Tracked& tracked, const GameClient& client);
		void OnChange(const EntityState& entity, Tracked& tracked, float dt);
		void OnVanish(const Tracked& tracked, const GameClient& client);
		void PlayLaunch(const EntityState& entity, const GameClient& client);
		void PlayProjectileImpact(const EntityState& entity);
		void PlayStrike(const EntityState& entity);
		void StartTelegraph(const EntityState& entity, Tracked& tracked);
		void StartCast(const EntityState& entity, Tracked& tracked, bool self);
		void StartWindup(const EntityState& entity, Tracked& tracked);
		void ChargeSpear(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self);
		void ChargeFireball(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self);
		void CancelObsidian(const EntityState& entity, bool self);
		void GuardSounds(const EntityState& entity, const EntityState& before, bool self);
		void PlayGuardHit(const HitEvent& hit);
		void WardSounds(const EntityState& entity, const EntityState& before, bool self);
		void PlayWardHit(const HitEvent& hit);
		void PlayAggro(const EntityState& entity);
		void PlayFootstep(const EntityState& entity, Tracked& tracked, float moved, float volume);
		void PlayMonsterStep(const EntityState& entity, Tracked& tracked, float moved);
		void PlayBossChange(const EntityState& entity, const EntityState& before);
		void AnnounceBoss(const EntityState& boss);
		void PlayEnemyDeath(const EntityState& last);
		void PlayLootTaken(const EntityState& last);
		void PlayHits();
		void ObserveLocalPlayer(const GameClient& client);
		void ObserveStatus(const GameClient& client);
		void ShadeSounds(const EntityState& entity, const EntityState& before, Tracked& tracked, bool self, float dt);
		void EndShade(float fade = 0.15f);
		void Plunge(float dip, float cut, float hold, float release);

		Timbre::AudioEngine& m_Engine;
		AudioBuses m_Buses;
		std::shared_ptr<Timbre::Reverb> m_Reverb;
		std::unique_ptr<SoundBank> m_Bank;
		std::unique_ptr<MusicDirector> m_Music;
		std::unique_ptr<Soundscape> m_Soundscape;
		Timbre::Snapshot m_Downed;
		Timbre::Snapshot m_Overlay;
		Timbre::Snapshot m_Danger;
		Timbre::Snapshot m_Chrono;
		Timbre::Snapshot m_ShadeMuffle;
		Timbre::Snapshot m_Plunge;
		std::shared_ptr<Timbre::Delay> m_Echo;
		float m_EchoWet = 0.0f;
		float m_PlungeTimer = -1.0f;
		float m_PlungeRelease = 0.0f;
		float m_SurfaceTimer = -1.0f;
		std::vector<Timbre::Voice> m_ChronoDrones;
		Timbre::Voice m_ChronoWind;
		Timbre::Voice m_ChronoSwell;
		float m_ChronoNear = 1.0f;
		bool m_ChronoOn = false;
		std::unordered_map<uint32_t, Tracked> m_Tracked;
		std::unordered_map<uint32_t, float> m_LastSwing;
		std::unordered_map<uint32_t, EclipseMark> m_Eclipses;
		std::set<std::pair<uint32_t, uint32_t>> m_FrameVolleys;
		std::vector<HitEvent> m_Hits;
		std::vector<HitEvent> m_PreviousHits;
		const GameClient* m_Client = nullptr;
		const Level* m_Level = nullptr;
		const Level* m_SceneLevel = nullptr;
		GameStatus m_Status;
		LocalPlayerState m_Local;
		Vec2 m_Focus;
		float m_Ground = 0.0f;
		uint32_t m_Self = 0;
		uint32_t m_AnnouncedBoss = 0;
		Random m_Random{ 0xA0D10u };
		float m_Time = 0.0f;
		float m_DeathAt = -1e9f;
		float m_RoundLostAt = -1e9f;
		Timbre::Voice m_RoundLostVoice;
		float m_MusicVolume = 1.0f;
		float m_EffectsVolume = 1.0f;
		float m_ReverbLevel = 0.0f;
		float m_ReverbDecay = 1.0f;
		float m_ReverbDamping = 0.5f;
		float m_ReverbPreDelay = 0.02f;
		float m_LastGrowl = -10.0f;
		float m_LastBossVoice = -10.0f;
		float m_NextThunder = 0.0f;
		float m_CrackCooldown = 0.0f;
		float m_ThunderCooldown = 0.0f;
		uint32_t m_FrameImpacts = 0;
		uint32_t m_Played = 0;
		bool m_Primed = false;
		bool m_Storm = false;
		bool m_Trace = false;
		bool m_Overlaid = false;
		bool m_StationOpen = false;
		bool m_PauseOpen = false;
		bool m_InMenu = false;
	};
}
