#include "GameClient.h"
#include "GameShared/Content/PropLibrary.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/World/Collision.h"
#include <RadianceEngine/Core/Log.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace Game
{
	namespace
	{
		constexpr size_t MaxSnapshots = 64;
		constexpr size_t MaxPendingInputs = 256;
		constexpr float MaxTicksPerUpdate = 8.0f;
		constexpr float CorrectionHalfLife = 0.06f;
		constexpr float TeleportDistance = 3.0f;
		constexpr float WarpDistance = 6.0f;
		constexpr float CorrectionThreshold = 1e-4f;
		constexpr double MinDelayMargin = 0.2;
		constexpr double StartDelayMargin = 1.5;
		constexpr double DelayGrowStep = 0.5;
		constexpr float DelayGrowCooldown = 0.5f;
		constexpr float DelayStableSeconds = 3.0f;
		constexpr double DelayRelaxRate = 0.5;
		constexpr double MaxExtrapolationTicks = 2.0;
		constexpr uint32_t MaxBodyLeadTicks = 8;
		constexpr double MaxProjectileLeadSeconds = 0.35;
		constexpr uint32_t PredictedEffectNetIdBase = GameClient::PredictedNetIdBase + 0x100000u;
		constexpr uint32_t PredictedImpactNetIdBase = GameClient::PredictedNetIdBase + 0x200000u;
	}

	bool GameClient::Connect(const std::string& address, const CharacterProfile& profile)
	{
		Reset({});
		m_Profile = profile;
		if (!m_Net.Connect(address, DefaultPort))
		{
			m_DisconnectReason = "\"" + address + "\" is not a valid address";
			return false;
		}
		m_State = ClientState::Connecting;
		return true;
	}

	bool GameClient::ConnectRelay(uint64_t host, const CharacterProfile& profile)
	{
		Reset({});
		m_Profile = profile;
		if (!m_Net.ConnectRelay(host))
		{
			m_DisconnectReason = "Can't reach the host through Steam";
			return false;
		}
		m_Relayed = true;
		m_State = ClientState::Connecting;
		return true;
	}

	void GameClient::ConnectLocal(ConnectionId connection, const CharacterProfile& profile)
	{
		Reset({});
		m_Profile = profile;
		m_Local = true;
		m_State = ClientState::Connecting;
		m_Net.ConnectLocal(connection);
	}

	void GameClient::Disconnect()
	{
		m_Net.Disconnect("Left the game");
		Reset("Left the game");
	}

	void GameClient::Reset(std::string reason)
	{
		m_State = ClientState::Disconnected;
		m_Local = false;
		m_Relayed = false;
		m_TickLocked = false;
		m_HasViewAim = false;
		m_DisconnectReason = std::move(reason);
		m_Welcome = {};
		m_Session = {};
		m_Notices.clear();
		m_Kills.clear();
		m_Level.reset();
		m_Players.clear();
		m_LocalPlayer = {};
		m_StarvedFrames = 0;
		m_Accumulator = 0.0f;
		m_InputSequence = 0;
		m_Corrections = 0;
		m_LastCorrection = 0.0f;
		ResetView();
	}

	void GameClient::ResetView()
	{
		m_Status = {};
		m_Chess = {};
		m_ChessVersion++;
		m_PendingHits.clear();
		m_NewHits.clear();
		m_Orbs.clear();
		m_Snapshots.clear();
		m_Decoder.Reset();
		m_Entities.clear();
		m_View.clear();
		m_ClockStarted = false;
		m_RenderTick = 0.0;
		m_PresentTick = 0.0;
		m_StableTime = 0.0f;
		m_GrowCooldown = 0.0f;
		m_Starved = false;
		m_SnapshotAge = 0.0f;
		m_PendingInputs.clear();
		m_HasPrediction = false;
		m_PredictedMotion = {};
		m_PreviousMotion = {};
		m_PredictedState = {};
		m_CorrectionOffset = {};
		m_PredictedProjectiles.clear();
		m_PredictedEffects.clear();
		m_PredictedTagCount = 0;
	}

	void GameClient::OnTravel(const ServerTravel& travel)
	{
		ResetView();
		m_Welcome.PlayerNetId = travel.PlayerNetId;
		m_Session = travel.Session;
		m_Recap.reset();
		m_Status.Mode = m_Session.Mode;
		m_Status.Map = m_Session.Map;
		m_Level = std::make_unique<Level>(BuildLevel(m_Session.Map, m_Session.MapSeed));
		m_InterpolationDelay = double(m_Welcome.SnapshotInterval) + StartDelayMargin;
		m_Travels++;
		RDN_LOG("Travelled to {} (map seed {})", GetMapDef(m_Session.Map).Name, m_Session.MapSeed);
	}

	void GameClient::Update(float dt, const InputSampler& sampleInput)
	{
		m_EmoteAge += dt;
		Predict(dt, sampleInput);
		Receive(dt);
	}

	void GameClient::Predict(float dt, const InputSampler& sampleInput)
	{
		if (m_State != ClientState::InGame)
			return;
		const float step = GetTickSeconds();
		m_Accumulator = std::min(m_Accumulator + dt, step * MaxTicksPerUpdate);
		while (m_Accumulator >= step)
		{
			m_Accumulator -= step;
			PredictTick(sampleInput ? sampleInput() : PlayerInput{});
		}
	}

	void GameClient::Receive(float dt)
	{
		m_Events.clear();
		m_Messages.clear();
		m_NewHits.clear();
		m_Net.Poll(m_Events, m_Messages);
		for (const NetEvent& event : m_Events)
			HandleEvent(event);
		for (const NetMessage& message : m_Messages)
		{
			HandleMessage(message);
			if (m_State == ClientState::Disconnected)
				return;
		}
		if (m_State != ClientState::InGame)
			return;

		m_SnapshotAge += dt;
		m_CorrectionOffset *= std::exp2(-dt / CorrectionHalfLife);
		AdvanceClock(dt);
		ReleaseHits();
		Interpolate();
		ComposeView(m_Accumulator / GetTickSeconds());
	}

	void GameClient::StartBrawl(MapKind map, const MatchRules& rules)
	{
		if (m_State == ClientState::InGame)
			Send(ClientAction{ .Action = ActionType::StartMatch, .Value = uint16_t(GameMode::Brawl), .Target = uint16_t(map), .Rules = rules }, SendMode::Reliable);
	}

	void GameClient::StartShardfall(const RunRules& rules)
	{
		if (m_State == ClientState::InGame)
			Send(PackRunRules(rules), SendMode::Reliable);
	}

	void GameClient::JoinMatch()
	{
		SendAction(ActionType::JoinMatch, 0);
	}

	bool GameClient::IsSpectating() const
	{
		const PlayerInfo* self = FindPlayer(m_Welcome.PlayerId);
		return self && self->Spectator && m_Session.Mode == GameMode::Brawl;
	}

	void GameClient::PickBrawlSpell(uint32_t slot, AbilityId spell)
	{
		SendAction(ActionType::BrawlSpell, slot, uint32_t(spell));
	}

	void GameClient::PreferSpell(uint32_t slot, AbilityId spell)
	{
		if (!ChooseSpell(m_Profile.Basic, m_Profile.Spells, slot, spell))
			return;
		m_SpellsVersion++;
		PickBrawlSpell(slot, spell);
	}

	bool GameClient::SetPath(uint8_t preset, PathMask mask)
	{
		if (preset >= PathPresets || !PathValid(mask, GetPathPoints()))
			return false;
		if (preset == m_Profile.PathPreset && mask == m_Profile.Paths[preset])
			return true;
		m_Profile.PathPreset = preset;
		m_Profile.Paths[preset] = mask;
		m_FeatsVersion++;
		if (m_State == ClientState::InGame)
			SendAction(ActionType::SetPath, 0, 0, mask);
		return true;
	}

	void GameClient::SetCosmetics(Cosmetics style)
	{
		style = SanitizeCosmetics(style);
		if (style == m_Profile.Style)
			return;
		m_Profile.Style = style;
		m_StyleVersion++;
		SendAction(ActionType::SetCosmetics, PackCosmetics(style));
	}

	void GameClient::SendPreferredSpells()
	{
		PickBrawlSpell(0, m_Profile.Basic);
		for (uint32_t slot = 0; slot < m_Profile.Spells.size(); slot++)
			PickBrawlSpell(slot, m_Profile.Spells[slot]);
	}

	void GameClient::ChooseCard(uint32_t choice)
	{
		SendAction(ActionType::BrawlCard, choice);
	}

	void GameClient::SetBrawlReady(bool ready)
	{
		SendAction(ActionType::BrawlReady, ready ? 1u : 0u);
	}

	void GameClient::VoteRematch(bool rematch)
	{
		SendAction(ActionType::Rematch, rematch ? 1u : 0u);
	}

	void GameClient::PlayEmote(Emote emote)
	{
		if (!m_HasPrediction || !m_PredictedState.Alive || m_PredictedState.IsCasting())
			return;
		m_Emote = PackEmote(emote, ++m_EmoteSequence);
		m_EmoteOrigin = m_PredictedMotion.Position;
		m_EmoteFacing = m_HasViewAim ? m_ViewAim : m_PredictedMotion.Facing;
		m_EmoteAge = 0.0f;
		SendAction(ActionType::Emote, uint32_t(emote));
	}

	void GameClient::PickRunCard(uint32_t choice)
	{
		SendAction(ActionType::RunPick, choice);
	}

	void GameClient::RerollRunCards()
	{
		SendAction(ActionType::RunReroll, 0);
	}

	void GameClient::BanishRunCard(uint32_t choice)
	{
		SendAction(ActionType::RunBanish, choice);
	}

	void GameClient::SkipRunCards()
	{
		SendAction(ActionType::RunSkip, 0);
	}

	void GameClient::PauseRun(bool paused)
	{
		SendAction(ActionType::RunPause, paused ? 1u : 0u);
	}

	void GameClient::BuyRunItem(uint32_t slot)
	{
		SendAction(ActionType::RunBuy, slot);
	}

	void GameClient::SellBoon(BoonId boon)
	{
		SendAction(ActionType::RunSellBoon, uint32_t(boon));
	}

	void GameClient::SwapRunSpells(uint32_t from, uint32_t to)
	{
		SendAction(ActionType::RunSwapSpells, from, to);
	}

	void GameClient::UseShrine(uint32_t choice)
	{
		SendAction(ActionType::RunShrine, choice);
	}

	void GameClient::EnterDoor(uint32_t slot)
	{
		SendAction(ActionType::RunDoor, slot);
	}

	void GameClient::SocketRune(RuneId rune, uint32_t slot, uint32_t socket)
	{
		SendAction(ActionType::RunSocket, uint32_t(rune), (slot << 8) | socket);
	}

	void GameClient::UnsocketRune(RuneId rune)
	{
		SendAction(ActionType::RunUnsocket, uint32_t(rune));
	}

	void GameClient::Spectate(int32_t direction)
	{
		SendAction(ActionType::Spectate, uint16_t(int16_t(direction)));
	}

	uint8_t GameClient::GetTeam(uint32_t playerId) const
	{
		const PlayerInfo* player = FindPlayer(playerId);
		return player ? player->Team : NoTeam;
	}

	bool GameClient::IsHostile(const EntityState& entity) const
	{
		if (!IsPvpMode(m_Session.Mode) || entity.Kind != EntityKind::Player || entity.Owner == m_Welcome.PlayerId || entity.Has(EntityFlags::Dead))
			return false;
		if (m_Session.Mode == GameMode::Brawl)
		{
			const BrawlPhase phase = m_Status.Brawl.Phase;
			const uint8_t team = m_Session.Rules.Teams >= 2 ? GetTeam(m_Welcome.PlayerId) : NoTeam;
			return m_Status.Match != MatchPhase::Ended && (phase == BrawlPhase::Draft || phase == BrawlPhase::Pick || phase == BrawlPhase::Fight) && (team == NoTeam || team != GetTeam(entity.Owner));
		}
		if (m_Status.Match != MatchPhase::Fight)
			return false;
		const uint8_t team = GetTeam(m_Welcome.PlayerId);
		return !m_Session.Rules.Teams || team == NoTeam || team != GetTeam(entity.Owner);
	}

	bool GameClient::IsRivalAshling(const EntityState& entity) const
	{
		if (entity.Kind != EntityKind::Ashling || entity.Has(EntityFlags::Dead))
			return false;
		EntityState owner = entity;
		owner.Kind = EntityKind::Player;
		return IsHostile(owner);
	}

	void GameClient::ReturnToHub()
	{
		SendAction(ActionType::ReturnToHub, 0);
	}

	void GameClient::MakeWish()
	{
		SendAction(ActionType::Wish, 0);
	}

	void GameClient::PlayChess(Chess::Command command, uint32_t argument)
	{
		SendAction(ActionType::Chess, uint32_t(command), argument, m_Chess.Revision);
	}

	void GameClient::Earn(Honor honor)
	{
		const uint8_t bit = HonorBit(honor);
		if ((m_Profile.Honors & bit) != 0)
			return;
		m_Profile.Honors |= bit;
		m_FeatsVersion++;
		SendAction(ActionType::SetHonors, m_Profile.Honors);
		Achieve(HonorAchievements[size_t(honor)]);
	}

	void GameClient::Achieve(Achievement id, uint32_t detail)
	{
		if (id == Achievement::Scholar)
		{
			const uint32_t learned = m_Profile.Scholar | (detail & FullSpellPool);
			if (learned != m_Profile.Scholar)
			{
				m_Profile.Scholar = learned;
				m_FeatsVersion++;
			}
			if (learned != FullSpellPool)
				return;
		}
		const AchievementMask bit = AchievementBit(id);
		if ((m_Profile.Achievements & bit) != 0)
			return;
		m_Profile.Achievements |= bit;
		m_FeatsVersion++;
		m_Achieved.push_back(id);
	}

	void GameClient::AdoptAchievements(AchievementMask mask)
	{
		mask &= AllAchievements;
		if ((m_Profile.Achievements | mask) == m_Profile.Achievements)
			return;
		m_Profile.Achievements |= mask;
		m_FeatsVersion++;
	}

	void GameClient::FinishTutorial()
	{
		if (m_Profile.Tutorial)
			return;
		m_Profile.Tutorial = true;
		m_FeatsVersion++;
	}

	void GameClient::TrackFeats(const LocalPlayerState& local)
	{
		if (!local.Valid || !m_Level || m_Session.Mode != GameMode::Hub)
			return;
		if (local.State.IsFalling() && m_LocalPlayer.Valid && !m_LocalPlayer.State.IsFalling())
		{
			m_Profile.Falls++;
			m_FeatsVersion++;
			if (m_Profile.Falls >= SkydiverFalls)
				Earn(Honor::Skydiver);
		}
		const std::vector<Constellation>& stars = m_Level->Constellations;
		uint64_t lit = m_Profile.Starlit;
		bool complete = !stars.empty();
		for (size_t i = 0; i < stars.size() && i < 16; i++)
		{
			const uint64_t bit = uint64_t(1) << size_t(stars[i].Spell);
			if ((local.Starlit >> i) & 1u)
				lit |= bit;
			complete &= (lit & bit) != 0;
		}
		if (lit != m_Profile.Starlit)
		{
			m_Profile.Starlit = lit;
			m_FeatsVersion++;
		}
		if (complete)
			Earn(Honor::Stargazer);
		const Landmark* islet = m_Level->FindLandmark(LandmarkKind::CatIslet);
		if (islet && !local.State.IsFalling() && LengthSquared(local.Motion.Position - islet->Position) <= islet->Radius * islet->Radius)
			Earn(Honor::Faithful);
	}

	void GameClient::SendAction(ActionType action, uint32_t value, uint32_t target, uint32_t extra)
	{
		if (m_State == ClientState::InGame)
			Send(ClientAction{ .Action = action, .Value = uint16_t(std::min(value, 0xFFFFu)), .Target = uint16_t(std::min(target, 0xFFFFu)), .Extra = extra }, SendMode::Reliable);
	}

	void GameClient::ReleaseHits()
	{
		while (!m_PendingHits.empty() && double(m_PendingHits.front().Tick) <= m_RenderTick + 1.0)
		{
			const HitEvent& hit = m_PendingHits.front().Hit;
			const EntityState* target = hit.Attacker != NoPlayer && hit.OnPlayer ? FindEntity(hit.Target) : nullptr;
			if (!target || target->Kind != EntityKind::Player || target->Owner != hit.Attacker)
				m_NewHits.push_back(hit);
			m_PendingHits.pop_front();
		}
		while (m_PendingHits.size() > 512)
			m_PendingHits.pop_front();
	}

	const EntityState* GameClient::FindEntity(uint32_t netId) const
	{
		const auto it = std::find_if(m_View.begin(), m_View.end(), [&](const EntityState& entity) { return entity.NetId == netId; });
		return it != m_View.end() ? &*it : nullptr;
	}

	const PlayerInfo* GameClient::FindPlayer(uint32_t playerId) const
	{
		const auto it = std::find_if(m_Players.begin(), m_Players.end(), [&](const PlayerInfo& player) { return player.PlayerId == playerId; });
		return it != m_Players.end() ? &*it : nullptr;
	}

	void GameClient::HandleEvent(const NetEvent& event)
	{
		if (event.Type == NetEventType::Connected)
		{
			m_State = ClientState::Joining;
			Send(ClientHello{ .Name = m_Profile.Name, .Honors = m_Profile.Honors, .Style = m_Profile.Style, .Basic = m_Profile.Basic, .Spells = m_Profile.Spells, .Path = PathValid(GetPath(), GetPathPoints()) ? GetPath() : 0 }, SendMode::Reliable);
			return;
		}
		std::string reason = m_DisconnectReason.empty() ? event.Reason : m_DisconnectReason;
		if (m_DisconnectReason.empty() && event.TimedOut)
			reason = m_State == ClientState::InGame ? "Lost the connection to the server" : m_Relayed ? "The host didn't answer through Steam" : "The server didn't answer. Check the address, and that the host's UDP port is open";
		Reset(reason);
	}

	void GameClient::HandleMessage(const NetMessage& message)
	{
		const std::optional<MessageType> type = PeekType(message.Data);
		if (!type)
			return;
		switch (*type)
		{
		case MessageType::ServerWelcome:
			if (ServerWelcome welcome; m_State == ClientState::Joining && Decode(message.Data, welcome))
			{
				if (welcome.PropHash != GetPropLibraryHash())
				{
					const std::string reason = "The host's prop definitions (res/Data/Props.json) don't match yours";
					m_Net.Disconnect(reason.c_str());
					Reset(reason);
					return;
				}
				m_Welcome = welcome;
				m_Session = welcome.Session;
				m_Status.Mode = m_Session.Mode;
				m_Status.Map = m_Session.Map;
				m_Level = std::make_unique<Level>(BuildLevel(m_Session.Map, m_Session.MapSeed));
				m_LocalPlayer.Traits = MakeBrawlTraits({ .Basic = m_Profile.Basic, .Spells = m_Profile.Spells });
				m_InterpolationDelay = double(welcome.SnapshotInterval) + StartDelayMargin;
				m_State = ClientState::InGame;
				RDN_LOG("Joined as player {} in {} ({} Hz, a snapshot every {} ticks, map seed {})", welcome.PlayerId + 1, GetMapDef(m_Session.Map).Name, welcome.TickRate, welcome.SnapshotInterval, m_Session.MapSeed);
			}
			break;
		case MessageType::ServerRunRecap:
			if (ServerRunRecap recap; m_State == ClientState::InGame && Decode(message.Data, recap))
			{
				if (!m_Recap && recap.Victory && m_Session.Run.Master != MasterId::None)
				{
					m_Profile.MasterWins++;
					m_FeatsVersion++;
				}
				m_Recap = std::move(recap);
			}
			break;
		case MessageType::ServerTravel:
			if (ServerTravel travel; m_State == ClientState::InGame && Decode(message.Data, travel))
				OnTravel(travel);
			break;
		case MessageType::ServerChess:
			if (ServerChess chess; m_State == ClientState::InGame && Decode(message.Data, chess))
			{
				m_Chess.Revision = chess.Revision;
				m_Chess.Seats = chess.Seats;
				m_Chess.Result = chess.Result;
				m_Chess.Winner = chess.Winner;
				m_Chess.DrawOffer = chess.DrawOffer;
				m_Chess.Moves = std::move(chess.Moves);
				Chess::Rebuild(m_Chess);
				m_ChessVersion++;
			}
			break;
		case MessageType::ServerNotice:
			if (ServerNotice notice; m_State == ClientState::InGame && Decode(message.Data, notice))
			{
				m_Notices.push_back(std::move(notice));
				if (m_Notices.size() > 16)
					m_Notices.erase(m_Notices.begin());
			}
			break;
		case MessageType::ServerAchievement:
			if (ServerAchievement achievement; m_State == ClientState::InGame && Decode(message.Data, achievement))
				Achieve(achievement.Id, achievement.Detail);
			break;
		case MessageType::ServerKillFeed:
			if (ServerKillFeed feed; m_State == ClientState::InGame && Decode(message.Data, feed))
			{
				m_Kills.insert(m_Kills.end(), feed.Kills.begin(), feed.Kills.end());
				if (m_Kills.size() > 32)
					m_Kills.erase(m_Kills.begin(), m_Kills.end() - 32);
			}
			break;
		case MessageType::ServerReject:
			if (ServerReject reject; Decode(message.Data, reject))
			{
				RDN_LOG_WARNING("The server rejected us: {}", reject.Reason);
				m_Net.Disconnect(reject.Reason.c_str());
				Reset(reject.Reason);
			}
			break;
		case MessageType::ServerPlayerList:
			if (ServerPlayerList list; Decode(message.Data, list))
				m_Players = std::move(list.Players);
			break;
		case MessageType::ServerSnapshot:
			if (ServerSnapshot snapshot; m_State == ClientState::InGame && m_Decoder.Decode(message.Data, snapshot))
				OnSnapshot(std::move(snapshot));
			break;
		default:
			break;
		}
	}

	void GameClient::OnSnapshot(ServerSnapshot&& snapshot)
	{
		if (snapshot.Epoch != m_Session.Epoch || (!m_Snapshots.empty() && snapshot.Tick <= m_Snapshots.back().Tick))
			return;
		TrackFeats(snapshot.LocalPlayer);
		m_SnapshotAge = 0.0f;
		std::sort(snapshot.Entities.begin(), snapshot.Entities.end(), [](const EntityState& a, const EntityState& b) { return a.NetId < b.NetId; });
		for (const HitEvent& hit : snapshot.Hits)
			m_PendingHits.push_back({ snapshot.Tick, hit });
		m_Status = snapshot.Status;
		m_Orbs = snapshot.Orbs;
		m_Snapshots.push_back(std::move(snapshot));
		while (m_Snapshots.size() > MaxSnapshots)
			m_Snapshots.pop_front();
		Reconcile(m_Snapshots.back());
	}

	void GameClient::Reconcile(const ServerSnapshot& snapshot)
	{
		const PlayerTraits knownTraits = m_LocalPlayer.Traits;
		m_LocalPlayer = snapshot.LocalPlayer;
		if (!m_LocalPlayer.Valid)
			m_LocalPlayer.Traits = knownTraits;
		while (!m_PendingInputs.empty() && m_PendingInputs.front().Sequence <= snapshot.LastProcessedInput)
			m_PendingInputs.pop_front();
		if (const ArenaState arena = ArenaFor(uint32_t(m_PendingInputs.size())); arena.Field)
			SinkFallenProps(*m_Level, *arena.Field, arena.Clock);
		if (snapshot.Status.Mode == GameMode::Tutorial)
			m_Level->SetOpenSpans(OpenBridges(snapshot.Status.Shore));
		if (!m_LocalPlayer.Valid)
		{
			m_HasPrediction = false;
			return;
		}

		const PlayerTraits& traits = GetTraits();
		Transform motion = m_LocalPlayer.Motion;
		PlayerState state = m_LocalPlayer.State;
		uint32_t ahead = 0;
		for (const PlayerInput& input : m_PendingInputs)
		{
			if (IsRunPaused())
				break;
			CollectBodies(ahead, m_Bodies);
			AddRivalBodies(state, m_Bodies);
			if (const float chrono = GetChronoScale(GetPlayerId(), double(GetLatestTick()) + double(ahead)) * HorizonScale(motion.Position); chrono > 0.0f)
				SimulatePlayer(*m_Level, motion, state, traits, input, GetTickSeconds() * chrono, m_Bodies, ArenaFor(ahead));
			ahead++;
		}

		const Vec2 error = m_PredictedMotion.Position - motion.Position;
		const float errorLength = Length(error);
		if (!m_HasPrediction || errorLength > TeleportDistance)
		{
			m_CorrectionOffset = {};
			m_PreviousMotion = motion;
		}
		else if (errorLength > CorrectionThreshold)
		{
			m_CorrectionOffset += error;
			m_PreviousMotion.Position -= error;
			m_Corrections++;
			m_LastCorrection = errorLength;
		}
		m_PredictedMotion = motion;
		m_PredictedState = state;
		m_HasPrediction = true;
	}

	ArenaState GameClient::ArenaFor(uint32_t ticksAhead) const
	{
		if (!m_Level || m_Session.Mode != GameMode::Brawl)
			return {};
		const BrawlStatus& brawl = m_Status.Brawl;
		const float clock = GetArenaClock(double(GetLatestTick()) + double(ticksAhead));
		if (!m_Level->Skyborne)
			return { .Clock = clock, .Deadly = brawl.Phase == BrawlPhase::Fight, .Field = &brawl.Plan };
		return { &brawl.Plan, clock, brawl.Phase == BrawlPhase::Fight, &brawl.Plan };
	}

	float GameClient::GetArenaClock(double tick) const
	{
		const BrawlStatus& brawl = m_Status.Brawl;
		const bool running = brawl.Phase == BrawlPhase::Countdown || brawl.Phase == BrawlPhase::Fight || brawl.Phase == BrawlPhase::Over;
		return brawl.Clock + (running ? float(tick - double(GetLatestTick())) * GetTickSeconds() * m_Status.Chrono.WorldScale() : 0.0f);
	}

	ChronoStatus GameClient::GetChrono(double tick) const
	{
		if (!m_Status.Chrono.Active())
			return {};
		return { m_Status.Chrono.Clock + float(tick - double(GetLatestTick())) * GetTickSeconds(), m_Status.Chrono.Caster, m_Status.Chrono.Perks };
	}

	void GameClient::PredictTick(PlayerInput input)
	{
		const bool frozen = IsRunPaused();
		if (frozen)
		{
			input.Move = {};
			input.Buttons = 0;
			input.Interact = 0;
		}
		input.Sequence = ++m_InputSequence;
		input.AimDistance = QuantizeAimDistance(input.AimDistance);
		const double view = std::max(m_RenderTick, 0.0);
		input.ViewTick = uint32_t(view);
		input.ViewFraction = uint8_t(std::min(255.0, (view - std::floor(view)) * 256.0));
		m_PendingInputs.push_back(input);
		while (m_PendingInputs.size() > MaxPendingInputs)
			m_PendingInputs.pop_front();
		const size_t redundancy = std::min<size_t>(m_PendingInputs.size(), InputRedundancy);
		Send(ClientInput{ .Inputs = { m_PendingInputs.end() - ptrdiff_t(redundancy), m_PendingInputs.end() }, .Acked = m_Decoder.GetLatestTick() }, SendMode::Unreliable);

		const float dt = GetTickSeconds();
		m_PreviousMotion = m_PredictedMotion;
		const float chrono = GetChronoScale(GetPlayerId(), double(GetLatestTick()) + double(m_PendingInputs.size() - 1)) * (m_HasPrediction ? HorizonScale(m_PredictedMotion.Position) : 1.0f);
		if (m_HasPrediction && !frozen && chrono > 0.0f)
		{
			const PlayerTraits& traits = GetTraits();
			const uint32_t ahead = uint32_t(m_PendingInputs.size() - 1);
			CollectBodies(ahead, m_Bodies);
			AddRivalBodies(m_PredictedState, m_Bodies);
			const PlayerActions actions = SimulatePlayer(*m_Level, m_PredictedMotion, m_PredictedState, traits, input, dt * chrono, m_Bodies, ArenaFor(ahead));
			if (actions.Teleported())
			{
				m_PreviousMotion = m_PredictedMotion;
				m_Teleports++;
			}
			const Vec2 cursor = m_PredictedMotion.Position + FromAngle(input.Aim) * input.AimDistance;
			for (PredictedEffect& effect : m_PredictedEffects)
				if (effect.Pending && effect.Ability == AbilityId::EarthSpike)
					effect.Facing = AngleOf(SteerSpike(effect.Position, FromAngle(effect.Facing), cursor));
			const uint16_t tag = uint16_t(input.Sequence);
			for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			{
				if (actions.HasRecast(slot))
					PredictRecast(actions.RecastAbility, actions, tag, slot);
				if (actions.HasFollowUp(slot))
				{
					SkillTraits step = traits.Skills[slot];
					step.Ability = ComboStep(step.Ability, actions.FollowUpCharges);
					if (step.Ability == AbilityId::SwordCleave && HasCard(m_LocalPlayer.Brawl.Cards, CardId::HurledEdge))
						step.Ability = AbilityId::SwordThrow;
					PredictAbility(step, slot, tag, actions, traits);
				}
				if (actions.HasBarraged(slot))
					PredictRecast(AbilityId::EarthSpike, actions, tag, slot);
			}
			for (uint32_t slot = 0; slot < AbilitySlots; slot++)
				if (actions.HasReleased(slot))
					PredictAbility(traits.Skills[slot], slot, tag, actions, traits);
		}
		StepPredictedEffects(dt, GetChrono(double(GetLatestTick()) + double(m_PendingInputs.size() - 1)));
	}

	void GameClient::PredictRecast(AbilityId ability, const PlayerActions& actions, uint16_t recastTag, uint32_t slot)
	{
		if (ability == AbilityId::EarthSpike)
		{
			const SkillTraits& skill = GetTraits().Skills[slot];
			const size_t index = std::min<size_t>(size_t(std::max(int32_t(skill.Recasts) - int32_t(actions.BarrageCharges), 0)), std::size(BarrageAreas) - 1);
			const uint8_t scale = uint8_t(std::clamp(std::lround(GetTraits().AreaScale * skill.AreaScale * BarrageAreas[index] * 16.0f), 1l, 255l));
			m_PredictedEffects.push_back({ .Tag = recastTag, .Ability = ability, .Position = actions.BarragePoint, .Facing = AngleOf(actions.Direction), .Remaining = GetAbility(ability).EffectDuration, .Scale = scale });
			RememberTag(recastTag);
			return;
		}
		if (ability == AbilityId::GlacialNova)
		{
			const float life = GetAbility(AbilityId::GlacialEruption).EffectDuration;
			std::vector<PredictedEffect> eruptions;
			for (const PredictedEffect& field : m_PredictedEffects)
				if (field.Ability == AbilityId::GlacialNova)
					eruptions.push_back({ .Tag = field.Tag, .Index = 1, .Ability = AbilityId::GlacialEruption, .Position = field.Position, .Facing = field.Facing, .Remaining = life, .Scale = field.Scale });
			std::erase_if(m_PredictedEffects, [](const PredictedEffect& effect) { return effect.Ability == AbilityId::GlacialNova; });
			if (eruptions.empty())
			{
				const uint8_t scale = uint8_t(std::clamp(std::lround(GetTraits().AreaScale * GetTraits().Skills[slot].AreaScale * 16.0f), 1l, 255l));
				eruptions.push_back({ .Tag = recastTag, .Index = 1, .Ability = AbilityId::GlacialEruption, .Position = actions.RecastPoint, .Facing = AngleOf(actions.Direction), .Remaining = life, .Scale = scale });
				RememberTag(recastTag);
			}
			m_PredictedEffects.insert(m_PredictedEffects.end(), eruptions.begin(), eruptions.end());
			return;
		}
		if (ability == AbilityId::PurpleFireball)
		{
			for (const PredictedProjectile& ball : m_PredictedProjectiles)
				if (ball.Ability == AbilityId::PurpleFireball && !ball.Reflected)
					m_PredictedEffects.push_back({ .Tag = ball.Tag, .Index = ball.Index, .Ability = ball.Ability, .Position = ball.Position, .Facing = AngleOf(ball.Velocity), .Remaining = GetAbility(ball.Ability).EffectDuration, .Scale = ball.Blast, .Charge = ball.Charge });
			std::erase_if(m_PredictedProjectiles, [](const PredictedProjectile& ball) { return ball.Ability == AbilityId::PurpleFireball; });
		}
	}

	bool GameClient::HomesShots(uint32_t slot, AbilityId ability) const
	{
		if (m_Session.Mode != GameMode::Shardfall || (SpellForms(ability) & FormShots) == 0)
			return false;
		return HasRune(SlotRunes(m_LocalPlayer.Run, slot), RuneId::Homing) || StackOf(m_LocalPlayer.Run.Boons, BoonId::Seeker) > 0;
	}

	void GameClient::PredictAbility(const SkillTraits& skill, uint32_t slot, uint16_t tag, const PlayerActions& actions, const PlayerTraits& traits)
	{
		const AbilityDef& ability = GetAbility(skill.Ability);
		const Vec2 origin = m_PredictedMotion.Position;
		if (ability.Id == AbilityId::Chronobreak)
			return;
		const uint8_t scale = uint8_t(std::clamp(std::lround(traits.AreaScale * skill.AreaScale * 16.0f), 1l, 255l));
		switch (ability.Kind)
		{
		case AbilityKind::Projectile:
		{
			const CardMask cards = m_LocalPlayer.Brawl.Cards;
			if ((ability.Id == AbilityId::ObsidianBlades && (HasCard(cards, CardId::SeekerBlades) || HasCard(cards, CardId::GlassHalo) || HasCard(cards, CardId::BladeRecall))) || (ability.Id == AbilityId::ArcLightning && HasCard(cards, CardId::BallLightning)) || (ability.Id == AbilityId::FrostSpear && HasCard(cards, CardId::ShardVolley) && actions.Charge <= SpearVolleyTap) || HomesShots(slot, ability.Id))
				return;
			const float charge = IsCharged(skill) ? actions.Charge : 0.0f;
			const ProjectilePattern pattern = ShotPattern(ability, GetProjectilePattern(ability, uint8_t(traits.ExtraProjectiles + skill.ExtraProjectiles), uint8_t(traits.ExtraPierce + skill.ExtraPierce), traits.ProjectileSpeedScale), charge, traits.ProjectileSpeedScale);
			const ChargedShot shot = ChargedShotOf(ability, charge);
			const float blast = (ability.ImpactRadius > 0.0f ? shot.Blast / ability.ImpactRadius : 1.0f) * traits.AreaScale * skill.AreaScale;
			const float speed = ability.Id == AbilityId::DarkBolt && HasCard(cards, CardId::LingeringVoid) ? pattern.Speed * LingeringVoidSpeed : pattern.Speed;
			for (uint32_t i = 0; i < pattern.Count && i < 16; i++)
			{
				const Vec2 heading = ProjectileDirection(pattern, actions.Direction, i);
				const Vec2 start = origin + heading * ability.SpawnOffset;
				if (CastSegment(*m_Level, origin, start, Block::Projectiles) < 1.0f)
					continue;
				m_PredictedProjectiles.push_back({
					.Tag = tag,
					.Index = uint8_t(i),
					.Ability = ability.Id,
					.Position = start,
					.Previous = start,
					.Velocity = heading * speed,
					.Lifetime = (speed > 0.0f ? ChargedRange(ability, charge) / speed : 0.0f) * skill.RangeScale,
					.Radius = shot.Radius,
					.Pierce = uint8_t(pattern.Pierce + CardPierce(ability.Id, m_LocalPlayer.Brawl.Cards)),
					.Scale = uint8_t(std::clamp(std::lround(shot.Size * 16.0f), 1l, 255l)),
					.Blast = uint8_t(std::clamp(std::lround(blast * 16.0f), 1l, 255l)),
					.Charge = IsChargedShot(ability.Id) ? PackCharge(charge) : uint8_t(0),
					.Explodes = shot.Blast > 0.0f,
					.Floor = LaunchFloor(*m_Level, origin),
				});
			}
			break;
		}
		case AbilityKind::Ground:
		{
			if (ability.Id == AbilityId::EarthSpike)
			{
				const CardMask cards = m_LocalPlayer.Brawl.Cards;
				const float seconds = SpikeSeconds(cards, ability.EffectDuration);
				const uint8_t flags = SpikeFlags(cards);
				m_PredictedEffects.push_back({ .Tag = tag, .Ability = ability.Id, .Position = actions.CastPoint, .Facing = AngleOf(actions.CastAim), .Remaining = seconds, .Scale = scale, .Charge = flags });
				if (HasCard(cards, CardId::SpikeBloom))
				{
					const float area = traits.AreaScale * skill.AreaScale;
					const float facing = AngleOf(actions.CastAim);
					const uint8_t flankScale = uint8_t(std::clamp(std::lround(area * BloomArea * 16.0f), 1l, 255l));
					const ArenaState arena = ArenaFor(0);
					for (uint32_t side = 0; side < 2; side++)
					{
						const Vec2 position = BloomBase(actions.CastPoint, facing, area, side);
						if (IsSpellGround(*m_Level, arena, position))
							m_PredictedEffects.push_back({ .Tag = tag, .Index = uint8_t(1 + side), .Ability = ability.Id, .Position = position, .Facing = facing, .Remaining = BloomDelay, .Scale = flankScale, .Pending = true });
					}
				}
				break;
			}
			if (ability.Id == AbilityId::FrostRift)
			{
				const float area = float(scale) / 16.0f;
				const RiftShape shape = CardRift(origin, Normalize(actions.Direction), area, m_LocalPlayer.Brawl.Cards);
				m_PredictedEffects.push_back({ .Tag = tag, .Ability = ability.Id, .Position = origin, .Facing = AngleOf(actions.Direction), .Remaining = RiftSeconds(shape, m_LocalPlayer.Brawl.Cards), .Scale = scale, .Charge = RiftFooting(*m_Level, ArenaFor(0), shape) });
				break;
			}
			Vec2 target = GetGroundTarget(*m_Level, origin, actions.Direction, actions.AimDistance, ability.Range);
			if (ability.Id == AbilityId::Eclipse)
			{
				target = EclipseTarget(origin, target, actions.Direction);
				const float delay = EclipseSeconds(Length(target - origin));
				const float close = EclipseClose(Length(target - origin));
				m_PredictedEffects.push_back({ .Tag = tag, .Ability = ability.Id, .Position = target, .Facing = AngleOf(actions.Direction), .Remaining = delay + close, .Scale = scale, .Charge = PackLead(std::max(delay + close - ability.ImpactDelay, 0.0f)), .Pending = true, .Close = close });
				for (uint32_t i = 0; i < std::size(EclipseBlades); i++)
				{
					const AbilityDef& blade = GetAbility(EclipseBlades[i]);
					const EclipseArc arc = GetEclipseArc(origin, target, i == 0, blade.SpawnOffset);
					if (CastSegment(*m_Level, origin, arc.Start, Block::Projectiles) < 1.0f)
						continue;
					m_PredictedProjectiles.push_back({ .Tag = tag, .Index = uint8_t(i), .Ability = blade.Id, .Position = arc.Start, .Previous = arc.Start, .Velocity = arc.Velocity, .Turn = arc.Turn, .Lifetime = delay + EclipseOvershoot, .Radius = blade.ProjectileRadius, .Pierce = blade.Pierce, .Floor = LaunchFloor(*m_Level, origin) });
				}
				break;
			}
			if (ability.Id == AbilityId::Comet && HasCard(m_LocalPlayer.Brawl.Cards, CardId::MeteorShower))
				break;
			const float landing = ability.ImpactDelay * StrikePace(ability.Id, m_LocalPlayer.Brawl.Cards);
			m_PredictedEffects.push_back({ .Tag = tag, .Ability = ability.Id, .Position = target, .Facing = AngleOf(actions.Direction), .Remaining = landing, .Scale = scale, .Charge = PackLead(landing - ability.ImpactDelay), .Pending = true });
			break;
		}
		case AbilityKind::Melee:
		case AbilityKind::Nova:
		case AbilityKind::Heal:
		case AbilityKind::Dash:
		case AbilityKind::Summon:
			m_PredictedEffects.push_back({ .Tag = tag, .Ability = ability.Id, .Position = origin, .Facing = AngleOf(actions.Direction), .Remaining = ability.EffectDuration, .Scale = scale });
			break;
		}
		RememberTag(tag);
	}

	void GameClient::StepPredictedEffects(float tick, const ChronoStatus& chrono)
	{
		std::vector<BodyCircle> walls;
		if (!m_PredictedProjectiles.empty())
			CollectWalls(walls);
		for (PredictedProjectile& projectile : m_PredictedProjectiles)
		{
			projectile.Previous = projectile.Position;
			const float dt = tick * chrono.ShotScale(GetPlayerId()) * HorizonShotScale(HorizonScale(projectile.Position));
			if (dt <= 0.0f)
				continue;
			const Vec2 half = FromAngle(projectile.Turn * dt * 0.5f);
			projectile.Velocity = Rotate(projectile.Velocity, half);
			const Vec2 end = projectile.Position + projectile.Velocity * dt;
			projectile.Velocity = Rotate(projectile.Velocity, half);
			const float travel = std::min(CastSegment(*m_Level, projectile.Position, end, Block::Projectiles, &projectile.Floor), walls.empty() ? 1.0f : CastBodies(projectile.Position, end, projectile.Radius, walls));
			projectile.Position = Lerp(projectile.Position, end, travel);
			const bool clear = travel >= 1.0f;
			projectile.Lifetime -= dt;
			if (!clear)
				projectile.Lifetime = 0.0f;
			for (const EntityState& entity : m_Entities)
			{
				const EnemyDef* def = FindEnemyDef(entity.Kind);
				const bool dummy = entity.Kind == EntityKind::Dummy;
				const bool ashling = IsRivalAshling(entity);
				if ((!def && !dummy && !ashling && (!IsHostile(entity) || entity.Has(EntityFlags::Dashing))) || entity.Has(EntityFlags::Falling))
					continue;
				const float radius = def ? def->Radius * entity.GetScale() : dummy ? DummyRadius : ashling ? AshlingRadius : PlayerRadius;
				float parameter = 0.0f;
				const bool warded = entity.Warded();
				const bool guarded = !warded && entity.Guarding() && entity.NetId != projectile.LastHit && GuardContact(projectile.Previous, projectile.Position, entity.Position, entity.Facing, projectile.Radius, parameter);
				if (!guarded && (entity.NetId == projectile.LastHit || !SegmentTouchesCircle(projectile.Previous, projectile.Position, entity.Position, (warded ? std::max(radius, DiamondWardReach) : radius) + projectile.Radius, parameter)))
					continue;
				if (warded)
				{
					projectile.Position = Lerp(projectile.Previous, projectile.Position, parameter);
					projectile.Lifetime = 0.0f;
					projectile.Explodes = false;
					projectile.Reflected = true;
					break;
				}
				if (guarded)
				{
					projectile.Position = Lerp(projectile.Previous, projectile.Position, parameter);
					projectile.Lifetime = 0.0f;
					break;
				}
				if (projectile.Explodes)
				{
					projectile.Position = Lerp(projectile.Previous, projectile.Position, parameter);
					projectile.Lifetime = 0.0f;
					break;
				}
				if (projectile.Ability == AbilityId::FrostSpear && projectile.Charge == 255 && IsPinnable(entity.Kind) && !entity.Has(EntityFlags::Champion) && !entity.Has(EntityFlags::Stunned))
				{
					const Vec2 heading = Normalize(projectile.Velocity);
					if (const std::optional<Vec2> spot = PinSpot(*m_Level, ArenaFor(0), entity.Position, radius, heading))
					{
						projectile.Position = Lerp(projectile.Previous, projectile.Position, parameter);
						projectile.Lifetime = 0.0f;
						m_PredictedEffects.push_back({ .Tag = projectile.Tag, .Index = projectile.Index, .Ability = AbilityId::SpearPin, .Position = *spot, .Facing = AngleOf(heading), .Remaining = GetAbility(AbilityId::SpearPin).EffectDuration, .Scale = 16, .Charge = PackPin(Length(*spot - entity.Position)) });
						break;
					}
				}
				if (projectile.Pierce == 0)
				{
					projectile.Position = Lerp(projectile.Previous, projectile.Position, parameter);
					projectile.Lifetime = 0.0f;
					break;
				}
				projectile.Pierce--;
				projectile.LastHit = entity.NetId;
			}
			if (projectile.Lifetime <= 0.0f && projectile.Explodes)
				m_PredictedEffects.push_back({ .Tag = projectile.Tag, .Index = projectile.Index, .Ability = projectile.Ability, .Position = projectile.Position, .Facing = AngleOf(projectile.Velocity), .Remaining = GetAbility(projectile.Ability).EffectDuration, .Scale = projectile.Blast, .Charge = projectile.Charge });
		}
		std::erase_if(m_PredictedProjectiles, [](const PredictedProjectile& projectile) { return projectile.Lifetime <= 0.0f; });
		const auto shapeOf = [&](const PredictedEffect& effect) { return CardRift(effect.Position, FromAngle(effect.Facing), float(effect.Scale) / 16.0f, m_LocalPlayer.Brawl.Cards); };
		for (PredictedEffect& wave : m_PredictedEffects)
		{
			if (wave.Ability != AbilityId::FrostRift)
				continue;
			const float before = wave.Front;
			wave.Front += RiftSpeed * tick * chrono.ShotScale(GetPlayerId());
			for (PredictedEffect& standing : m_PredictedEffects)
				if (&standing != &wave && standing.Ability == AbilityId::FrostRift)
					standing.Charge &= uint8_t(~CrossedRows(shapeOf(wave), before, wave.Front, shapeOf(standing), standing.Front, standing.Charge));
		}
		for (PredictedEffect& effect : m_PredictedEffects)
		{
			effect.Remaining -= tick * chrono.ShotScale(GetPlayerId());
			if (effect.Pending && effect.Ability == AbilityId::Eclipse && !effect.Locked && effect.Remaining <= effect.Close)
			{
				effect.Locked = std::count_if(m_PredictedProjectiles.begin(), m_PredictedProjectiles.end(), [&](const PredictedProjectile& blade) { return blade.Tag == effect.Tag && CreditOf(blade.Ability) == AbilityId::Eclipse; }) == std::ptrdiff_t(std::size(EclipseBlades));
				if (effect.Locked)
					std::erase_if(m_PredictedProjectiles, [&](const PredictedProjectile& blade) { return blade.Tag == effect.Tag && CreditOf(blade.Ability) == AbilityId::Eclipse; });
				else
				{
					effect.Pending = false;
					effect.Remaining = 0.0f;
				}
			}
			if (effect.Pending && effect.Remaining <= 0.0f)
			{
				effect.Pending = false;
				effect.Remaining = GetAbility(effect.Ability).EffectDuration;
			}
		}
		std::erase_if(m_PredictedEffects, [](const PredictedEffect& effect) { return effect.Remaining <= 0.0f; });
	}

	void GameClient::RememberTag(uint16_t tag)
	{
		const size_t count = std::min<size_t>(m_PredictedTagCount, m_PredictedTags.size());
		if (count > 0 && m_PredictedTags[(m_PredictedTagCount - 1) % m_PredictedTags.size()] == tag)
			return;
		m_PredictedTags[m_PredictedTagCount++ % m_PredictedTags.size()] = tag;
	}

	bool GameClient::IsPredictedTag(uint16_t tag) const
	{
		const size_t count = std::min<size_t>(m_PredictedTagCount, m_PredictedTags.size());
		return tag != 0 && std::find(m_PredictedTags.begin(), m_PredictedTags.begin() + count, tag) != m_PredictedTags.begin() + count;
	}

	float GameClient::HorizonScale(Vec2 point) const
	{
		float scale = 1.0f;
		if (m_Snapshots.empty())
			return scale;
		for (const EntityState& entity : m_Snapshots.back().Entities)
		{
			if (entity.Kind != EntityKind::Player || entity.NetId == m_Welcome.PlayerNetId || entity.Poise == 0 || entity.Has(EntityFlags::Dead) || !IsHostile(entity))
				continue;
			if (const PlayerInfo* holder = FindPlayer(entity.Owner); holder && HasCard(holder->Cards, CardId::EventHorizon))
				scale = std::min(scale, HorizonTimeScale(Length(point - entity.Position), UnpackHorizon(entity.Poise)));
		}
		return scale;
	}

	void GameClient::AddRivalBodies(const PlayerState& state, std::vector<BodyCircle>& bodies) const
	{
		if (m_Snapshots.empty() || !InSwordCombo(state, GetTraits()))
			return;
		for (const EntityState& entity : m_Snapshots.back().Entities)
			if (entity.Kind == EntityKind::Player && entity.NetId != m_Welcome.PlayerNetId && !entity.Has(EntityFlags::Dead) && IsHostile(entity))
				bodies.push_back({ entity.Position, PlayerRadius });
	}

	void GameClient::CollectBodies(uint32_t ticksAhead, std::vector<BodyCircle>& bodies) const
	{
		bodies.clear();
		if (m_Snapshots.empty())
			return;
		const ServerSnapshot& latest = m_Snapshots.back();
		const ServerSnapshot* previous = m_Snapshots.size() >= 2 ? &m_Snapshots[m_Snapshots.size() - 2] : nullptr;
		const float lead = previous ? float(std::min(ticksAhead, MaxBodyLeadTicks)) / float(latest.Tick - previous->Tick) : 0.0f;
		for (const EntityState& entity : latest.Entities)
		{
			const EnemyDef* def = FindEnemyDef(entity.Kind);
			if (!def || entity.Health == 0 || (def->Boss && entity.Variant != 0))
				continue;
			Vec2 position = entity.Position;
			if (lead > 0.0f)
			{
				const auto before = std::lower_bound(previous->Entities.begin(), previous->Entities.end(), entity.NetId, [](const EntityState& state, uint32_t netId) { return state.NetId < netId; });
				if (before != previous->Entities.end() && before->NetId == entity.NetId && LengthSquared(entity.Position - before->Position) < WarpDistance * WarpDistance)
					position += (entity.Position - before->Position) * lead;
			}
			bodies.push_back({ position, def->Radius * (entity.Has(EntityFlags::Elite) ? EliteSize : 1.0f) });
		}
		std::vector<BodyCircle> walls;
		CollectWalls(walls);
		bodies.insert(bodies.end(), walls.begin(), walls.end());
		const uint8_t team = m_Session.Rules.Teams >= 2 ? GetTeam(m_Welcome.PlayerId) : NoTeam;
		for (const EntityState& entity : latest.Entities)
		{
			if (entity.Kind != EntityKind::Effect || entity.Owner == m_Welcome.PlayerId || entity.Owner == NoPlayer || (team != NoTeam && team == GetTeam(entity.Owner)))
				continue;
			if (entity.Variant == uint8_t(AbilityId::IcePrison))
				PrisonRing(entity.Position, GetAbility(AbilityId::GlacialEruption).Reach * entity.GetScale(), bodies);
			else if (const PlayerInfo* owner = entity.Variant == uint8_t(AbilityId::FrostRift) ? FindPlayer(entity.Owner) : nullptr; owner && HasCard(owner->Cards, CardId::GlacialWall))
				RiftWall(CardRift(entity.Position, FromAngle(entity.Facing), entity.GetScale(), owner->Cards), entity.Charge, 1e9f, bodies);
		}
	}

	void GameClient::CollectWalls(std::vector<BodyCircle>& walls) const
	{
		walls.clear();
		const float reach = GetAbility(AbilityId::EarthSpike).Reach;
		if (!m_Snapshots.empty())
			for (const EntityState& entity : m_Snapshots.back().Entities)
				if (entity.Kind == EntityKind::Effect && entity.Variant == uint8_t(AbilityId::EarthSpike) && (entity.Charge & SpikeWallFlag) != 0 && !entity.Has(EntityFlags::Pending))
					walls.push_back(SpikeWall(entity.Position, entity.Facing, entity.GetScale(), reach));
		for (const PredictedEffect& effect : m_PredictedEffects)
			if (effect.Ability == AbilityId::EarthSpike && (effect.Charge & SpikeWallFlag) != 0)
				walls.push_back(SpikeWall(effect.Position, effect.Facing, float(effect.Scale) / 16.0f, reach));
	}

	void GameClient::AdvanceClock(float dt)
	{
		if (m_Snapshots.empty())
			return;
		if (m_TickLocked && m_Welcome.SnapshotInterval == 1)
		{
			m_RenderTick = std::max(double(m_Snapshots.back().Tick) - 1.0 + double(m_Accumulator / GetTickSeconds()), double(m_Snapshots.front().Tick));
			m_InterpolationDelay = double(m_Snapshots.back().Tick) - m_RenderTick;
			m_ClockStarted = true;
			return;
		}
		const double interval = double(m_Welcome.SnapshotInterval);
		m_GrowCooldown = std::max(m_GrowCooldown - dt, 0.0f);
		if (m_Starved)
		{
			m_StableTime = 0.0f;
			if (m_GrowCooldown <= 0.0f)
			{
				m_InterpolationDelay = std::min(m_InterpolationDelay + DelayGrowStep, 3.0 * interval + 6.0);
				m_GrowCooldown = DelayGrowCooldown;
			}
		}
		else if ((m_StableTime += dt) > DelayStableSeconds)
			m_InterpolationDelay = std::max(interval + MinDelayMargin, m_InterpolationDelay - double(dt) * DelayRelaxRate);

		const double target = double(m_Snapshots.back().Tick) - m_InterpolationDelay;
		if (!m_ClockStarted || std::abs(target - m_RenderTick) > std::max(8.0 * interval, 12.0))
		{
			m_RenderTick = target;
			m_ClockStarted = true;
			return;
		}
		m_RenderTick += dt * double(m_Welcome.TickRate);
		m_RenderTick += (target - m_RenderTick) * std::min(1.0, double(dt) * 2.0);
	}

	void GameClient::Interpolate()
	{
		m_Entities.clear();
		m_Starved = false;
		if (m_Snapshots.empty())
			return;
		if (m_RenderTick <= double(m_Snapshots.front().Tick))
		{
			m_Entities = m_Snapshots.front().Entities;
			return;
		}
		const bool starved = m_RenderTick >= double(m_Snapshots.back().Tick);
		if (starved)
		{
			m_Starved = true;
			m_StarvedFrames++;
			if (m_Snapshots.size() < 2)
			{
				m_Entities = m_Snapshots.back().Entities;
				return;
			}
		}

		size_t next = starved ? m_Snapshots.size() - 1 : 1;
		while (double(m_Snapshots[next].Tick) <= m_RenderTick && !starved)
			next++;
		const ServerSnapshot& from = m_Snapshots[next - 1];
		const ServerSnapshot& to = m_Snapshots[next];
		const double renderTick = std::min(m_RenderTick, double(to.Tick) + MaxExtrapolationTicks);
		const float alpha = float((renderTick - double(from.Tick)) / double(to.Tick - from.Tick));

		size_t i = 0;
		for (const EntityState& target : to.Entities)
		{
			while (i < from.Entities.size() && from.Entities[i].NetId < target.NetId)
				i++;
			EntityState entity = target;
			if (i < from.Entities.size() && from.Entities[i].NetId == target.NetId && LengthSquared(target.Position - from.Entities[i].Position) < WarpDistance * WarpDistance)
			{
				entity.Position = Lerp(from.Entities[i].Position, target.Position, alpha);
				if (target.Kind == EntityKind::Projectile)
					entity.Ward = uint8_t(std::clamp(std::lround(std::lerp(float(from.Entities[i].Ward), float(target.Ward), alpha)), 0l, 255l));
				if (!starved)
					entity.Facing = LerpAngle(from.Entities[i].Facing, target.Facing, alpha);
			}
			m_Entities.push_back(entity);
		}
	}

	Vec2 GameClient::ExtrapolateProjectile(const EntityState& entity, double ticks) const
	{
		const AbilityDef& ability = GetAbility(AbilityId(std::min<uint32_t>(entity.Variant, uint32_t(AbilityId::Count) - 1)));
		const Vec2 end = entity.Position + FromAngle(entity.Facing) * (ability.ProjectileSpeed * float(ticks) * GetTickSeconds());
		return Lerp(entity.Position, end, CastSegment(*m_Level, entity.Position, end, Block::Projectiles));
	}

	void GameClient::ComposeView(float alpha)
	{
		m_View.clear();
		const uint32_t playerId = m_Welcome.PlayerId;
		m_PresentTick = double(GetLatestTick()) + double(m_PendingInputs.size()) - 1.0 + double(alpha);
		const double lead = std::clamp(m_PresentTick - m_RenderTick, 0.0, MaxProjectileLeadSeconds * double(m_Welcome.TickRate));
		for (const EntityState& entity : m_Entities)
		{
			if (m_HasPrediction && entity.NetId == m_Welcome.PlayerNetId)
				continue;
			if ((entity.Kind == EntityKind::Projectile || entity.Kind == EntityKind::Effect) && entity.Owner == playerId && IsPredictedTag(entity.Tag))
				continue;
			if (entity.Kind == EntityKind::Projectile && entity.Owner == NoPlayer)
			{
				EntityState leading = entity;
				leading.Position = ExtrapolateProjectile(entity, lead);
				leading.Ward = PackReach(UnpackReach(entity.Ward) - Length(leading.Position - entity.Position));
				m_View.push_back(leading);
				continue;
			}
			m_View.push_back(entity);
		}
		if (!m_HasPrediction)
			return;

		EntityState self;
		self.NetId = m_Welcome.PlayerNetId;
		self.Kind = EntityKind::Player;
		self.Position = Lerp(m_PreviousMotion.Position, m_PredictedMotion.Position, alpha) + m_CorrectionOffset;
		const bool held = GetChronoScale(GetPlayerId(), double(GetLatestTick()) + double(m_PendingInputs.size())) <= 0.0f;
		self.Facing = m_HasViewAim && m_PredictedState.Alive && !m_PredictedState.IsStunned() && !m_PredictedState.IsShaded() && !held ? m_ViewAim : m_PredictedMotion.Facing;
		self.Owner = playerId;
		self.Variant = uint8_t(AbilityId::Count);
		self.Health = m_LocalPlayer.MaxHealth > 0 ? uint8_t(std::clamp((m_LocalPlayer.Health * 255 + m_LocalPlayer.MaxHealth - 1) / m_LocalPlayer.MaxHealth, 0, 255)) : 255;
		if (!m_PredictedState.Alive)
			self.Flags |= uint16_t(EntityFlags::Dead);
		if (m_PredictedState.Invulnerable > 0.0f || m_PredictedState.IsDashing())
			self.Flags |= uint16_t(EntityFlags::Dashing);
		if (m_PredictedState.IsShaded())
			self.Flags |= uint32_t(EntityFlags::Shade) | (GetTraits().ShadeUnseen ? uint32_t(EntityFlags::Unseen) : 0u);
		if (m_PredictedState.Chill > 0.0f)
			self.Flags |= uint16_t(EntityFlags::Chilled);
		if (m_PredictedState.Stun > 0.0f)
			self.Flags |= uint16_t(EntityFlags::Stunned);
		if (m_PredictedState.Static > 0.0f)
			self.Flags |= uint16_t(EntityFlags::Static);
		if (m_PredictedState.Quake > 0.0f)
			self.Flags |= uint32_t(EntityFlags::Quaking);
		if (IsWarded(m_PredictedState))
		{
			self.Flags |= uint16_t(EntityFlags::Warded);
			self.Ward = PackGuard(m_PredictedState.WardLeft, WardDurability(GetTraits()));
		}
		if (m_PredictedState.WardShatter > 0.0f)
			self.Flags |= uint32_t(EntityFlags::WardShattered);
		if (LengthSquared(m_PredictedState.Push) > 36.0f)
			self.Flags |= uint16_t(EntityFlags::Flung);
		if (m_PredictedState.IsFalling())
			self.Flags |= uint16_t(m_PredictedState.Fall < FallSeconds ? EntityFlags::Falling : EntityFlags::Lifted);
		constexpr uint16_t ServerFlags = uint16_t(EntityFlags::Burning) | uint16_t(EntityFlags::Ignited) | uint16_t(EntityFlags::Marked) | uint16_t(EntityFlags::Barrier);
		if (const auto server = std::find_if(m_Entities.begin(), m_Entities.end(), [&](const EntityState& entity) { return entity.NetId == m_Welcome.PlayerNetId; }); server != m_Entities.end())
			self.Flags |= server->Flags & (ServerFlags | uint32_t(EntityFlags::BloodShield));
		if (GetTraits().WeaveStacks > 0 && m_PredictedState.Weave >= GetTraits().WeaveStacks)
			self.Flags |= uint32_t(EntityFlags::Archmage);
		if (!m_PredictedState.Alive || m_PredictedState.IsCasting() || m_PredictedState.IsStunned() || m_PredictedState.IsDashing() || !EmoteHolds(UnpackEmote(m_Emote), m_EmoteAge, Length(m_PredictedMotion.Position - m_EmoteOrigin)))
			m_Emote = 0;
		if (m_Emote != 0)
		{
			self.Variant = m_Emote;
			self.Facing = m_EmoteFacing;
		}
		if (m_PredictedState.CastSlot >= 0)
		{
			const SkillTraits& skill = GetTraits().Skills[size_t(m_PredictedState.CastSlot)];
			self.Flags |= uint16_t(EntityFlags::Attacking);
			self.Variant = uint8_t(ComboStepOf(m_PredictedState, GetTraits(), uint32_t(m_PredictedState.CastSlot)));
			if (IsCharged(skill))
				self.Charge = PackCharge(ChargePower(m_PredictedState, skill));
			if (IsGuard(skill))
				self.Charge = PackGuard(GuardLeft(m_PredictedState, GetTraits()), skill.Durability);
			if (AimsFromPoint(skill.Ability))
			{
				self.CastPoint = m_PredictedState.CastPoint;
				self.CastAim = AngleOf(m_PredictedState.CastAim);
			}
		}
		if (IsGuardBroken(m_PredictedState, GetTraits()))
			self.Flags |= uint32_t(EntityFlags::Shattered);
		m_View.push_back(self);

		for (const PredictedProjectile& projectile : m_PredictedProjectiles)
			m_View.push_back({ .NetId = PredictedNetIdBase + (uint32_t(projectile.Tag) << 4) + projectile.Index, .Kind = EntityKind::Projectile, .Position = Lerp(projectile.Previous, projectile.Position, alpha), .Facing = AngleOf(projectile.Velocity), .Owner = playerId, .Tag = projectile.Tag, .Variant = uint8_t(projectile.Ability), .Scale = projectile.Scale, .Charge = projectile.Charge,
				.Ward = projectile.Ability == AbilityId::FrostSpear ? PackReach(projectile.Lifetime * Length(projectile.Velocity) + (1.0f - alpha) * Length(projectile.Position - projectile.Previous)) : uint8_t(0) });
		for (const PredictedEffect& effect : m_PredictedEffects)
			m_View.push_back({ .NetId = (effect.Pending ? PredictedEffectNetIdBase : PredictedImpactNetIdBase) + (uint32_t(effect.Tag) << 4) + effect.Index, .Kind = EntityKind::Effect, .Position = effect.Position, .Facing = effect.Facing, .Owner = playerId, .Tag = effect.Tag, .Variant = uint8_t(effect.Ability), .Scale = effect.Scale, .Flags = uint16_t(effect.Pending ? uint16_t(EntityFlags::Pending) : 0), .Charge = effect.Charge });
	}
}
