#pragma once
#include "App/AppState.h"
#include "App/Controls.h"
#include "Online/SteamPlatform.h"
#include "Rendering/LevelRenderer.h"
#include "Rendering/CharacterAnimator.h"
#include "Rendering/BasicVisuals.h"
#include "Rendering/Characters.h"
#include "Rendering/CosmeticVisuals.h"
#include "Rendering/Crawlers.h"
#include "Rendering/Effects.h"
#include "Rendering/Lighting.h"
#include "Rendering/PostProcess.h"
#include "Rendering/SpellVisuals.h"
#include "UI/UiTypes.h"
#include <GameShared/Client/GameClient.h>
#include <GameShared/Save/CharacterProfile.h>
#include <GameShared/Server/GameServer.h>
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Game
{
	class GameApp;
	class UiTooltip;
	class UiDrawList;
	class WorldRenderer;

	struct SessionConfig
	{
		bool Host = true;
		uint16_t Port = DefaultPort;
		std::string Address;
		uint64_t RelayHost = 0;
		std::string HostName;
		uint32_t LobbyTicket = 0;
		MapKind Map = MapKind::Hub;
		GameMode StartMode = GameMode::Hub;
		ShoreStep Shore = ShoreStep::Walk;
		CharacterProfile Profile;
	};

	class SessionState final : public AppState
	{
	public:
		SessionState(GameApp& app, SessionConfig config);
		~SessionState() override;

		void Update(float dt) override;
		void DrawUi() override;
		bool Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex) override;
		bool NeedsFullRate() const override { return m_Server && m_Server->GetPlayerCount() > 1; }
		bool WantsPointer() const override;

	private:
		enum class Critter : uint8_t
		{
			CatBody,
			CatHead,
			CatTail,
			Duck,
			Balloon,
			DummyPost,
			DummyBody,
			Count,
		};

		static constexpr float BalloonLift = 1.55f;
		static constexpr float FallGravity = 21.0f;

		struct ChessGlide
		{
			uint8_t Cell = 0;
			uint8_t From = 0;
			uint8_t To = 0;
			float Start = 0.0f;
		};

		struct ChessSink
		{
			uint8_t Cell = 0;
			uint8_t Square = 0;
			float Start = 0.0f;
		};

		struct ChessPending
		{
			Chess::Move Move;
			uint32_t Revision = 0;
			float Time = 0.0f;
		};

		enum class SwordPhase : uint8_t
		{
			Hidden,
			Hover,
			Windup,
			Release,
			Recover,
		};

		struct EntityFx
		{
			uint8_t LastHealth = 255;
			float Trail = 1.0f;
			float TrailHold = 0.0f;
			float BloodFlash = 0.0f;
			float Flash = 0.0f;
			glm::vec3 FlashColor{ 1.0f };
			float Stop = 0.0f;
			float Age = 0.0f;
			bool Seen = false;
			bool Hurt = false;
			Vec2 Push;
			float SinceHit = 1e9f;
			float FallAge = -1.0f;
			float FallFrom = 0.0f;
			float SpearAge = -1.0f;
			float SpearReady = -1.0f;
			float SpikeAge = -1.0f;
			float FireballAge = -1.0f;
			float FireballReady = -1.0f;
			float ObsidianAge = -1.0f;
			float EclipseAge = -1.0f;
			glm::vec3 BladeOffset{ 0.0f };
			float BladeTurn = 0.0f;
			float BladeStruck = -1.0f;
			uint32_t BladeSlot = 0;
			float DeathAge = -1.0f;
			float SpawnAge = 1e9f;
			float CrystalForm = 0.0f;
			float SwordShow = 0.0f;
			float SwordIdle = 1e3f;
			float SwordGlow = 0.0f;
			float SwordClock = 0.0f;
			float SwordWindup = 0.25f;
			uint8_t SwordPhase = 0;
			AbilityId SwordSwing = AbilityId::Count;
			bool SwordHeld = false;
			bool SwordForming = false;
			bool SwordConfirmed = false;
			CrystalSwordLook SwordFrom;
			CrystalSwordLook SwordNow;
			CrystalSwordLook SwordDrawn;
			Vec2 SwordStrikePoint;
			float SwordStrikeFacing = 0.0f;
			float SwordStrikeReach = 0.0f;
			float SwordFacing = 0.0f;
			glm::vec3 SwordBase{ 0.0f };
			glm::vec3 SwordGripSpeed{ 0.0f };
			glm::vec3 SwordAimSpeed{ 0.0f };
			glm::vec3 SwordFlatSpeed{ 0.0f };
			std::array<std::pair<glm::vec3, glm::vec3>, 6> SwordHistory{};
			uint32_t SwordHistoryCount = 0;
			float SwordHistoryStep = 0.016f;
			glm::vec3 DeathColor{ 0.0f };
			Element HitElement = Element::Physical;
			Vec2 AshVelocity;
			float AshFierce = 0.0f;
			float HopPhase = -1.0f;
			float HopClock = -1.0f;
			float HopLength = 0.0f;
			float Landed = 1.0f;
			AbilityId Cast = AbilityId::Count;
			float ShadeAge = -1.0f;
			float Shade = 0.0f;
			Vec2 ShadeHeading;
			Vec2 ShadeStain;
			Vec2 ShadeFollow;
			float ShadeLeft = 1e9f;
			glm::vec3 ShadeOrigin{ 0.0f };
			float ShadeOriginFacing = 0.0f;
			bool ShadeFromOrigin = false;
			bool ShadeUnseen = false;
			uint32_t RiftRow = 0;
			uint8_t RiftRisen = 0;
			EntityState Last;
			CharacterAnimator Animator;
		};

		struct SwordPiece
		{
			glm::vec3 Position{ 0.0f };
			glm::vec3 Velocity{ 0.0f };
			glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
			glm::vec3 Heading{ 1.0f, 0.0f, 0.0f };
			float Spin = 0.0f;
			float Angle = 0.0f;
			float Size = 1.0f;
			float Age = 0.0f;
			float Life = 1.0f;
			uint32_t Variant = 0;
			uint32_t Seed = 0;
			bool Burst = false;
			bool Ice = false;
		};

		struct SwordSpire
		{
			glm::vec3 Base{ 0.0f };
			glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
			float Size = 1.0f;
			float Yaw = 0.0f;
			float Delay = 0.0f;
			float Age = 0.0f;
			float Life = 1.0f;
			uint32_t Variant = 0;
			uint32_t Seed = 0;
			bool Cluster = false;
		};

		enum class StreamState : uint8_t
		{
			Flying,
			Ring,
			Blocked,
			Spent,
		};

		struct EnergyStream
		{
			struct Sample
			{
				glm::vec3 Position{ 0.0f };
				float Distance = 0.0f;
			};

			std::vector<Sample> Path;
			EntityState Last;
			uint32_t NetId = 0;
			uint32_t Eclipse = 0;
			uint32_t Seed = 0;
			StreamState State = StreamState::Flying;
			float Tail = 0.0f;
			float Length = 0.0f;
			float Speed = 8.0f;
			float Surge = 0.0f;
			float Glow = 0.0f;
			float Ended = 0.0f;
			float Pace = 1.0f;
			bool Sun = true;
			bool Seen = true;
		};

		struct EclipseRing
		{
			EclipseLook Look;
			uint32_t NetId = 0;
			float Lit = -1.0f;
			float Pace = 1.0f;
			float Close = 0.0f;
			float Gone = 0.0f;
			float Broken = 0.0f;
			bool Seen = true;
		};

		struct BladeFade
		{
			glm::vec3 Position{ 0.0f };
			glm::vec3 Velocity{ 0.0f };
			float Facing = 0.0f;
			float Roll = 0.0f;
			float Age = 0.0f;
			float Ground = 0.0f;
			uint32_t Slot = 0;
			uint32_t Seed = 0;
			bool Stuck = false;
		};

		struct Corpse
		{
			EntityState Entity;
			CharacterAnimator Animator;
			float Age = 0.0f;
		};

		struct ChronoMoment
		{
			bool Active = false;
			float Clock = -1.0f;
			float Real = 0.0f;
			float World = 1.0f;
			float Caster = 1.0f;
			uint32_t CasterId = NoPlayer;
			glm::vec3 Origin{ 0.0f };
			float Pose = 1.0f;
			float Release = ChronoRelease;
			float Lag = ChronoVictimLag;
			float Swirl = 0.0f;
			float Spin = 0.0f;
			float Grey = 0.0f;
			float Fade = 0.0f;
			float StopAt = -1.0f;
			float ReleaseAt = -1.0f;
			bool Burst = false;
			bool Popped = false;
			bool Flaked = false;
			bool Slammed = false;
			bool Woke = false;
			bool Swelled = false;
			uint32_t Seed = 1;
			glm::vec3 Feet{ 0.0f };
			float Stride = 0.0f;
			uint32_t StepCount = 0;
			float Creak = 0.0f;
			std::array<glm::vec4, 24> Cracks{};
		};

		struct DamageNumber
		{
			Vec2 Position;
			float Age = 0.0f;
			float Drift = 0.0f;
			uint16_t Damage = 0;
			bool Critical = false;
			bool OnPlayer = false;
			Element Damages = Element::Physical;
			bool Guarded = false;
			bool Warded = false;
			bool Mind = false;
		};

		struct ShieldView
		{
			HexShieldLook Look;
			bool Up = false;
			bool Broken = false;
			bool Seen = false;
		};

		struct WardView
		{
			DiamondWardLook Look;
			float Dropped = 1e3f;
			bool Up = false;
			bool Seen = false;
		};

		struct Flight
		{
			float Height = 0.0f;
			bool Seen = false;
			float Launch = 0.0f;
			float Span = 0.0f;
			float Facing = 0.0f;
		};

		struct Body
		{
			float Height = 0.0f;
			float Speed = 0.0f;
			bool Aloft = false;
			bool Seen = false;
		};

		struct SpearPath
		{
			Vec2 Start;
			Vec2 Last;
			float Facing = 0.0f;
			float Size = 1.0f;
			uint32_t Seed = 0;
			float Grown = 0.0f;
		};

		struct SpearFall
		{
			glm::vec3 Tip{ 0.0f };
			glm::vec3 Goal{ 0.0f };
			Vec2 Point;
			float Pitch = 0.0f;
			float Left = 0.0f;
			bool Walled = false;
			bool Lands = false;
		};

		struct SpearImpale
		{
			glm::vec3 From{ 0.0f };
			glm::vec3 Stuck{ 0.0f };
			Vec2 Point;
			float Facing = 0.0f;
			float Pitch = 0.0f;
			float Age = 0.0f;
			float Carry = 0.0f;
			float Burst = 0.0f;
			float End = 0.0f;
			float Power = 1.0f;
			bool Pinned = false;
			bool Walled = false;
			bool Grounded = false;
			uint32_t Owner = 0;
			uint32_t Seed = 0;
		};

		struct ArcChannel
		{
			uint32_t Owner = 0;
			uint32_t Anchor = 0;
			glm::vec3 Origin{ 0.0f };
			bool Wand = false;
		};

		struct ArcFade
		{
			ArcChannel Start;
			uint32_t Target = 0;
			glm::vec3 End{ 0.0f };
			uint32_t Seed = 0;
			float Age = 0.0f;
		};

		struct SpikeRuin
		{
			Vec2 Position;
			float Facing = 0.0f;
			float Age = 0.0f;
			uint32_t Seed = 0;
			float Extend = 1.0f;
			bool Shattered = false;
		};

		struct SpikeShard
		{
			glm::mat4 Basis{ 1.0f };
			glm::vec3 Pivot{ 0.0f };
			glm::vec3 Center{ 0.0f };
			glm::vec3 Velocity{ 0.0f };
			glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
			float Spin = 0.0f;
			float Angle = 0.0f;
			float Radius = 0.1f;
			float Age = 0.0f;
			float Life = 1.0f;
			uint32_t Mesh = 0;
			uint32_t Seed = 0;
			bool Buried = false;
		};

		struct NovaField
		{
			Vec2 Position;
			uint32_t Owner = NoPlayer;
			uint16_t Tag = 0;
			uint32_t Seed = 0;
			float Scale = 1.0f;
			float Age = 0.0f;
			float Erupt = -1.0f;
			float Strength = 1.0f;
			float Mist = 0.0f;
			uint64_t Popped = 0;
			uint64_t Shattered = 0;
			bool Ripe = false;
			bool Thawed = false;
		};

		struct VoidWell
		{
			Vec2 Position;
			uint32_t Owner = NoPlayer;
			uint16_t Tag = 0;
			uint32_t Seed = 0;
			float Scale = 1.0f;
			float Age = 0.0f;
			float PullAge = -1.0f;
			float Pull = -1.0f;
			float Tempo = 1.0f;
			float Orphan = 0.0f;
			bool Seen = false;
			bool Detonated = false;
			std::vector<uint32_t> Bodies;
		};

		struct NovaSpike
		{
			Vec2 Point;
			float Angle = 0.0f;
			float Small = 0.4f;
			float Big = 1.5f;
			float Lean = 0.9f;
			float Stand = 0.7f;
			float Appear = 0.0f;
			float Burst = 0.0f;
			float Break = 0.5f;
			uint32_t Variant = 0;
			bool Fang = true;
			bool Main = false;
			bool Sprout = false;
		};

		struct Notice
		{
			std::string Text;
			glm::vec4 Color{ 1.0f };
			float Age = 0.0f;
		};

		PlayerInput SampleInput();
		void UpdateAim();
		void UpdatePadAim();
		std::string SlotKey(uint32_t slot) const;
		void OnTravel();
		void UpdateInteractions();
		bool Interact();
		void OpenStation(StationKind kind);
		void LatchButtonPresses();
		void ExplainBlockedSkill(uint32_t slot);
		void HandleHotkeys();
		void UsePortal(int32_t portal);
		bool IsProfileDirty() const;
		void SaveProgress(bool force);
		std::optional<glm::vec3> MouseOnPlane(float height) const;
		std::optional<glm::vec3> MouseAimPoint() const;
		std::optional<glm::vec2> ProjectToScreen(const glm::vec3& position) const;
		float GroundHeight(Vec2 position) const;
		bool IsBuilding() const { return m_LevelBuild.valid() || (m_Client.GetLevel() && m_LevelRenderer.NeedsPrepare(*m_Client.GetLevel())); }
		bool IsOpenAir(Vec2 position) const;
		bool InStorm() const;
		bool OverGap(Vec2 position) const;
		Fx BurnBurst() const;
		float LaunchHeight(const EntityState& entity) const;
		glm::vec3 Ground(Vec2 position, float lift = 0.0f) const { return { position.x, GroundHeight(position) + lift, position.y }; }
		void UpdateCamera(float dt);
		void UpdatePortals(float dt);
		void UpdateArena(float dt);
		void UpdateEffects(float dt);
		void UpdateFeedback(float dt);
		void UpdateWonders();
		float FlashOf(uint32_t netId) const;
		glm::vec4 HitLight(const EntityState& entity) const;
		float AgeOf(uint32_t netId) const;
		float PendingAge(const EntityState& entity) const;
		float LocalArea(const EntityState& caster, AbilityId ability) const;
		const CharacterAnimator* AnimatorOf(uint32_t netId) const;
		float BarHeight(const EntityState& entity) const;
		glm::vec3 BodyBase(const EntityState& entity, float lift = 0.0f) const;
		void DrawStunStars(WorldRenderer& renderer, const glm::vec3& center) const;
		void UpdateAnimators(float dt);
		void UpdateChrono(float dt);
		void UpdateApexFx(float dt);
		void DrawApexFx(WorldRenderer& renderer) const;
		void BeginChrono(uint32_t caster);
		void EndChrono();
		float ChronoStep(const EntityState& entity, float flow) const;
		ChronoView ChronoLook() const;
		void DrawChrono(WorldRenderer& renderer) const;
		glm::vec3 ChronoCasterFeet() const;
		float ChronoFraming() const;
		float ChronoGlass(const EntityState& entity) const;
		glm::vec4 ChronoAccent(const EntityState& entity, const glm::vec4& accent) const;
		glm::vec4 ShadeSight(const EntityState& entity, const glm::vec4& accent) const;
		bool ChronoVictim(const EntityState& entity) const;
		void DrawLetterbox();
		void ChronoStageInput(PlayerInput& input);
		void DrawChronoCards();
		void DrawArtStage();
		void OnEntityAppeared(const EntityState& entity);
		void EmitContinuous(float dt);
		AbilityId AbilityOf(const EntityState& entity) const;
		glm::vec3 ProjectilePoint(const EntityState& entity) const;
		std::optional<SpearFall> SpearDescent(const EntityState& entity) const;
		glm::vec3 EffectColor(const EntityState& entity) const;
		glm::vec3 MeteorPoint(const EntityState& entity, float progress) const;
		void DrawMeteor(WorldRenderer& renderer, const EntityState& entity, float progress) const;
		void DrawCometFall(WorldRenderer& renderer, const glm::vec3& target, const glm::vec3& position, const glm::vec3& direction, float scale, float progress, uint32_t seed) const;
		void CometLanded(const glm::vec3& ground, float radius, float scale, uint32_t seed);
		void MoltenCrater(const glm::vec3& ground, float radius, uint32_t seed);
		void LingerAppeared(const EntityState& entity);
		void UpdateCometChunks(float dt);
		void DrawCometChunks(WorldRenderer& renderer) const;
		const EntityState* FindBody(uint32_t owner) const;
		CardMask CardsOf(uint32_t owner) const;
		RiftShape RiftOf(const EntityState& entity) const;
		glm::vec3 HandOf(const EntityState& body) const;
		EclipseCourse CourseOf(const EntityState& eclipse) const;
		EnergyArc StreamArc(const EnergyStream& stream) const;
		EnergyArc FormingArc(const EntityState& caster, float age, bool sun) const;
		void StartStream(EnergyStream& stream, const EntityState& entity, const EclipseCourse* course);
		void FeedStream(EnergyStream& stream, const EntityState& entity, float step);
		void EndStream(EnergyStream& stream, StreamState state);
		void LoseStream(EnergyStream& stream);
		void EclipseHit(const HitEvent& hit);
		bool HasPartner(const EnergyStream& stream) const;
		void UpdateEnergyStreams(float dt);
		void UpdateEclipseRings(float dt);
		void EclipseMoments(EntityFx& fx, const EntityState& entity, float dt);
		const EntityState* EclipseFor(const EntityState& blade, float reach) const;
		void ThrowStones(const glm::vec3& ground, float radius, uint32_t seed);
		void DrawThunder(WorldRenderer& renderer, const EntityState& entity, float age, bool pending) const;
		ArcChannel ArcStart(const EntityState& projectile) const;
		glm::vec3 ArcOrigin(const ArcChannel& channel) const;
		glm::vec3 ArcEnd(uint32_t target, const glm::vec3& fallback) const;
		ArcFade EndArc(uint32_t netId, const EntityState& last) const;
		void DrawArc(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& head) const;
		void DrawBall(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& head) const;
		void DrawArcFades(WorldRenderer& renderer) const;
		void DrawSwordStrike(WorldRenderer& renderer, const EntityState& entity, float age) const;
		void DrawFloatingSword(WorldRenderer& renderer, const EntityState& entity, const EntityFx& fx) const;
		void DrawThrownSword(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& center) const;
		float SwordAreaOf(const EntityState& entity) const;
		CharacterAnimator::Input AnimationInput(const EntityState& entity) const;
		void DrawCorpses(WorldRenderer& renderer) const;
		glm::vec4 CharacterTint(const EntityState& entity) const;
		glm::vec3 DeathColorOf(const EntityState& entity, const EntityFx& fx) const;
		ModelDissolve BodyDissolve(const EntityState& entity) const;
		float ShadeOf(const EntityState& entity) const;
		bool IsUnseen(const EntityState& entity) const;
		void ShadeBody(const EntityState& entity, float shade, glm::vec4& flash, const ModelDissolve& dissolve, uint32_t& flags) const;
		void DrawShade(WorldRenderer& renderer, const EntityState& entity, const CharacterLook& look, const CharacterPose& pose, const glm::vec3& base, float shade) const;
		void DrawUnseen(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& base) const;
		void DrawTendrils(WorldRenderer& renderer, uint32_t netId, const glm::vec3& base, float scale, float t, bool entering) const;
		ModelDissolve ShadeVanish(const EntityState& entity) const;
		PlayerLook LookOf(const EntityState& player) const;
		LevelView ComputeView() const;
		void DrawEntity(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawPlayer(WorldRenderer& renderer, const EntityState& entity) const;
		IceSpearLook ChargingSpear(const EntityState& caster, const EntityFx* fx) const;
		void SpearMoments(EntityFx& fx, const EntityState& entity, float dt);
		void DrawSpearCharge(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& base) const;
		GroundDecal FrostLane(const SpearPath& path) const;
		FireballLook ChargingFireball(const EntityState& caster, const EntityFx* fx) const;
		void FireballMoments(EntityFx& fx, const EntityState& entity, float dt);
		void DrawFireballCharge(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& base) const;
		uint32_t FormingBlades(const EntityState& caster, float age, std::array<ObsidianLook, ObsidianVolley>& blades) const;
		void ObsidianMoments(EntityFx& fx, const EntityState& entity, float dt);
		void SwordMoments(EntityFx& fx, const EntityState& entity, float dt);
		void ShadeMoments(EntityFx& fx, const EntityState& entity, bool inserted, float dt);
		void AshlingMoments(EntityFx& fx, const EntityState& entity, bool inserted, float dt);
		AshlingLook SummonLook(const EntityState& entity, const EntityFx& fx) const;
		void DrawSummon(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawPreyMark(WorldRenderer& renderer, const EntityState& prey, const glm::vec3& base) const;
		void SwordStruck(const EntityState& strike);
		void SwordHit(const HitEvent& hit);
		void ShatterSword(EntityFx& fx, const EntityState& entity, float area);
		void EruptCrystals(const EntityState& strike);
		void UpdateSwordDebris(float dt);
		void DrawSwordDebris(WorldRenderer& renderer) const;
		void DrawObsidianCharge(WorldRenderer& renderer, const EntityState& entity) const;
		void LaunchBlade(EntityFx& fx, const EntityState& entity);
		void StrikeBlade(const HitEvent& hit);
		void FadeBlade(const EntityFx& fx, const glm::vec3& point);
		void DrawBlade(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& center, const glm::vec3& base) const;
		Vec2 SpikeAimOf(const EntityState& caster) const;
		void SpikeMoments(EntityFx& fx, const EntityState& entity, float dt);
		void EruptSpike(const EntityState& spike);
		void SpikeChunks(const glm::vec3& base, float facing, uint32_t seed, bool crumble);
		void SkewerHit(const HitEvent& hit);
		void PlaceSatellites(EarthSpikeLook& look, Vec2 position) const;
		void AddTrauma(float amount);
		void Rumble(const glm::vec3& point, float strength, uint32_t owner = NoPlayer);
		void FeelHit(const HitEvent& hit);
		void UpdateDanger(float dt);
		void EndSpike(const EntityState& spike, float age = -1.0f);
		void ShatterSpike(const EarthSpikeLook& look, bool burst);
		void UpdateSpikeShards(float dt);
		void DrawSpikeShards(WorldRenderer& renderer) const;
		EarthSpikeLook SpikeLook(const EntityState& spike, float age = -1.0f) const;
		void DrawBarrageReticle(WorldRenderer& renderer, const EntityState& self) const;
		void DrawSpikeTelegraph(WorldRenderer& renderer, const glm::vec3& origin, float facing, float progress, float area, uint32_t seed) const;
		GroundDecal SpikeRift(const EntityState& spike, float glow) const;
		void DrawSpikeAim(WorldRenderer& renderer, const EntityState& caster) const;
		void DrawSpikeRuins(WorldRenderer& renderer) const;
		void NovaAppeared(const EntityState& entity);
		uint32_t NovaSpikes(const NovaField& field, std::span<NovaSpike> spikes) const;
		void UpdateNovaFields(float dt);
		void DrawNovaField(WorldRenderer& renderer, const NovaField& field) const;
		VoidWell* FindVoidWell(uint32_t owner, uint16_t tag, Vec2 position);
		void UpdateVoidWells(float dt);
		void DrawVoidWells(WorldRenderer& renderer) const;
		void ShieldMoments(const EntityState& entity, float dt);
		void ShieldStruck(const HitEvent& hit);
		void DrawShields(WorldRenderer& renderer) const;
		void WardMoments(const EntityState& entity, float dt);
		void WardStruck(const HitEvent& hit);
		void DrawWards(WorldRenderer& renderer) const;
		void DrawEnemy(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawFighterAura(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& body, float size) const;
		void DrawObelisk(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawProjectile(WorldRenderer& renderer, const EntityState& entity) const;
		void RiftMoments(EntityFx& fx, const EntityState& entity, uint8_t broken);
		void ImpaleSpear(const EntityState& spear, const glm::vec3& point, bool struck);
		void PinSpear(const EntityState& pin);
		void BlastSpear(const SpearImpale& spear);
		void CrumbleSpear(const SpearImpale& spear);
		void PierceHit(const HitEvent& hit);
		void UpdateImpales(float dt);
		void DrawImpales(WorldRenderer& renderer) const;
		void ThrowIceChunks(const glm::vec3& foot, const glm::vec3& axis, float height, float yaw, uint32_t count, uint32_t seed);
		void ShatterRow(const RiftShape& shape, uint32_t row, uint32_t seed);
		DarkOrbLook DarkOrb(const EntityState& entity, const glm::vec3& center, float age) const;
		bool DrawBasicProjectile(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& center, const glm::vec3& base) const;
		bool DrawBasicEffect(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawEffect(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawTelegraph(WorldRenderer& renderer, const EntityState& entity, float progress) const;
		bool DrawSpellMarkFor(WorldRenderer& renderer, AbilityId ability, const glm::vec3& base, float radius, float progress, float age, uint32_t seed, float fade = 1.0f, float yaw = 0.0f) const;
		void DrawBoss(WorldRenderer& renderer, const EntityState& entity) const;

		void DrawWorldUi();
		void DrawCursor();
		void DrawOverlay();
		void DrawStatus();
		void DrawHud();
		void DrawSpectatorBar();
		void DrawScoreboard();
		void DrawAbilityBar(const UiRect& area);
		void DrawConnectionWarning();
		void DrawBanner();
		void DrawTitleOrnament(float center, float y, float titleWidth);
		void DrawInteractionLabels();
		void DrawStationWindow();
		void DrawMatchStatus();
		void DrawMatchResults();
		void DrawKillFeed();
		void DrawPeak(WorldRenderer& renderer) const;
		void UpdateMatchFeedback(float dt);
		void UpdateBrawlFeedback();
		void DrawBrawlStatus();
		void DrawBrawlLoadout();
		void DrawSpellSlots(UiRect area, const BrawlSpells& spells);
		void DrawSpellList(const UiRect& area, const BrawlSpells& spells);
		void DrawSpellPage(const UiRect& area, const BrawlSpells& spells);
		void UpdateCardNews(float dt);
		void DrawApexNews();
		void TakeCard(uint32_t choice, CardId card);
		void DrawCardFace(const UiRect& rect, CardId id, float hover, float fade, std::optional<uint32_t> key, bool taken, float reveal, float burst, float burnAway = 0.0f);
		void DrawCardRow(UiRect area, CardMask cards, float size, const char* empty);
		void DrawBoonRow(UiRect area, const BoonStacks& boons, float size, const char* empty);
		void ShowCardTooltip(CardId card);
		void DrawRunCardFace(const UiRect& rect, const RunCard& card, float hover, std::optional<uint32_t> key, float reveal, bool banishing);
		void DrawRunSpells(UiRect area, const RunLoadout& loadout, float size);
		void DrawRunOffer();
		void DrawOfferBadge(const RunLoadout& run);
		void DrawRunRecap();
		void DrawRunMarker();
		void DrawActMap();
		void DrawMerchant();
		void DrawGrimoire();
		static constexpr int RunePayload = 32;
		void DrawRunItems();
		void DrawChampionBar();
		void DrawStaggerLine(UiDrawList& draw, const UiRect& line, const EntityState& entity) const;
		RoomKind CurrentRoomKind() const;
		void UpdateRunFeel(float dt);
		void UpdateGates(float dt);
		bool GateOpen(uint8_t slot) const;
		int32_t NearGate() const;
		bool EnterGate();
		void DrawRunStreak();
		void UpdateEmoteWheel();
		void DrawEmoteWheel();
		void DrawSpellStrip(const UiRect& area);
		bool AcceptSpellDrop(const UiRect& rect, uint32_t slot, bool clicked);
		bool CanEditSpells() const;
		static constexpr int SpellPayload = 30;
		static constexpr int KeyPayload = 31;
		static constexpr int RunSlotPayload = 33;
		void DrawDraggedSpell();
		void DrawSpellbook();
		void DrawCalderaGate();
		void DrawGateModes(UiRect area);
		void DrawPathWindow();
		void DrawShardfallTests(UiRect content);
		void DrawStarPool(WorldRenderer& renderer) const;
		void ResetShore();
		Vec2 ShoreLightGoal() const;
		void UpdateShore(float dt);
		bool NearShoreGate() const;
		bool EnterShoreGate();
		void DrawShore(WorldRenderer& renderer) const;
		void DrawShoreLesson();
		void DrawMastersTab(UiRect content);
		void DrawPathTab(UiRect content);
		void DrawGateMatch(UiRect area);
		void DrawGateCustom(UiRect area);
		void DrawGateTeams(UiRect area);
		void DrawGateFooter(UiRect area);
		void DrawBotRules(UiRect& area);
		void DrawArenaChoice(UiRect& area);
		void DrawTeamChoice(UiRect& area);
		void SetBrawlTeams(uint8_t teams);
		void TidyBrawlSeats();
		void DefaultBrawlBots();
		void AddBrawlBot(int delta);
		std::array<uint32_t, MaxTeams> CountTeamMembers() const;
		static constexpr int SeatPayload = 32;
		bool WonBrawlRound(uint32_t playerId) const;
		void DescribeBrawlSpell(UiTooltip& tooltip, AbilityId spell) const;
		MapKind ChosenArena() const;
		std::string EnterLabel() const;
		void SyncSpellbook();
		void DrawBrawlPlayer(WorldRenderer& renderer, const EntityState& entity, const glm::vec3& base) const;
		void DrawDummy(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawBalloon(WorldRenderer& renderer, const EntityState& entity) const;
		void DrawCritter(WorldRenderer& renderer, Critter critter, const glm::mat4& transform, const glm::vec4& tint = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), float emission = 0.0f, float ground = 0.0f, const glm::vec4& flash = glm::vec4(0.0f)) const;
		glm::vec3 BalloonAnchor(const EntityState& entity) const;
		float LeviathanPass() const;
		void DrawWonders(WorldRenderer& renderer) const;
		void DrawChess();
		void DrawChessTable(WorldRenderer& renderer) const;
		void DrawDistortionStage(WorldRenderer& renderer) const;
		std::vector<LevelFire> StageFires() const;
		void DrawFireStage(WorldRenderer& renderer) const;
		void DrawAshlingStage(WorldRenderer& renderer) const;
		glm::vec3 StageSpot(float across, float along) const;
		bool StageBolt(int index, glm::vec3& center, float& facing) const;
		int StageBlastCount() const;
		float StageBlast(int index, glm::vec3& ground, float& power) const;
		FireballLook StageCharge() const;
		float StageComet(glm::vec3& ground) const;
		float StageSpike() const;
		EntityState StageSpikeEntity() const;
		void UpdateSpikeStage(float dt);
		void DrawSpikeStage(WorldRenderer& renderer) const;
		void UpdateChess();
		void CommitChessMove(uint8_t from, uint8_t to, Chess::Piece promotion);
		Chess::Position ShownChessPosition() const;
		void DrawLavaWarning();
		void DrawSkyWarnings();
		void UpdateStorm(const BrawlStatus& brawl);
		void UpdateCaldera(const BrawlStatus& brawl, float dt);
		void DrawHallRing(WorldRenderer& renderer) const;
		bool DescribeOutcome(std::string& title, std::string& text) const;
		bool BrawlRanksAbove(const PlayerInfo& a, const PlayerInfo& b) const;
		void SortStandings(std::vector<PlayerInfo>& players) const;
		std::vector<uint8_t> TeamOrder() const;
		std::string PlayerName(uint32_t playerId) const;
		glm::vec3 ColorOf(uint32_t playerId) const;
		void DrawPauseMenu();
		void DrawConnecting();
		void DrawNetworkWindow();
		void ReturnToMenu(std::string message);
		void UpdateSteam(float dt);
		Presence DescribePresence() const;
		void DrawInvitePage(glm::vec2 center);
		void DrawAchievementsPage(glm::vec2 center);
		void DrawAchievementToasts();

		GameApp& m_App;
		SessionConfig m_Config;
		std::unique_ptr<GameServer> m_Server;
		GameClient m_Client;
		std::string m_Error;
		bool m_Leaving = false;
		bool m_Paused = false;
		bool m_PauseSettings = false;
		bool m_PauseWardrobe = false;
		bool m_PauseInvite = false;
		bool m_PauseAchievements = false;
		float m_PauseTime = 0.0f;
		uint32_t m_LobbyTicket = 0;
		struct Toast
		{
			Achievement Id = Achievement::FirstFling;
			float Age = 0.0f;
		};
		std::vector<Toast> m_Toasts;
		std::vector<std::pair<uint64_t, float>> m_Invited;
		size_t m_InviteScroll = 0;
		bool m_ShowNetStats = false;
		float m_Aim = 0.0f;
		float m_AimDistance = 0.0f;
		float m_Time = 0.0f;
		uint8_t m_SeenSurge = 0;
		float m_WardUpAt = -1.0f;
		float m_SurgeTime = -10.0f;
		float m_Fps = 0.0f;
		float m_FpsWindow = 0.0f;
		uint32_t m_FpsFrames = 0;
		uint8_t m_LatchedButtons = 0;
		std::optional<glm::vec3> m_AimPoint;
		std::unordered_map<uint32_t, EntityFx> m_Fx;
		std::vector<Corpse> m_Corpses;
		ChronoMoment m_Chrono;
		struct HorizonView
		{
			glm::vec3 Feet{ 0.0f };
			float Radius = 0.0f;
			float Power = 0.0f;
			uint32_t Seed = 0;
			bool Own = false;
			bool Hostile = false;
			bool Seen = false;
		};
		std::unordered_map<uint32_t, HorizonView> m_Horizons;
		struct OvercastFlare
		{
			uint32_t NetId = 0;
			glm::vec3 Chest{ 0.0f };
			float Age = 0.0f;
		};
		std::vector<OvercastFlare> m_Overcasts;
		std::unordered_map<uint32_t, float> m_SeenDebt;
		bool m_InHorizon = false;
		float m_HorizonCue = 0.0f;
		float m_RealDt = 0.0f;
		float m_ChronoStageClock = 0.0f;
		std::unique_ptr<CharacterLibrary> m_Characters;
		std::unique_ptr<EffectSystem> m_Effects;
		std::unique_ptr<CosmeticVisuals> m_Cosmetics;
		std::unique_ptr<CrawlerSystem> m_Crawlers;
		std::optional<uint32_t> m_MeteorMesh;
		std::array<std::optional<uint32_t>, 4> m_ChunkMeshes;
		std::optional<uint32_t> m_ObeliskMesh;
		SpellMeshes m_SpellMeshes;
		std::unordered_map<uint32_t, SpearPath> m_SpearPaths;
		std::vector<SpikeRuin> m_SpikeRuins;
		std::vector<SpikeShard> m_SpikeShards;
		std::vector<NovaField> m_NovaFields;
		std::vector<VoidWell> m_VoidWells;
		std::unordered_map<uint32_t, ShieldView> m_Shields;
		std::vector<HexShieldShard> m_ShieldShards;
		std::unordered_map<uint32_t, WardView> m_Wards;
		std::vector<DiamondShard> m_WardShards;
		std::array<std::vector<uint32_t>, size_t(Critter::Count)> m_Critters;
		std::array<std::vector<uint32_t>, 12> m_ChessMeshes;
		uint32_t m_ChessSeen = UINT32_MAX;
		std::vector<uint16_t> m_ChessSeenMoves;
		Chess::Position m_ChessSeenPosition;
		Chess::Verdict m_ChessSeenResult = Chess::Verdict::Playing;
		std::vector<std::string> m_ChessNotation;
		std::array<std::vector<Chess::Piece>, 2> m_ChessCaptured;
		std::vector<ChessGlide> m_ChessGlides;
		std::vector<ChessSink> m_ChessSinks;
		int32_t m_ChessPick = -1;
		std::optional<std::pair<uint8_t, uint8_t>> m_ChessPromotion;
		std::optional<ChessPending> m_ChessPending;
		std::optional<std::pair<size_t, uint16_t>> m_ChessVoiced;
		WorldCamera m_Camera;
		SceneLighting m_Lighting;
		std::vector<DamageNumber> m_DamageNumbers;
		uint32_t m_HitCounter = 0;
		std::vector<Notice> m_Notices;
		uint32_t m_SavedSpellsVersion = 0;
		uint32_t m_SavedFeatsVersion = 0;
		uint32_t m_SavedStyleVersion = 0;
		uint32_t m_SpellsSentEpoch = UINT32_MAX;
		float m_SaveTimer = -1.0f;
		float m_WishCooldown = 0.0f;
		float m_CameraGlide = 0.0f;
		float m_Zoom = 1.0f;
		float m_ZoomTarget = 1.0f;
		uint64_t m_SeenStarlit = 0;
		bool m_StarlitKnown = false;
		float m_SeenLeviathan = -1.0f;
		LevelRenderer m_LevelRenderer;
		std::future<void> m_LevelBuild;
		bool m_WorldShown = false;
		std::unordered_map<uint32_t, Flight> m_ProjectileHeights;
		std::unordered_map<uint32_t, Body> m_BodyHeights;
		std::unordered_map<uint32_t, ArcChannel> m_Arcs;
		std::vector<ArcFade> m_ArcFades;
		std::vector<DarkOrbLook> m_OrbFades;
		std::vector<SpearImpale> m_Impales;
		std::vector<BladeSlash> m_BladeSlashes;
		std::vector<BladeFade> m_BladeFades;
		std::vector<SwordPiece> m_SwordPieces;
		std::vector<SwordSpire> m_SwordSpires;
		std::vector<EnergyStream> m_EnergyStreams;
		std::vector<EclipseRing> m_EclipseRings;
		std::vector<EclipseLook> m_EclipseBursts;
		mutable std::unordered_map<uint32_t, std::pair<glm::vec3, float>> m_WandTips;
		mutable std::unordered_map<uint32_t, glm::vec3> m_ChestShift;
		struct Flame
		{
			glm::vec3 Position{ 0.0f };
			float Life = 0.0f;
			uint32_t Key = 0;
			float Scale = 0.85f;
			bool Molten = false;
		};
		std::vector<Flame> m_Flames;
		struct LingerZone
		{
			glm::vec3 Position{ 0.0f };
			float Radius = 1.0f;
			float Grow = 0.0f;
			float Life = 0.0f;
			float Age = 0.0f;
			uint32_t Key = 0;
			Element Damages = Element::Physical;
		};
		std::vector<LingerZone> m_Zones;
		struct FireballBurst
		{
			glm::vec3 Ground{ 0.0f };
			float Radius = 1.0f;
			float Power = 0.0f;
			float Age = 0.0f;
			uint32_t Seed = 0;
			bool Comet = false;
			float Smoke = 1.0f;
		};
		std::vector<FireballBurst> m_FireballBursts;
		std::vector<std::pair<glm::vec3, float>> m_CometDust;
		struct CometChunk
		{
			glm::vec3 Position{ 0.0f };
			glm::vec3 Velocity{ 0.0f };
			glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
			float Angle = 0.0f;
			float Spin = 0.0f;
			float Size = 0.1f;
			float Age = 0.0f;
			float Life = 1.0f;
			uint64_t Key = 0;
			uint8_t Mesh = 0;
			bool Cold = false;
			uint32_t Model = UINT32_MAX;
		};
		std::vector<CometChunk> m_CometChunks;
		uint32_t m_CometChunkKeys = 0;
		uint32_t m_FlameKeys = 0;
		int32_t m_HoveredPortal = -1;
		int32_t m_ReachablePortal = -1;
		uint8_t m_PendingInteract = 0;
		bool m_SuppressPrimary = false;
		uint32_t m_SeenTeleports = 0;
		float m_Fade = 0.0f;
		std::string m_Hint;
		float m_HintTime = 0.0f;
		float m_ManaShort = 0.0f;
		bool m_Overview = false;
		uint32_t m_SeenTravels = 0;
		std::optional<StationKind> m_Station;
		int32_t m_NearStation = -1;
		RunRules m_RunRules;
		MatchRules m_BrawlRules;
		uint32_t m_SoloBots = 1;
		uint32_t m_AutoBots = 0;
		bool m_BotsChosen = false;
		int m_BrawlArena = 0;
		int m_GateTab = 0;
		int m_GateMode = 0;
		CollapsePlan m_SeenPlan;
		bool m_HasPlan = false;
		float m_SeenClock = -1e5f;
		float m_RestoreAge = 1e9f;
		std::vector<uint8_t> m_Risen;
		std::vector<uint8_t> m_Fallen;
		float m_CrumbleCooldown = 0.0f;
		float m_Flash = 0.0f;
		float m_Dusk = 0.0f;
		bool m_LeviathanCalled = false;
		float m_DuskTime = 0.0f;
		float m_Trauma = 0.0f;
		float m_ShakeClock = 0.0f;
		glm::vec2 m_Kick{ 0.0f };
		glm::vec2 m_KickSpeed{ 0.0f };
		float m_Danger = 0.0f;
		float m_DangerLevel = 0.0f;
		float m_ShadeView = 0.0f;
		float m_BlindView = 0.0f;
		float m_ShadePunch = 0.0f;
		float m_ShadeRelease = 0.0f;
		bool m_ShadeWas = false;
		float m_Heartbeat = 0.0f;
		float m_StormClock = -1e9f;
		float m_RitualPulse = 0.0f;
		float m_LastSpireStrike = 0.0f;
		struct BoltMark
		{
			Vec2 Center;
			float Time = 0.0f;
			uint32_t Seed = 0;
		};
		std::vector<BoltMark> m_BoltMarks;
		float m_CalderaClock = -1e9f;
		float m_HeartPhase = 0.0f;
		BrawlPhase m_SeenBrawlPhase = BrawlPhase::Draft;
		uint8_t m_SeenRound = 0;
		uint8_t m_FoughtRound = 0;
		bool m_LoadoutOpen = true;
		bool m_EmoteWheel = false;
		glm::vec2 m_EmoteCenter{ 0.0f };
		glm::vec2 m_PadAim{ 0.0f };
		float m_PadAimIdle = 10.0f;
		Emote m_EmoteChoice = Emote::None;
		float m_EmoteStageClock = 0.0f;
		float m_BasicStageClock = 0.0f;
		uint32_t m_BasicStageTarget = 0;
		float m_ShadeStageClock = 0.0f;
		float m_AshlingStageClock = 0.0f;
		Vec2 m_LastMove;
		bool m_ActMapOpen = false;
		bool m_MerchantOpen = false;
		bool m_GrimoireOpen = false;
		std::array<float, DoorSlots> m_GateRise{};
		ShoreStatus m_SeenShore;
		std::array<float, std::size(ShoreBridges)> m_BridgeRise{};
		float m_ShoreGateRise = 0.0f;
		float m_ShoreFlash = 0.0f;
		glm::vec3 m_ShoreLight{ 0.0f };
		bool m_ShoreLightPlaced = false;
		uint8_t m_GateVote = NoRoom;
		std::optional<Vec2> m_GateStageSpot;
		float m_GateStageClock = 0.0f;
		std::optional<RuneId> m_SelectedRune;
		float m_RuneNote = 0.0f;
		bool m_RuneFighting = false;
		uint32_t m_MerchantRoom = UINT32_MAX;
		std::optional<uint32_t> m_ChosenCard;
		int32_t m_HoveredCard = -1;
		float m_CardReveal = 0.0f;
		float m_TakenAge = 0.0f;
		std::optional<AbilityId> m_SelectedSpell;
		AbilityId m_BookSpell = AbilityId::Count;
		AbilityId m_BookPageSpell = AbilityId::Count;
		float m_BookPageHeight = 0.0f;
		struct CardNews
		{
			uint32_t PlayerId = NoPlayer;
			CardId Card = CardId::Count;
			float Age = 0.0f;
		};
		std::vector<CardNews> m_CardNews;
		std::vector<CardNews> m_ApexNews;
		std::array<CardMask, MaxPlayers> m_KnownCards{};
		bool m_CardsKnown = false;
		std::optional<uint32_t> m_RunPending;
		bool m_RunBanishing = false;
		float m_RunReveal = 0.0f;
		bool m_OffersOpen = false;
		float m_OfferLock = 0.0f;
		float m_OfferFresh = 0.0f;
		RunOffer m_SeenOffer{};
		uint8_t m_SeenOffers = 0;
		bool m_RunPauseSent = false;
		std::unordered_map<uint32_t, float> m_SeenBursts;
		std::vector<std::pair<float, Vec2>> m_RecentKills;
		uint32_t m_Streak = 0;
		uint32_t m_StreakBest = 0;
		uint32_t m_StreakShown = 0;
		float m_StreakIdle = 1e9f;
		float m_StreakPulse = 0.0f;
		float m_StreakFlash = 0.0f;
		float m_StreakFade = 0.0f;
		uint32_t m_MultiCount = 0;
		float m_MultiAge = 1e9f;
		struct FeedEntry
		{
			KillRecord Kill;
			float Age = 0.0f;
		};
		std::vector<FeedEntry> m_Feed;
		MatchPhase m_SeenMatch = MatchPhase::Countdown;
		int32_t m_SeenCountdown = -1;
		bool m_FightHitArmed = false;
		GameMode m_SeenMode = GameMode::Count;
		std::string m_BannerTitle;
		std::string m_BannerText;
		glm::vec4 m_BannerColor{ 1.0f };
		float m_BannerTime = 0.0f;
		bool m_CameraPlaced = false;
		glm::vec3 m_CameraTarget{ 0.0f };
		glm::mat4 m_ViewProjection{ 1.0f };
		Rdn::Extent2D m_Extent;
	};
}
