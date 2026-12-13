#pragma once
#include "Rendering/Particles.h"
#include "Rendering/Trails.h"
#include <GameShared/Content/Definitions.h>
#include <glm/glm.hpp>
#include <array>
#include <bitset>
#include <cstdint>
#include <span>
#include <vector>

namespace Game
{
	class WorldRenderer;

	inline constexpr float SpearTapLength = 0.9f;
	inline constexpr float SpearFullLength = 2.1f;
	inline constexpr float SpearHoldHeight = 1.4f;
	inline constexpr float SpearHoldSide = 0.3f;
	inline constexpr float SpearCrownSteps[] = { 0.15f, 0.4f, 0.65f, 0.9f };
	inline constexpr float SpikeLength = 3.5f;
	inline constexpr float SpikeTilt = 0.75f;
	inline constexpr float SpikeCollarDepth = 1.0f;
	inline constexpr float SpikeSatelliteLag = 0.045f;
	inline constexpr size_t SpikePieces = 5;
	inline constexpr size_t SpikeVariants = 3;
	inline constexpr float SpikeModelCollarDepth = 0.35f;
	struct SpikeSatellite
	{
		float Along;
		float Side;
		float Size;
		float Lean;
		float Yaw;
	};
	inline constexpr SpikeSatellite SpikeSatellites[] = {
		{ 0.95f, 0.4f, 0.44f, -0.22f, 0.35f },
		{ 1.75f, -0.3f, 0.33f, -0.12f, -0.3f },
	};
	inline constexpr float NovaDecalBox = 1.35f;
	inline constexpr float FireballHoldHeight = 1.2f;
	inline constexpr float EmberFlightHeight = 0.9f;
	inline constexpr float EmberFlareSize = 1.7f;
	inline constexpr float FireballHoldReach = 0.45f;
	inline constexpr float FireballBallRadius = 0.2f;
	inline constexpr float FireballBlastHeight = 0.75f;
	inline constexpr float FireballBlastSpin = 1.0f;
	inline constexpr float FireballBlastDome = 0.45f;
	inline constexpr float FireballBlastLight = 6.0f;
	inline constexpr float FireballSteps[] = { 0.33f, 0.66f };
	inline constexpr float CometRockSize = 0.75f;
	inline constexpr float CometBlastFire = 0.8f;
	inline constexpr float CometBlastSmoke = 1.9f;
	inline constexpr float CometBlastLight = 7.0f;
	inline constexpr float CometCraterLife = 10.0f;
	inline constexpr float CometCraterCooling = 0.45f;
	inline constexpr glm::vec3 CometCraterGlow{ 1.6f, 0.52f, 0.13f };
	inline constexpr glm::vec3 CometLight{ 1.0f, 0.4f, 0.1f };
	inline constexpr float ObsidianLength = 0.95f;
	inline constexpr float ObsidianHoldHeight = 1.05f;
	inline constexpr float ObsidianFanReach = 0.5f;
	inline constexpr float ObsidianFanAngle = 2.6f;
	inline constexpr float ObsidianFormSeconds = 0.065f;
	inline constexpr float ObsidianFormStagger = 0.013f;
	inline constexpr float ObsidianSweepStart = 0.07f;
	inline constexpr float ObsidianSweepSeconds = 0.05f;
	inline constexpr float ObsidianMergeSeconds = 0.09f;
	inline constexpr float ObsidianSlashSeconds = 0.2f;
	inline constexpr float ObsidianFadeSeconds = 0.34f;
	inline constexpr float ObsidianStickSeconds = 0.22f;
	inline constexpr glm::vec3 ObsidianSheen{ 0.42f, 0.16f, 0.85f };
	inline constexpr float HexShieldCellSize = 0.15f;
	inline constexpr float HexShieldSphere = 1.25f;
	inline constexpr float HexShieldBack = 0.25f;
	inline constexpr float HexShieldLift = 1.0f;
	inline constexpr float HexShieldTilt = 0.15f;
	inline constexpr float HexShieldHalfWidth = 1.1f;
	inline constexpr float HexShieldHalfTop = 0.85f;
	inline constexpr float HexShieldHalfBottom = 1.42f;
	inline constexpr float HexShieldRaiseSeconds = 0.2f;
	inline constexpr float HexShieldLowerSeconds = 0.2f;
	inline constexpr float HexShieldShatterSeconds = 0.25f;
	inline constexpr float HexShieldCracks[] = { 0.66f, 0.33f };
	inline constexpr glm::vec3 HexShieldColor{ 0.16f, 0.82f, 1.0f };
	inline constexpr size_t HexShieldImpactSlots = 8;
	inline constexpr size_t HexShieldScarSlots = 6;
	inline constexpr size_t HexShieldMaxCells = 192;
	inline constexpr float DiamondFoot = 0.03f;
	inline constexpr float DiamondPavilion = 0.42f;
	inline constexpr float DiamondPavilionRadius = 0.5f;
	inline constexpr float DiamondGirdle = 0.95f;
	inline constexpr float DiamondGirdleRadius = 0.8f;
	inline constexpr float DiamondCrown = 1.6f;
	inline constexpr float DiamondCrownRadius = 0.56f;
	inline constexpr float DiamondApex = 2.75f;
	inline constexpr float DiamondImpactHeight = 1.15f;
	inline constexpr float DiamondFormSeconds = 0.28f;
	inline constexpr float DiamondDissolveSeconds = 0.55f;
	inline constexpr float DiamondCracks[] = { 0.66f, 0.33f };
	inline constexpr glm::vec3 DiamondGold{ 1.0f, 0.85f, 0.55f };
	inline constexpr glm::vec3 DiamondViolet{ 0.78f, 0.62f, 1.0f };
	inline constexpr size_t DiamondImpactSlots = 6;
	inline constexpr size_t DiamondScarSlots = 8;
	inline constexpr float SwordBlade = 1.25f;
	inline constexpr float SwordGuard = 0.1f;
	inline constexpr float SwordFormSeconds = 0.08f;
	inline constexpr float SwordFadeSeconds = 0.26f;
	inline constexpr float SwordLinger = 0.45f;
	inline constexpr float SwordSlashHeight = 0.95f;
	inline constexpr float SwordSweepSeconds = 0.09f;
	inline constexpr float SwordSweepLead = 0.5f;
	inline constexpr float SwordSlashSpread = 0.1f;
	inline constexpr uint32_t SwordGlints = 4;
	inline constexpr glm::vec3 SwordCrystal{ 0.42f, 1.0f, 0.86f };
	inline constexpr glm::vec3 SwordCore{ 0.86f, 1.0f, 0.97f };
	inline constexpr float EclipseArcHeight = 0.8f;
	inline constexpr float EnergyArcWidth = 1.1f;
	inline constexpr float EnergyArcLength = 3.0f;
	inline constexpr float EclipseFillSeconds = 0.22f;
	inline constexpr float EclipseSwingReach = 2.4f;
	inline constexpr float EclipseSwingContact = 0.78f;
	inline constexpr float EclipseHandReach = 0.62f;
	inline constexpr float EclipseExtent = 2.6f;
	inline constexpr float BurstExtent = 1.3f;
	inline constexpr float EclipseHeight = 0.3f;
	inline constexpr float EclipseBurstSeconds = 1.35f;
	inline constexpr glm::vec3 SunGold{ 1.0f, 0.62f, 0.16f };
	inline constexpr glm::vec3 SunCore{ 1.0f, 0.9f, 0.62f };
	inline constexpr glm::vec3 MoonViolet{ 0.42f, 0.34f, 1.0f };

	struct SpellMeshes
	{
		uint32_t Spear = UINT32_MAX;
		std::array<uint32_t, 2> Spike{ UINT32_MAX, UINT32_MAX };
		uint32_t SpikeCollar = UINT32_MAX;
		std::array<std::array<uint32_t, SpikePieces>, SpikeVariants> SpikeParts{};
		std::array<std::array<glm::vec3, SpikePieces>, SpikeVariants> SpikePivots{};
		std::array<std::array<float, SpikePieces>, SpikeVariants> SpikeRadii{};
		std::array<uint32_t, 4> SpikeFrags{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		float CollarDepth = SpikeCollarDepth;
		bool SpikeModel = false;
		std::array<uint32_t, 6> Ice{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 4> Obsidian{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 3> Fang{ UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 5> IceSlivers{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 4> RiftSpikes{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 4> Sprouts{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		uint32_t Sword = UINT32_MAX;
		std::array<uint32_t, 4> SwordShards{ UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX };
		std::array<uint32_t, 3> SwordClusters{ UINT32_MAX, UINT32_MAX, UINT32_MAX };
	};

	struct EarthSpikeLook
	{
		glm::vec3 Base{ 0.0f };
		float Facing = 0.0f;
		float Extend = 1.0f;
		float Collar = 1.0f;
		float Tilt = SpikeTilt;
		float Sway = 0.0f;
		float Scale = 1.0f;
		float Dissolve = 0.0f;
		float Satellite = 1.0f;
		std::array<glm::vec3, std::size(SpikeSatellites)> SatelliteBase{};
		uint32_t Seed = 0;
	};

	struct IceClusterLook
	{
		glm::vec3 Base{ 0.0f };
		float Yaw = 0.0f;
		float Lean = 0.0f;
		float Scale = 1.0f;
		float Sink = 0.0f;
		float Frost = 0.0f;
		float Glow = 0.0f;
		float Melt = 0.0f;
		uint32_t Variant = 0;
		bool Fang = false;
		bool Sprout = false;
	};

	struct IceSpearLook
	{
		glm::vec3 Center{ 0.0f };
		float Facing = 0.0f;
		float Pitch = 0.0f;
		float Roll = 0.0f;
		float Size = 1.0f;
		float Grow = 1.0f;
		float Power = 0.0f;
		float Flash = 0.0f;
		float Fracture = 0.0f;
		float Ground = 0.0f;
		bool Flying = false;
	};

	struct CrystalSwordLook
	{
		glm::vec3 Grip{ 0.0f };
		glm::vec3 Forward{ 1.0f, 0.0f, 0.0f };
		glm::vec3 Flat{ 0.0f, 1.0f, 0.0f };
		float Scale = 1.0f;
		float Form = 1.0f;
		float Fade = 0.0f;
		float Glow = 0.0f;
		float Ground = 0.0f;
	};

	struct CrystalShardLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
		glm::vec3 Up{ 1.0f, 0.0f, 0.0f };
		float Size = 1.0f;
		float Glow = 0.0f;
		float Fade = 0.0f;
		float Ground = 0.0f;
		uint32_t Variant = 0;
		bool Cluster = false;
	};

	struct EnergyArc
	{
		std::array<glm::vec3, 26> Points{};
		float Size = 1.0f;
		float Glow = 0.0f;
		float Meld = 0.0f;
		float Fade = 0.0f;
		float Rest = 1.0f;
		float Travel = 0.0f;
		float Surge = 0.0f;
		float Flash = 0.0f;
		bool Sun = true;
	};

	struct EclipseCourse
	{
		glm::vec2 Center{ 0.0f };
		float Axis = 0.0f;
		float Distance = 1.0f;
		float Seconds = 1.0f;
		float Close = 0.2f;
		float Ring = 1.0f;
	};

	struct EclipseLook
	{
		glm::vec3 Ground{ 0.0f };
		float Facing = 0.0f;
		float Radius = 2.0f;
		float Age = 0.0f;
		float Contact = 1.2f;
		uint32_t Seed = 0;
	};

	struct SwordSlashLook
	{
		glm::vec3 Center{ 0.0f };
		float Facing = 0.0f;
		float Reach = 2.5f;
		float HalfArc = 1.2f;
		float Age = 0.0f;
		float Life = 0.26f;
		bool Backhand = false;
		uint32_t Seed = 0;
	};

	struct SwordCleaveLook
	{
		glm::vec3 Ground{ 0.0f };
		float Facing = 0.0f;
		float Reach = 3.3f;
		float Width = 0.9f;
		float Age = 0.0f;
		float Life = 0.32f;
		uint32_t Seed = 0;
	};

	struct ObsidianLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Forward{ 1.0f, 0.0f, 0.0f };
		float Roll = 0.0f;
		float Size = 1.0f;
		float Grow = 1.0f;
		float Glint = 0.0f;
		float Flash = 0.0f;
		float Sweep = -1.0f;
		float Dissolve = 0.0f;
		float Ground = 0.0f;
		uint32_t Variant = 0;
	};

	struct BladeSlash
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Axis{ 1.0f, 0.0f, 0.0f };
		float Age = 0.0f;
		float Size = 1.0f;
		float Kill = 0.0f;
	};

	struct FlameLook
	{
		glm::vec3 Base{ 0.0f };
		glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
		float Width = 0.1f;
		float Height = 0.3f;
		glm::vec3 Color{ 1.3f, 0.57f, 0.15f };
		float Wild = 0.5f;
		float Speed = 2.0f;
		float Comet = 0.0f;
		float Additive = 0.3f;
		float Emission = 0.35f;
		uint32_t Seed = 0;
	};

	struct FireballLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Forward{ 1.0f, 0.0f, 0.0f };
		float Size = 1.0f;
		float Grow = 1.0f;
		float Power = 0.0f;
		float Flash = 0.0f;
		float Ground = 0.0f;
		bool Grounded = false;
		bool Flying = false;
	};

	struct FireballBlastLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Ground{ 0.0f };
		float Radius = 1.0f;
		float Power = 0.0f;
		float Age = 0.0f;
	};

	struct CometLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Direction{ 0.0f, -1.0f, 0.0f };
		float Scale = 1.0f;
		float Progress = 0.0f;
	};

	struct CometBlastLook
	{
		glm::vec3 Ground{ 0.0f };
		float Radius = 1.0f;
		float Age = 0.0f;
		float Smoke = 1.0f;
	};

	inline constexpr float AshlingBodyScale = 1.05f;
	inline constexpr float AshlingHover = 0.38f;
	inline constexpr glm::vec3 AshlingLight{ 1.0f, 0.42f, 0.12f };

	struct AshlingLook
	{
		glm::vec3 Ground{ 0.0f };
		float Lift = 0.0f;
		float Facing = 0.0f;
		float Size = 1.0f;
		float Squash = 1.0f;
		float Lean = 0.0f;
		float Sweep = 0.0f;
		float Bend = 0.0f;
		float Fierce = 0.0f;
		float Fade = 0.0f;
		float Glow = 1.0f;
		float Weary = 0.0f;
	};

	struct HexShieldImpact
	{
		glm::vec2 Point{ 0.0f };
		float Age = 1e3f;
		float Strength = 0.0f;
	};

	struct HexShieldLook
	{
		glm::vec3 Base{ 0.0f };
		float Facing = 0.0f;
		float Raise = 0.0f;
		float Guard = 1.0f;
		float Flash = 0.0f;
		float Shatter = 0.0f;
		std::array<HexShieldImpact, HexShieldImpactSlots> Impacts{};
		uint32_t ImpactHead = 0;
		std::array<glm::vec2, HexShieldScarSlots> Scars{};
		uint32_t ScarCount = 0;
		std::bitset<HexShieldMaxCells> Popped;
		uint32_t Seed = 0;
	};

	struct HexShieldCell
	{
		glm::vec2 Point{ 0.0f };
		float Rim = 0.0f;
		uint32_t Seed = 0;
	};

	struct HexShieldShard
	{
		glm::vec3 Position{ 0.0f };
		glm::vec3 Velocity{ 0.0f };
		glm::vec3 Right{ 1.0f, 0.0f, 0.0f };
		glm::vec3 Up{ 0.0f, 1.0f, 0.0f };
		glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
		glm::vec2 Plane{ 0.0f };
		float Spin = 0.0f;
		float Size = 0.1f;
		float Floor = 0.0f;
		float Age = 0.0f;
		float Life = 1.0f;
		uint32_t Seed = 0;
	};

	struct DiamondImpact
	{
		glm::vec3 Point{ 0.0f };
		float Age = 1e3f;
		float Strength = 0.0f;
	};

	struct DiamondWardLook
	{
		glm::vec3 Base{ 0.0f };
		float Age = 0.0f;
		float Fade = 1.0f;
		float Dissolve = 0.0f;
		float Ward = 1.0f;
		float Flash = 0.0f;
		float Spin = 0.0f;
		std::array<DiamondImpact, DiamondImpactSlots> Impacts{};
		std::array<glm::vec3, DiamondScarSlots> Scars{};
		uint32_t ScarCount = 0;
		uint32_t Seed = 0;
	};

	struct DiamondShard
	{
		std::array<glm::vec3, 3> Corners{};
		glm::vec3 Center{ 0.0f };
		glm::vec3 Velocity{ 0.0f };
		glm::vec3 Axis{ 0.0f, 1.0f, 0.0f };
		float Spin = 0.0f;
		float Angle = 0.0f;
		float Floor = 0.0f;
		float Age = 0.0f;
		float Life = 1.0f;
		uint32_t Seed = 0;
	};

	inline constexpr glm::vec3 ArcCore{ 1.5f, 1.75f, 2.2f };
	inline constexpr glm::vec3 ArcGlow{ 0.24f, 0.36f, 1.0f };
	inline constexpr glm::vec3 StormCore{ 1.85f, 1.75f, 2.3f };
	inline constexpr glm::vec3 StormGlow{ 0.46f, 0.28f, 1.0f };
	inline constexpr float ArcFadeSeconds = 0.16f;
	inline constexpr float ArcSparkSeconds = 0.14f;
	inline constexpr float StormBoltSeconds = 0.26f;
	inline constexpr uint32_t StormGroundArcs = 7;

	struct StormStrikeLook
	{
		glm::vec3 Ground{ 0.0f };
		float Radius = 1.3f;
		float Age = 0.0f;
		uint32_t Seed = 0;
		float Scale = 1.0f;
		std::array<glm::vec3, StormGroundArcs> Ends{};
	};

	struct RuneCircle
	{
		glm::vec3 Center{ 0.0f };
		float Radius = 1.0f;
		glm::vec3 Color{ 1.0f };
		float Intensity = 1.0f;
		float Spin = 0.35f;
		float Progress = -1.0f;
		float Appear = 1.0f;
		float Inner = 0.0f;
		uint32_t Seed = 0;
	};

	enum class SpellMarkKind : uint8_t
	{
		Comet,
		Storm,
		Void,
		Firebomb,
		Aftershock,
		Resonance,
		Ritual,
		Frost,
		Eclipse,
	};

	struct SpellMark
	{
		glm::vec3 Center{ 0.0f };
		float Radius = 1.0f;
		float Yaw = 0.0f;
		glm::vec3 Color{ 1.0f };
		float Intensity = 1.0f;
		float Progress = -1.0f;
		float Appear = 1.0f;
		float Fade = 1.0f;
		SpellMarkKind Kind = SpellMarkKind::Comet;
		uint32_t Seed = 0;
		float Inner = 0.0f;
		uint32_t Cells = 0;
	};

	float RingExtent(float radius, float thickness);
	GroundDecal SpellMarkDecal(const SpellMark& mark);
	GroundDecal CraterDecal(const glm::vec3& ground, float extent, const glm::vec3& glow, uint32_t seed);
	GroundDecal FireballCraterDecal(const glm::vec3& ground, float radius, float power, uint32_t seed);
	float FireballCraterCooling(float power);
	void DrawSpellMark(WorldRenderer& renderer, const SpellMark& mark);

	SpellMeshes RegisterSpellMeshes(WorldRenderer& renderer);
	void DrawIceSpear(WorldRenderer& renderer, const SpellMeshes& meshes, const IceSpearLook& look, float time, uint32_t seed);
	float SpikeThrust(float age);
	float SpearSpan(float power);
	glm::vec3 SpearForward(float facing, float pitch);
	void DrawEarthSpike(WorldRenderer& renderer, const SpellMeshes& meshes, const EarthSpikeLook& look);
	glm::mat4 EarthSpikeFrame(const EarthSpikeLook& look);
	void DrawSpikeShard(WorldRenderer& renderer, uint32_t mesh, const glm::mat4& transform, float dissolve, float ground, uint32_t seed);
	void DrawIceCluster(WorldRenderer& renderer, const SpellMeshes& meshes, const IceClusterLook& look);
	uint32_t NovaArmCount(uint32_t seed);
	float NovaArmAngle(uint32_t seed, uint32_t arm);
	void DrawObsidianBlade(WorldRenderer& renderer, const SpellMeshes& meshes, const ObsidianLook& look, float time, uint32_t seed);
	void DrawBladeSlash(WorldRenderer& renderer, const BladeSlash& slash);
	glm::vec3 SwordTip(const CrystalSwordLook& look);
	void DrawCrystalSword(WorldRenderer& renderer, const SpellMeshes& meshes, const CrystalSwordLook& look, float time, uint32_t seed);
	void DrawCrystalShard(WorldRenderer& renderer, const SpellMeshes& meshes, const CrystalShardLook& look, uint32_t seed);
	EclipseCourse GetEclipseCourse(const glm::vec2& center, float axis, float span, float radius);
	float EclipseContact(const EclipseCourse& course);
	bool IsEclipseNear(const EclipseCourse& course);
	glm::vec2 EclipseSwing(const EclipseCourse& course, bool sun, float t);
	glm::vec2 EclipseCoursePoint(const EclipseCourse& course, bool sun, float gap);
	void DrawEnergyArc(WorldRenderer& renderer, const EnergyArc& arc, uint32_t seed);
	void DrawEclipseClose(WorldRenderer& renderer, const EclipseLook& look, float close, float fill, float fade);
	void DrawEclipseBurst(WorldRenderer& renderer, const EclipseLook& look);
	GroundDecal EclipseScarDecal(const glm::vec3& ground, float radius, uint32_t seed);
	void DrawEclipsePath(WorldRenderer& renderer, const glm::vec3& from, const glm::vec3& to, float width, float core, float intensity);
	void DrawSwordSlash(WorldRenderer& renderer, const SwordSlashLook& look);
	void DrawSwordCleave(WorldRenderer& renderer, const SwordCleaveLook& look);
	TrailStyle SwordTrail();
	float FireballViolet(float power);
	glm::vec3 FireballColor(float power);
	glm::vec3 FireballFlameHue(float power);
	glm::vec3 FireballFlameTint(float power);
	void DrawPurpleFireball(WorldRenderer& renderer, const FireballLook& look, float time, uint32_t seed);
	void DrawArcChannel(WorldRenderer& renderer, const glm::vec3& from, const glm::vec3& to, uint32_t seed, float time, float intensity);
	void DrawArcSparks(WorldRenderer& renderer, const glm::vec3& center, uint32_t seed, float reach, float intensity, uint32_t count);
	float ArcFadeIntensity(float age, uint32_t seed, float time);
	float StormStroke(float age);
	glm::vec2 StormArcOffset(uint32_t seed, uint32_t index, float radius);
	void DrawStormLeader(WorldRenderer& renderer, const glm::vec3& ground, float radius, uint32_t seed, float progress, float time);
	void DrawStormBolt(WorldRenderer& renderer, const glm::vec3& ground, uint32_t seed, float age, float scale = 1.0f);
	void DrawStormStrike(WorldRenderer& renderer, const StormStrikeLook& look, float time);
	void DrawStormJump(WorldRenderer& renderer, const glm::vec3& from, const glm::vec3& to, uint32_t seed, float age, float time);
	float FireballBlastFire(float power);
	float FireballBlastSmoke(float power);
	float FireballBlastLife(float power);
	void DrawFireballBlast(WorldRenderer& renderer, const FireballBlastLook& look, uint32_t seed);
	void DrawComet(WorldRenderer& renderer, const CometLook& look, float time, uint32_t seed);
	void DrawCometBlast(WorldRenderer& renderer, const CometBlastLook& look, uint32_t seed);
	glm::vec3 AshlingCenter(const AshlingLook& look);
	void DrawAshling(WorldRenderer& renderer, const AshlingLook& look, float time, uint32_t seed);
	TrailStyle AshlingTrail(float strength);
	std::span<const HexShieldCell> HexShieldCells();
	glm::vec3 HexShieldPoint(const glm::vec3& base, float facing, const glm::vec2& point, glm::vec3* normal = nullptr);
	glm::vec2 HexShieldLocal(const glm::vec3& base, float facing, const glm::vec3& world);
	void DrawHexShield(WorldRenderer& renderer, const HexShieldLook& look, float time);
	float HexShieldRim(const glm::vec2& point);
	void ShatterHexShield(HexShieldLook& look, std::vector<HexShieldShard>& shards);
	void UpdateHexShards(std::vector<HexShieldShard>& shards, float dt);
	void DrawHexShards(WorldRenderer& renderer, std::span<const HexShieldShard> shards);
	glm::vec3 DiamondPoint(const glm::vec3& base, const glm::vec3& toward, float height, glm::vec3* normal = nullptr);
	glm::vec3 DiamondLocal(const DiamondWardLook& look, const glm::vec3& world);
	void DrawDiamondWard(WorldRenderer& renderer, const DiamondWardLook& look, float time);
	void DrawDiamondCaustics(WorldRenderer& renderer, const DiamondWardLook& look, const glm::vec3& sunDirection);
	void ShatterDiamondWard(const DiamondWardLook& look, std::vector<DiamondShard>& shards);
	void UpdateDiamondShards(std::vector<DiamondShard>& shards, float dt);
	void DrawDiamondShards(WorldRenderer& renderer, std::span<const DiamondShard> shards);
	void DrawCrystalWard(WorldRenderer& renderer, const glm::vec3& base, const glm::vec3& eye, float form, float time, uint32_t seed);

	void DrawRuneCircle(WorldRenderer& renderer, const RuneCircle& circle);
	void DrawGroundRing(WorldRenderer& renderer, const glm::vec3& center, float radius, const glm::vec3& color, float intensity, float thickness, float dashes = 0.0f, float spin = 0.0f, uint32_t pattern = 0);
	void DrawGroundGlow(WorldRenderer& renderer, const glm::vec3& center, float radius, const glm::vec3& color, float intensity);
	void DrawContactShadow(WorldRenderer& renderer, const glm::vec3& center, float radius, float strength);
	void DrawSectorTelegraph(WorldRenderer& renderer, const glm::vec3& apex, float facing, float reach, float halfArc, const glm::vec3& color, float intensity, float progress, float appear = 1.0f);
	void DrawLaneTelegraph(WorldRenderer& renderer, const glm::vec3& start, float facing, float length, float width, const glm::vec3& color, float intensity, float progress, float appear = 1.0f);

	void DrawGlow(WorldRenderer& renderer, const glm::vec3& position, float size, const glm::vec3& color, float softness = 0.2f);
	void DrawStar(WorldRenderer& renderer, const glm::vec3& position, float size, const glm::vec3& color, float rotation = 0.0f);
	void DrawFloatingRing(WorldRenderer& renderer, const glm::vec3& center, float radius, const glm::vec3& color, float thickness);
	void DrawBloodBubble(WorldRenderer& renderer, const glm::vec3& center, const glm::vec3& eye, float radius, const glm::vec3& color, float strength, float flash, uint32_t seed);
	void DrawBeam(WorldRenderer& renderer, const glm::vec3& base, float height, float width, const glm::vec3& color, float emission = 1.0f);
	void DrawStreak(WorldRenderer& renderer, const glm::vec3& from, const glm::vec3& to, float width, const glm::vec3& color);
	void DrawSlash(WorldRenderer& renderer, const glm::vec3& center, float facing, float reach, float halfArc, float sweep, const glm::vec3& color, bool mirrored, float inner = 0.45f);
	void DrawProjectileVisual(WorldRenderer& renderer, AbilityId ability, const glm::vec3& center, float facing, const glm::vec3& color, float time, uint32_t seed, const glm::vec3& owner = glm::vec3(0.0f));
	TrailStyle ProjectileTrail(AbilityId ability, float power = 0.0f, float size = 1.0f);
	TrailStyle DashTrail(const glm::vec3& color);
	TrailStyle WandTrail(const glm::vec3& color);

	void DrawShockwave(WorldRenderer& renderer, const glm::vec3& ground, float radius, float width, float strength, float facing = 0.0f, float halfArc = 3.1416f);
	void DrawAirShockwave(WorldRenderer& renderer, const glm::vec3& center, float radius, float width, float strength);
	void DrawHeatHaze(WorldRenderer& renderer, const glm::vec3& center, float radius, float strength, float frequency, float rise, uint32_t seed);
	void DrawFlame(WorldRenderer& renderer, const FlameLook& look);
	void DrawImplosion(WorldRenderer& renderer, const glm::vec3& center, float radius, float strength, float phase, uint32_t pulses = 3);
	void DrawGravityLens(WorldRenderer& renderer, const glm::vec3& center, float horizon, float einstein, const glm::vec3& ring, float strength = 1.0f);
}
