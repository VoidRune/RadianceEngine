#include "WorldRenderer.h"
#include "Rendering/Effects.h"
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Core/Timer.h>
#include <RadianceEngine/Graphics/ShaderCompiler.h>
#include <glm/gtc/packing.hpp>
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>
#include <span>
#include <tuple>
#include <utility>

namespace Game
{
	namespace
	{
		constexpr uint32_t RoundSegments = 16;
		constexpr uint32_t SphereStacks = 8;
		constexpr uint32_t SphereSlices = 12;
		constexpr float TwoPi = 6.28318531f;
		constexpr float GlassScatter = 0.35f;

		struct MeshVertex
		{
			glm::vec4 Position;
			glm::vec4 Normal;
		};

		using Mesh = std::vector<MeshVertex>;

		void Triangle(Mesh& mesh, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 na, glm::vec3 nb, glm::vec3 nc)
		{
			mesh.push_back({ glm::vec4(a, 1.0f), glm::vec4(na, 0.0f) });
			mesh.push_back({ glm::vec4(b, 1.0f), glm::vec4(nb, 0.0f) });
			mesh.push_back({ glm::vec4(c, 1.0f), glm::vec4(nc, 0.0f) });
		}

		void Triangle(Mesh& mesh, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 normal)
		{
			Triangle(mesh, a, b, c, normal, normal, normal);
		}

		void Quad(Mesh& mesh, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 normal)
		{
			Triangle(mesh, a, b, c, normal);
			Triangle(mesh, a, c, d, normal);
		}

		Mesh MakeBox()
		{
			Mesh mesh;
			for (const glm::vec3 normal : { glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1) })
			{
				const glm::vec3 tangent = normal.y != 0.0f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
				const glm::vec3 bitangent = glm::cross(normal, tangent);
				Quad(mesh, normal - tangent - bitangent, normal + tangent - bitangent, normal + tangent + bitangent, normal - tangent + bitangent, normal);
			}
			return mesh;
		}

		Mesh MakeCylinder()
		{
			Mesh mesh;
			for (uint32_t i = 0; i < RoundSegments; i++)
			{
				const float a0 = TwoPi * float(i) / float(RoundSegments);
				const float a1 = TwoPi * float(i + 1) / float(RoundSegments);
				const glm::vec3 n0(std::cos(a0), 0.0f, std::sin(a0));
				const glm::vec3 n1(std::cos(a1), 0.0f, std::sin(a1));
				const glm::vec3 down(0.0f, -1.0f, 0.0f);
				const glm::vec3 up(0.0f, 1.0f, 0.0f);
				Triangle(mesh, n0 + down, n1 + down, n1 + up, n0, n1, n1);
				Triangle(mesh, n0 + down, n1 + up, n0 + up, n0, n1, n0);
				Triangle(mesh, up, n0 + up, n1 + up, up);
				Triangle(mesh, down, n1 + down, n0 + down, down);
			}
			return mesh;
		}

		Mesh MakeCylinderX()
		{
			Mesh mesh = MakeCylinder();
			for (MeshVertex& vertex : mesh)
			{
				std::swap(vertex.Position.x, vertex.Position.y);
				std::swap(vertex.Normal.x, vertex.Normal.y);
			}
			return mesh;
		}

		Mesh MakeCone()
		{
			Mesh mesh;
			const glm::vec3 apex(0.0f, 1.0f, 0.0f);
			const glm::vec3 down(0.0f, -1.0f, 0.0f);
			const auto sideNormal = [](float angle) { return glm::normalize(glm::vec3(2.0f * std::cos(angle), 1.0f, 2.0f * std::sin(angle))); };
			for (uint32_t i = 0; i < RoundSegments; i++)
			{
				const float a0 = TwoPi * float(i) / float(RoundSegments);
				const float a1 = TwoPi * float(i + 1) / float(RoundSegments);
				const glm::vec3 p0(std::cos(a0), -1.0f, std::sin(a0));
				const glm::vec3 p1(std::cos(a1), -1.0f, std::sin(a1));
				Triangle(mesh, p0, p1, apex, sideNormal(a0), sideNormal(a1), sideNormal(0.5f * (a0 + a1)));
				Triangle(mesh, down, p1, p0, down);
			}
			return mesh;
		}

		Mesh MakeSphere()
		{
			Mesh mesh;
			const auto point = [](uint32_t stack, uint32_t slice)
			{
				const float latitude = -0.5f * 3.14159265f + 3.14159265f * float(stack) / float(SphereStacks);
				const float longitude = TwoPi * float(slice) / float(SphereSlices);
				return glm::vec3(std::cos(latitude) * std::cos(longitude), std::sin(latitude), std::cos(latitude) * std::sin(longitude));
			};
			for (uint32_t stack = 0; stack < SphereStacks; stack++)
				for (uint32_t slice = 0; slice < SphereSlices; slice++)
				{
					const glm::vec3 a = point(stack, slice);
					const glm::vec3 b = point(stack, slice + 1);
					const glm::vec3 c = point(stack + 1, slice + 1);
					const glm::vec3 d = point(stack + 1, slice);
					Triangle(mesh, a, b, c, a, b, c);
					Triangle(mesh, a, c, d, a, c, d);
				}
			return mesh;
		}

		Mesh MakeWedge()
		{
			Mesh mesh;
			Quad(mesh, { -1, -1, -1 }, { 1, -1, -1 }, { 1, -1, 1 }, { -1, -1, 1 }, { 0, -1, 0 });
			Quad(mesh, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 }, { 0, 0, 1 });
			Quad(mesh, { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, 1 }, { -1, 1, 1 }, glm::normalize(glm::vec3(0, 1, -1)));
			Triangle(mesh, { -1, -1, -1 }, { -1, -1, 1 }, { -1, 1, 1 }, { -1, 0, 0 });
			Triangle(mesh, { 1, -1, -1 }, { 1, 1, 1 }, { 1, -1, 1 }, { 1, 0, 0 });
			return mesh;
		}

		Mesh MakeRoof()
		{
			Mesh mesh;
			Quad(mesh, { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, 0 }, { -1, 1, 0 }, glm::normalize(glm::vec3(0, 1, -2)));
			Quad(mesh, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 0 }, { -1, 1, 0 }, glm::normalize(glm::vec3(0, 1, 2)));
			Triangle(mesh, { -1, -1, -1 }, { -1, -1, 1 }, { -1, 1, 0 }, { -1, 0, 0 });
			Triangle(mesh, { 1, -1, -1 }, { 1, 1, 0 }, { 1, -1, 1 }, { 1, 0, 0 });
			Quad(mesh, { -1, -1, -1 }, { 1, -1, -1 }, { 1, -1, 1 }, { -1, -1, 1 }, { 0, -1, 0 });
			return mesh;
		}

		constexpr uint32_t LavaTextureSize = 512;
		constexpr int32_t LavaCells = 14;
		constexpr float LavaPeriod = 16.0f;

		float LavaHash(uint32_t x, uint32_t y, uint32_t salt)
		{
			uint32_t h = x * 374761393u + y * 668265263u + salt * 2246822519u;
			h = (h ^ (h >> 13)) * 1274126177u;
			return float((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
		}

		uint32_t Wrap(int32_t value, int32_t period)
		{
			return uint32_t(((value % period) + period) % period);
		}

		float TileNoise(glm::vec2 uv, int32_t cells, uint32_t salt)
		{
			const glm::vec2 p = uv * float(cells);
			const glm::vec2 cell = glm::floor(p);
			glm::vec2 f = p - cell;
			f = f * f * (3.0f - 2.0f * f);
			const int32_t x = int32_t(cell.x);
			const int32_t y = int32_t(cell.y);
			const auto at = [&](int32_t dx, int32_t dy) { return LavaHash(Wrap(x + dx, cells), Wrap(y + dy, cells), salt); };
			return glm::mix(glm::mix(at(0, 0), at(1, 0), f.x), glm::mix(at(0, 1), at(1, 1), f.x), f.y);
		}

		glm::vec2 CrustPoint(int32_t x, int32_t y)
		{
			const uint32_t wx = Wrap(x, LavaCells);
			const uint32_t wy = Wrap(y, LavaCells);
			return glm::vec2(float(x), float(y)) + 0.1f + 0.8f * glm::vec2(LavaHash(wx, wy, 11), LavaHash(wx, wy, 12));
		}

		std::vector<uint16_t> BakeLavaTexture()
		{
			std::vector<uint16_t> texels(size_t(LavaTextureSize) * LavaTextureSize * 4);
			const float cellWorld = LavaPeriod / float(LavaCells);
			for (uint32_t ty = 0; ty < LavaTextureSize; ty++)
				for (uint32_t tx = 0; tx < LavaTextureSize; tx++)
				{
					const glm::vec2 uv = (glm::vec2(float(tx), float(ty)) + 0.5f) / float(LavaTextureSize);
					const glm::vec2 p = uv * float(LavaCells);
					const glm::ivec2 cell(glm::floor(p));
					glm::vec2 nearest(0.0f);
					glm::ivec2 nearestCell = cell;
					float best = 1e9f;
					for (int32_t j = -1; j <= 1; j++)
						for (int32_t i = -1; i <= 1; i++)
						{
							const glm::vec2 d = CrustPoint(cell.x + i, cell.y + j) - p;
							if (const float dd = glm::dot(d, d); dd < best)
							{
								best = dd;
								nearest = d;
								nearestCell = cell + glm::ivec2(i, j);
							}
						}
					float border = 1e9f;
					for (int32_t j = -2; j <= 2; j++)
						for (int32_t i = -2; i <= 2; i++)
						{
							const glm::vec2 d = CrustPoint(nearestCell.x + i, nearestCell.y + j) - p;
							const glm::vec2 between = d - nearest;
							if (glm::dot(between, between) > 1e-6f)
								border = std::min(border, glm::dot(0.5f * (nearest + d), glm::normalize(between)));
						}
					uint16_t* texel = &texels[(size_t(ty) * LavaTextureSize + tx) * 4];
					texel[0] = glm::packHalf1x16(std::min(border * cellWorld, 4.0f));
					texel[1] = glm::packHalf1x16(LavaHash(Wrap(nearestCell.x, LavaCells), Wrap(nearestCell.y, LavaCells), 13));
					texel[2] = glm::packHalf1x16(0.7f * TileNoise(uv, 5, 21) + 0.3f * TileNoise(uv, 10, 22));
					texel[3] = glm::packHalf1x16(0.7f * TileNoise(uv, 3, 23) + 0.3f * TileNoise(uv, 6, 24));
				}
			return texels;
		}

		constexpr uint32_t VeinTextureSize = 1024;
		constexpr size_t MaxIceField = 64 * 64;

		std::vector<uint16_t> BakeVeinTexture()
		{
			std::vector<uint16_t> texels(size_t(VeinTextureSize) * VeinTextureSize);
			for (uint32_t ty = 0; ty < VeinTextureSize; ty++)
				for (uint32_t tx = 0; tx < VeinTextureSize; tx++)
				{
					const glm::vec2 uv = (glm::vec2(float(tx), float(ty)) + 0.5f) / float(VeinTextureSize);
					const float n = 0.64f * TileNoise(uv, 18, 31) + 0.28f * TileNoise(uv, 52, 32) + 0.08f * TileNoise(uv, 140, 33);
					texels[size_t(ty) * VeinTextureSize + tx] = uint16_t(std::lround(std::clamp(n, 0.0f, 1.0f) * 65535.0f));
				}
			return texels;
		}

		constexpr float CullMargin = 0.6f;
		constexpr float LodPixels = 1.0f;
		constexpr float ShadowSkipEmission = 0.9f;

		template <typename T>
		void FitBounds(T& mesh, const std::vector<ModelVertex>& vertices, std::span<const uint32_t> indices)
		{
			glm::vec3 low(std::numeric_limits<float>::max());
			glm::vec3 high(std::numeric_limits<float>::lowest());
			for (const uint32_t index : indices)
				if (index < vertices.size())
				{
					low = glm::min(low, vertices[index].Position);
					high = glm::max(high, vertices[index].Position);
				}
			mesh.Min = low;
			mesh.Max = high;
		}

		using Frustum = std::array<glm::vec4, 6>;

		Frustum MakeFrustum(const glm::mat4& clip)
		{
			const auto row = [&](int i) { return glm::vec4(clip[0][i], clip[1][i], clip[2][i], clip[3][i]); };
			return { row(3) + row(0), row(3) - row(0), row(3) + row(1), row(3) - row(1), row(2), row(3) - row(2) };
		}

		bool InFrustum(const Frustum& frustum, const ModelInstance& instance, const glm::vec3& min, const glm::vec3& max)
		{
			if (min.x > max.x)
				return true;
			const glm::vec3 centre = 0.5f * (min + max);
			const glm::vec3 half = 0.5f * (max - min);
			glm::vec3 worldCentre, worldHalf;
			for (int k = 0; k < 3; k++)
			{
				const glm::vec3 axis(instance.Rows[k]);
				worldCentre[k] = glm::dot(axis, centre) + instance.Rows[k].w;
				worldHalf[k] = glm::dot(glm::abs(axis), half) + CullMargin;
			}
			for (const glm::vec4& plane : frustum)
			{
				if (glm::dot(glm::vec3(plane), worldCentre) + glm::dot(glm::abs(glm::vec3(plane)), worldHalf) + plane.w < 0.0f)
					return false;
			}
			return true;
		}

		Rdn::Format ImageFormat(TextureFormat value)
		{
			switch (value)
			{
			case TextureFormat::Rgba8Srgb:
				return Rdn::Format::R8G8B8A8_Srgb;
			case TextureFormat::Bc7:
				return Rdn::Format::BC7_Unorm;
			case TextureFormat::Bc7Srgb:
				return Rdn::Format::BC7_Srgb;
			case TextureFormat::Bc5:
				return Rdn::Format::BC5_Unorm;
			default:
				return Rdn::Format::R8G8B8A8_Unorm;
			}
		}

		double StreamClock()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		constexpr uint64_t RetireFrames = 4;
		constexpr double EvictGrace = 2.0;

		template<typename T>
		uint32_t PickLod(const T& mesh, const ModelInstance& instance, const glm::vec3& eye, float pixelsPerUnit)
		{
			if (mesh.LodCount == 0 || mesh.Min.x > mesh.Max.x)
				return 0;
			const glm::vec3 centre = 0.5f * (mesh.Min + mesh.Max);
			const glm::vec3 half = 0.5f * (mesh.Max - mesh.Min);
			glm::vec3 gap;
			float scale = 0.0f;
			for (int k = 0; k < 3; k++)
			{
				const glm::vec3 axis(instance.Rows[k]);
				gap[k] = std::max(std::abs(glm::dot(axis, centre) + instance.Rows[k].w - eye[k]) - glm::dot(glm::abs(axis), half), 0.0f);
				scale = std::max(scale, glm::dot(axis, axis));
			}
			const float pixels = std::sqrt(scale) * pixelsPerUnit / std::max(glm::length(gap), 0.05f);
			uint32_t lod = 0;
			while (lod < mesh.LodCount && mesh.Lods[lod].Error * pixels <= LodPixels)
				lod++;
			return lod;
		}
	}

	WorldRenderer::WorldRenderer(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format colorFormat)
		: m_Device(device), m_Allocator(allocator)
	{
		if (!CreatePipeline() || !CreateModelPipeline())
			RDN_LOG_ERROR("The world shaders failed to compile, the world won't be drawn");
		if (!CreateLavaPipeline())
			RDN_LOG_ERROR("The lava shaders failed to compile, lava won't be drawn");
		CreateShadowPipelines();
		m_Particles = std::make_unique<ParticleSystem>(device, allocator);
		m_Particles->SetMaterials(MakeParticleMaterials());
		m_Deferred = std::make_unique<DeferredLighting>(device, allocator);
		m_Gi = std::make_unique<RadianceCascades>(device, allocator);
		m_Post = std::make_unique<PostProcess>(device, allocator, colorFormat);
		m_Distortion = std::make_unique<ScreenDistortion>(device, allocator);
		m_Glass = std::make_unique<GlassRenderer>(device, allocator);
		m_Trails = std::make_unique<TrailRenderer>(device, allocator);
		m_Grass = std::make_unique<GrassRenderer>(device, allocator);
		m_Lightning = std::make_unique<LightningRenderer>(device, allocator);
		m_Void = std::make_unique<VoidRenderer>(device, allocator);
		m_Blast = std::make_unique<BlastRenderer>(device, allocator);
		m_Ashlings = std::make_unique<AshlingRenderer>(device, allocator);
		m_Sun = std::make_unique<SunRenderer>(device, allocator);
		m_Portal = std::make_unique<PortalRenderer>(device, allocator);
		if (m_ModelVertexShader)
			m_Lake = std::make_unique<LakeRenderer>(device, allocator, m_ModelVertexShader.get());
		CreateMeshes();
		EnsureCapacity(16384);
		EnsureModelCapacity(1024, 4096);
		m_ModelSampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_ModelSampler.get(), Rdn::SamplerDesc{ .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		m_NearestSampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_NearestSampler.get(), Rdn::SamplerDesc{ .MinFilter = Rdn::Filter::Nearest, .MagFilter = Rdn::Filter::Nearest, .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		m_RepeatSampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_RepeatSampler.get(), Rdn::SamplerDesc{ .AddressMode = Rdn::SamplerAddressMode::Repeat, .MaxAnisotropy = 8.0f });
		m_EnvironmentSampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_EnvironmentSampler.get(), Rdn::SamplerDesc{ .AddressMode = Rdn::SamplerAddressMode::Repeat, .AddressModeV = Rdn::SamplerAddressMode::ClampToEdge });
		const auto create = [&](Rdn::Format format, const void* pixel, uint64_t size)
		{
			auto image = std::make_unique<Rdn::GpuImage>();
			m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{ .ImageSize = { 1, 1, 1 }, .Format = format, .UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
			m_Allocator.SetImageData(image.get(), pixel, size, Rdn::ImageLayout::ShaderReadOnlyOptimal);
			return image;
		};
		const uint8_t open = 255;
		m_SkyMask = create(Rdn::Format::R8_Unorm, &open, 1);
		const uint8_t none = 0;
		m_LavaLight = create(Rdn::Format::R8_Unorm, &none, 1);
		const uint16_t black[4] = { 0, 0, 0, 0x3C00 };
		m_BlackEnvironment = create(Rdn::Format::R16G16B16A16_Sfloat, black, sizeof(black));
	}

	WorldRenderer::~WorldRenderer()
	{
		m_Device.WaitIdle();
		m_Particles.reset();
		m_Deferred.reset();
		m_Gi.reset();
		m_Post.reset();
		m_Distortion.reset();
		m_Glass.reset();
		m_Trails.reset();
		m_Grass.reset();
		m_Lightning.reset();
		m_Void.reset();
		m_Ashlings.reset();
		m_Blast.reset();
		m_Sun.reset();
		m_Portal.reset();
		m_Lake.reset();
		ReleaseModelData();
		for (Rdn::GpuRingBuffer* buffer : { m_InstanceBuffer.get(), m_ModelInstanceBuffer.get(), m_PaletteBuffer.get(), m_IceFieldBuffer.get() })
			if (buffer)
				m_Allocator.ReleaseResource(buffer);
		if (m_MeshBuffer)
			m_Allocator.ReleaseResource(m_MeshBuffer.get());
		for (Rdn::GpuImage* image : { m_SkyMask.get(), m_LavaLight.get(), m_BlackEnvironment.get(), m_LavaTexture.get() })
			if (image)
				m_Allocator.ReleaseResource(image);
		for (Rdn::Sampler* sampler : { m_ModelSampler.get(), m_NearestSampler.get(), m_RepeatSampler.get(), m_EnvironmentSampler.get() })
			if (sampler)
				m_Allocator.ReleaseResource(sampler);
		for (Rdn::Pipeline* pipeline : { m_ShadowPipeline.get(), m_ModelShadowPipeline.get(), m_ModelAlphaShadowPipeline.get(), m_BackPipeline.get(), m_ModelBackPipeline.get(), m_CrystalPipeline.get(), m_IceSheetPipeline.get(), m_IcewaterPipeline.get(), m_DissolvePipeline.get(), m_DissolveShadowPipeline.get(), m_XrayMaskPipeline.get(), m_XrayPipeline.get() })
			if (pipeline)
				m_Allocator.ReleaseResource(pipeline);
		for (Rdn::Shader* shader : { m_ModelShadowShader.get(), m_ModelBackShader.get(), m_CrystalFragmentShader.get(), m_IceSheetShader.get(), m_IcewaterFragmentShader.get(), m_DissolveVertexShader.get(), m_DissolveFragmentShader.get(), m_DissolveShadowShader.get(), m_XrayShader.get(), m_XrayCompositeVertex.get(), m_XrayCompositeShader.get() })
			if (shader)
				m_Allocator.ReleaseResource(shader);
		for (const auto& [pipeline, vertex, fragment] : { std::tuple(m_Pipeline.get(), m_VertexShader.get(), m_FragmentShader.get()), std::tuple(m_ModelPipeline.get(), m_ModelVertexShader.get(), m_ModelFragmentShader.get()), std::tuple(m_LavaPipeline.get(), m_LavaVertexShader.get(), m_LavaFragmentShader.get()) })
		{
			if (!pipeline)
				continue;
			m_Allocator.ReleaseResource(pipeline);
			m_Allocator.ReleaseResource(vertex);
			m_Allocator.ReleaseResource(fragment);
		}
	}

	void WorldRenderer::ReleaseModelData()
	{
		StopStreaming();
		for (StreamedTexture& streamed : m_Streamed)
			if (streamed.Full)
				m_Allocator.ReleaseResource(streamed.Full.get());
		m_Streamed.clear();
		for (const RetiredResources& retired : m_Retired)
		{
			for (const std::unique_ptr<Rdn::GpuImage>& image : retired.Images)
				m_Allocator.ReleaseResource(image.get());
			for (const std::unique_ptr<Rdn::DescriptorSet>& set : retired.Sets)
				m_Allocator.ReleaseResource(set.get());
		}
		m_Retired.clear();
		m_BindDirty = false;
		for (Rdn::GpuBuffer* buffer : { m_ModelVertices.get(), m_ModelIndices.get(), m_MaterialBuffer.get() })
			if (buffer)
				m_Allocator.ReleaseResource(buffer);
		for (Rdn::DescriptorSet* set : { m_TextureSet.get(), m_ShadowTextureSet.get(), m_BackTextureSet.get() })
			if (set)
				m_Allocator.ReleaseResource(set);
		for (const std::unique_ptr<Rdn::GpuImage>& texture : m_Textures)
			m_Allocator.ReleaseResource(texture.get());
		if (m_PortalNoise)
			m_Allocator.ReleaseResource(m_PortalNoise.get());
		for (const EnvironmentGpu& environment : m_Environments)
			m_Allocator.ReleaseResource(environment.Image.get());
		m_ModelVertices.reset();
		m_ModelIndices.reset();
		m_MaterialBuffer.reset();
		m_TextureSet.reset();
		m_ShadowTextureSet.reset();
		m_BackTextureSet.reset();
		m_Textures.clear();
		m_TextureSamplers.clear();
		m_Environments.clear();
		m_DrawMeshes.clear();
		m_Materials.clear();
	}

	bool WorldRenderer::LoadModels(std::span<const ModelPack> packs, TextureQuality quality, uint64_t textureBudget, std::string& error)
	{
		StopStreaming();
		if (!m_Models.Load(packs, error))
			return false;
		const ModelLibraryData& data = m_Models.GetData();
		if (data.Vertices.empty() || data.Indices.empty())
		{
			error = "the model library has no geometry";
			return false;
		}
		const bool compressed = std::any_of(data.Textures.begin(), data.Textures.end(), [](const ModelTexture& texture) { return texture.Format != TextureFormat::Rgba8 && texture.Format != TextureFormat::Rgba8Srgb; });
		if (compressed && !m_Device.GetProperties().TextureCompressionBC)
		{
			error = "this GPU can't sample BC compressed textures";
			return false;
		}
		m_Device.WaitIdle();
		ReleaseModelData();

		const auto createTexture = [&](uint32_t width, uint32_t height, uint32_t mips, Rdn::Format imageFormat, const void* pixels, uint64_t size)
		{
			auto image = std::make_unique<Rdn::GpuImage>();
			m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{
				.ImageSize = { width, height, 1 },
				.Format = imageFormat,
				.UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst | Rdn::ImageUsage::TransferSrc,
				.MipLevels = mips,
			});
			m_Allocator.SetImageData(image.get(), pixels, size, Rdn::ImageLayout::ShaderReadOnlyOptimal);
			return image;
		};
		const uint32_t white = 0xFFFFFFFFu;
		m_Textures.push_back(createTexture(1, 1, 1, Rdn::Format::R8G8B8A8_Unorm, &white, sizeof(white)));
		m_TextureSamplers.push_back(m_NearestSampler.get());
		const std::vector<uint16_t> veins = BakeVeinTexture();
		m_Textures.push_back(createTexture(VeinTextureSize, VeinTextureSize, 1, Rdn::Format::R16_Unorm, veins.data(), veins.size() * sizeof(uint16_t)));
		if (m_PortalNoise)
			m_Allocator.ReleaseResource(m_PortalNoise.get());
		m_PortalNoise = createTexture(VeinTextureSize, VeinTextureSize, uint32_t(std::bit_width(VeinTextureSize)), Rdn::Format::R16_Unorm, veins.data(), veins.size() * sizeof(uint16_t));
		m_TextureSamplers.push_back(m_RepeatSampler.get());
		const auto droppedMips = [](const ModelTexture& texture, TextureQuality level)
		{
			uint32_t skip = 0;
			while (skip + 1 < texture.MipCount && (std::max(texture.Width, texture.Height) >> skip) > TextureQualitySizes[size_t(level)])
				skip++;
			return skip;
		};
		m_TextureBytes = {};
		m_DroppedMips.clear();
		m_TextureQuality = quality;
		m_Streamed = std::vector<StreamedTexture>(data.Textures.size());
		m_StreamResident = 0;
		m_TailBytes = 0;
		m_StreamBudget = textureBudget > 0 ? textureBudget : m_Device.GetProperties().DeviceLocalMemory * 3 / 10;
		for (size_t i = 0; i < data.Textures.size(); i++)
		{
			const ModelTexture& texture = data.Textures[i];
			const uint64_t full = TextureByteSize(texture.Format, texture.Width, texture.Height, texture.MipCount);
			for (size_t level = 0; level < m_TextureBytes.size(); level++)
				m_TextureBytes[level] += full - TextureByteSize(texture.Format, texture.Width, texture.Height, droppedMips(texture, TextureQuality(level)));
			uint32_t mips = texture.MipCount;
			if (mips == 1 && !texture.Nearest && (texture.Format == TextureFormat::Rgba8 || texture.Format == TextureFormat::Rgba8Srgb))
				while ((std::max(texture.Width, texture.Height) >> mips) > 0)
					mips++;
			const uint32_t skip = droppedMips(texture, quality);
			m_DroppedMips.push_back(uint8_t(skip));
			const uint32_t first = std::max(skip, texture.TailMip);
			const uint64_t offset = TextureByteSize(texture.Format, texture.Width, texture.Height, first) - TextureByteSize(texture.Format, texture.Width, texture.Height, texture.TailMip);
			m_Textures.push_back(createTexture(std::max(texture.Width >> first, 1u), std::max(texture.Height >> first, 1u), mips - first, ImageFormat(texture.Format), texture.Pixels.data() + offset, texture.Pixels.size() - offset));
			m_TextureSamplers.push_back(texture.Nearest ? m_NearestSampler.get() : texture.Repeat ? m_RepeatSampler.get() : m_ModelSampler.get());
			m_Streamed[i].Streams = texture.Streamed() && skip < texture.TailMip;
			if (m_Streamed[i].Streams)
			{
				m_Streamed[i].Bytes = full - TextureByteSize(texture.Format, texture.Width, texture.Height, skip);
				m_TailBytes += texture.Pixels.size() - offset;
			}
			else
				m_TailBytes += full - TextureByteSize(texture.Format, texture.Width, texture.Height, skip);
		}
		const Rdn::Timer fill;
		std::vector<uint32_t> fills;
		uint64_t planned = m_TailBytes;
		for (size_t i = 0; i < data.Textures.size(); i++)
			if (m_Streamed[i].Streams && planned + m_Streamed[i].Bytes <= m_StreamBudget)
			{
				planned += m_Streamed[i].Bytes;
				fills.push_back(uint32_t(i));
			}
		std::atomic<size_t> next = 0;
		std::vector<std::thread> workers(std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8));
		for (std::thread& worker : workers)
			worker = std::thread([&]
			{
				for (size_t k = next++; k < fills.size(); k = next++)
					m_Streamed[fills[k]].Full = LoadFullTexture(fills[k]);
			});
		for (std::thread& worker : workers)
			worker.join();
		uint32_t filled = 0;
		for (const uint32_t i : fills)
		{
			StreamedTexture& streamed = m_Streamed[i];
			streamed.Failed = !streamed.Full;
			if (streamed.Full)
			{
				m_StreamResident += streamed.Bytes;
				filled++;
			}
		}
		RDN_LOG("Model textures use {} MB of GPU memory at {} texture quality ({} MB with every texture, {} MB at full size, {} MB budget), {} streamed textures loaded in {:.0f} ms",
			(m_TailBytes + m_StreamResident) >> 20, TextureQualityNames[size_t(quality)], m_TextureBytes[size_t(quality)] >> 20, m_TextureBytes[size_t(TextureQuality::Ultra)] >> 20, m_StreamBudget >> 20, filled, fill.ElapsedMilliseconds());
		const uint8_t unpaved = 0;
		m_ReliefMaskSlot = uint32_t(m_Textures.size());
		m_Textures.push_back(createTexture(1, 1, 1, Rdn::Format::R8_Unorm, &unpaved, sizeof(unpaved)));
		m_TextureSamplers.push_back(m_ModelSampler.get());

		const auto slot = [](uint32_t texture) { return texture == NoTexture ? 0u : texture + 2; };
		m_GlassSurfaces.clear();
		m_Materials.push_back({});
		for (const ModelMesh& mesh : data.Meshes)
		{
			const bool glows = mesh.Emissive.x + mesh.Emissive.y + mesh.Emissive.z > 0.0f;
			const bool pbr = mesh.Normal != NoTexture || (mesh.Surface != NoTexture && data.Textures[mesh.Surface].Format == TextureFormat::Bc7);
			const bool alphaTested = mesh.AlphaCutoff > 0.0f && !glows;
			MaterialGpu material;
			material.Albedo = glows ? 0 : slot(mesh.Texture);
			material.Surface = glows ? 0 : slot(mesh.Surface);
			material.Normal = glows ? 0 : slot(mesh.Normal);
			material.Flags = (alphaTested ? 1u : 0u) | (pbr ? 2u : 0u) | (mesh.DoubleSided ? 0u : 64u) | (mesh.Translucency > 0.0f ? MaterialTranslucent : 0u);
			material.Color = glm::vec4(glows ? mesh.Emissive : glm::vec3(mesh.Color), alphaTested ? mesh.AlphaCutoff : 0.0f);
			material.Params = glm::vec4(mesh.Roughness, mesh.Translucency > 0.0f ? 1.0f : mesh.Metallic, 1.0f, mesh.Translucency);
			material.Extra = glm::vec4(glows ? glm::vec3(0.0f) : mesh.Emission, 0.0f);
			uint32_t glass = UINT32_MAX;
			if (mesh.Transmission > 0.0f && !mesh.Skinned)
			{
				glass = uint32_t(m_GlassSurfaces.size());
				m_GlassSurfaces.push_back({ .Absorb = glm::vec4(mesh.Absorption, mesh.Ior), .Look = glm::vec4(mesh.Transmission, mesh.Water ? 1.0f : GlassScatter, 0.0f, 0.0f), .Min = mesh.Min, .Max = mesh.Max, .Water = mesh.Water });
			}
			m_DrawMeshes.push_back({ .FirstIndex = mesh.FirstIndex, .IndexCount = mesh.IndexCount, .Material = uint32_t(m_Materials.size()), .Flags = mesh.Water ? MeshWater : 0u, .Skinned = mesh.Skinned, .Glows = glows, .AlphaTested = alphaTested, .Glass = glass });
			FitBounds(m_DrawMeshes.back(), data.Vertices, std::span(data.Indices).subspan(mesh.FirstIndex, mesh.IndexCount));
			m_DrawMeshes.back().Lods = mesh.Lods;
			m_DrawMeshes.back().LodCount = mesh.Skinned ? 0 : mesh.LodCount;
			m_Materials.push_back(material);
		}
		m_LibraryMeshes = uint32_t(m_DrawMeshes.size());
		m_LibraryGlassSurfaces = m_GlassSurfaces.size();
		m_TilingMaterialBase = uint32_t(m_Materials.size());
		for (const ModelMaterial& tiling : data.Materials)
		{
			MaterialGpu material;
			material.Albedo = slot(tiling.Albedo);
			material.Surface = slot(tiling.Surface);
			material.Normal = slot(tiling.Normal);
			material.Flags = 2u;
			material.Color = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f);
			material.Params = glm::vec4(1.0f, 1.0f, 1.0f / tiling.Size, 0.0f);
			m_Materials.push_back(material);
		}
		m_PlainMaterial = uint32_t(m_Materials.size());
		m_Materials.push_back({ .Params = glm::vec4(0.92f, 0.0f, 1.0f, 0.0f) });
		UploadMaterials();

		for (const ModelEnvironment& source : data.Environments)
		{
			EnvironmentGpu environment;
			environment.Image = createTexture(source.Width, source.Height, source.MipCount, Rdn::Format::R16G16B16A16_Sfloat, source.Pixels.data(), source.Pixels.size() * sizeof(uint16_t));
			for (size_t k = 0; k < 9; k++)
				environment.Irradiance[k] = glm::vec4(source.Irradiance[k], 0.0f);
			environment.MipCount = source.MipCount;
			m_Environments.push_back(std::move(environment));
		}
		m_LevelVertices.clear();
		m_LevelIndices.clear();
		UploadGeometry({}, {});
		BindTextures();
		m_ModelDraws.assign(m_DrawMeshes.size(), {});
		m_ModelShadowDraws.assign(m_DrawMeshes.size(), {});
		m_ModelDissolveDraws.assign(m_DrawMeshes.size(), {});
		m_ModelGlassDraws.assign(m_DrawMeshes.size(), {});
		m_ModelUnderDraws.assign(m_DrawMeshes.size(), {});
		m_Models.ReleaseTexturePixels();
		m_StreamStop = false;
		if (std::any_of(m_Streamed.begin(), m_Streamed.end(), [](const StreamedTexture& streamed) { return streamed.Streams; }))
			m_StreamThread = std::thread([this] { StreamLoop(); });
		return true;
	}

	void WorldRenderer::UploadGeometry(const std::vector<ModelVertex>& levelVertices, const std::vector<uint32_t>& levelIndices)
	{
		m_GeometryDirty = false;
		const ModelLibraryData& data = m_Models.GetData();
		for (Rdn::GpuBuffer* buffer : { m_ModelVertices.get(), m_ModelIndices.get() })
			if (buffer)
				m_Allocator.ReleaseResource(buffer);
		std::vector<ModelVertex> vertices = data.Vertices;
		vertices.insert(vertices.end(), m_EffectVertices.begin(), m_EffectVertices.end());
		vertices.insert(vertices.end(), levelVertices.begin(), levelVertices.end());
		std::vector<uint32_t> indices = data.Indices;
		const uint32_t effectBase = uint32_t(data.Vertices.size());
		for (const uint32_t index : m_EffectIndices)
			indices.push_back(effectBase + index);
		const uint32_t base = effectBase + uint32_t(m_EffectVertices.size());
		for (const uint32_t index : levelIndices)
			indices.push_back(base + index);
		m_ModelVertices = std::make_unique<Rdn::GpuBuffer>();
		m_Allocator.CreateGpuBuffer(m_ModelVertices.get(), Rdn::GpuBufferDesc{
			.Size = vertices.size() * sizeof(ModelVertex),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer | Rdn::BufferUsage::TransferDst,
			.MemoryProperty = Rdn::MemoryProperty::DeviceLocal,
		});
		m_Allocator.SetDeviceLocalBufferData(m_ModelVertices.get(), vertices.data(), vertices.size() * sizeof(ModelVertex));
		m_ModelIndices = std::make_unique<Rdn::GpuBuffer>();
		m_Allocator.CreateGpuBuffer(m_ModelIndices.get(), Rdn::GpuBufferDesc{
			.Size = indices.size() * sizeof(uint32_t),
			.UsageFlags = Rdn::BufferUsage::IndexBuffer | Rdn::BufferUsage::TransferDst,
			.MemoryProperty = Rdn::MemoryProperty::DeviceLocal,
		});
		m_Allocator.SetDeviceLocalBufferData(m_ModelIndices.get(), indices.data(), indices.size() * sizeof(uint32_t));
	}

	void WorldRenderer::UploadMaterials()
	{
		m_MaterialsDirty = false;
		if (m_MaterialBuffer)
			m_Allocator.ReleaseResource(m_MaterialBuffer.get());
		m_MaterialBuffer = std::make_unique<Rdn::GpuBuffer>();
		m_Allocator.CreateGpuBuffer(m_MaterialBuffer.get(), Rdn::GpuBufferDesc{
			.Size = m_Materials.size() * sizeof(MaterialGpu),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer | Rdn::BufferUsage::TransferDst,
			.MemoryProperty = Rdn::MemoryProperty::DeviceLocal,
		});
		m_Allocator.SetDeviceLocalBufferData(m_MaterialBuffer.get(), m_Materials.data(), m_Materials.size() * sizeof(MaterialGpu));
	}

	Rdn::GpuImage* WorldRenderer::BoundTexture(uint32_t slot) const
	{
		if (slot >= 2 && slot - 2 < m_Streamed.size() && m_Streamed[slot - 2].Full)
			return m_Streamed[slot - 2].Full.get();
		return m_Textures[slot].get();
	}

	std::unique_ptr<Rdn::GpuImage> WorldRenderer::LoadFullTexture(uint32_t index) const
	{
		const ModelTexture& texture = m_Models.GetData().Textures[index];
		std::vector<uint8_t> pixels;
		if (!ReadTextureHead(texture, pixels))
			return nullptr;
		pixels.insert(pixels.end(), texture.Pixels.begin(), texture.Pixels.end());
		const uint32_t skip = m_DroppedMips[index];
		const uint64_t offset = TextureByteSize(texture.Format, texture.Width, texture.Height, skip);
		auto image = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{
			.ImageSize = { std::max(texture.Width >> skip, 1u), std::max(texture.Height >> skip, 1u), 1 },
			.Format = ImageFormat(texture.Format),
			.UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst | Rdn::ImageUsage::TransferSrc,
			.MipLevels = texture.MipCount - skip,
		});
		m_Allocator.SetImageData(image.get(), pixels.data() + offset, pixels.size() - offset, Rdn::ImageLayout::ShaderReadOnlyOptimal);
		return image;
	}

	void WorldRenderer::StreamLoop()
	{
		for (;;)
		{
			uint32_t index = 0;
			{
				std::unique_lock lock(m_StreamMutex);
				m_StreamWake.wait(lock, [this] { return m_StreamStop || !m_StreamQueue.empty(); });
				if (m_StreamStop)
					return;
				index = m_StreamQueue.front();
				m_StreamQueue.pop_front();
			}
			std::unique_ptr<Rdn::GpuImage> image = LoadFullTexture(index);
			std::scoped_lock lock(m_StreamMutex);
			m_StreamReady.emplace_back(index, std::move(image));
		}
	}

	void WorldRenderer::StopStreaming()
	{
		if (m_StreamThread.joinable())
		{
			{
				std::scoped_lock lock(m_StreamMutex);
				m_StreamStop = true;
			}
			m_StreamWake.notify_all();
			m_StreamThread.join();
		}
		m_StreamQueue.clear();
		for (auto& [index, image] : m_StreamReady)
			if (image)
				m_Allocator.ReleaseResource(image.get());
		m_StreamReady.clear();
	}

	void WorldRenderer::RequestTexture(uint32_t slot, double now)
	{
		if (slot < 2 || slot - 2 >= m_Streamed.size())
			return;
		StreamedTexture& streamed = m_Streamed[slot - 2];
		streamed.LastUse = now;
		if (streamed.Full || streamed.Queued || streamed.Failed || !streamed.Streams)
			return;
		streamed.Queued = true;
		{
			std::scoped_lock lock(m_StreamMutex);
			m_StreamQueue.push_back(slot - 2);
		}
		m_StreamWake.notify_one();
	}

	void WorldRenderer::RequestMaterial(uint32_t material, double now)
	{
		if (material >= m_Materials.size())
			return;
		const MaterialGpu& source = m_Materials[material];
		for (const uint32_t slot : { source.Albedo, source.Surface, source.Normal })
			RequestTexture(slot, now);
	}

	void WorldRenderer::UpdateStreaming()
	{
		m_StreamFrame++;
		while (!m_Retired.empty() && m_Retired.front().Frame + RetireFrames <= m_StreamFrame)
		{
			for (const std::unique_ptr<Rdn::GpuImage>& image : m_Retired.front().Images)
				m_Allocator.ReleaseResource(image.get());
			for (const std::unique_ptr<Rdn::DescriptorSet>& set : m_Retired.front().Sets)
				m_Allocator.ReleaseResource(set.get());
			m_Retired.pop_front();
		}
		if (m_Streamed.empty())
			return;
		RetiredResources retired{ .Frame = m_StreamFrame };
		std::vector<std::pair<uint32_t, std::unique_ptr<Rdn::GpuImage>>> ready;
		{
			std::scoped_lock lock(m_StreamMutex);
			ready.swap(m_StreamReady);
		}
		for (auto& [index, image] : ready)
		{
			StreamedTexture& streamed = m_Streamed[index];
			streamed.Queued = false;
			if (!image)
			{
				streamed.Failed = true;
				RDN_LOG_WARNING("Can't stream the texture {}", m_Models.GetData().Textures[index].Name);
				continue;
			}
			if (streamed.Full)
			{
				m_Allocator.ReleaseResource(image.get());
				continue;
			}
			streamed.Full = std::move(image);
			m_StreamResident += streamed.Bytes;
			m_BindDirty = true;
		}
		const double now = StreamClock();
		if (now >= m_EvictCheck)
		{
			m_EvictCheck = now + 0.5;
			while (m_TailBytes + m_StreamResident > m_StreamBudget)
			{
				StreamedTexture* oldest = nullptr;
				for (StreamedTexture& streamed : m_Streamed)
					if (streamed.Full && !streamed.Pinned && now - streamed.LastUse > EvictGrace && (!oldest || streamed.LastUse < oldest->LastUse))
						oldest = &streamed;
				if (!oldest)
					break;
				retired.Images.push_back(std::move(oldest->Full));
				m_StreamResident -= oldest->Bytes;
				m_BindDirty = true;
			}
		}
		if (m_BindDirty)
		{
			for (std::unique_ptr<Rdn::DescriptorSet>* set : { &m_TextureSet, &m_ShadowTextureSet, &m_BackTextureSet })
				if (*set)
					retired.Sets.push_back(std::move(*set));
			BindTextures();
			m_BindDirty = false;
		}
		if (!retired.Images.empty() || !retired.Sets.empty())
			m_Retired.push_back(std::move(retired));
	}

	void WorldRenderer::BindTextures()
	{
		Rdn::DescriptorWrite write;
		for (uint32_t i = 0; i < m_Textures.size(); i++)
			write.AddWrite(Rdn::ImageWrite(0, Rdn::DescriptorType::CombinedImageSampler, BoundTexture(i)->GetImageView(), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_TextureSamplers[i]->GetHandle(), i));
		const auto bind = [&](std::unique_ptr<Rdn::DescriptorSet>& set, Rdn::Pipeline* pipeline)
		{
			if (!pipeline)
				return;
			set = std::make_unique<Rdn::DescriptorSet>();
			m_Allocator.AllocateDescriptorSet(set.get(), pipeline, 1, uint32_t(m_Textures.size()));
			m_Allocator.UpdateDescriptorSet(set.get(), write);
		};
		bind(m_TextureSet, m_ModelPipeline.get());
		bind(m_ShadowTextureSet, m_ModelAlphaShadowPipeline.get());
		bind(m_BackTextureSet, m_ModelBackPipeline.get());
	}

	uint32_t WorldRenderer::AddEffectMesh(std::string_view name, const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, const EffectMaterial& material, uint32_t flags)
	{
		if (const std::optional<uint32_t> existing = FindEffectMesh(name))
			return *existing;
		m_Materials.push_back({ .Flags = 2u | 64u | (material.Translucency > 0.0f ? MaterialTranslucent : 0u) | (material.Ice ? MaterialIce : 0u), .Color = glm::vec4(material.Color, 0.0f), .Params = glm::vec4(material.Roughness, material.Translucency > 0.0f ? 1.0f : material.Metallic, 1.0f, material.Translucency), .Extra = glm::vec4(material.Emission, 0.0f) });
		m_MaterialsDirty = true;
		const uint32_t mesh = AddEffectMesh(name, vertices, indices, uint32_t(m_Materials.size() - 1), flags);
		if (material.Transmission > 0.0f && mesh < m_DrawMeshes.size() && !vertices.empty())
		{
			GlassSurface surface{ .Absorb = glm::vec4(material.Absorption, material.Ior), .Look = glm::vec4(material.Transmission, GlassScatter, 0.0f, 0.0f), .Min = vertices.front().Position, .Max = vertices.front().Position };
			for (const ModelVertex& vertex : vertices)
			{
				surface.Min = glm::min(surface.Min, vertex.Position);
				surface.Max = glm::max(surface.Max, vertex.Position);
			}
			m_DrawMeshes[mesh].Glass = uint32_t(m_GlassSurfaces.size());
			m_GlassSurfaces.push_back(surface);
			m_LibraryGlassSurfaces = m_GlassSurfaces.size();
		}
		return mesh;
	}

	uint32_t WorldRenderer::AddEffectMesh(std::string_view name, const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, uint32_t material, uint32_t flags)
	{
		if (const std::optional<uint32_t> existing = FindEffectMesh(name))
			return *existing;
		if (!m_LevelVertices.empty() || m_DrawMeshes.size() != m_LibraryMeshes)
		{
			RDN_LOG_ERROR("Effect mesh {} must be added before any level geometry", name);
			return 0;
		}
		const uint32_t firstIndex = uint32_t(m_Models.GetData().Indices.size() + m_EffectIndices.size());
		const uint32_t baseVertex = uint32_t(m_EffectVertices.size());
		m_EffectVertices.insert(m_EffectVertices.end(), vertices.begin(), vertices.end());
		for (const uint32_t index : indices)
			m_EffectIndices.push_back(baseVertex + index);
		const uint32_t mesh = uint32_t(m_DrawMeshes.size());
		m_DrawMeshes.push_back({ .FirstIndex = firstIndex, .IndexCount = uint32_t(indices.size()), .Material = material, .Flags = flags });
		FitBounds(m_DrawMeshes.back(), vertices, indices);
		m_LibraryMeshes = uint32_t(m_DrawMeshes.size());
		m_EffectMeshes.emplace_back(std::string(name), mesh);
		m_GeometryDirty = true;
		m_ModelDraws.resize(m_DrawMeshes.size());
		m_ModelShadowDraws.resize(m_DrawMeshes.size());
		m_ModelDissolveDraws.resize(m_DrawMeshes.size());
		m_ModelGlassDraws.resize(m_DrawMeshes.size());
		m_ModelUnderDraws.resize(m_DrawMeshes.size());
		return mesh;
	}

	void WorldRenderer::FlushMeshes()
	{
		if (!m_GeometryDirty && !m_MaterialsDirty)
			return;
		m_Device.WaitIdle();
		if (m_MaterialsDirty)
			UploadMaterials();
		if (m_GeometryDirty)
			UploadGeometry(m_LevelVertices, m_LevelIndices);
	}

	std::optional<uint32_t> WorldRenderer::FindEffectMesh(std::string_view name) const
	{
		for (const auto& [key, mesh] : m_EffectMeshes)
			if (key == name)
				return mesh;
		return std::nullopt;
	}

	uint32_t WorldRenderer::AddLevelGeometry(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices, const std::vector<LevelMeshDesc>& meshes)
	{
		const uint32_t first = uint32_t(m_DrawMeshes.size());
		if (meshes.empty())
			return first;
		m_Device.WaitIdle();
		const uint32_t firstIndex = uint32_t(m_Models.GetData().Indices.size() + m_EffectIndices.size() + m_LevelIndices.size());
		const uint32_t baseVertex = uint32_t(m_LevelVertices.size());
		m_LevelVertices.insert(m_LevelVertices.end(), vertices.begin(), vertices.end());
		for (const uint32_t index : indices)
			m_LevelIndices.push_back(baseVertex + index);
		for (const LevelMeshDesc& desc : meshes)
		{
			if ((desc.Flags & MeshSplat) != 0)
			{
				m_DrawMeshes.push_back({ .FirstIndex = firstIndex + desc.FirstIndex, .IndexCount = desc.IndexCount, .Material = desc.Material, .Layer = desc.Layer, .Flags = desc.Flags });
				FitBounds(m_DrawMeshes.back(), vertices, std::span(indices).subspan(desc.FirstIndex, desc.IndexCount));
				continue;
			}
			const uint32_t material = std::min<uint32_t>(desc.Material, uint32_t(m_Materials.size() - 1));
			uint32_t glass = UINT32_MAX;
			if (desc.River)
			{
				GlassSurface surface{ .Absorb = desc.Absorb, .Look = desc.Look, .Min = glm::vec3(1e9f), .Max = glm::vec3(-1e9f), .Water = true, .River = true };
				for (uint32_t i = desc.FirstIndex; i < desc.FirstIndex + desc.IndexCount; i++)
				{
					surface.Min = glm::min(surface.Min, vertices[indices[i]].Position);
					surface.Max = glm::max(surface.Max, vertices[indices[i]].Position);
				}
				glass = uint32_t(m_GlassSurfaces.size());
				m_GlassSurfaces.push_back(surface);
			}
			m_DrawMeshes.push_back({ .FirstIndex = firstIndex + desc.FirstIndex, .IndexCount = desc.IndexCount, .Material = material, .Layer = std::min<uint32_t>(desc.Layer, uint32_t(m_Materials.size() - 1)), .Flags = desc.Flags,
				.AlphaTested = (m_Materials[material].Flags & 1u) != 0, .Glass = glass });
			FitBounds(m_DrawMeshes.back(), vertices, std::span(indices).subspan(desc.FirstIndex, desc.IndexCount));
		}
		UploadGeometry(m_LevelVertices, m_LevelIndices);
		m_ModelDraws.resize(m_DrawMeshes.size());
		m_ModelShadowDraws.resize(m_DrawMeshes.size());
		m_ModelDissolveDraws.resize(m_DrawMeshes.size());
		m_ModelGlassDraws.resize(m_DrawMeshes.size());
		m_ModelUnderDraws.resize(m_DrawMeshes.size());
		return first;
	}

	void WorldRenderer::ClearLevelGeometry()
	{
		if (m_LevelVertices.empty() && m_DrawMeshes.size() == m_LibraryMeshes)
			return;
		m_Device.WaitIdle();
		m_LevelVertices.clear();
		m_LevelIndices.clear();
		m_DrawMeshes.resize(m_LibraryMeshes);
		m_GlassSurfaces.resize(m_LibraryGlassSurfaces);
		UploadGeometry({}, {});
		m_ModelDraws.resize(m_DrawMeshes.size());
		m_ModelShadowDraws.resize(m_DrawMeshes.size());
		m_ModelDissolveDraws.resize(m_DrawMeshes.size());
		m_ModelGlassDraws.resize(m_DrawMeshes.size());
		m_ModelUnderDraws.resize(m_DrawMeshes.size());
	}

	void WorldRenderer::SetSkyMask(uint32_t width, uint32_t height, const std::vector<uint8_t>& openness, glm::vec2 origin, glm::vec2 size)
	{
		m_Device.WaitIdle();
		if (m_SkyMask)
			m_Allocator.ReleaseResource(m_SkyMask.get());
		const bool valid = width > 0 && height > 0 && openness.size() == size_t(width) * height && size.x > 0.0f && size.y > 0.0f;
		const uint8_t open = 255;
		m_SkyMask = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(m_SkyMask.get(), Rdn::GpuImageDesc{ .ImageSize = { valid ? width : 1, valid ? height : 1, 1 }, .Format = Rdn::Format::R8_Unorm, .UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
		m_Allocator.SetImageData(m_SkyMask.get(), valid ? openness.data() : &open, valid ? openness.size() : 1, Rdn::ImageLayout::ShaderReadOnlyOptimal);
		m_SkyMaskTransform = valid ? glm::vec4(1.0f / size.x, 1.0f / size.y, -origin.x / size.x, -origin.y / size.y) : glm::vec4(0.0f);
	}

	void WorldRenderer::SetLavaLight(uint32_t width, uint32_t height, const std::vector<uint8_t>& coverage, glm::vec2 origin, glm::vec2 size)
	{
		const bool valid = width > 0 && height > 0 && coverage.size() == size_t(width) * size_t(height);
		const uint8_t none = 0;
		if (m_LavaLight)
			m_Allocator.ReleaseResource(m_LavaLight.get());
		m_LavaLight = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(m_LavaLight.get(), Rdn::GpuImageDesc{ .ImageSize = { valid ? width : 1, valid ? height : 1, 1 }, .Format = Rdn::Format::R8_Unorm, .UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
		m_Allocator.SetImageData(m_LavaLight.get(), valid ? coverage.data() : &none, valid ? coverage.size() : 1, Rdn::ImageLayout::ShaderReadOnlyOptimal);
		m_LavaLightTransform = valid ? glm::vec4(1.0f / size.x, 1.0f / size.y, -origin.x / size.x, -origin.y / size.y) : glm::vec4(0.0f);
	}

	std::optional<uint32_t> WorldRenderer::FindMaterialSlot(std::string_view name) const
	{
		const std::optional<uint32_t> material = m_Models.FindMaterial(name);
		return material ? std::optional<uint32_t>(m_TilingMaterialBase + *material) : std::nullopt;
	}

	void WorldRenderer::SetMaterialLook(uint32_t slot, const glm::vec3& tint, float relief, float joint)
	{
		if (slot >= m_Materials.size() || slot < m_TilingMaterialBase)
			return;
		MaterialGpu& material = m_Materials[slot];
		if (material.Color == glm::vec4(tint, joint) && material.Params.w == relief)
			return;
		m_Device.WaitIdle();
		material.Color = glm::vec4(tint, joint);
		material.Params.w = relief;
		UploadMaterials();
	}

	void WorldRenderer::SetReliefMask(uint32_t slot, uint32_t width, uint32_t height, const std::vector<uint8_t>& mask, glm::vec2 origin, float step)
	{
		if (slot >= m_Materials.size() || slot < m_TilingMaterialBase || m_ReliefMaskSlot >= m_Textures.size() || mask.size() != size_t(width) * height || width == 0 || height == 0)
			return;
		m_Device.WaitIdle();
		m_Allocator.ReleaseResource(m_Textures[m_ReliefMaskSlot].get());
		auto image = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{ .ImageSize = { width, height, 1 }, .Format = Rdn::Format::R8_Unorm, .UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
		m_Allocator.SetImageData(image.get(), mask.data(), mask.size(), Rdn::ImageLayout::ShaderReadOnlyOptimal);
		m_Textures[m_ReliefMaskSlot] = std::move(image);
		for (Rdn::DescriptorSet* set : { m_TextureSet.get(), m_ShadowTextureSet.get(), m_BackTextureSet.get() })
			if (set)
				m_Allocator.ReleaseResource(set);
		BindTextures();
		m_Materials[slot].Extra = glm::vec4(origin, 1.0f / step, float(m_ReliefMaskSlot));
		UploadMaterials();
	}

	void WorldRenderer::SetGrassField(const GrassField& field)
	{
		GrassPaving paving;
		if (field.PavingMaterial && *field.PavingMaterial < m_Materials.size())
		{
			const MaterialGpu& material = m_Materials[*field.PavingMaterial];
			if (material.Albedo != 0 && material.Albedo < m_Textures.size() && material.Surface != 0 && material.Surface < m_Textures.size())
			{
				for (const uint32_t slot : { material.Albedo, material.Surface })
				{
					if (slot < 2 || slot - 2 >= m_Streamed.size())
						continue;
					StreamedTexture& streamed = m_Streamed[slot - 2];
					streamed.Pinned = true;
					if (!streamed.Full && streamed.Streams && (streamed.Full = LoadFullTexture(slot - 2)))
					{
						m_StreamResident += streamed.Bytes;
						m_BindDirty = true;
					}
				}
				const size_t texture = material.Albedo - 2;
				paving = { .Image = BoundTexture(material.Albedo), .Cells = BoundTexture(material.Surface), .Scale = material.Params.z, .Joint = field.PavingJoint,
					.LodBias = material.Albedo >= 2 && texture < m_DroppedMips.size() ? float(m_DroppedMips[texture]) : 0.0f };
			}
		}
		m_Grass->SetField(field, paving);
	}

	std::optional<int32_t> WorldRenderer::FindEnvironment(std::string_view name) const
	{
		const std::optional<uint32_t> environment = m_Models.FindEnvironment(name);
		return environment && *environment < m_Environments.size() ? std::optional<int32_t>(int32_t(*environment)) : std::nullopt;
	}

	EnvironmentView WorldRenderer::GetEnvironmentView() const
	{
		EnvironmentView view;
		view.SkyMask = m_SkyMask.get();
		view.SkyMaskTransform = m_SkyMaskTransform;
		view.LavaLight = m_LavaLight.get();
		view.LavaTransform = m_LavaLightTransform;
		view.Sampler = m_EnvironmentSampler.get();
		view.Image = m_BlackEnvironment.get();
		const int32_t index = m_Lighting.Environment;
		if (index >= 0 && size_t(index) < m_Environments.size())
		{
			const EnvironmentGpu& environment = m_Environments[size_t(index)];
			view.Image = environment.Image.get();
			view.Irradiance = environment.Irradiance;
			view.Params = glm::vec4(m_Lighting.EnvironmentIntensity, std::cos(m_Lighting.EnvironmentRotation), std::sin(m_Lighting.EnvironmentRotation), float(environment.MipCount - 1));
		}
		return view;
	}

	bool WorldRenderer::CreatePipeline()
	{
		Rdn::ShaderDesc vertexDesc;
		Rdn::ShaderDesc fragmentDesc;
		if (!Rdn::ShaderCompiler::Compile("res/Shaders/Game/World.vert", vertexDesc) || !Rdn::ShaderCompiler::Compile("res/Shaders/Game/World.frag", fragmentDesc))
			return false;
		m_VertexShader = std::make_unique<Rdn::Shader>();
		m_FragmentShader = std::make_unique<Rdn::Shader>();
		m_Allocator.CreateShader(m_VertexShader.get(), vertexDesc);
		m_Allocator.CreateShader(m_FragmentShader.get(), fragmentDesc);

		m_Pipeline = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_Pipeline.get(), Rdn::PipelineDesc{
			.ShaderStages = { m_VertexShader.get(), m_FragmentShader.get() },
			.CullMode = Rdn::CullMode::None,
			.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
			.DepthAttachmentFormat = DepthFormat,
			.PushDescriptorSets = { 0 },
		});
		return true;
	}

	bool WorldRenderer::CreateLavaPipeline()
	{
		Rdn::ShaderDesc vertexDesc;
		Rdn::ShaderDesc fragmentDesc;
		if (!Rdn::ShaderCompiler::Compile("res/Shaders/Game/Lava.vert", vertexDesc) || !Rdn::ShaderCompiler::Compile("res/Shaders/Game/Lava.frag", fragmentDesc))
			return false;
		m_LavaVertexShader = std::make_unique<Rdn::Shader>();
		m_LavaFragmentShader = std::make_unique<Rdn::Shader>();
		m_Allocator.CreateShader(m_LavaVertexShader.get(), vertexDesc);
		m_Allocator.CreateShader(m_LavaFragmentShader.get(), fragmentDesc);
		m_LavaPipeline = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_LavaPipeline.get(), Rdn::PipelineDesc{
			.ShaderStages = { m_LavaVertexShader.get(), m_LavaFragmentShader.get() },
			.CullMode = Rdn::CullMode::None,
			.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
			.DepthAttachmentFormat = DepthFormat,
			.PushDescriptorSets = { 0 },
		});
		if (Rdn::ShaderDesc icewaterDesc; Rdn::ShaderCompiler::Compile("res/Shaders/Game/Icewater.frag", icewaterDesc))
		{
			m_IcewaterFragmentShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_IcewaterFragmentShader.get(), icewaterDesc);
			m_IcewaterPipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_IcewaterPipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_LavaVertexShader.get(), m_IcewaterFragmentShader.get() },
				.CullMode = Rdn::CullMode::None,
				.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
		}
		else
			RDN_LOG_ERROR("The freezing water shader failed to compile, the Frozen Lake shows lava instead");
		return true;
	}

	void WorldRenderer::EnsureLavaTexture()
	{
		if (m_LavaTexture)
			return;
		const std::vector<uint16_t> texels = BakeLavaTexture();
		m_LavaTexture = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(m_LavaTexture.get(), Rdn::GpuImageDesc{ .ImageSize = { LavaTextureSize, LavaTextureSize, 1 }, .Format = Rdn::Format::R16G16B16A16_Sfloat, .UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
		m_Allocator.SetImageData(m_LavaTexture.get(), texels.data(), texels.size() * sizeof(uint16_t), Rdn::ImageLayout::ShaderReadOnlyOptimal);
	}

	bool WorldRenderer::CreateModelPipeline()
	{
		Rdn::ShaderDesc vertexDesc;
		Rdn::ShaderDesc fragmentDesc;
		if (!Rdn::ShaderCompiler::Compile("res/Shaders/Game/Model.vert", vertexDesc) || !Rdn::ShaderCompiler::Compile("res/Shaders/Game/Model.frag", fragmentDesc))
			return false;
		m_ModelVertexShader = std::make_unique<Rdn::Shader>();
		m_ModelFragmentShader = std::make_unique<Rdn::Shader>();
		m_Allocator.CreateShader(m_ModelVertexShader.get(), vertexDesc);
		m_Allocator.CreateShader(m_ModelFragmentShader.get(), fragmentDesc);
		m_ModelPipeline = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_ModelPipeline.get(), Rdn::PipelineDesc{
			.ShaderStages = { m_ModelVertexShader.get(), m_ModelFragmentShader.get() },
			.CullMode = Rdn::CullMode::None,
			.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
			.DepthAttachmentFormat = DepthFormat,
			.PushDescriptorSets = { 0 },
		});
		if (Rdn::ShaderDesc crystalDesc; CompileVariant("res/Shaders/Game/Model.frag", "CRYSTAL", crystalDesc, Rdn::ShaderStage::Fragment))
		{
			m_CrystalFragmentShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_CrystalFragmentShader.get(), crystalDesc);
			m_CrystalPipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_CrystalPipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_ModelVertexShader.get(), m_CrystalFragmentShader.get() },
				.CullMode = Rdn::CullMode::None,
				.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
		}
		else
			RDN_LOG_ERROR("The crystal variant of the model shader failed to compile, the Caldera loses its crystal veins");
		if (Rdn::ShaderDesc iceDesc; Rdn::ShaderCompiler::Compile("res/Shaders/Game/IceSheet.frag", iceDesc))
		{
			m_IceSheetShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_IceSheetShader.get(), iceDesc);
			m_IceSheetPipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_IceSheetPipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_ModelVertexShader.get(), m_IceSheetShader.get() },
				.CullMode = Rdn::CullMode::None,
				.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
			m_IceFieldBuffer = std::make_unique<Rdn::GpuRingBuffer>();
			m_Allocator.CreateGpuRingBuffer(m_IceFieldBuffer.get(), Rdn::GpuRingBufferDesc{
				.ElementSize = uint32_t(MaxIceField * sizeof(glm::vec4)),
				.ElementCount = m_Device.GetFramesInFlightCount(),
				.UsageFlags = Rdn::BufferUsage::StorageBuffer,
				.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
				.Mapped = true,
			});
		}
		else
			RDN_LOG_ERROR("The ice sheet shader failed to compile, the Frozen Lake shows plain ice");
		Rdn::ShaderDesc dissolveVertexDesc;
		Rdn::ShaderDesc dissolveFragmentDesc;
		if (CompileVariant("res/Shaders/Game/Model.vert", "DISSOLVE", dissolveVertexDesc, Rdn::ShaderStage::Vertex) && CompileVariant("res/Shaders/Game/Model.frag", "DISSOLVE", dissolveFragmentDesc, Rdn::ShaderStage::Fragment))
		{
			m_DissolveVertexShader = std::make_unique<Rdn::Shader>();
			m_DissolveFragmentShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_DissolveVertexShader.get(), dissolveVertexDesc);
			m_Allocator.CreateShader(m_DissolveFragmentShader.get(), dissolveFragmentDesc);
			m_DissolvePipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_DissolvePipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_DissolveVertexShader.get(), m_DissolveFragmentShader.get() },
				.CullMode = Rdn::CullMode::None,
				.ColorAttachmentFormats = { AlbedoFormat, SurfaceFormat, EmissionFormat },
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
			if (Rdn::ShaderDesc dissolveShadowDesc; CompileVariant("res/Shaders/Game/ModelShadow.frag", "DISSOLVE", dissolveShadowDesc, Rdn::ShaderStage::Fragment))
			{
				m_DissolveShadowShader = std::make_unique<Rdn::Shader>();
				m_Allocator.CreateShader(m_DissolveShadowShader.get(), dissolveShadowDesc);
			}
		}
		else
			RDN_LOG_ERROR("The dissolve variant of the model shader failed to compile, dissolving models pop instead");
		if (Rdn::ShaderDesc shadowDesc; Rdn::ShaderCompiler::Compile("res/Shaders/Game/ModelShadow.frag", shadowDesc))
		{
			m_ModelShadowShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_ModelShadowShader.get(), shadowDesc);
		}
		else
			RDN_LOG_ERROR("The alpha tested shadow shader failed to compile, foliage won't cast shadows");
		if (Rdn::ShaderDesc backDesc; Rdn::ShaderCompiler::Compile("res/Shaders/Game/ModelBack.frag", backDesc))
		{
			m_ModelBackShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_ModelBackShader.get(), backDesc);
		}
		else
			RDN_LOG_ERROR("The back face shader failed to compile, dynamic lighting uses a fixed object thickness");
		Rdn::ShaderDesc xrayDesc;
		Rdn::ShaderDesc compositeVertexDesc;
		Rdn::ShaderDesc compositeDesc;
		if (Rdn::ShaderCompiler::Compile("res/Shaders/Game/ModelXray.frag", xrayDesc) && Rdn::ShaderCompiler::Compile("res/Shaders/Game/Composite.vert", compositeVertexDesc) && Rdn::ShaderCompiler::Compile("res/Shaders/Game/XrayComposite.frag", compositeDesc))
		{
			m_XrayShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_XrayShader.get(), xrayDesc);
			m_XrayCompositeVertex = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_XrayCompositeVertex.get(), compositeVertexDesc);
			m_XrayCompositeShader = std::make_unique<Rdn::Shader>();
			m_Allocator.CreateShader(m_XrayCompositeShader.get(), compositeDesc);
			m_XrayMaskPipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_XrayMaskPipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_ModelVertexShader.get(), m_XrayShader.get() },
				.CullMode = Rdn::CullMode::None,
				.ColorAttachmentFormats = { HeroMaskFormat },
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
			m_XrayPipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(m_XrayPipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = { m_XrayCompositeVertex.get(), m_XrayCompositeShader.get() },
				.CullMode = Rdn::CullMode::None,
				.DepthTest = false,
				.DepthWrite = false,
				.Blend = Rdn::BlendMode::Premultiplied,
				.ColorAttachmentFormats = { SceneColorFormat },
				.PushDescriptorSets = { 0 },
			});
		}
		else
			RDN_LOG_ERROR("The x-ray shader failed to compile, hidden players get no silhouette");
		return true;
	}

	void WorldRenderer::CreateShadowPipelines()
	{
		const auto create = [&](std::initializer_list<Rdn::Shader*> stages)
		{
			auto pipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(pipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = stages,
				.CullMode = Rdn::CullMode::None,
				.DepthAttachmentFormat = ShadowFormat,
				.PushDescriptorSets = { 0 },
			});
			return pipeline;
		};
		if (m_Pipeline)
			m_ShadowPipeline = create({ m_VertexShader.get() });
		if (m_ModelPipeline)
			m_ModelShadowPipeline = create({ m_ModelVertexShader.get() });
		if (m_ModelPipeline && m_ModelShadowShader)
			m_ModelAlphaShadowPipeline = create({ m_ModelVertexShader.get(), m_ModelShadowShader.get() });
		if (m_DissolveVertexShader && m_DissolveShadowShader)
			m_DissolveShadowPipeline = create({ m_DissolveVertexShader.get(), m_DissolveShadowShader.get() });
		const auto createBack = [&](std::initializer_list<Rdn::Shader*> stages, Rdn::CullMode cull)
		{
			auto pipeline = std::make_unique<Rdn::Pipeline>();
			m_Allocator.CreatePipeline(pipeline.get(), Rdn::PipelineDesc{
				.ShaderStages = stages,
				.CullMode = cull,
				.DepthAttachmentFormat = DepthFormat,
				.PushDescriptorSets = { 0 },
			});
			return pipeline;
		};
		if (m_Pipeline)
			m_BackPipeline = createBack({ m_VertexShader.get() }, Rdn::CullMode::Front);
		if (m_ModelPipeline && m_ModelBackShader)
			m_ModelBackPipeline = createBack({ m_ModelVertexShader.get(), m_ModelBackShader.get() }, Rdn::CullMode::None);
	}

	void WorldRenderer::CreateMeshes()
	{
		Mesh meshes[] = { MakeBox(), MakeCylinder(), MakeCylinderX(), MakeCone(), MakeSphere(), MakeWedge(), MakeRoof() };
		static_assert(std::size(meshes) == size_t(MeshKind::Count));
		for (Mesh& mesh : meshes)
			for (size_t i = 0; i + 2 < mesh.size(); i += 3)
			{
				const glm::vec3 a(mesh[i].Position);
				const glm::vec3 normal = glm::vec3(mesh[i].Normal) + glm::vec3(mesh[i + 1].Normal) + glm::vec3(mesh[i + 2].Normal);
				if (glm::dot(glm::cross(glm::vec3(mesh[i + 1].Position) - a, glm::vec3(mesh[i + 2].Position) - a), normal) < 0.0f)
					std::swap(mesh[i + 1], mesh[i + 2]);
			}
		std::vector<MeshVertex> vertices;
		for (size_t i = 0; i < std::size(meshes); i++)
		{
			m_Meshes[i] = { uint32_t(vertices.size()), uint32_t(meshes[i].size()) };
			vertices.insert(vertices.end(), meshes[i].begin(), meshes[i].end());
		}
		m_MeshBuffer = std::make_unique<Rdn::GpuBuffer>();
		m_Allocator.CreateGpuBuffer(m_MeshBuffer.get(), Rdn::GpuBufferDesc{
			.Size = vertices.size() * sizeof(MeshVertex),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer,
			.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
			.Mapped = true,
		});
		m_MeshBuffer->Write(vertices.data(), vertices.size() * sizeof(MeshVertex));
	}

	void WorldRenderer::EnsureCapacity(uint32_t instances)
	{
		if (instances <= m_Capacity)
			return;
		if (m_InstanceBuffer)
		{
			m_Device.WaitIdle();
			m_Allocator.ReleaseResource(m_InstanceBuffer.get());
		}
		m_Capacity = std::max(instances + instances / 2, 16384u);
		m_Capacity = (m_Capacity + 15) / 16 * 16;
		m_InstanceBuffer = std::make_unique<Rdn::GpuRingBuffer>();
		m_Allocator.CreateGpuRingBuffer(m_InstanceBuffer.get(), Rdn::GpuRingBufferDesc{
			.ElementSize = uint32_t(m_Capacity * sizeof(BoxInstance)),
			.ElementCount = m_Device.GetFramesInFlightCount(),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer,
			.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
			.Mapped = true,
		});
	}

	void WorldRenderer::EnsureModelCapacity(uint32_t instances, uint32_t joints)
	{
		const auto grow = [&](std::unique_ptr<Rdn::GpuRingBuffer>& buffer, uint32_t& capacity, uint32_t needed, uint32_t minimum, size_t stride)
		{
			if (needed <= capacity)
				return;
			if (buffer)
			{
				m_Device.WaitIdle();
				m_Allocator.ReleaseResource(buffer.get());
			}
			capacity = std::max((needed + needed / 2 + 255) / 256 * 256, minimum);
			buffer = std::make_unique<Rdn::GpuRingBuffer>();
			m_Allocator.CreateGpuRingBuffer(buffer.get(), Rdn::GpuRingBufferDesc{
				.ElementSize = uint32_t(capacity * stride),
				.ElementCount = m_Device.GetFramesInFlightCount(),
				.UsageFlags = Rdn::BufferUsage::StorageBuffer,
				.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
				.Mapped = true,
			});
		};
		grow(m_ModelInstanceBuffer, m_ModelCapacity, instances, 1024, sizeof(ModelInstance));
		grow(m_PaletteBuffer, m_PaletteCapacity, joints, 4096, sizeof(glm::mat4));
	}

	void WorldRenderer::Begin(const WorldCamera& camera, const SceneLighting& lighting, float focusHeight, bool fadeBelowFocus)
	{
		m_Relief = nullptr;
		m_Chrono = {};
		for (std::vector<BoxInstance>& instances : m_Instances)
			instances.clear();
		for (std::vector<BoxInstance>& casters : m_ShadowCasters)
			casters.clear();
		for (std::vector<ModelInstance>& draws : m_ModelDraws)
			draws.clear();
		for (std::vector<ModelInstance>& draws : m_ModelShadowDraws)
			draws.clear();
		for (std::vector<ModelInstance>& draws : m_ModelDissolveDraws)
			draws.clear();
		for (std::vector<ModelInstance>& draws : m_ModelGlassDraws)
			draws.clear();
		for (std::vector<ModelInstance>& draws : m_ModelUnderDraws)
			draws.clear();
		if (m_Lake)
			m_Lake->BeginFrame();
		m_Lights.clear();
		m_LavaQuads.clear();
		m_Palettes.clear();
		m_Particles->BeginFrame();
		m_Distortion->BeginFrame();
		m_Glass->BeginFrame();
		m_Trails->BeginFrame(m_Particles->GetTime());
		m_Grass->BeginFrame(m_Particles->GetTime());
		m_Lightning->BeginFrame(m_Particles->GetTime());
		m_Void->BeginFrame(m_Particles->GetTime());
		m_Blast->BeginFrame(m_Particles->GetTime());
		m_Ashlings->BeginFrame(m_Particles->GetTime());
		m_Sun->BeginFrame(m_Particles->GetTime());
		m_Portal->BeginFrame(m_Particles->GetTime());
		if (lighting.Grade != m_Post->GetGrade() && !m_Post->HasCustomLut())
			m_Post->SetGrade(lighting.Grade);
		m_Camera = camera;
		m_Lighting = lighting;
		m_Lighting.FocusHeight = focusHeight;
		m_FocusHeight = focusHeight;
		m_Constants.ViewProjection = camera.ViewProjection;
		const glm::vec3 toSun = -glm::normalize(lighting.SunDirection);
		m_Constants.Focus = glm::vec4(fadeBelowFocus ? focusHeight : -1e4f, 0.0f, toSun.x, toSun.z);
		m_Constants.Eye = glm::vec4(camera.Eye, lighting.Rain > 0.0f ? lighting.Rain : -lighting.Pulse);
		m_Constants.Sight = glm::vec4(0.0f);
	}

	void WorldRenderer::DrawShadowCaster(MeshKind mesh, const glm::vec3& center, const glm::vec3& halfExtents, float yaw)
	{
		if (size_t(mesh) < m_ShadowCasters.size())
			m_ShadowCasters[size_t(mesh)].push_back({ glm::vec4(center, yaw), glm::vec4(halfExtents, 0.0f), glm::vec4(0.0f), glm::vec4(1.0f, 0.0f, 0.0f, 0.0f) });
	}

	void WorldRenderer::DrawLava(const glm::vec4& area, float height, float time)
	{
		m_LavaQuads.push_back({ glm::vec4((area.x + area.z) * 0.5f, height, (area.y + area.w) * 0.5f, 0.0f), glm::vec4((area.z - area.x) * 0.5f, 0.0f, (area.w - area.y) * 0.5f, 0.0f), glm::vec4(time, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f) });
	}

	void WorldRenderer::Draw(MeshKind mesh, const glm::vec3& center, const glm::vec3& halfExtents, const glm::vec3& color, float yaw, float emission, float ground, const BoxSurface& surface)
	{
		if (size_t(mesh) < m_Instances.size())
			m_Instances[size_t(mesh)].push_back({ glm::vec4(center, yaw), glm::vec4(halfExtents, ground), glm::vec4(color, emission), glm::vec4(surface.Roughness, surface.Metallic, surface.Cut ? 1.0f : 0.0f, 0.0f) });
	}

	uint32_t WorldRenderer::AddPalette(const JointMatrices& skin, uint32_t joints)
	{
		const uint32_t offset = uint32_t(m_Palettes.size());
		joints = std::min(joints, MaxModelJoints);
		m_Palettes.insert(m_Palettes.end(), skin.begin(), skin.begin() + joints);
		return offset;
	}

	void WorldRenderer::DrawModel(uint32_t mesh, const glm::mat4& transform, uint32_t palette, const glm::vec4& tint, float emission, float ground, const glm::vec4& accent, uint32_t accentFlags, const glm::vec4& flash, const ModelDissolve& dissolve)
	{
		if (mesh < m_ModelDraws.size())
			SubmitModel(mesh, MakeModelInstance(mesh, transform, palette, tint, emission, ground, accent, accentFlags, flash, dissolve));
	}

	ModelInstance WorldRenderer::MakeModelInstance(uint32_t mesh, const glm::mat4& transform, uint32_t palette, const glm::vec4& tint, float emission, float ground, const glm::vec4& accent, uint32_t accentFlags, const glm::vec4& flash, const ModelDissolve& dissolve) const
	{
		const DrawMesh& source = m_DrawMeshes[mesh < m_DrawMeshes.size() ? mesh : 0];
		const glm::mat4 rows = glm::transpose(transform);
		ModelInstance instance{
			.Rows = { rows[0], rows[1], rows[2] },
			.Tint = tint,
			.Shading = glm::vec4(source.Glows ? 1.0f : emission, ground, 0.0f, 0.0f),
			.Info = glm::uvec4(source.Skinned ? palette : NoPalette, source.Material, source.Layer, source.Flags | accentFlags),
			.Accent = accent,
			.Flash = flash,
		};
		SetDissolve(instance, dissolve);
		return instance;
	}

	void WorldRenderer::DrawModelRanges(Rdn::CommandBuffer& cmd, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex, bool characters) const
	{
		Rdn::DescriptorWrite write;
		write.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_ModelInstanceBuffer->GetHandle(), m_ModelInstanceBuffer->GetOffset(frameIndex), uint64_t(modelCount) * sizeof(ModelInstance)));
		write.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_ModelVertices->GetHandle(), 0, m_ModelVertices->GetSize()));
		write.AddWrite(Rdn::BufferWrite(2, Rdn::DescriptorType::StorageBuffer, m_PaletteBuffer->GetHandle(), m_PaletteBuffer->GetOffset(frameIndex), uint64_t(paletteCount) * sizeof(glm::mat4)));
		write.AddWrite(Rdn::BufferWrite(3, Rdn::DescriptorType::StorageBuffer, m_MaterialBuffer->GetHandle(), 0, m_MaterialBuffer->GetSize()));
		cmd.BindIndexBuffer(m_ModelIndices->GetHandle(), Rdn::IndexType::Uint32);
		for (Rdn::Pipeline* pipeline : { m_ModelPipeline.get(), m_CrystalPipeline.get() })
		{
			const bool crystal = pipeline == m_CrystalPipeline.get();
			if (!pipeline)
				continue;
			cmd.BindPipeline(pipeline->GetHandle());
			cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, pipeline->GetLayout(), 0, write);
			cmd.BindDescriptorSets(Rdn::PipelineBindPoint::Graphics, pipeline->GetLayout(), 1, { m_TextureSet->GetHandle() });
			cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, pipeline->GetLayout(), &m_Constants, sizeof(m_Constants));
			for (size_t mesh = 0; mesh < m_ModelViewRanges.size(); mesh++)
			{
				const DrawMesh& source = m_DrawMeshes[mesh];
				const auto [first, total] = m_ModelViewRanges[mesh];
				const uint32_t skinned = mesh < m_ModelCharacterCounts.size() ? m_ModelCharacterCounts[mesh] : 0;
				const uint32_t instances = characters ? skinned : total - skinned;
				if (instances == 0 || ((source.Flags & MeshCrystal) != 0 && m_CrystalPipeline) != crystal || ((source.Flags & MeshIce) != 0 && m_IceSheetPipeline))
					continue;
				if (characters)
					cmd.DrawIndexed(source.IndexCount, instances, source.FirstIndex, 0, first + total - skinned);
				else
					DrawLods(cmd, mesh, first, ViewKey, LodLevels);
			}
		}
	}

	void WorldRenderer::DrawLods(Rdn::CommandBuffer& cmd, size_t mesh, uint32_t first, uint32_t key, uint32_t keys) const
	{
		const DrawMesh& source = m_DrawMeshes[mesh];
		const LodCounts& counts = m_ModelLodCounts[mesh];
		for (uint32_t k = key; k < key + keys; k++)
		{
			const uint32_t lod = (k - ShadowKey) % LodLevels;
			if (const uint32_t instances = counts[k]; instances > 0)
			{
				const MeshLod range = lod == 0 ? MeshLod{ source.FirstIndex, source.IndexCount } : source.Lods[lod - 1];
				cmd.DrawIndexed(range.IndexCount, instances, range.FirstIndex, 0, first);
			}
			first += counts[k];
		}
	}

	void WorldRenderer::RenderXray(Rdn::RenderGraph& graph, Rdn::RGImage scene, const GBuffer& gbuffer, Rdn::Extent2D extent, const WorldCamera& camera, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex)
	{
		if (!m_XrayPipeline || !m_XrayMaskPipeline || modelCount == 0 || std::none_of(m_ModelHeroMeshes.begin(), m_ModelHeroMeshes.end(), [](uint8_t hero) { return hero != 0; }))
			return;
		const Rdn::RGImage mask = graph.CreateImage("Hero mask", Rdn::RGImageDesc{ .Size = Rdn::Extent3D(extent), .Format = HeroMaskFormat });
		const Rdn::RGImage maskDepth = graph.CreateImage("Hero depth", Rdn::RGImageDesc{ .Size = Rdn::Extent3D(extent), .Format = DepthFormat });
		graph.AddPass("Hero mask", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(mask, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store, { 0.0f, 0.0f, 0.0f, 0.0f });
				builder.SetDepthAttachment(maskDepth, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store);
			},
			[this, modelCount, paletteCount, frameIndex](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				Rdn::DescriptorWrite write;
				write.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_ModelInstanceBuffer->GetHandle(), m_ModelInstanceBuffer->GetOffset(frameIndex), uint64_t(modelCount) * sizeof(ModelInstance)));
				write.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_ModelVertices->GetHandle(), 0, m_ModelVertices->GetSize()));
				write.AddWrite(Rdn::BufferWrite(2, Rdn::DescriptorType::StorageBuffer, m_PaletteBuffer->GetHandle(), m_PaletteBuffer->GetOffset(frameIndex), uint64_t(paletteCount) * sizeof(glm::mat4)));
				cmd.BindIndexBuffer(m_ModelIndices->GetHandle(), Rdn::IndexType::Uint32);
				cmd.BindPipeline(m_XrayMaskPipeline->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_XrayMaskPipeline->GetLayout(), 0, write);
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_XrayMaskPipeline->GetLayout(), &m_Constants, sizeof(m_Constants));
				for (size_t mesh = 0; mesh < m_ModelViewRanges.size(); mesh++)
				{
					const DrawMesh& source = m_DrawMeshes[mesh];
					const auto [first, total] = m_ModelViewRanges[mesh];
					const uint32_t skinned = mesh < m_ModelCharacterCounts.size() ? m_ModelCharacterCounts[mesh] : 0;
					if (skinned > 0 && m_ModelHeroMeshes[mesh])
						cmd.DrawIndexed(source.IndexCount, skinned, source.FirstIndex, 0, first + total - skinned);
				}
			});
		const glm::vec4 clip(camera.Near, camera.Far, float(extent.Width), float(extent.Height));
		graph.AddPass("Xray", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(scene, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
				for (const Rdn::RGImage image : { mask, maskDepth, gbuffer.Depth, gbuffer.Emission })
					builder.UseImage(image, Rdn::RGImageUsage::Sampled);
			},
			[this, mask, maskDepth, depth = gbuffer.Depth, emission = gbuffer.Emission, clip](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				const auto sampled = [&](uint32_t binding, Rdn::RGImage image) { return Rdn::ImageWrite(binding, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(image), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_NearestSampler->GetHandle()); };
				cmd.BindPipeline(m_XrayPipeline->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_XrayPipeline->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(sampled(0, mask)).AddWrite(sampled(1, maskDepth)).AddWrite(sampled(2, depth)).AddWrite(sampled(3, emission)));
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_XrayPipeline->GetLayout(), &clip, sizeof(clip));
				cmd.Draw(3, 1, 0, 0);
			});
	}

	void WorldRenderer::RenderCharacters(Rdn::RenderGraph& graph, const GBuffer& gbuffer, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex)
	{
		if (modelCount == 0 || !m_TextureSet || std::all_of(m_ModelCharacterCounts.begin(), m_ModelCharacterCounts.end(), [](uint32_t count) { return count == 0; }))
			return;
		graph.AddPass("GBuffer characters", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				for (const Rdn::RGImage attachment : { gbuffer.Albedo, gbuffer.Surface, gbuffer.Emission })
					builder.AddColorAttachment(attachment, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
				builder.SetDepthAttachment(gbuffer.Depth, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
			},
			[this, modelCount, paletteCount, frameIndex](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				DrawModelRanges(cmd, modelCount, paletteCount, frameIndex, true);
			});
	}

	void WorldRenderer::SetDissolve(ModelInstance& instance, const ModelDissolve& dissolve)
	{
		instance.Dissolve = glm::vec4(dissolve.Amount, std::max(dissolve.Width, 1e-3f), dissolve.Scale, dissolve.Sweep);
		instance.Burn = glm::vec4(dissolve.Edge, dissolve.Seed);
	}

	void WorldRenderer::SubmitModel(uint32_t mesh, const ModelInstance& instance, bool shadowOnly)
	{
		if (mesh >= m_ModelDraws.size() || instance.Dissolve.x >= 1.0f)
			return;
		if (const uint32_t glass = m_DrawMeshes[mesh].Glass; glass != UINT32_MAX && !shadowOnly && m_GlassModels && m_Glass->HasModels())
		{
			m_ModelGlassDraws[mesh].push_back(instance);
			if (!m_GlassSurfaces[glass].Water)
				m_ModelShadowDraws[mesh].push_back(instance);
			return;
		}
		if (shadowOnly)
			m_ModelShadowDraws[mesh].push_back(instance);
		else
			(instance.Dissolve.x > 0.0f && m_DissolvePipeline ? m_ModelDissolveDraws : m_ModelDraws)[mesh].push_back(instance);
		if (!shadowOnly && instance.Info.x != NoPalette)
			m_Grass->Push(glm::vec3(instance.Rows[0].w, instance.Rows[1].w, instance.Rows[2].w), GrassPushRadius, instance.Info.x);
	}

	void WorldRenderer::SubmitUnder(uint32_t mesh, const ModelInstance& instance)
	{
		if (mesh < m_ModelUnderDraws.size())
			m_ModelUnderDraws[mesh].push_back(instance);
	}

	void WorldRenderer::SetIceField(int32_t width, int32_t height, std::span<const glm::vec4> field, float wallLow, float wallHigh)
	{
		if (size_t(width) * size_t(height) > MaxIceField || field.size() < size_t(width) * size_t(height))
			return;
		m_IceField.assign(field.begin(), field.begin() + ptrdiff_t(size_t(width) * size_t(height)));
		m_IceFieldSize = glm::vec4(float(width), float(height), wallLow, wallHigh);
	}

	void WorldRenderer::StampGrass(const GroundDecal& decal)
	{
		const float alpha = std::clamp(decal.Color.a, 0.0f, 1.0f);
		if (alpha <= 0.01f || decal.Wall)
			return;
		GrassStamp stamp{ .Center = decal.Center, .Extent = decal.Extent * 0.95f, .Yaw = decal.Yaw };
		switch (decal.Shape)
		{
		case DecalShape::Scorch:
		{
			const float size = std::clamp((std::max(decal.Extent.x, decal.Extent.y) - 0.2f) / 0.4f, 0.0f, 1.0f);
			stamp.Kind = GrassStampKind::Burn;
			stamp.Strength = alpha * (0.35f + 0.65f * size);
			stamp.Heat = std::clamp(decal.Params.x, 0.0f, 1.0f) * alpha * size;
			break;
		}
		case DecalShape::Crater:
			stamp.Kind = GrassStampKind::Burn;
			stamp.Extent = decal.Extent * 0.55f;
			stamp.Strength = alpha;
			stamp.Heat = 0.3f * std::clamp(decal.Params.x, 0.0f, 1.0f) * alpha;
			break;
		case DecalShape::Cracks:
			if (decal.Params.x <= 0.0f || decal.Params.y > 0.0f)
				return;
			stamp.Kind = GrassStampKind::Burn;
			stamp.Strength = 0.5f * alpha;
			stamp.Heat = 0.6f * std::clamp(decal.Params.x, 0.0f, 1.0f) * alpha;
			break;
		case DecalShape::Frost:
		case DecalShape::FrostLane:
			stamp.Kind = GrassStampKind::Frost;
			stamp.Strength = alpha;
			break;
		default:
			return;
		}
		m_Grass->Stamp(stamp);
	}

	void WorldRenderer::DrawDecal(const GroundDecal& decal)
	{
		StampGrass(decal);
		if (!m_Relief)
		{
			m_Particles->DrawDecal(decal);
			return;
		}
		const Plateau& peak = m_Relief->GetPlateau();
		const Vec2 center(decal.Center.x, decal.Center.z);
		const float reach = std::max(decal.Extent.x, decal.Extent.y);
		float deviation = 0.0f;
		for (int32_t k = 0; k < 17; k++)
		{
			const Vec2 point = k == 16 ? center : center + FromAngle(float(k % 8) * Pi * 0.25f) * (k < 8 ? reach : 0.5f * reach);
			if (peak.RimDistance(point) >= 0.0f)
				deviation = std::max(deviation, std::abs(m_Relief->Height(point) - decal.Center.y));
		}
		GroundDecal deeper = decal;
		deeper.Depth = std::max(decal.Depth, std::min(deviation / 0.6f + 0.05f, 3.0f));
		m_Particles->DrawDecal(deeper);
	}

	void WorldRenderer::DrawLight(const SpellLight& light)
	{
		if (m_PointLights && glm::dot(light.Color, glm::vec3(1.0f)) > 0.0f && light.Radius > 0.0f)
			m_Lights.push_back(light);
	}

	void WorldRenderer::Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D display, uint32_t frameIndex, const std::array<float, 4>& clearColor)
	{
		FlushMeshes();
		UpdateStreaming();
		constexpr float MaxRenderExtent = 8192.0f;
		const bool gi = HasGi();
		const float guardBand = GetGuardBand();
		const float scale = std::min(m_RenderScale * m_Supersample, MaxRenderExtent / (float(std::max({ display.Width, display.Height, 1u })) * (1.0f + 2.0f * guardBand)));
		const Rdn::Extent2D output = std::abs(scale - 1.0f) > 0.001f ? Rdn::Extent2D{ std::max(uint32_t(std::lround(float(display.Width) * scale)), 1u), std::max(uint32_t(std::lround(float(display.Height) * scale)), 1u) } : display;
		const glm::uvec2 guard(uint32_t(std::lround(float(output.Width) * guardBand)), uint32_t(std::lround(float(output.Height) * guardBand)));
		const Rdn::Extent2D extent{ output.Width + 2 * guard.x, output.Height + 2 * guard.y };
		WorldCamera camera = m_Camera;
		camera.Projection[0][0] *= float(output.Width) / float(extent.Width);
		camera.Projection[1][1] *= float(output.Height) / float(extent.Height);
		camera.ViewProjection = camera.Projection * camera.View;
		m_Constants.ViewProjection = camera.ViewProjection;
		if (m_Gi)
			m_Gi->Update(extent, camera, m_Relief ? m_Relief->GetPlane() : m_FocusHeight);

		m_Packed.clear();
		for (size_t i = 0; i < m_BoxRanges.size(); i++)
		{
			const std::vector<BoxInstance>& source = i < m_Instances.size() ? m_Instances[i] : m_ShadowCasters[i - m_Instances.size()];
			m_BoxRanges[i] = { uint32_t(m_Packed.size()), uint32_t(source.size()) };
			m_Packed.insert(m_Packed.end(), source.begin(), source.end());
		}
		m_LavaRange = { uint32_t(m_Packed.size()), m_LavaPipeline ? uint32_t(m_LavaQuads.size()) : 0u };
		if (m_LavaRange.second > 0)
		{
			EnsureLavaTexture();
			m_Packed.insert(m_Packed.end(), m_LavaQuads.begin(), m_LavaQuads.end());
		}
		const uint32_t count = m_Pipeline ? uint32_t(m_Packed.size()) : 0;
		if (count > 0)
		{
			EnsureCapacity(count);
			std::memcpy(static_cast<uint8_t*>(m_InstanceBuffer->GetMappedPtr()) + m_InstanceBuffer->GetOffset(frameIndex), m_Packed.data(), count * sizeof(BoxInstance));
		}

		const uint32_t resolution = ShadowResolution[size_t(m_ShadowQuality)];
		const ShadowView shadow = FitShadowView(camera, m_Lighting.SunDirection, m_FocusHeight, resolution, m_ShadowExtent);
		const Frustum viewFrustum = MakeFrustum(camera.ViewProjection);
		const Frustum shadowFrustum = MakeFrustum(shadow.ViewProjection);
		const bool casting = m_ShadowQuality != ShadowQuality::Off;
		const auto casts = [&](const ModelInstance& instance, const DrawMesh& source)
		{
			return casting && instance.Shading.x < ShadowSkipEmission && InFrustum(shadowFrustum, instance, source.Min, source.Max);
		};
		m_ModelRanges.resize(m_ModelDraws.size());
		m_ModelViewRanges.resize(m_ModelDraws.size());
		m_ModelCasterRanges.resize(m_ModelDraws.size());
		m_ModelLodCounts.resize(m_ModelDraws.size());
		const float pixelsPerUnit = std::abs(camera.Projection[1][1]) * 0.5f * float(extent.Height);
		m_ModelCharacterCounts.assign(m_ModelDraws.size(), 0);
		m_ModelHeroMeshes.assign(m_ModelDraws.size(), 0);
		m_ModelShadowRanges.resize(m_ModelDraws.size());
		m_ModelDissolveRanges.resize(m_ModelDraws.size());
		m_ModelGlassRanges.resize(m_ModelDraws.size());
		m_ModelUnderRanges.resize(m_ModelDraws.size());
		m_PackedModels.clear();
		for (size_t mesh = 0; mesh < m_ModelDraws.size(); mesh++)
		{
			std::vector<ModelInstance>& draws = m_ModelDraws[mesh];
			const auto characters = std::stable_partition(draws.begin(), draws.end(), [](const ModelInstance& instance) { return instance.Info.x == NoPalette; });
			m_ModelCharacterCounts[mesh] = uint32_t(draws.end() - characters);
			m_ModelHeroMeshes[mesh] = std::any_of(characters, draws.end(), [](const ModelInstance& instance) { return (instance.Info.w & MeshHero) != 0; });
			const uint32_t first = uint32_t(m_PackedModels.size());
			const uint32_t total = uint32_t(draws.size());
			const DrawMesh& source = m_DrawMeshes[mesh];
			const bool lods = m_Lods && source.LodCount > 0;
			LodCounts& counts = m_ModelLodCounts[mesh];
			counts.fill(0);
			if (m_Culling || lods)
			{
				m_CullClasses.clear();
				for (auto it = draws.begin(); it != characters; ++it)
				{
					const bool seen = !m_Culling || InFrustum(viewFrustum, *it, source.Min, source.Max);
					const bool lit = m_Culling && casts(*it, source);
					const uint32_t lod = lods && (seen || lit) ? PickLod(source, *it, camera.Eye, pixelsPerUnit) : 0;
					m_CullClasses.push_back(uint8_t(seen ? ViewKey + lod : lit ? ShadowKey + lod : 0));
				}
				for (uint8_t key = 0; key < counts.size(); key++)
					for (size_t i = 0; i < m_CullClasses.size(); i++)
						if (m_CullClasses[i] == key)
						{
							m_PackedModels.push_back(draws[i]);
							counts[key]++;
						}
				m_PackedModels.insert(m_PackedModels.end(), characters, draws.end());
			}
			else
			{
				m_PackedModels.insert(m_PackedModels.end(), draws.begin(), draws.end());
				counts[ViewKey] = total - m_ModelCharacterCounts[mesh];
			}
			const uint32_t hidden = counts[0];
			const uint32_t shadowOnly = std::accumulate(counts.begin() + ShadowKey, counts.begin() + ViewKey, 0u);
			m_ModelRanges[mesh] = { first, total };
			m_ModelViewRanges[mesh] = { first + hidden + shadowOnly, total - hidden - shadowOnly };
			m_ModelCasterRanges[mesh] = { first + hidden, total - hidden };
		}
		for (size_t mesh = 0; mesh < m_ModelShadowDraws.size(); mesh++)
		{
			const std::vector<ModelInstance>& draws = m_ModelShadowDraws[mesh];
			const uint32_t first = uint32_t(m_PackedModels.size());
			if (m_Culling)
			{
				for (const ModelInstance& instance : draws)
					if (casts(instance, m_DrawMeshes[mesh]))
						m_PackedModels.push_back(instance);
			}
			else
				m_PackedModels.insert(m_PackedModels.end(), draws.begin(), draws.end());
			m_ModelShadowRanges[mesh] = { first, uint32_t(m_PackedModels.size()) - first };
		}
		for (size_t mesh = 0; mesh < m_ModelDissolveDraws.size(); mesh++)
		{
			m_ModelDissolveRanges[mesh] = { uint32_t(m_PackedModels.size()), uint32_t(m_ModelDissolveDraws[mesh].size()) };
			m_PackedModels.insert(m_PackedModels.end(), m_ModelDissolveDraws[mesh].begin(), m_ModelDissolveDraws[mesh].end());
		}
		for (size_t mesh = 0; mesh < m_ModelGlassDraws.size(); mesh++)
		{
			m_ModelGlassRanges[mesh] = { uint32_t(m_PackedModels.size()), uint32_t(m_ModelGlassDraws[mesh].size()) };
			m_PackedModels.insert(m_PackedModels.end(), m_ModelGlassDraws[mesh].begin(), m_ModelGlassDraws[mesh].end());
		}
		for (size_t mesh = 0; mesh < m_ModelUnderDraws.size(); mesh++)
		{
			m_ModelUnderRanges[mesh] = { uint32_t(m_PackedModels.size()), uint32_t(m_ModelUnderDraws[mesh].size()) };
			m_PackedModels.insert(m_PackedModels.end(), m_ModelUnderDraws[mesh].begin(), m_ModelUnderDraws[mesh].end());
		}
		if (!m_Streamed.empty())
		{
			const double now = StreamClock();
			for (size_t mesh = 0; mesh < m_DrawMeshes.size(); mesh++)
			{
				const bool used = (mesh < m_ModelCasterRanges.size() && m_ModelCasterRanges[mesh].second > 0)
					|| (mesh < m_ModelDissolveRanges.size() && m_ModelDissolveRanges[mesh].second > 0) || (mesh < m_ModelGlassRanges.size() && m_ModelGlassRanges[mesh].second > 0)
					|| (mesh < m_ModelUnderRanges.size() && m_ModelUnderRanges[mesh].second > 0);
				if (!used)
					continue;
				const DrawMesh& source = m_DrawMeshes[mesh];
				if ((source.Flags & MeshSplat) != 0)
				{
					for (const uint32_t ids : { source.Material, source.Layer })
					{
						RequestMaterial(ids & 0xFFFFu, now);
						RequestMaterial(ids >> 16, now);
					}
					continue;
				}
				RequestMaterial(source.Material, now);
				if (source.Layer != 0)
					RequestMaterial(source.Layer, now);
			}
		}
		const uint32_t modelCount = m_ModelPipeline && m_ModelIndices ? uint32_t(m_PackedModels.size()) : 0;
		if (m_Palettes.empty())
			m_Palettes.push_back(glm::mat4(1.0f));
		const uint32_t paletteCount = uint32_t(m_Palettes.size());
		if (modelCount > 0)
		{
			EnsureModelCapacity(modelCount, paletteCount);
			std::memcpy(static_cast<uint8_t*>(m_ModelInstanceBuffer->GetMappedPtr()) + m_ModelInstanceBuffer->GetOffset(frameIndex), m_PackedModels.data(), modelCount * sizeof(ModelInstance));
			std::memcpy(static_cast<uint8_t*>(m_PaletteBuffer->GetMappedPtr()) + m_PaletteBuffer->GetOffset(frameIndex), m_Palettes.data(), paletteCount * sizeof(glm::mat4));
		}
		m_LastCount = count + modelCount;
		GlassModelBatch& glass = m_Glass->GetModels();
		if (modelCount > 0 && m_TextureSet)
		{
			glass.Instances = m_ModelInstanceBuffer.get();
			glass.InstanceBytes = uint64_t(modelCount) * sizeof(ModelInstance);
			glass.Vertices = m_ModelVertices.get();
			glass.Indices = m_ModelIndices.get();
			glass.Materials = m_MaterialBuffer.get();
			glass.Textures = m_TextureSet.get();
			for (size_t mesh = 0; mesh < m_ModelGlassRanges.size(); mesh++)
			{
				const auto [first, instances] = m_ModelGlassRanges[mesh];
				if (instances == 0)
					continue;
				const DrawMesh& source = m_DrawMeshes[mesh];
				const GlassSurface& surface = m_GlassSurfaces[source.Glass];
				const glm::vec4 look = surface.River ? surface.Look : glm::vec4(surface.Look.x, surface.Look.y, m_GiQuality != GiQuality::Off ? 1.0f : 0.0f, (source.Flags & MeshDeep) != 0 ? 1.0f : surface.Look.w);
				glass.Draws.push_back({ .FirstIndex = source.FirstIndex, .IndexCount = source.IndexCount, .FirstInstance = first, .InstanceCount = instances, .Absorb = surface.Absorb, .Look = look, .Water = surface.Water, .River = surface.River });
				for (uint32_t i = first; i < first + instances; i++)
				{
					const ModelInstance& instance = m_PackedModels[i];
					for (uint32_t corner = 0; corner < 8; corner++)
					{
						const glm::vec4 local(corner & 1u ? surface.Max.x : surface.Min.x, corner & 2u ? surface.Max.y : surface.Min.y, corner & 4u ? surface.Max.z : surface.Min.z, 1.0f);
						const glm::vec3 world(glm::dot(instance.Rows[0], local), glm::dot(instance.Rows[1], local), glm::dot(instance.Rows[2], local));
						glass.Min = glm::min(glass.Min, world);
						glass.Max = glm::max(glass.Max, world);
					}
				}
			}
		}

		if (m_IceFieldBuffer && !m_IceField.empty())
			std::memcpy(static_cast<uint8_t*>(m_IceFieldBuffer->GetMappedPtr()) + m_IceFieldBuffer->GetOffset(frameIndex), m_IceField.data(), m_IceField.size() * sizeof(glm::vec4));
		const auto image = [&](const char* name, Rdn::Format format) { return graph.CreateImage(name, Rdn::RGImageDesc{ .Size = Rdn::Extent3D(extent), .Format = format }); };
		const GBuffer gbuffer{
			.Albedo = image("GBuffer albedo", AlbedoFormat),
			.Surface = image("GBuffer surface", SurfaceFormat),
			.Emission = image("Scene emission", EmissionFormat),
			.Depth = image("World depth", DepthFormat),
		};
		const Rdn::RGImage scene = image("Scene color", SceneColorFormat);
		const glm::vec3 background = glm::pow(glm::vec3(clearColor[0], clearColor[1], clearColor[2]), glm::vec3(2.2f));
		graph.AddPass("GBuffer", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				for (const Rdn::RGImage attachment : { gbuffer.Albedo, gbuffer.Surface, gbuffer.Emission })
					builder.AddColorAttachment(attachment, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store, { 0.0f, 0.0f, 0.0f, 0.0f });
				builder.SetDepthAttachment(gbuffer.Depth, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store);
			},
			[this, count, modelCount, paletteCount, frameIndex, lava = m_LavaRange](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				if (count > 0)
				{
					cmd.BindPipeline(m_Pipeline->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Pipeline->GetLayout(), 0, Rdn::DescriptorWrite()
						.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_InstanceBuffer->GetHandle(), m_InstanceBuffer->GetOffset(frameIndex), uint64_t(count) * sizeof(BoxInstance)))
						.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_MeshBuffer->GetHandle(), 0, m_MeshBuffer->GetSize())));
					cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Pipeline->GetLayout(), &m_Constants, sizeof(m_Constants));
					for (size_t mesh = 0; mesh < m_Instances.size(); mesh++)
						if (m_BoxRanges[mesh].second > 0)
							cmd.Draw(m_Meshes[mesh].VertexCount, m_BoxRanges[mesh].second, m_Meshes[mesh].FirstVertex, m_BoxRanges[mesh].first);
				}
				if (modelCount > 0 && m_TextureSet)
				{
					Rdn::DescriptorWrite write;
					write.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_ModelInstanceBuffer->GetHandle(), m_ModelInstanceBuffer->GetOffset(frameIndex), uint64_t(modelCount) * sizeof(ModelInstance)));
					write.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_ModelVertices->GetHandle(), 0, m_ModelVertices->GetSize()));
					write.AddWrite(Rdn::BufferWrite(2, Rdn::DescriptorType::StorageBuffer, m_PaletteBuffer->GetHandle(), m_PaletteBuffer->GetOffset(frameIndex), uint64_t(paletteCount) * sizeof(glm::mat4)));
					write.AddWrite(Rdn::BufferWrite(3, Rdn::DescriptorType::StorageBuffer, m_MaterialBuffer->GetHandle(), 0, m_MaterialBuffer->GetSize()));
					DrawModelRanges(cmd, modelCount, paletteCount, frameIndex, false);
					if (m_IceSheetPipeline && !m_IceField.empty())
					{
						const struct { glm::mat4 ViewProjection; glm::vec4 Focus; glm::vec4 Eye; glm::vec4 FieldSize; } constants{ m_Constants.ViewProjection, m_Constants.Focus, m_Constants.Eye, m_IceFieldSize };
						Rdn::DescriptorWrite iceWrite = write;
						iceWrite.AddWrite(Rdn::BufferWrite(4, Rdn::DescriptorType::StorageBuffer, m_IceFieldBuffer->GetHandle(), m_IceFieldBuffer->GetOffset(frameIndex), uint64_t(m_IceField.size()) * sizeof(glm::vec4)));
						cmd.BindPipeline(m_IceSheetPipeline->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_IceSheetPipeline->GetLayout(), 0, iceWrite);
						cmd.BindDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_IceSheetPipeline->GetLayout(), 1, { m_TextureSet->GetHandle() });
						cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_IceSheetPipeline->GetLayout(), &constants, sizeof(constants));
						for (size_t mesh = 0; mesh < m_ModelViewRanges.size(); mesh++)
							if (m_ModelViewRanges[mesh].second > 0 && (m_DrawMeshes[mesh].Flags & MeshIce) != 0)
								cmd.DrawIndexed(m_DrawMeshes[mesh].IndexCount, m_ModelViewRanges[mesh].second, m_DrawMeshes[mesh].FirstIndex, 0, m_ModelViewRanges[mesh].first);
					}
					if (m_DissolvePipeline && std::any_of(m_ModelDissolveRanges.begin(), m_ModelDissolveRanges.end(), [](const auto& range) { return range.second > 0; }))
					{
						cmd.BindPipeline(m_DissolvePipeline->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_DissolvePipeline->GetLayout(), 0, write);
						cmd.BindDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_DissolvePipeline->GetLayout(), 1, { m_TextureSet->GetHandle() });
						cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_DissolvePipeline->GetLayout(), &m_Constants, sizeof(m_Constants));
						for (size_t mesh = 0; mesh < m_ModelDissolveRanges.size(); mesh++)
							if (const auto [first, instances] = m_ModelDissolveRanges[mesh]; instances > 0)
								cmd.DrawIndexed(m_DrawMeshes[mesh].IndexCount, instances, m_DrawMeshes[mesh].FirstIndex, 0, first);
					}
				}
				if (count > 0 && lava.second > 0 && m_LavaTexture)
				{
					const LavaConstants constants{ m_Constants.ViewProjection, glm::vec4(m_Constants.Focus.x, m_Lighting.Pulse, m_Lighting.Fury, m_Lighting.LavaCrust) };
					const Rdn::Pipeline& liquid = m_FrozenLiquid && m_IcewaterPipeline ? *m_IcewaterPipeline : *m_LavaPipeline;
					cmd.BindPipeline(liquid.GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, liquid.GetLayout(), 0, Rdn::DescriptorWrite()
						.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_InstanceBuffer->GetHandle(), m_InstanceBuffer->GetOffset(frameIndex), uint64_t(count) * sizeof(BoxInstance)))
						.AddWrite(Rdn::ImageWrite(1, Rdn::DescriptorType::CombinedImageSampler, m_LavaTexture->GetImageView(), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_RepeatSampler->GetHandle())));
					cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, liquid.GetLayout(), &constants, sizeof(constants));
					cmd.Draw(6, lava.second, 0, lava.first);
				}
			});
		m_Grass->Render(graph, gbuffer, frameIndex, camera, extent);
		Rdn::RGImage backDepth{};
		if (gi && GiPresets[size_t(m_GiQuality)].BackFaces && m_BackPipeline)
		{
			backDepth = image("World back depth", DepthFormat);
			RenderBackFaces(graph, backDepth, count, modelCount, paletteCount, frameIndex);
		}
		const Rdn::RGImage shadowMap = graph.CreateImage("Shadow map", Rdn::RGImageDesc{ .Size = { resolution, resolution, 1 }, .Format = ShadowFormat });
		RenderShadows(graph, shadowMap, shadow, count, modelCount, paletteCount, frameIndex);
		m_Particles->Upload(extent, frameIndex, camera);
		m_Particles->RenderDecals(graph, gbuffer, frameIndex);
		RenderCharacters(graph, gbuffer, modelCount, paletteCount, frameIndex);
		m_Particles->Simulate(graph, gbuffer.Depth, frameIndex);
		const Rdn::Extent2D half = HalfExtent(extent);
		Rdn::RGImage giSource{};
		Rdn::RGImage emitters{};
		if (gi)
		{
			giSource = m_Gi->CreateSource(graph, extent);
			emitters = graph.CreateImage("Particle light", Rdn::RGImageDesc{ .Size = { half.Width, half.Height, 1 }, .Format = ParticleLightFormat });
			m_Particles->DrawLight(graph, emitters, gbuffer.Depth, frameIndex);
		}
		const float edgeBand = guard.x > 0 ? 0.5f * float(std::min(guard.x, guard.y)) : 0.04f * float(std::min(half.Width, half.Height));
		const EnvironmentView environment = GetEnvironmentView();
		if (m_Lights.size() > MaxSpellLights)
		{
			const auto weight = [](const SpellLight& light) { return glm::dot(light.Color, glm::vec3(0.2126f, 0.7152f, 0.0722f)) * light.Radius * light.Radius; };
			std::stable_sort(m_Lights.begin(), m_Lights.end(), [&](const SpellLight& a, const SpellLight& b) { return weight(a) > weight(b); });
			if (m_Lights.size() > MaxSceneLights)
				m_Lights.resize(MaxSceneLights);
		}
		m_Deferred->Render(graph, gbuffer, scene, shadowMap, giSource, emitters, extent, frameIndex, camera, m_Lighting, environment, shadow, m_ShadowQuality, m_Constants.Focus.x, edgeBand, background, m_View, m_Lights, m_Translucency);
		if (gi)
			m_Gi->Render(graph, gbuffer, giSource, emitters, backDepth, scene, extent, frameIndex, camera, m_Lighting, environment, m_GiQuality, m_Constants.Focus.x, edgeBand, m_View);
		if (m_View != DebugView::Irradiance && m_View != DebugView::GiSource)
		{
			if (m_Lake && m_Lighting.Lake.Active && m_View == DebugView::Lit && modelCount > 0 && m_TextureSet && m_Textures.size() > 1)
			{
				m_LakeDraws.Under.clear();
				m_LakeDraws.Glow.clear();
				m_LakeDraws.Mirror.clear();
				for (size_t mesh = 0; mesh < m_ModelUnderRanges.size(); mesh++)
				{
					const DrawMesh& source = m_DrawMeshes[mesh];
					if (const auto [first, instances] = m_ModelUnderRanges[mesh]; instances > 0)
						((source.Flags & MeshUnderGlow) != 0 ? m_LakeDraws.Glow : m_LakeDraws.Under).push_back({ source.FirstIndex, source.IndexCount, first, instances });
					if (const auto [first, instances] = m_ModelRanges[mesh]; instances > 0 && (source.Flags & (MeshIce | MeshGround | MeshSplat | MeshWater)) == 0)
						m_LakeDraws.Mirror.push_back({ source.FirstIndex, source.IndexCount, first, instances });
				}
				const LakeModels models{
					.Instances = m_ModelInstanceBuffer.get(),
					.InstanceBytes = uint64_t(modelCount) * sizeof(ModelInstance),
					.Palette = m_PaletteBuffer.get(),
					.PaletteBytes = uint64_t(paletteCount) * sizeof(glm::mat4),
					.Vertices = m_ModelVertices.get(),
					.Indices = m_ModelIndices.get(),
					.Materials = m_MaterialBuffer.get(),
					.Textures = m_TextureSet.get(),
					.RepeatSampler = m_RepeatSampler.get(),
					.Caustics = m_Particles->GetCausticTexture()->GetImageView(),
					.Noise = m_Textures[1]->GetImageView(),
				};
				m_Lake->Render(graph, scene, gbuffer, extent, frameIndex, camera, m_Lighting, m_Particles->GetTime(), !m_LakeFullResolution, models, m_LakeDraws);
			}
			RenderXray(graph, scene, gbuffer, extent, camera, modelCount, paletteCount, frameIndex);
			m_Sun->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
			m_Portal->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera, m_PortalNoise->GetImageView(), *m_RepeatSampler);
			m_Glass->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera, m_Lighting, environment, m_Particles->GetTime(), m_Lights);
			m_Trails->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
			m_Lightning->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
			m_Ashlings->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
			m_Blast->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
			m_Particles->Draw(graph, scene, gbuffer.Emission, gbuffer.Depth, frameIndex);
			m_Void->Render(graph, scene, gbuffer.Emission, gbuffer.Depth, extent, frameIndex, camera);
		}
		m_Post->Raw = IsRawView(m_View);
		m_Post->SceneExposure = m_Lighting.Exposure;
		const DistortionView distortion = IsRawView(m_View) ? DistortionView{} : m_Distortion->Render(graph, gbuffer.Depth, extent, frameIndex, camera, m_Particles->GetTime());
		m_Post->Render(graph, scene, gbuffer.Emission, target, extent, output, distortion, display, m_Chrono, gbuffer.Depth, frameIndex);
	}

	void WorldRenderer::RenderBackFaces(Rdn::RenderGraph& graph, Rdn::RGImage target, uint32_t boxCount, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex)
	{
		graph.AddPass("GI back faces", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder) { builder.SetDepthAttachment(target, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store); },
			[this, boxCount, modelCount, paletteCount, frameIndex](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				if (boxCount > 0 && m_BackPipeline)
				{
					cmd.BindPipeline(m_BackPipeline->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_BackPipeline->GetLayout(), 0, Rdn::DescriptorWrite()
						.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_InstanceBuffer->GetHandle(), m_InstanceBuffer->GetOffset(frameIndex), uint64_t(boxCount) * sizeof(BoxInstance)))
						.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_MeshBuffer->GetHandle(), 0, m_MeshBuffer->GetSize())));
					cmd.PushConstants(Rdn::ShaderStage::Vertex, m_BackPipeline->GetLayout(), &m_Constants, BaseConstantsSize);
					for (size_t mesh = 0; mesh < m_Instances.size(); mesh++)
						if (m_BoxRanges[mesh].second > 0)
							cmd.Draw(m_Meshes[mesh].VertexCount, m_BoxRanges[mesh].second, m_Meshes[mesh].FirstVertex, m_BoxRanges[mesh].first);
				}
				if (modelCount == 0 || !m_ModelBackPipeline || !m_BackTextureSet)
					return;
				Rdn::DescriptorWrite write;
				write.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_ModelInstanceBuffer->GetHandle(), m_ModelInstanceBuffer->GetOffset(frameIndex), uint64_t(modelCount) * sizeof(ModelInstance)));
				write.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_ModelVertices->GetHandle(), 0, m_ModelVertices->GetSize()));
				write.AddWrite(Rdn::BufferWrite(2, Rdn::DescriptorType::StorageBuffer, m_PaletteBuffer->GetHandle(), m_PaletteBuffer->GetOffset(frameIndex), uint64_t(paletteCount) * sizeof(glm::mat4)));
				write.AddWrite(Rdn::BufferWrite(3, Rdn::DescriptorType::StorageBuffer, m_MaterialBuffer->GetHandle(), 0, m_MaterialBuffer->GetSize()));
				cmd.BindPipeline(m_ModelBackPipeline->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_ModelBackPipeline->GetLayout(), 0, write);
				cmd.BindDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_ModelBackPipeline->GetLayout(), 1, { m_BackTextureSet->GetHandle() });
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_ModelBackPipeline->GetLayout(), &m_Constants, sizeof(m_Constants));
				cmd.BindIndexBuffer(m_ModelIndices->GetHandle(), Rdn::IndexType::Uint32);
				for (size_t mesh = 0; mesh < m_ModelViewRanges.size(); mesh++)
					if (const auto [first, total] = m_ModelViewRanges[mesh]; total > 0 && (m_DrawMeshes[mesh].Flags & (MeshGround | MeshSplat)) == 0)
					{
						const DrawMesh& source = m_DrawMeshes[mesh];
						const uint32_t skinned = m_ModelCharacterCounts[mesh];
						DrawLods(cmd, mesh, first, ViewKey, LodLevels);
						if (skinned > 0)
							cmd.DrawIndexed(source.IndexCount, skinned, source.FirstIndex, 0, first + total - skinned);
					}
			});
	}

	void WorldRenderer::RenderShadows(Rdn::RenderGraph& graph, Rdn::RGImage shadowMap, const ShadowView& shadow, uint32_t boxCount, uint32_t modelCount, uint32_t paletteCount, uint32_t frameIndex)
	{
		const PushConstants constants{ shadow.ViewProjection, glm::vec4(m_Constants.Focus.x, 1.0f, 0.0f, 0.0f) };
		const bool draw = m_ShadowQuality != ShadowQuality::Off;
		graph.AddPass("Shadows", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder) { builder.SetDepthAttachment(shadowMap, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store); },
			[this, constants, draw, boxCount, modelCount, paletteCount, frameIndex](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				if (!draw)
					return;
				if (boxCount > 0 && m_ShadowPipeline)
				{
					cmd.BindPipeline(m_ShadowPipeline->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_ShadowPipeline->GetLayout(), 0, Rdn::DescriptorWrite()
						.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_InstanceBuffer->GetHandle(), m_InstanceBuffer->GetOffset(frameIndex), uint64_t(boxCount) * sizeof(BoxInstance)))
						.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_MeshBuffer->GetHandle(), 0, m_MeshBuffer->GetSize())));
					cmd.PushConstants(Rdn::ShaderStage::Vertex, m_ShadowPipeline->GetLayout(), &constants, BaseConstantsSize);
					for (size_t range = 0; range < m_BoxRanges.size(); range++)
						if (m_BoxRanges[range].second > 0)
						{
							const MeshRange& mesh = m_Meshes[range % m_Meshes.size()];
							cmd.Draw(mesh.VertexCount, m_BoxRanges[range].second, mesh.FirstVertex, m_BoxRanges[range].first);
						}
				}
				if (modelCount == 0 || !m_ModelShadowPipeline)
					return;
				Rdn::DescriptorWrite write;
				write.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_ModelInstanceBuffer->GetHandle(), m_ModelInstanceBuffer->GetOffset(frameIndex), uint64_t(modelCount) * sizeof(ModelInstance)));
				write.AddWrite(Rdn::BufferWrite(1, Rdn::DescriptorType::StorageBuffer, m_ModelVertices->GetHandle(), 0, m_ModelVertices->GetSize()));
				write.AddWrite(Rdn::BufferWrite(2, Rdn::DescriptorType::StorageBuffer, m_PaletteBuffer->GetHandle(), m_PaletteBuffer->GetOffset(frameIndex), uint64_t(paletteCount) * sizeof(glm::mat4)));
				cmd.BindPipeline(m_ModelShadowPipeline->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_ModelShadowPipeline->GetLayout(), 0, write);
				cmd.PushConstants(Rdn::ShaderStage::Vertex, m_ModelShadowPipeline->GetLayout(), &constants, BaseConstantsSize);
				cmd.BindIndexBuffer(m_ModelIndices->GetHandle(), Rdn::IndexType::Uint32);
				bool alphaTested = false;
				const auto draw = [&](bool alpha)
				{
					for (const auto* ranges : { &m_ModelCasterRanges, &m_ModelShadowRanges })
						for (size_t mesh = 0; mesh < ranges->size(); mesh++)
						{
							const auto [first, instances] = (*ranges)[mesh];
							const DrawMesh& source = m_DrawMeshes[mesh];
							if ((source.Flags & MeshGround) != 0)
								continue;
							alphaTested |= instances > 0 && source.AlphaTested;
							if (instances == 0 || source.AlphaTested != alpha)
								continue;
							if (ranges == &m_ModelShadowRanges)
							{
								cmd.DrawIndexed(source.IndexCount, instances, source.FirstIndex, 0, first);
								continue;
							}
							const uint32_t skinned = m_ModelCharacterCounts[mesh];
							DrawLods(cmd, mesh, first, ShadowKey, 2 * LodLevels);
							if (skinned > 0)
								cmd.DrawIndexed(source.IndexCount, skinned, source.FirstIndex, 0, first + instances - skinned);
						}
				};
				draw(false);
				const bool dissolving = m_DissolveShadowPipeline && std::any_of(m_ModelDissolveRanges.begin(), m_ModelDissolveRanges.end(), [](const auto& range) { return range.second > 0; });
				if ((!alphaTested && !dissolving) || !m_ShadowTextureSet)
					return;
				write.AddWrite(Rdn::BufferWrite(3, Rdn::DescriptorType::StorageBuffer, m_MaterialBuffer->GetHandle(), 0, m_MaterialBuffer->GetSize()));
				const auto bind = [&](const Rdn::Pipeline& pipeline)
				{
					cmd.BindPipeline(pipeline.GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, pipeline.GetLayout(), 0, write);
					cmd.BindDescriptorSets(Rdn::PipelineBindPoint::Graphics, pipeline.GetLayout(), 1, { m_ShadowTextureSet->GetHandle() });
					cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, pipeline.GetLayout(), &constants, BaseConstantsSize);
				};
				if (alphaTested && m_ModelAlphaShadowPipeline)
				{
					bind(*m_ModelAlphaShadowPipeline);
					draw(true);
				}
				if (!dissolving)
					return;
				bind(*m_DissolveShadowPipeline);
				for (size_t mesh = 0; mesh < m_ModelDissolveRanges.size(); mesh++)
					if (const auto [first, instances] = m_ModelDissolveRanges[mesh]; instances > 0 && (m_DrawMeshes[mesh].Flags & MeshGround) == 0)
						cmd.DrawIndexed(m_DrawMeshes[mesh].IndexCount, instances, m_DrawMeshes[mesh].FirstIndex, 0, first);
			});
	}
}
