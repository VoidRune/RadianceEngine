#include "MusicDirector.h"
#include <algorithm>
#include <limits>

namespace Game
{
	namespace
	{
		constexpr float CrossfadeOut = 3.0f;
		constexpr float CrossfadeIn = 3.5f;
		constexpr float AfterGapFadeIn = 0.5f;
		constexpr float MinimumPlaySeconds = 100.0f;

		struct TrackFile
		{
			const char* Path;
			bool Loop;
		};

		constexpr TrackFile TrackFiles[] = {
			{ "res/Audio/Music/Cosmos.ogg", true },
			{ "res/Audio/Music/Cathedral.ogg", true },
			{ "res/Audio/Music/HubKatabasis.ogg", false },
			{ "res/Audio/Music/HubOldOnes.ogg", false },
			{ "res/Audio/Music/HubBalefire.ogg", false },
			{ "res/Audio/Music/HubLullaby.ogg", false },
			{ "res/Audio/Music/HubSolemn.ogg", false },
			{ "res/Audio/Music/RoundNightfall.ogg", false },
			{ "res/Audio/Music/RoundEncounter.ogg", false },
			{ "res/Audio/Music/RoundEmergent.ogg", false },
			{ "res/Audio/Music/RoundUprising.ogg", false },
			{ "res/Audio/Music/RoundBlackMirror.ogg", true },
		};

		constexpr const char* StingerFiles[] = {
			"res/Audio/Music/Victory.ogg",
			"res/Audio/Music/Defeat.ogg",
		};
	}

	MusicDirector::MusicDirector(Timbre::AudioEngine& engine, Timbre::Bus bus)
	{
		static_assert(std::size(TrackFiles) == size_t(Track::Count));
		static_assert(std::size(StingerFiles) == size_t(MusicStinger::Count));
		Timbre::SoundDesc desc;
		desc.Mode = Timbre::LoadMode::Stream;
		desc.Bus = bus;
		desc.Priority = 255;
		for (size_t i = 0; i < m_Tracks.size(); i++)
		{
			desc.Looping = TrackFiles[i].Loop;
			m_Tracks[i] = engine.LoadSound(TrackFiles[i].Path, desc);
		}
		for (size_t i = 0; i < m_Stingers.size(); i++)
		{
			desc.Looping = false;
			m_Stingers[i] = engine.LoadSound(StingerFiles[i], desc);
		}
	}

	MusicDirector::Playlist MusicDirector::PlaylistFor(MusicMood mood)
	{
		static constexpr Track Menu[] = { Track::Cosmos, Track::Cathedral };
		static constexpr Track Hub[] = { Track::HubKatabasis, Track::HubBalefire, Track::HubSolemn, Track::HubOldOnes, Track::HubLullaby };
		static constexpr Track Round[] = { Track::RoundNightfall, Track::RoundEncounter, Track::RoundBlackMirror, Track::RoundEmergent, Track::RoundUprising };
		switch (mood)
		{
		case MusicMood::Menu:
			return { Menu };
		case MusicMood::Hub:
			return { Hub, 40.0f, 100.0f };
		case MusicMood::Horde:
		case MusicMood::Arena:
			return { Round };
		default:
			return {};
		}
	}

	void MusicDirector::SetMood(MusicMood mood)
	{
		if (mood == m_Mood)
			return;
		m_Mood = mood;
		const Playlist playlist = PlaylistFor(mood);
		m_Position = playlist.Tracks.empty() ? 0 : m_Random() % playlist.Tracks.size();
		m_Voice.Stop(CrossfadeOut);
		m_Voice = {};
		m_PendingStart = m_Suspended && mood != MusicMood::None;
		if (!m_Suspended && mood != MusicMood::None)
			StartTrack(CrossfadeIn, 0.6f);
	}

	void MusicDirector::StartTrack(float fadeIn, float delay)
	{
		m_TrackTime = 0.0f;
		m_PendingStart = false;
		m_NextAt = std::numeric_limits<float>::max();
		const Playlist playlist = PlaylistFor(m_Mood);
		if (playlist.Tracks.empty())
			return;
		const Track track = playlist.Tracks[m_Position % playlist.Tracks.size()];
		Timbre::Sound& sound = m_Tracks[size_t(track)];
		m_Voice = sound.Play({ .FadeIn = fadeIn, .Delay = delay });
		if (playlist.Tracks.size() < 2)
			return;
		const float duration = sound.GetDuration();
		if (TrackFiles[size_t(track)].Loop)
		{
			m_NextAt = std::max(MinimumPlaySeconds, 2.0f * duration);
			return;
		}
		const float gap = std::uniform_real_distribution<float>(playlist.GapMin, playlist.GapMax)(m_Random);
		m_NextAt = delay + (gap > 0.0f ? duration + gap : std::max(duration - CrossfadeOut, 1.0f));
	}

	void MusicDirector::PlayStinger(MusicStinger stinger)
	{
		m_StingerVoice.Stop(0.5f);
		if (!m_Suspended)
			m_Voice.SetPaused(true, 1.0f);
		m_Suspended = true;
		m_StingerVoice = m_Stingers[size_t(stinger)].Play({ .Delay = 0.4f });
	}

	void MusicDirector::Update(float dt)
	{
		if (m_Suspended)
		{
			if (m_StingerVoice.IsPlaying())
				return;
			m_Suspended = false;
			if (m_PendingStart || !m_Voice.IsPlaying())
				StartTrack(CrossfadeIn, 0.3f);
			else
				m_Voice.SetPaused(false, 2.5f);
			return;
		}

		m_TrackTime += dt;
		if (m_TrackTime < m_NextAt)
			return;
		const bool gap = PlaylistFor(m_Mood).GapMax > 0.0f;
		m_Voice.Stop(CrossfadeOut);
		m_Position++;
		StartTrack(gap ? AfterGapFadeIn : CrossfadeIn, gap ? 0.0f : 1.0f);
	}
}
