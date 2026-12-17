#pragma once
#include "Rendering/Animation.h"
#include "Rendering/Distortion.h"
#include "Rendering/Glass.h"
#include "Rendering/Grass.h"
#include "Rendering/Lake.h"
#include "Rendering/Lightning.h"
#include "Rendering/Void.h"
#include "Rendering/Blast.h"
#include "Rendering/Sun.h"
#include "Rendering/Portal.h"
#include "Rendering/Lighting.h"
#include "Rendering/ModelLibrary.h"
#include "Rendering/Particles.h"
#include "Rendering/PeakRelief.h"
#include "Rendering/PostProcess.h"
#include "Rendering/RadianceCascades.h"
#include "Rendering/Trails.h"
#include <GameShared/Content/Props.h>
#include <RadianceEngine/Graphics/RenderGraph.h>
#include <RadianceEngine/Graphics/ResourceAllocator.h>
#include <glm/glm.hpp>
#include <array>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Game
{
	inline constexpr uint32_t NoPalette = UINT32_MAX;
	inline constexpr uint32_t MeshLayered = 4;
	inline constexpr uint32_t MeshWet = 8;
	inline constexpr uint32_t MeshVertexTint = 16;
	inline constexpr uint32_t MeshLavaGlow = 32;
	inline constexpr uint32_t MeshWater = 128;
	inline constexpr uint32_t MeshGround = 256;
	inline constexpr uint32_t MeshSplat = 512;
	inline constexpr uint32_t MeshVeins = 1024;
	inline constexpr uint32_t MeshAccentTrim = 2048;
	inline constexpr uint32_t MeshAccentDye = 4096;
	inline constexpr uint32_t MeshCrystal = 8192;
	inline constexpr uint32_t MeshIce = 16384;
	inline constexpr uint32_t MeshCliff = 32768;
	inline constexpr uint32_t MeshTwoTone = 65536;
	inline constexpr uint32_t MeshBright = 131072;
	inline constexpr uint32_t MeshUnderGlow = 524288;
	inline constexpr uint32_t MeshRock = 1048576;
	inline constexpr uint32_t MeshSeam = 2097152;
	inline constexpr uint32_t MeshFlow = 4194304;
	inline constexpr uint32_t MeshObsidian = 8388608;
	inline constexpr uint32_t MeshMetal = 16777216;
	inline constexpr uint32_t MeshHeated = 33554432;
	inline constexpr uint32_t MeshPolished = 67108864;
	inline constexpr uint32_t MeshHero = 134217728;
	inline constexpr uint32_t MeshDeep = 268435456;
	inline constexpr uint32_t MeshHeartbeat = 536870912;
	inline constexpr uint32_t MeshWorn = 1073741824;
	inline constexpr uint32_t MeshShade = 2147483648u;
	inline constexpr uint32_t MaterialTranslucent = 256;
	inline constexpr uint32_t MaterialIce = 512;

	struct LevelMeshDesc
	{
		uint32_t FirstIndex = 0;
		uint32_t IndexCount = 0;
		uint32_t Material = 0;
		uint32_t Layer = 0;
		uint32_t Flags = 0;
		bool River = false;
		glm::vec4 Absorb{ 0.0f };
		glm::vec4 Look{ 0.0f };
	};

	struct BoxSurface
	{
		float Roughness = 0.8f;
		float Metallic = 0.0f;
		bool Cut = false;
	};

	struct BoxInstance
	{
		glm::vec4 CenterYaw;
		glm::vec4 HalfExtents;
		glm::vec4 ColorEmission;
		glm::vec4 Surface;
	};

	struct ModelInstance
	{
		glm::vec4 Rows[3];
		glm::vec4 Tint;
		glm::vec4 Shading;
		glm::uvec4 Info;
		glm::vec4 Accent{ 0.0f };
		glm::vec4 Flash{ 0.0f };
		glm::vec4 Dissolve{ 0.0f };
		glm::vec4 Burn{ 0.0f };
	};

	struct ModelDissolve
	{
		float Amount = 0.0f;
		glm::vec3 Edge{ 0.0f };
		float Width = 0.07f;
		float Scale = 3.0f;
		float Sweep = 0.0f;
		float Seed = 0.0f;
	};

	struct EffectMaterial
	{
		glm::vec3 Color{ 1.0f };
		float Roughness = 0.5f;
		float Metallic = 0.0f;
		glm::vec3 Emission{ 0.0f };
		float Translucency = 0.0f;
		float Transmission = 0.0f;
		float Ior = 1.5f;
		glm::vec3 Absorption{ 0.0f };
		bool Ice = false;
	};

	class WorldRenderer
	{
	public:
		WorldRenderer(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format colorFormat);
		~WorldRenderer();
		WorldRenderer(const WorldRenderer&) = delete;
		WorldRenderer& operator=(const WorldRenderer&) = delete;

		bool LoadModels(std::span<const ModelPack> packs, TextureQuality quality, uint64_t textureBudget, std::string& error);
		uint64_t GetTextureBytes(TextureQuality quality) const { return m_TextureBytes[size_t(quality)]; }
		uint64_t GetResidentTextureBytes() const { return m_StreamResident + m_TailBytes; }
		uint64_t GetTextureBudget() const { return m_StreamBudget; }
		const ModelLibrary& GetModels() const { return m_Models; }
		uint32_t AddEffectMesh(std::string_view name, const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, const EffectMaterial& material, uint32_t flags = 0);
		uint32_t AddEffectMesh(std::string_view name, const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, uint32_t material, uint32_t flags = 0);
		std::optional<uint32_t> FindEffectMesh(std::string_view name) const;
		void FlushMeshes();
		uint32_t AddLevelGeometry(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, const std::vector<LevelMeshDesc>& meshes);
		void ClearLevelGeometry();
		void SetSkyMask(uint32_t width, uint32_t height, const std::vector<uint8_t>& openness, glm::vec2 origin, glm::vec2 size);
		void SetLavaLight(uint32_t width, uint32_t height, const std::vector<uint8_t>& coverage, glm::vec2 origin, glm::vec2 size);
		std::optional<uint32_t> FindMaterialSlot(std::string_view name) const;
		uint32_t GetPlainMaterial() const { return m_PlainMaterial; }
		void AddMeshFlags(uint32_t mesh, uint32_t flags)
		{
			if (mesh < m_DrawMeshes.size())
				m_DrawMeshes[mesh].Flags |= flags;
		}
		void SetMeshMaterial(uint32_t mesh, uint32_t material)
		{
			if (mesh < m_DrawMeshes.size())
				m_DrawMeshes[mesh].Material = m_DrawMeshes[mesh].Layer = material;
		}
		void SetFrozenLiquid(bool frozen) { m_FrozenLiquid = frozen; }
		void SubmitUnder(uint32_t mesh, const ModelInstance& instance);
		void SetIceField(int32_t width, int32_t height, std::span<const glm::vec4> field, float wallLow, float wallHigh);
		void DrawLakeLight(const LakeLight& light) { if (m_Lake) m_Lake->AddLight(light); }
		void SetLakeBeast(const glm::vec4& beast) { if (m_Lake) m_Lake->SetBeast(beast); }
		void SetLakeFullResolution(bool full) { m_LakeFullResolution = full; }
		void SetGroundRelief(const PeakRelief* relief) { m_Relief = relief; }
		std::optional<int32_t> FindEnvironment(std::string_view name) const;
		ParticleSystem& GetParticles() { return *m_Particles; }
		PostProcess& GetPost() { return *m_Post; }
		DebugView GetDebugView() const { return m_View; }
		void SetDebugView(DebugView view) { m_View = view; }
		ShadowQuality GetShadowQuality() const { return m_ShadowQuality; }
		void SetShadowQuality(ShadowQuality quality) { m_ShadowQuality = quality; }
		GiQuality GetGiQuality() const { return m_GiQuality; }
		void SetGiQuality(GiQuality quality) { m_GiQuality = quality; }
		float GetGuardBand() const { return HasGi() ? GiPresets[size_t(m_GiQuality)].GuardBand : 0.0f; }

		void Begin(const WorldCamera& camera, const SceneLighting& lighting, float focusHeight = 0.0f, bool fadeBelowFocus = true);
		void SetSight(const glm::vec3& feet, bool enabled) { m_Constants.Sight = glm::vec4(feet, enabled ? 1.0f : 0.0f); }
		void SetChrono(const ChronoView& chrono) { m_Chrono = chrono; }
		void Draw(MeshKind mesh, const glm::vec3& center, const glm::vec3& halfExtents, const glm::vec3& color, float yaw = 0.0f, float emission = 0.0f, float ground = 0.0f, const BoxSurface& surface = {});
		void DrawBox(const glm::vec3& center, const glm::vec3& halfExtents, const glm::vec3& color, float yaw = 0.0f, float emission = 0.0f, float ground = 0.0f, const BoxSurface& surface = {}) { Draw(MeshKind::Box, center, halfExtents, color, yaw, emission, ground, surface); }
		void DrawShadowCaster(MeshKind mesh, const glm::vec3& center, const glm::vec3& halfExtents, float yaw = 0.0f);
		void DrawLava(const glm::vec4& area, float height, float time);
		uint32_t AddPalette(const JointMatrices& skin, uint32_t joints);
		void DrawModel(uint32_t mesh, const glm::mat4& transform, uint32_t palette = NoPalette, const glm::vec4& tint = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), float emission = 0.0f, float ground = 0.0f, const glm::vec4& accent = glm::vec4(0.0f), uint32_t accentFlags = 0, const glm::vec4& flash = glm::vec4(0.0f), const ModelDissolve& dissolve = {});
		ModelInstance MakeModelInstance(uint32_t mesh, const glm::mat4& transform, uint32_t palette = NoPalette, const glm::vec4& tint = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), float emission = 0.0f, float ground = 0.0f, const glm::vec4& accent = glm::vec4(0.0f), uint32_t accentFlags = 0, const glm::vec4& flash = glm::vec4(0.0f), const ModelDissolve& dissolve = {}) const;
		static void SetDissolve(ModelInstance& instance, const ModelDissolve& dissolve);
		void SubmitModel(uint32_t mesh, const ModelInstance& instance, bool shadowOnly = false);
		void DrawSprite(const ParticleSprite& sprite) { m_Particles->DrawSprite(sprite); }
		void DrawDecal(const GroundDecal& decal);
		void StampGrass(const GroundDecal& decal);
		void DrawLight(const SpellLight& light);
		bool GetTranslucency() const { return m_Translucency; }
		void SetTranslucency(bool enabled) { m_Translucency = enabled; }
		void SetPointLights(bool enabled) { m_PointLights = enabled; }
		void SetCulling(bool enabled) { m_Culling = enabled; }
		void SetLods(bool enabled) { m_Lods = enabled; }
		void SetRenderScale(float scale) { m_RenderScale = std::clamp(scale, 0.5f, 1.0f); }
		float GetRenderScale() const { return m_RenderScale; }
		void SetAntiAliasing(AntiAliasing mode)
		{
			m_Supersample = SupersampleFactors[size_t(mode)];
			m_Post->Smaa = mode != AntiAliasing::Off;
		}
		void SetGlassModels(bool enabled) { m_GlassModels = enabled; }
		void DrawFacet(const GlassFacet& facet) { m_Glass->Draw(facet); }
		uint32_t AddShield(const EnergyShield& shield) { return m_Glass->AddShield(shield); }
		void DrawCell(const EnergyCell& cell) { m_Glass->DrawCell(cell); }
		void DrawFish(const glm::vec4& fish) { m_Glass->DrawFish(fish); }
		void DrawRipple(const glm::vec4& ripple) { m_Glass->DrawRipple(ripple); }
		void DrawDistortion(const Distorter& distorter) { m_Distortion->Draw(distorter); }
		void DrawTrail(uint64_t key, const glm::vec3& position, const TrailStyle& style, float strength = 1.0f) { m_Trails->Emit(key, position, style, strength); }
		void DrawRibbon(std::span<const glm::vec3> points, const TrailStyle& style, uint32_t seed, float strength = 1.0f) { m_Trails->Weave(points, style, seed, strength); }
		TrailRenderer& GetTrails() { return *m_Trails; }
		GrassRenderer& GetGrass() { return *m_Grass; }
		void SetGrassField(const GrassField& field);
		void SetMaterialLook(uint32_t slot, const glm::vec3& tint, float relief, float joint);
		void SetReliefMask(uint32_t slot, uint32_t width, uint32_t height, const std::vector<uint8_t>& mask, glm::vec2 origin, float step);
		void SetGrassQuality(GrassQuality quality) { m_Grass->Quality = quality; }
		GrassQuality GetGrassQuality() const { return m_Grass->Quality; }
		void DrawLightning(const LightningShape& bolt) { m_Lightning->Draw(bolt); }
		VoidRenderer& GetVoid() { return *m_Void; }
		BlastRenderer& GetBlast() { return *m_Blast; }
		AshlingRenderer& GetAshlings() { return *m_Ashlings; }
		SunRenderer& GetSun() { return *m_Sun; }
		PortalRenderer& GetPortal() { return *m_Portal; }
		ScreenDistortion& GetDistortion() { return *m_Distortion; }
		void Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex, const std::array<float, 4>& clearColor);

		bool IsReady() const { return m_Pipeline != nullptr; }
		uint32_t GetInstanceCount() const { return m_LastCount; }

	private:
		struct MeshRange
		{
			uint32_t FirstVertex = 0;
			uint32_t VertexCount = 0;
		};

		struct DrawMesh
		{
			uint32_t FirstIndex = 0;
			uint32_t IndexCount = 0;
			uint32_t Material = 0;
			uint32_t Layer = 0;
			uint32_t Flags = 0;
			bool Skinned = false;
			bool Glows = false;
			bool AlphaTested = false;
			uint32_t Glass = UINT32_MAX;
			glm::vec3 Min{ 1.0f };
			glm::vec3 Max{ -1.0f };
			std::array<MeshLod, MaxMeshLods> Lods{};
			uint32_t LodCount = 0;
		};

		static constexpr uint32_t LodLevels = MaxMeshLods + 1;
		static constexpr uint32_t ShadowKey = 1;
		static constexpr uint32_t ViewKey = ShadowKey + LodLevels;
		using LodCounts = std::array<uint32_t, ViewKey + LodLevels>;

		struct GlassSurface
		{
			glm::vec4 Absorb{ 0.0f };
			glm::vec4 Look{ 0.0f };
			glm::vec3 Min{ 0.0f };
			glm::vec3 Max{ 0.0f };
			bool Water = false;
			bool River = false;
		};

		struct MaterialGpu
		{
			uint32_t Albedo = 0;
			uint32_t Surface = 0;
			uint32_t Normal = 0;
			uint32_t Flags = 0;
			glm::vec4 Color{ 1.0f };
			glm::vec4 Params{ 1.0f, 1.0f, 1.0f, 0.0f };
			glm::vec4 Extra{ 0.0f };
		};

		struct EnvironmentGpu
		{
			std::unique_ptr<Rdn::GpuImage> Image;
			std::array<glm::vec4, 9> Irradiance{};
			uint32_t MipCount = 1;
		};

		struct PushConstants
		{
			glm::mat4 ViewProjection;
			glm::vec4 Focus;
			glm::vec4 Eye{ 0.0f };
			glm::vec4 Sight{ 0.0f };
		};

		static constexpr uint32_t BaseConstantsSize = uint32_t(sizeof(glm::mat4) + sizeof(glm::vec4));

		struct LavaConstants
		{
			glm::mat4 ViewProjection;
			glm::vec4 Params;
		};

		bool HasGi() const { return m_GiQuality != GiQuality::Off && m_Gi && m_Gi->IsReady() && m_Deferred && m_Deferred->HasGi(); }
		bool CreatePipeline();
		bool CreateModelPipeline();
		bool CreateLavaPipeline();
		void EnsureLavaTexture();
		void CreateShadowPipelines();
		void RenderShadows(Rdn::RenderGraph& graph, Rdn::RGImage shadowMap, const ShadowView& shadow, uint32_t boxCount, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex);
		void RenderBackFaces(Rdn::RenderGraph& graph, Rdn::RGImage target, uint32_t boxCount, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex);
		void RenderCharacters(Rdn::RenderGraph& graph, const GBuffer& gbuffer, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex);
		void RenderXray(Rdn::RenderGraph& graph, Rdn::RGImage scene, const GBuffer& gbuffer, Rdn::Extent2D extent, const WorldCamera& camera, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex);
		void DrawModelRanges(Rdn::CommandBuffer& cmd, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex, bool characters) const;
		void DrawLods(Rdn::CommandBuffer& cmd, size_t mesh, uint32_t first, uint32_t key, uint32_t keys) const;
		void CreateMeshes();
		void EnsureCapacity(uint32_t instances);
		void EnsureModelCapacity(uint32_t instances, uint32_t joints);
		void ReleaseModelData();
		void UploadGeometry(const std::vector<ModelVertex>& levelVertices, const std::vector<uint32_t>& levelIndices);
		void UploadMaterials();
		void BindTextures();
		Rdn::GpuImage* BoundTexture(uint32_t slot) const;
		std::unique_ptr<Rdn::GpuImage> LoadFullTexture(uint32_t index) const;
		void RequestTexture(uint32_t slot, double now);
		void RequestMaterial(uint32_t material, double now);
		void UpdateStreaming();
		void StreamLoop();
		void StopStreaming();
		EnvironmentView GetEnvironmentView() const;

		Rdn::Device& m_Device;
		Rdn::ResourceAllocator& m_Allocator;
		std::unique_ptr<Rdn::Shader> m_VertexShader;
		std::unique_ptr<Rdn::Shader> m_FragmentShader;
		std::unique_ptr<Rdn::Pipeline> m_Pipeline;
		std::unique_ptr<Rdn::Pipeline> m_ShadowPipeline;
		std::unique_ptr<Rdn::Pipeline> m_ModelShadowPipeline;
		std::unique_ptr<Rdn::Pipeline> m_BackPipeline;
		std::unique_ptr<Rdn::Pipeline> m_ModelBackPipeline;
		std::unique_ptr<Rdn::GpuRingBuffer> m_InstanceBuffer;
		std::unique_ptr<Rdn::GpuBuffer> m_MeshBuffer;
		std::array<MeshRange, size_t(MeshKind::Count)> m_Meshes{};
		uint32_t m_Capacity = 0;
		uint32_t m_LastCount = 0;
		std::array<std::vector<BoxInstance>, size_t(MeshKind::Count)> m_Instances;
		std::array<std::vector<BoxInstance>, size_t(MeshKind::Count)> m_ShadowCasters;
		std::array<std::pair<uint32_t, uint32_t>, size_t(MeshKind::Count) * 2> m_BoxRanges{};
		std::vector<BoxInstance> m_Packed;
		PushConstants m_Constants{};
		std::unique_ptr<Rdn::Shader> m_LavaVertexShader;
		std::unique_ptr<Rdn::Shader> m_LavaFragmentShader;
		std::unique_ptr<Rdn::Pipeline> m_LavaPipeline;
		std::unique_ptr<Rdn::Shader> m_IcewaterFragmentShader;
		std::unique_ptr<Rdn::Pipeline> m_IcewaterPipeline;
		std::unique_ptr<Rdn::Shader> m_IceSheetShader;
		std::unique_ptr<Rdn::Pipeline> m_IceSheetPipeline;
		std::unique_ptr<Rdn::GpuRingBuffer> m_IceFieldBuffer;
		std::vector<glm::vec4> m_IceField;
		glm::vec4 m_IceFieldSize{ 1.0f, 1.0f, 0.0f, 1.0f };
		std::unique_ptr<LakeRenderer> m_Lake;
		LakeDraws m_LakeDraws;
		bool m_LakeFullResolution = true;
		bool m_FrozenLiquid = false;
		std::unique_ptr<Rdn::GpuImage> m_LavaTexture;
		std::vector<BoxInstance> m_LavaQuads;
		std::pair<uint32_t, uint32_t> m_LavaRange{};

		ModelLibrary m_Models;
		std::unique_ptr<Rdn::Shader> m_ModelVertexShader;
		std::unique_ptr<Rdn::Shader> m_ModelFragmentShader;
		std::unique_ptr<Rdn::Shader> m_ModelShadowShader;
		std::unique_ptr<Rdn::Shader> m_ModelBackShader;
		std::unique_ptr<Rdn::Pipeline> m_ModelPipeline;
		std::unique_ptr<Rdn::Shader> m_CrystalFragmentShader;
		std::unique_ptr<Rdn::Pipeline> m_CrystalPipeline;
		std::unique_ptr<Rdn::Pipeline> m_ModelAlphaShadowPipeline;
		std::unique_ptr<Rdn::Shader> m_DissolveVertexShader;
		std::unique_ptr<Rdn::Shader> m_DissolveFragmentShader;
		std::unique_ptr<Rdn::Shader> m_DissolveShadowShader;
		std::unique_ptr<Rdn::Pipeline> m_DissolvePipeline;
		std::unique_ptr<Rdn::Pipeline> m_DissolveShadowPipeline;
		std::unique_ptr<Rdn::GpuBuffer> m_ModelVertices;
		std::unique_ptr<Rdn::GpuBuffer> m_ModelIndices;
		std::unique_ptr<Rdn::GpuBuffer> m_MaterialBuffer;
		std::vector<std::unique_ptr<Rdn::GpuImage>> m_Textures;
		std::vector<const Rdn::Sampler*> m_TextureSamplers;
		std::unique_ptr<Rdn::DescriptorSet> m_TextureSet;
		std::unique_ptr<Rdn::DescriptorSet> m_ShadowTextureSet;
		std::unique_ptr<Rdn::DescriptorSet> m_BackTextureSet;
		std::vector<DrawMesh> m_DrawMeshes;
		std::vector<MaterialGpu> m_Materials;
		std::vector<ModelVertex> m_EffectVertices;
		std::vector<uint32_t> m_EffectIndices;
		std::vector<std::pair<std::string, uint32_t>> m_EffectMeshes;
		std::vector<ModelVertex> m_LevelVertices;
		std::vector<uint32_t> m_LevelIndices;
		uint32_t m_LibraryMeshes = 0;
		bool m_GeometryDirty = false;
		bool m_MaterialsDirty = false;
		uint32_t m_TilingMaterialBase = 0;
		uint32_t m_ReliefMaskSlot = UINT32_MAX;
		uint32_t m_PlainMaterial = 0;
		std::vector<EnvironmentGpu> m_Environments;
		std::unique_ptr<Rdn::GpuImage> m_BlackEnvironment;
		std::unique_ptr<Rdn::GpuImage> m_SkyMask;
		glm::vec4 m_SkyMaskTransform{ 0.0f, 0.0f, 0.0f, 0.0f };
		std::unique_ptr<Rdn::GpuImage> m_LavaLight;
		glm::vec4 m_LavaLightTransform{ 0.0f };
		std::unique_ptr<Rdn::Sampler> m_ModelSampler;
		std::unique_ptr<Rdn::Sampler> m_NearestSampler;
		std::unique_ptr<Rdn::Sampler> m_RepeatSampler;
		std::unique_ptr<Rdn::Sampler> m_EnvironmentSampler;
		std::unique_ptr<Rdn::GpuRingBuffer> m_ModelInstanceBuffer;
		std::unique_ptr<Rdn::GpuRingBuffer> m_PaletteBuffer;
		uint32_t m_ModelCapacity = 0;
		uint32_t m_PaletteCapacity = 0;
		std::vector<std::vector<ModelInstance>> m_ModelDraws;
		std::vector<std::vector<ModelInstance>> m_ModelShadowDraws;
		std::vector<std::vector<ModelInstance>> m_ModelDissolveDraws;
		std::vector<std::vector<ModelInstance>> m_ModelGlassDraws;
		std::vector<std::vector<ModelInstance>> m_ModelUnderDraws;
		std::vector<GlassSurface> m_GlassSurfaces;
		size_t m_LibraryGlassSurfaces = 0;
		std::vector<ModelInstance> m_PackedModels;
		std::vector<glm::mat4> m_Palettes;
		WorldCamera m_Camera;
		SceneLighting m_Lighting;
		float m_FocusHeight = 0.0f;
		const PeakRelief* m_Relief = nullptr;
		DebugView m_View = DebugView::Lit;
		ChronoView m_Chrono;
		ShadowQuality m_ShadowQuality = ShadowQuality::High;
		GiQuality m_GiQuality = GiQuality::Medium;
		glm::vec2 m_ShadowExtent{ 0.0f };
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelRanges;
		std::vector<uint32_t> m_ModelCharacterCounts;
		std::vector<uint8_t> m_ModelHeroMeshes;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelViewRanges;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelCasterRanges;
		std::vector<uint8_t> m_CullClasses;
		std::vector<LodCounts> m_ModelLodCounts;
		bool m_Lods = true;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelShadowRanges;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelDissolveRanges;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelGlassRanges;
		std::vector<std::pair<uint32_t, uint32_t>> m_ModelUnderRanges;
		bool m_GlassModels = true;
		std::vector<SpellLight> m_Lights;
		bool m_Translucency = true;
		bool m_PointLights = true;
		bool m_Culling = true;
		std::array<uint64_t, size_t(TextureQuality::Count)> m_TextureBytes{};
		std::vector<uint8_t> m_DroppedMips;

		struct StreamedTexture
		{
			std::unique_ptr<Rdn::GpuImage> Full;
			uint64_t Bytes = 0;
			double LastUse = -1.0;
			bool Queued = false;
			bool Pinned = false;
			bool Failed = false;
			bool Streams = false;
		};

		struct RetiredResources
		{
			uint64_t Frame = 0;
			std::vector<std::unique_ptr<Rdn::GpuImage>> Images;
			std::vector<std::unique_ptr<Rdn::DescriptorSet>> Sets;
		};

		std::vector<StreamedTexture> m_Streamed;
		std::deque<RetiredResources> m_Retired;
		TextureQuality m_TextureQuality = TextureQuality::High;
		uint64_t m_StreamResident = 0;
		uint64_t m_TailBytes = 0;
		uint64_t m_StreamBudget = 0;
		uint64_t m_StreamFrame = 0;
		double m_EvictCheck = 0.0;
		bool m_BindDirty = false;
		std::thread m_StreamThread;
		std::mutex m_StreamMutex;
		std::condition_variable m_StreamWake;
		std::deque<uint32_t> m_StreamQueue;
		std::vector<std::pair<uint32_t, std::unique_ptr<Rdn::GpuImage>>> m_StreamReady;
		bool m_StreamStop = false;
		float m_RenderScale = 1.0f;
		float m_Supersample = 1.0f;
		std::unique_ptr<ParticleSystem> m_Particles;
		std::unique_ptr<DeferredLighting> m_Deferred;
		std::unique_ptr<RadianceCascades> m_Gi;
		std::unique_ptr<PostProcess> m_Post;
		std::unique_ptr<ScreenDistortion> m_Distortion;
		std::unique_ptr<GlassRenderer> m_Glass;
		std::unique_ptr<TrailRenderer> m_Trails;
		std::unique_ptr<GrassRenderer> m_Grass;
		std::unique_ptr<LightningRenderer> m_Lightning;
		std::unique_ptr<VoidRenderer> m_Void;
		std::unique_ptr<BlastRenderer> m_Blast;
		std::unique_ptr<AshlingRenderer> m_Ashlings;
		std::unique_ptr<SunRenderer> m_Sun;
		std::unique_ptr<PortalRenderer> m_Portal;
		std::unique_ptr<Rdn::Shader> m_XrayShader;
		std::unique_ptr<Rdn::Pipeline> m_XrayMaskPipeline;
		std::unique_ptr<Rdn::Shader> m_XrayCompositeVertex;
		std::unique_ptr<Rdn::Shader> m_XrayCompositeShader;
		std::unique_ptr<Rdn::Pipeline> m_XrayPipeline;
		std::unique_ptr<Rdn::GpuImage> m_PortalNoise;
	};
}
