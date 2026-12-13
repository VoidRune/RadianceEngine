#pragma once
#include "Rendering/Particles.h"
#include <GameShared/Content/Definitions.h>
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Game
{
	class WorldRenderer;
	struct SpellMeshes;

	enum class ParticleKind : uint8_t
	{
		Glow,
		Fire,
		Ember,
		Smoke,
		Spark,
		Frost,
		IceShard,
		Lightning,
		Arcane,
		Poison,
		Heal,
		Dust,
		Bone,
		Shockwave,
		Flash,
		Gold,
		Snow,
		Wind,
		Rain,
		Mote,
		VioletFire,
		VioletEmber,
		EmberFlame,
		HueFlame,
		HueFlameRise,
		HueBlast,
		HueSpark,
		Streak,
		HexShard,
		DiamondShard,
		Obsidian,
		SulfurFire,
		Leaf,
		Spray,
		Mist,
		ShadeFlame,
		Count,
	};

	enum class Fx : uint8_t
	{
		FireTrail,
		FrostTrail,
		BoltTrail,
		IceTrail,
		ArrowTrail,
		PoisonTrail,
		ArcaneTrail,
		ShardTrail,
		Explosion,
		MeteorImpact,
		FrostNova,
		FrostBurst,
		LightningBurst,
		ArrowImpact,
		PoisonSplash,
		ArcaneBurst,
		FireBurst,
		HitPhysical,
		HitFire,
		HitCold,
		HitLightning,
		HitPoison,
		Critical,
		Death,
		Dodge,
		Blink,
		Heal,
		Slam,
		GroundSlam,
		Cyclone,
		Debris,
		CrystalBurst,
		LootSparkle,
		GatewaySwirl,
		CastFire,
		CastFrost,
		CastLightning,
		CastArcane,
		CastNature,
		MeteorTrail,
		Campfire,
		LanternFlame,
		CandleFlame,
		TorchFlame,
		EmberTrail,
		FireballWake,
		Gust,
		Starstep,
		BalloonPop,
		CoinToss,
		BombBurst,
		Snowfall,
		SeaSmoke,
		IceBreak,
		Crumble,
		WindStreak,
		SunDust,
		Rain,
		SpearAura,
		SpearReady,
		SpearRelease,
		SpearCrack,
		SpearShatter,
		SpearDraw,
		SpearPierce,
		SpearBlast,
		SpearSlam,
		SpearBow,
		ShardChip,
		RiftRise,
		RiftBreak,
		DarkWake,
		DarkStrike,
		DarkSnuff,
		SpearTrail,
		SpikeTremor,
		SpikeEruption,
		SpikeCrumble,
		IceCrumble,
		FireballKindle,
		FireballAura,
		FireballReady,
		FireballRing,
		FireballRelease,
		FireballSputter,
		FireballTrail,
		FireballBlast,
		ShieldRaise,
		ShieldImpact,
		ShieldCrack,
		ShieldShatter,
		WardForm,
		WardDeflect,
		WardCrack,
		WardShatter,
		ObsidianForm,
		ObsidianRelease,
		ObsidianTrail,
		ObsidianImpact,
		ObsidianCrumble,
		ObsidianSummon,
		ObsidianKill,
		NovaSpread,
		NovaMist,
		NovaBurst,
		NovaErupt,
		NovaShatter,
		VoidBurst,
		Spindrift,
		StormCrackle,
		SulfurFlame,
		VentSteam,
		GeyserBlast,
		LavaFountain,
		AshFall,
		EmberDrift,
		LavaSplash,
		ForgeSmoke,
		FallSpray,
		AuraEmberHands,
		AuraEmberMantle,
		AuraEmberRise,
		AuraAstralDust,
		AuraCrownMist,
		AuraFrostHands,
		AuraFrostMist,
		AuraFrostFlurry,
		AuraFrostCrownMist,
		FallingLeaves,
		CometDebris,
		WaterSpray,
		WaterMist,
		WaterSplash,
		SwordConjure,
		SwordSpark,
		SwordHit,
		SwordCleave,
		SwordShatter,
		SwordFade,
		SwordAura,
		SwordDust,
		EclipseSlam,
		EclipseBreak,
		EclipseCore,
		AshlingTrail,
		AshlingKindle,
		AshlingSnuff,
		AshlingFade,
		AshlingCall,
		AshlingStrike,
		AshlingLand,
		Tremor,
		ChronoStep,
		ChronoRelease,
		ChronoAir,
		ChronoFlake,
		ShadeMelt,
		ShadeSparks,
		ShadeFlame,
		ShadeReform,
		LingerFire,
		LingerFrost,
		LingerStorm,
		LingerDust,
		LingerPoison,
		Count,
	};

	std::vector<ParticleMaterial> MakeParticleMaterials();
	std::optional<Fx> TrailFor(AbilityId ability);
	std::optional<Fx> ProjectileImpactFor(AbilityId ability);
	std::optional<Fx> EffectBurstFor(AbilityId ability);
	std::optional<Fx> CastFor(AbilityId ability);
	Fx HitFor(Element element);

	class EffectSystem
	{
	public:
		using HeightAt = std::function<float(const glm::vec2&)>;

		explicit EffectSystem(ParticleSystem& particles) : m_Particles(particles) {}

		void Burst(Fx fx, const glm::vec3& position, const glm::vec3& direction = { 0.0f, 1.0f, 0.0f }, float scale = 1.0f, const glm::vec3& tint = glm::vec3(1.0f));
		void Trail(Fx fx, uint64_t key, const glm::vec3& position, float dt, float scale = 1.0f, const glm::vec3& tint = glm::vec3(1.0f));
		void Along(Fx fx, uint64_t key, const glm::vec3& from, const glm::vec3& to, float dt, float scale = 1.0f, const glm::vec3& tint = glm::vec3(1.0f));
		void Stream(Fx fx, const glm::vec3& center, const glm::vec3& direction, float rate, float dt);
		void Converge(uint64_t key, const glm::vec3& target, float radius, float rate, float life, float dt, float size = 1.0f, ParticleKind kind = ParticleKind::Mote, const glm::vec3& tint = glm::vec3(1.0f), float swirl = 0.0f, float arrive = 1.0f);
		void FlameRing(const glm::vec3& center, float radius, float power, const glm::vec3& hue, float spin);
		void CometCrater(const glm::vec3& center, float radius, float smoke = 1.0f);
		void DustSurge(const glm::vec3& center, float radius, const glm::vec3& tint, float amount = 1.0f, uint32_t seed = 0);
		void Mark(const GroundDecal& decal, float life, float fadeIn = 0.05f, float startScale = 1.0f, float endScale = 1.0f, float growTime = 0.25f, float cooling = 0.0f);
		void Spike(const glm::vec3& base, float height, float yaw, float lean, uint32_t variant, float life, float delay = 0.0f);
		void Shockwave(const glm::vec3& ground, float radius, float life, float strength, float width = 0.25f, float facing = 0.0f, float halfArc = 3.1416f, bool real = false);
		void AirShockwave(const glm::vec3& center, float radius, float life, float strength, float width = 0.2f, bool real = false);
		void Impact(AbilityId ability, const glm::vec3& ground, float facing, float scale, const glm::vec3& color, uint32_t seed, const HeightAt& heightAt, float power = 0.0f);
		void Update(float dt, float real);
		void Draw(WorldRenderer& renderer, const SpellMeshes& meshes) const;
		void EndFrame();
		void Clear();

	private:
		struct TrailState
		{
			glm::vec3 Last{ 0.0f };
			std::vector<float> Carry;
			bool Touched = false;
		};

		struct DecalMark
		{
			GroundDecal Decal;
			float Life = 1.0f;
			float FadeIn = 0.05f;
			float StartScale = 1.0f;
			float EndScale = 1.0f;
			float GrowTime = 0.25f;
			float Cooling = 0.0f;
			float Age = 0.0f;
		};

		struct SpikeMark
		{
			glm::vec3 Base{ 0.0f };
			float Height = 0.5f;
			float Lean = 0.0f;
			float Yaw = 0.0f;
			uint32_t Variant = 0;
			float Life = 1.0f;
			float Age = 0.0f;
		};

		struct WaveMark
		{
			glm::vec3 Ground{ 0.0f };
			float Radius = 1.0f;
			float Life = 0.4f;
			float Strength = 0.1f;
			float Width = 0.25f;
			float Facing = 0.0f;
			float HalfArc = 3.1416f;
			float Age = 0.0f;
			bool Air = false;
			bool Real = false;
		};

		struct ConvergeState
		{
			float Carry = 0.0f;
			uint32_t Count = 0;
			bool Touched = false;
		};

		ParticleSystem& m_Particles;
		std::unordered_map<uint64_t, TrailState> m_Trails;
		std::unordered_map<uint64_t, ConvergeState> m_Converges;
		std::vector<DecalMark> m_Marks;
		std::vector<SpikeMark> m_Spikes;
		std::vector<WaveMark> m_Waves;
		std::array<float, size_t(Fx::Count)> m_StreamCarry{};
	};
}
