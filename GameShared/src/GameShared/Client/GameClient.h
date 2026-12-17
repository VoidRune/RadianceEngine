#pragma once
#include "GameShared/Content/Definitions.h"
#include "GameShared/Content/Hub.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Net/Protocol.h"
#include "GameShared/Net/SnapshotCodec.h"
#include "GameShared/Net/Transport.h"
#include "GameShared/Save/CharacterProfile.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/World/Level.h"
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Game
{
	enum class ClientState
	{
		Disconnected,
		Connecting,
		Joining,
		InGame,
	};

	using InputSampler = std::function<PlayerInput()>;

	class GameClient
	{
	public:
		static constexpr uint32_t PredictedNetIdBase = 0x80000000u;

		bool Connect(const std::string& address, const CharacterProfile& profile);
		bool ConnectRelay(uint64_t host, const CharacterProfile& profile);
		void ConnectLocal(ConnectionId connection, const CharacterProfile& profile);
		void Disconnect();

		void Update(float dt, const InputSampler& sampleInput = {});
		void Predict(float dt, const InputSampler& sampleInput);
		void Receive(float dt);
		void SetTickPhase(float accumulator) { m_Accumulator = accumulator; m_TickLocked = m_Local; }
		void SetViewAim(float aim) { m_ViewAim = aim; m_HasViewAim = true; }
		void StartBrawl(MapKind map, const MatchRules& rules);
		void StartShardfall(const RunRules& rules);
		void PickBrawlSpell(uint32_t slot, AbilityId spell);
		void PreferSpell(uint32_t slot, AbilityId spell);
		void SendPreferredSpells();
		AbilityId GetPreferredBasic() const { return m_Profile.Basic; }
		const BrawlSpells& GetPreferredSpells() const { return m_Profile.Spells; }
		uint32_t GetSpellsVersion() const { return m_SpellsVersion; }
		uint32_t GetFeatsVersion() const { return m_FeatsVersion; }
		void SetCosmetics(Cosmetics style);
		Cosmetics GetCosmetics() const { return m_Profile.Style; }
		uint32_t GetStyleVersion() const { return m_StyleVersion; }
		PathMask GetPath() const { return m_Profile.Paths[std::min<size_t>(m_Profile.PathPreset, PathPresets - 1)]; }
		uint32_t GetPathPoints() const { return m_PathPoints ? *m_PathPoints : PathPoints(m_Profile.MasterWins); }
		void SetPathPointsOverride(uint32_t points) { m_PathPoints = std::min(points, PathHold); }
		bool SetPath(uint8_t preset, PathMask mask);
		void ChooseCard(uint32_t choice);
		void SetBrawlReady(bool ready);
		void VoteRematch(bool rematch);
		void PlayEmote(Emote emote);
		Emote CurrentEmote() const { return UnpackEmote(m_Emote); }
		void PickRunCard(uint32_t choice);
		void RerollRunCards();
		void BanishRunCard(uint32_t choice);
		void SkipRunCards();
		void PauseRun(bool paused);
		void BuyRunItem(uint32_t slot);
		void SellBoon(BoonId boon);
		void SwapRunSpells(uint32_t from, uint32_t to);
		void UseShrine(uint32_t choice);
		void EnterDoor(uint32_t slot);
		void SocketRune(RuneId rune, uint32_t slot, uint32_t socket);
		void UnsocketRune(RuneId rune);
		const std::optional<ServerRunRecap>& GetRecap() const { return m_Recap; }
		void FinishTutorial();
		bool IsRunPaused() const { return m_Session.Mode == GameMode::Shardfall && m_Status.Run.Paused; }
		void Spectate(int32_t direction);
		void JoinMatch();
		bool IsSpectating() const;
		void ReturnToHub();
		void MakeWish();
		void PlayChess(Chess::Command command, uint32_t argument = 0);
		const Chess::Match& GetChess() const { return m_Chess; }
		uint32_t GetChessVersion() const { return m_ChessVersion; }

		ClientState GetState() const { return m_State; }
		bool IsLocal() const { return m_Local; }
		const std::string& GetDisconnectReason() const { return m_DisconnectReason; }
		const Level* GetLevel() const { return m_Level.get(); }
		std::shared_ptr<const Level> ShareLevel() const { return m_Level; }
		const TileMap* GetMap() const { return m_Level ? &m_Level->Map : nullptr; }
		uint32_t GetTeleportCount() const { return m_Teleports; }
		const std::vector<EntityState>& GetEntities() const { return m_View; }
		const EntityState* FindEntity(uint32_t netId) const;
		const std::vector<PlayerInfo>& GetPlayers() const { return m_Players; }
		const PlayerInfo* FindPlayer(uint32_t playerId) const;
		const LocalPlayerState& GetLocalPlayer() const { return m_LocalPlayer; }
		const PlayerState& GetPredictedState() const { return m_PredictedState; }
		const PlayerTraits& GetTraits() const { return m_LocalPlayer.Traits; }
		const SessionInfo& GetSession() const { return m_Session; }
		uint32_t GetTravelCount() const { return m_Travels; }
		std::vector<ServerNotice> TakeNotices() { return std::exchange(m_Notices, {}); }
		std::vector<Achievement> TakeAchievements() { return std::exchange(m_Achieved, {}); }
		void AdoptAchievements(AchievementMask mask);
		bool IsRelayed() const { return m_Relayed; }
		std::vector<KillRecord> TakeKills() { return std::exchange(m_Kills, {}); }
		bool IsHostile(const EntityState& entity) const;
		bool IsRivalAshling(const EntityState& entity) const;
		uint8_t GetTeam(uint32_t playerId) const;
		const std::vector<HitEvent>& GetNewHits() const { return m_NewHits; }
		const CharacterProfile& GetProfile() const { return m_Profile; }
		const GameStatus& GetStatus() const { return m_Status; }
		const std::vector<Orb>& GetOrbs() const { return m_Orbs; }
		uint32_t GetPlayerId() const { return m_Welcome.PlayerId; }
		uint32_t GetPlayerNetId() const { return m_Welcome.PlayerNetId; }
		uint32_t GetTickRate() const { return m_Welcome.TickRate; }
		double GetRenderTick() const { return m_RenderTick; }
		double GetPresentTick() const { return m_PresentTick; }
		float GetArenaClock(double tick) const;
		ChronoStatus GetChrono(double tick) const;
		float GetChronoScale(uint32_t playerId, double tick) const { return GetChrono(tick).ScaleFor(playerId); }
		ArenaState GetPredictedArena() const { return ArenaFor(0); }
		double GetInterpolationDelay() const { return m_InterpolationDelay; }
		uint32_t GetLatestTick() const { return m_Snapshots.empty() ? 0 : m_Snapshots.back().Tick; }
		float GetSnapshotAge() const { return m_SnapshotAge; }
		uint32_t GetSnapshotFailures() const { return m_Decoder.GetFailures(); }
		int32_t GetPing() const { return m_Net.GetPing(); }
		ConnectionStats GetConnectionStats() const { return m_Net.GetStats(); }
		uint32_t GetPendingInputCount() const { return uint32_t(m_PendingInputs.size()); }
		uint32_t GetCorrectionCount() const { return m_Corrections; }
		float GetLastCorrection() const { return m_LastCorrection; }
		uint32_t GetStarvedFrames() const { return m_StarvedFrames; }

	private:
		struct PredictedProjectile
		{
			uint16_t Tag = 0;
			uint8_t Index = 0;
			AbilityId Ability = AbilityId::EmberBolt;
			Vec2 Position;
			Vec2 Previous;
			Vec2 Velocity;
			float Turn = 0.0f;
			float Lifetime = 0.0f;
			float Radius = 0.0f;
			uint8_t Pierce = 0;
			uint8_t Scale = 16;
			uint8_t Blast = 16;
			uint8_t Charge = 0;
			bool Explodes = false;
			bool Reflected = false;
			uint32_t LastHit = 0;
			float Floor = NoFloor;
		};

		struct PredictedEffect
		{
			uint16_t Tag = 0;
			uint8_t Index = 0;
			AbilityId Ability = AbilityId::EmberBolt;
			Vec2 Position;
			float Facing = 0.0f;
			float Remaining = 0.0f;
			uint8_t Scale = 16;
			uint8_t Charge = 0;
			bool Pending = false;
			bool Locked = false;
			float Front = 0.0f;
			float Close = 0.0f;
		};

		struct PendingHit
		{
			uint32_t Tick = 0;
			HitEvent Hit;
		};

		void HandleEvent(const NetEvent& event);
		void HandleMessage(const NetMessage& message);
		void OnSnapshot(ServerSnapshot&& snapshot);
		void TrackFeats(const LocalPlayerState& local);
		void Earn(Honor honor);
		void Achieve(Achievement id, uint32_t detail = 0);
		void OnTravel(const ServerTravel& travel);
		void ResetView();
		void Reconcile(const ServerSnapshot& snapshot);
		void PredictTick(PlayerInput input);
		void CollectBodies(uint32_t ticksAhead, std::vector<BodyCircle>& bodies) const;
		void AddRivalBodies(const PlayerState& state, std::vector<BodyCircle>& bodies) const;
		float HorizonScale(Vec2 point) const;
		void CollectWalls(std::vector<BodyCircle>& walls) const;
		ArenaState ArenaFor(uint32_t ticksAhead) const;
		void PredictAbility(const SkillTraits& skill, uint32_t slot, uint16_t tag, const PlayerActions& actions, const PlayerTraits& traits);
		bool HomesShots(uint32_t slot, AbilityId ability) const;
		void PredictRecast(AbilityId ability, const PlayerActions& actions, uint16_t recastTag, uint32_t slot);
		void ReleaseHits();
		void SendAction(ActionType action, uint32_t value, uint32_t target = 0, uint32_t extra = 0);
		void StepPredictedEffects(float tick, const ChronoStatus& chrono);
		void AdvanceClock(float dt);
		void Interpolate();
		void ComposeView(float alpha);
		Vec2 ExtrapolateProjectile(const EntityState& entity, double ticks) const;
		void RememberTag(uint16_t tag);
		bool IsPredictedTag(uint16_t tag) const;
		float GetTickSeconds() const { return 1.0f / float(m_Welcome.TickRate > 0 ? m_Welcome.TickRate : 60u); }
		void Reset(std::string reason);

		template<typename T>
		void Send(const T& message, SendMode mode)
		{
			m_Net.Send(Encode(message), mode);
		}

		NetClient m_Net;
		ClientState m_State = ClientState::Disconnected;
		bool m_Local = false;
		bool m_Relayed = false;
		CharacterProfile m_Profile;
		std::string m_DisconnectReason;
		ServerWelcome m_Welcome;
		SessionInfo m_Session;
		uint32_t m_Travels = 0;
		Chess::Match m_Chess;
		uint32_t m_ChessVersion = 0;
		uint32_t m_SpellsVersion = 0;
		uint32_t m_FeatsVersion = 0;
		uint32_t m_StyleVersion = 0;
		std::optional<uint32_t> m_PathPoints;
		std::vector<ServerNotice> m_Notices;
		std::vector<Achievement> m_Achieved;
		std::vector<KillRecord> m_Kills;
		std::shared_ptr<Level> m_Level;
		uint32_t m_Teleports = 0;
		std::vector<PlayerInfo> m_Players;
		GameStatus m_Status;
		LocalPlayerState m_LocalPlayer;
		std::deque<PendingHit> m_PendingHits;
		std::vector<HitEvent> m_NewHits;
		std::vector<Orb> m_Orbs;
		std::optional<ServerRunRecap> m_Recap;

		SnapshotDecoder m_Decoder;
		std::deque<ServerSnapshot> m_Snapshots;
		double m_RenderTick = 0.0;
		double m_PresentTick = 0.0;
		bool m_ClockStarted = false;
		bool m_TickLocked = false;
		double m_InterpolationDelay = 3.0;
		float m_StableTime = 0.0f;
		float m_GrowCooldown = 0.0f;
		bool m_Starved = false;
		uint32_t m_StarvedFrames = 0;
		float m_SnapshotAge = 0.0f;
		std::vector<EntityState> m_Entities;
		std::vector<EntityState> m_View;

		float m_Accumulator = 0.0f;
		uint32_t m_InputSequence = 0;
		std::deque<PlayerInput> m_PendingInputs;
		bool m_HasPrediction = false;
		Transform m_PredictedMotion;
		Transform m_PreviousMotion;
		PlayerState m_PredictedState;
		Vec2 m_CorrectionOffset;
		uint32_t m_Corrections = 0;
		float m_LastCorrection = 0.0f;
		std::vector<BodyCircle> m_Bodies;
		float m_ViewAim = 0.0f;
		bool m_HasViewAim = false;
		uint8_t m_Emote = 0;
		uint8_t m_EmoteSequence = 0;
		Vec2 m_EmoteOrigin;
		float m_EmoteFacing = 0.0f;
		float m_EmoteAge = 0.0f;
		std::vector<PredictedProjectile> m_PredictedProjectiles;
		std::vector<PredictedEffect> m_PredictedEffects;
		std::array<uint16_t, 64> m_PredictedTags{};
		uint32_t m_PredictedTagCount = 0;

		std::vector<NetEvent> m_Events;
		std::vector<NetMessage> m_Messages;
	};
}
