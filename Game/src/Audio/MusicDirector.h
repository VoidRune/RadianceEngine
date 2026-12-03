#pragma once
#include <TimbreAudio/AudioEngine.h>
#include <array>
#include <cstdint>
#include <random>
#include <span>

namespace Game
{
	enum class MusicMood : uint8_t
	{
		None,
		Menu,
		Hub,
		Horde,
		Arena,
		Count,
	};

	enum class MusicStinger : uint8_t
	{
		Victory,
		Defeat,
		Count,
	};

	class MusicDirector
	{
	public:
		MusicDirector(Timbre::AudioEngine& engine, Timbre::Bus bus);

		void SetMood(MusicMood mood);
		MusicMood GetMood() const { return m_Mood; }
		void PlayStinger(MusicStinger stinger);
		void Update(float dt);

	private:
		enum class Track : uint8_t
		{
			Cosmos,
			Cathedral,
			HubKatabasis,
			HubOldOnes,
			HubBalefire,
			HubLullaby,
			HubSolemn,
			RoundNightfall,
			RoundEncounter,
			RoundEmergent,
			RoundUprising,
			RoundBlackMirror,
			Count,
		};

		struct Playlist
		{
			std::span<const Track> Tracks;
			float GapMin = 0.0f;
			float GapMax = 0.0f;
		};

		static Playlist PlaylistFor(MusicMood mood);
		void StartTrack(float fadeIn, float delay);

		std::array<Timbre::Sound, size_t(Track::Count)> m_Tracks;
		std::array<Timbre::Sound, size_t(MusicStinger::Count)> m_Stingers;
		MusicMood m_Mood = MusicMood::None;
		size_t m_Position = 0;
		float m_TrackTime = 0.0f;
		float m_NextAt = 0.0f;
		Timbre::Voice m_Voice;
		Timbre::Voice m_StingerVoice;
		bool m_Suspended = false;
		bool m_PendingStart = false;
		std::minstd_rand m_Random{ std::random_device{}() };
	};
}
