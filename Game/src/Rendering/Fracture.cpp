#include "Fracture.h"
#include "Rendering/GBuffer.h"
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Graphics/ShaderCompiler.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Game
{
	namespace
	{
		constexpr uint32_t DebrisCount = 20;
		constexpr float Thickness = 0.015f;
		constexpr float ReformSwell = 0.07f;
		constexpr float ReformHold = 0.35f;
		constexpr float Near = 0.2f;
		constexpr float Far = 4.0f;
		constexpr float TwoPi = 6.2831853f;

		uint32_t Hash(uint32_t x)
		{
			x ^= x >> 16;
			x *= 0x7FEB352Du;
			x ^= x >> 15;
			x *= 0x846CA68Bu;
			x ^= x >> 16;
			return x;
		}

		float Random(uint32_t seed, uint32_t index)
		{
			return float(Hash(seed * 0x9E3779B9u + index * 0x85EBCA6Bu + 0x632BE5ABu) & 0xFFFFFFu) / 16777215.0f;
		}

		float Smooth(float x)
		{
			x = std::clamp(x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		std::vector<glm::vec2> Clip(const std::vector<glm::vec2>& polygon, glm::vec2 point, glm::vec2 normal)
		{
			std::vector<glm::vec2> kept;
			for (size_t i = 0; i < polygon.size(); i++)
			{
				const glm::vec2 a = polygon[i];
				const glm::vec2 b = polygon[(i + 1) % polygon.size()];
				const float da = glm::dot(a - point, normal);
				const float db = glm::dot(b - point, normal);
				if (da <= 0.0f)
					kept.push_back(a);
				if ((da <= 0.0f) != (db <= 0.0f))
					kept.push_back(a + (b - a) * (da / (da - db)));
			}
			return kept;
		}

		float Cross(glm::vec2 a, glm::vec2 b, glm::vec2 c)
		{
			return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
		}

		std::vector<uint16_t> Triangulate(std::vector<glm::vec2>& outline)
		{
			float area = 0.0f;
			for (size_t i = 0; i < outline.size(); i++)
				area += Cross(glm::vec2(0.0f), outline[i], outline[(i + 1) % outline.size()]);
			if (area < 0.0f)
				std::reverse(outline.begin(), outline.end());
			std::vector<uint16_t> open(outline.size());
			for (size_t i = 0; i < open.size(); i++)
				open[i] = uint16_t(i);
			std::vector<uint16_t> triangles;
			size_t guard = 0;
			while (open.size() > 3 && guard++ < outline.size() * outline.size())
			{
				bool clipped = false;
				for (size_t i = 0; i < open.size() && !clipped; i++)
				{
					const uint16_t a = open[(i + open.size() - 1) % open.size()];
					const uint16_t b = open[i];
					const uint16_t c = open[(i + 1) % open.size()];
					if (Cross(outline[a], outline[b], outline[c]) <= 1e-7f)
						continue;
					bool empty = true;
					for (const uint16_t other : open)
						if (other != a && other != b && other != c && Cross(outline[a], outline[b], outline[other]) >= 0.0f && Cross(outline[b], outline[c], outline[other]) >= 0.0f && Cross(outline[c], outline[a], outline[other]) >= 0.0f)
						{
							empty = false;
							break;
						}
					if (!empty)
						continue;
					triangles.insert(triangles.end(), { a, b, c });
					open.erase(open.begin() + ptrdiff_t(i));
					clipped = true;
				}
				if (!clipped)
				{
					for (size_t i = 1; i + 1 < open.size(); i++)
						triangles.insert(triangles.end(), { open[0], open[i], open[i + 1] });
					open.clear();
				}
			}
			if (open.size() == 3)
				triangles.insert(triangles.end(), { open[0], open[1], open[2] });
			return triangles;
		}
	}

	RealityFracture::RealityFracture(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format targetFormat)
		: m_Device(device), m_Allocator(allocator)
	{
		const auto compile = [&](const char* path) -> Rdn::Shader*
		{
			Rdn::ShaderDesc desc;
			if (!Rdn::ShaderCompiler::Compile(path, desc))
				return nullptr;
			m_Shaders.push_back(std::make_unique<Rdn::Shader>());
			m_Allocator.CreateShader(m_Shaders.back().get(), desc);
			return m_Shaders.back().get();
		};
		Rdn::Shader* screen = compile("res/Shaders/Game/FractureScreen.vert");
		Rdn::Shader* emptiness = compile("res/Shaders/Game/FractureVoid.frag");
		Rdn::Shader* shardVertex = compile("res/Shaders/Game/FractureShard.vert");
		Rdn::Shader* shardFragment = compile("res/Shaders/Game/FractureShard.frag");
		Rdn::Shader* flash = compile("res/Shaders/Game/FractureFlash.frag");
		if (!screen || !emptiness || !shardVertex || !shardFragment || !flash)
		{
			RDN_LOG_ERROR("The reality fracture shaders failed to compile, Chronobreak won't shatter the screen");
			return;
		}
		m_Void = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_Void.get(), Rdn::PipelineDesc{
			.ShaderStages = { screen, emptiness },
			.CullMode = Rdn::CullMode::None,
			.DepthTest = false,
			.DepthWrite = false,
			.ColorAttachmentFormats = { targetFormat },
			.DepthAttachmentFormat = DepthFormat,
		});
		m_Shards = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_Shards.get(), Rdn::PipelineDesc{
			.ShaderStages = { shardVertex, shardFragment },
			.CullMode = Rdn::CullMode::None,
			.DepthTest = true,
			.DepthWrite = true,
			.ColorAttachmentFormats = { targetFormat },
			.DepthAttachmentFormat = DepthFormat,
			.PushDescriptorSets = { 0 },
		});
		m_Flash = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_Flash.get(), Rdn::PipelineDesc{
			.ShaderStages = { screen, flash },
			.CullMode = Rdn::CullMode::None,
			.DepthTest = false,
			.DepthWrite = false,
			.Blend = Rdn::BlendMode::Additive,
			.ColorAttachmentFormats = { targetFormat },
			.DepthAttachmentFormat = DepthFormat,
		});
		m_VertexBuffer = std::make_unique<Rdn::GpuRingBuffer>();
		m_Allocator.CreateGpuRingBuffer(m_VertexBuffer.get(), Rdn::GpuRingBufferDesc{
			.ElementSize = uint32_t(MaxVertices * sizeof(VertexGpu)),
			.ElementCount = m_Device.GetFramesInFlightCount(),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer,
			.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
			.Mapped = true,
		});
		m_Sampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_Sampler.get(), Rdn::SamplerDesc{ .MinFilter = Rdn::Filter::Linear, .MagFilter = Rdn::Filter::Linear, .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		m_Vertices.reserve(MaxVertices);
	}

	RealityFracture::~RealityFracture()
	{
		m_Device.WaitIdle();
		for (Rdn::Pipeline* pipeline : { m_Void.get(), m_Shards.get(), m_Flash.get() })
			if (pipeline)
				m_Allocator.ReleaseResource(pipeline);
		if (m_VertexBuffer)
			m_Allocator.ReleaseResource(m_VertexBuffer.get());
		if (m_Sampler)
			m_Allocator.ReleaseResource(m_Sampler.get());
		for (const std::unique_ptr<Rdn::Shader>& shader : m_Shaders)
			m_Allocator.ReleaseResource(shader.get());
	}

	void RealityFracture::Shatter(uint32_t seed, float aspect, glm::vec2 center)
	{
		m_Seed = seed;
		m_Aspect = aspect;
		m_Center = glm::vec2((center.x * 2.0f - 1.0f) * aspect, center.y * 2.0f - 1.0f);
		m_Pieces.clear();
		uint32_t index = 0;
		const auto next = [&] { return Random(seed, index++); };
		const glm::vec2 origin = m_Center;
		float reach = 0.0f;
		for (const glm::vec2 corner : { glm::vec2(-aspect, -1.0f), glm::vec2(aspect, -1.0f), glm::vec2(aspect, 1.0f), glm::vec2(-aspect, 1.0f) })
			reach = std::max(reach, glm::distance(origin, corner));
		reach += 0.15f;

		struct Ray
		{
			std::vector<glm::vec2> Points;
			std::vector<float> Radii;
		};
		const uint32_t rayCount = 11 + uint32_t(next() * 5.0f);
		const float spacing = TwoPi / float(rayCount);
		const float spin = next() * TwoPi;
		std::vector<Ray> rays(rayCount);
		for (uint32_t i = 0; i < rayCount; i++)
		{
			Ray& ray = rays[i];
			const float base = spin + (float(i) + (next() - 0.5f) * 0.6f) * spacing;
			float angle = base;
			float radius = 0.0f;
			ray.Points.push_back(origin);
			ray.Radii.push_back(0.0f);
			while (radius < reach)
			{
				const float step = 0.02f + (0.025f + 0.07f * next()) * std::min(radius + 0.25f, 1.0f);
				radius = std::min(radius + step, reach);
				angle = std::clamp(angle + (next() - 0.5f) * 0.07f, base - 0.15f * spacing, base + 0.15f * spacing);
				const glm::vec2 dir(std::cos(angle), std::sin(angle));
				ray.Points.push_back(origin + dir * radius + glm::vec2(-dir.y, dir.x) * ((next() - 0.5f) * (0.004f + 0.014f * radius)));
				ray.Radii.push_back(radius);
			}
		}
		const auto along = [](const Ray& ray, float radius)
		{
			for (size_t k = 1; k < ray.Points.size(); k++)
				if (ray.Radii[k] >= radius)
					return glm::mix(ray.Points[k - 1], ray.Points[k], (radius - ray.Radii[k - 1]) / std::max(ray.Radii[k] - ray.Radii[k - 1], 1e-5f));
			return ray.Points.back();
		};
		const auto between = [](const Ray& ray, float from, float to, bool outward, std::vector<glm::vec2>& outline)
		{
			const size_t start = outline.size();
			for (size_t k = 0; k < ray.Points.size(); k++)
				if (ray.Radii[k] > from + 1e-4f && ray.Radii[k] < to - 1e-4f)
					outline.push_back(ray.Points[k]);
			if (!outward)
				std::reverse(outline.begin() + ptrdiff_t(start), outline.end());
		};
		const auto keep = [&](std::vector<glm::vec2> outline)
		{
			outline = Clip(outline, { aspect, 0.0f }, { 1.0f, 0.0f });
			outline = Clip(outline, { -aspect, 0.0f }, { -1.0f, 0.0f });
			outline = Clip(outline, { 0.0f, 1.0f }, { 0.0f, 1.0f });
			outline = Clip(outline, { 0.0f, -1.0f }, { 0.0f, -1.0f });
			if (outline.size() < 3)
				return;
			float area = 0.0f;
			glm::vec2 centroid(0.0f);
			for (size_t k = 0; k < outline.size(); k++)
			{
				const glm::vec2 a = outline[k];
				const glm::vec2 b = outline[(k + 1) % outline.size()];
				const float cross = a.x * b.y - b.x * a.y;
				area += cross;
				centroid += (a + b) * cross;
			}
			area *= 0.5f;
			if (std::abs(area) < 2e-5f)
				return;
			Piece piece;
			piece.Centroid = centroid / (6.0f * area);
			piece.Triangles = Triangulate(outline);
			piece.Outline = std::move(outline);
			piece.Small = 1.0f - std::clamp(std::sqrt(std::abs(area)) / 0.6f, 0.0f, 1.0f);
			piece.Border = std::any_of(piece.Outline.begin(), piece.Outline.end(), [&](glm::vec2 point) { return std::abs(point.x) > aspect - 1e-3f || std::abs(point.y) > 1.0f - 1e-3f; });
			for (float& value : piece.Random)
				value = next();
			const float pick = next();
			piece.Invert = pick < 0.42f ? 0.8f + 0.2f * next() : pick < 0.7f ? 0.3f + 0.25f * next() : 0.08f * next();
			m_Pieces.push_back(std::move(piece));
		};

		for (uint32_t i = 0; i < rayCount; i++)
		{
			const Ray& left = rays[i];
			const Ray& right = rays[(i + 1) % rayCount];
			std::vector<float> rings{ 0.0f };
			float radius = 0.04f + 0.07f * next();
			while (radius < reach)
			{
				rings.push_back(radius);
				radius = radius * (1.4f + 0.8f * next()) + 0.035f;
			}
			rings.push_back(reach);
			std::vector<glm::vec2> inner{ origin };
			for (size_t k = 1; k < rings.size(); k++)
			{
				const float ring = rings[k];
				const glm::vec2 a = along(left, ring);
				const glm::vec2 b = along(right, ring);
				std::vector<glm::vec2> arc{ a };
				if (k + 1 < rings.size())
				{
					const float from = std::atan2(a.y - origin.y, a.x - origin.x);
					float sweep = std::atan2(b.y - origin.y, b.x - origin.x) - from;
					while (sweep < 0.0f)
						sweep += TwoPi;
					const uint32_t bends = 1 + uint32_t(next() * 3.0f);
					for (uint32_t j = 1; j <= bends; j++)
					{
						const float t = (float(j) + (next() - 0.5f) * 0.6f) / float(bends + 1);
						arc.push_back(origin + glm::vec2(std::cos(from + sweep * t), std::sin(from + sweep * t)) * (ring * (1.0f + (next() - 0.5f) * 0.16f)));
					}
				}
				arc.push_back(b);
				std::vector<glm::vec2> outline = inner;
				between(right, rings[k - 1], ring, true, outline);
				outline.insert(outline.end(), arc.rbegin(), arc.rend());
				between(left, rings[k - 1], ring, false, outline);
				keep(std::move(outline));
				inner = std::move(arc);
			}
		}

		for (uint32_t d = 0; d < DebrisCount; d++)
		{
			const float angle = next() * TwoPi;
			const glm::vec2 dir(std::cos(angle), std::sin(angle));
			const glm::vec2 side(-dir.y, dir.x);
			const glm::vec2 spot = origin + dir * (0.05f + 0.9f * std::pow(next(), 1.5f));
			const float length = 0.03f + 0.07f * next();
			const float width = 0.007f + 0.014f * next();
			Piece debris;
			debris.Debris = true;
			debris.Small = 1.0f;
			debris.Centroid = spot;
			debris.Outline = { spot + dir * (length * 0.6f), spot - dir * (length * 0.4f) + side * width, spot - dir * (length * 0.4f) - side * width };
			debris.Triangles = Triangulate(debris.Outline);
			for (float& value : debris.Random)
				value = next();
			debris.Invert = next() < 0.5f ? 1.0f : 0.2f;
			m_Pieces.push_back(std::move(debris));
		}
	}

	void RealityFracture::Emit(const Piece& piece, float separate, float time)
	{
		const std::array<float, 8>& r = piece.Random;
		glm::vec2 out = piece.Centroid - m_Center;
		const float reach = glm::length(out);
		out = reach > 1e-3f ? out / reach : glm::vec2(std::cos(r[0] * TwoPi), std::sin(r[0] * TwoPi));
		const glm::vec2 across(-out.y, out.x);
		const float drift = std::sin(time * 0.8f + r[5] * TwoPi);
		glm::vec2 shift = out * (0.012f + 0.012f * r[0] + 0.05f * reach);
		float lift = 0.03f + 0.03f * r[2] + 0.004f * drift;
		float hinge = (0.06f + 0.07f * r[6]) * (1.0f - 0.4f * piece.Small) + 0.01f * drift;
		float spin = piece.Border ? 0.0f : (r[7] - 0.5f) * 0.06f * piece.Small;
		glm::vec3 axis(out.y, -out.x, 0.0f);
		if (piece.Debris)
		{
			shift = out * (0.05f + 0.08f * r[0]) + across * (r[1] - 0.5f) * 0.03f;
			lift = 0.05f + 0.08f * r[2];
			hinge = 0.3f + 0.4f * r[6];
			spin = (r[7] - 0.5f) * 0.9f;
			axis = glm::normalize(glm::vec3(r[3] - 0.5f, r[4] - 0.5f, (r[5] - 0.5f) * 0.3f) + glm::vec3(1e-4f, 0.0f, 0.0f));
		}
		const glm::mat3 rotation(glm::rotate(glm::mat4(1.0f), spin * separate, glm::vec3(0.0f, 0.0f, 1.0f)) * glm::rotate(glm::mat4(1.0f), hinge * separate, axis));
		const glm::vec3 pivot(piece.Centroid, -1.0f);
		const glm::vec3 move(shift * separate, lift * separate);
		const float scale = piece.Debris ? Smooth(separate * 3.0f) : 1.0f;
		if (scale <= 0.01f)
			return;
		const glm::vec3 light = glm::normalize(glm::vec3(-0.45f, -0.55f, 0.7f));
		const float shade = std::clamp(0.5f + 2.5f * (glm::dot(rotation * glm::vec3(0.0f, 0.0f, 1.0f), light) - light.z), 0.0f, 1.0f);
		const auto place = [&](glm::vec2 point, float depth)
		{
			const glm::vec3 q = pivot + rotation * glm::vec3((point - piece.Centroid) * scale, depth) + move;
			const float w = -q.z;
			return glm::vec4(q.x / m_Aspect, q.y, (Far / (Far - Near)) * w - Far * Near / (Far - Near), w);
		};
		const auto uvOf = [&](glm::vec2 point) { return glm::vec2((point.x / m_Aspect + 1.0f) * 0.5f, (point.y + 1.0f) * 0.5f); };
		const size_t count = piece.Outline.size();
		const bool sides = separate > 0.002f;
		if (m_Vertices.size() + piece.Triangles.size() + (sides ? count * 6 : 0) > MaxVertices)
			return;
		m_Placed.resize(count);
		for (size_t k = 0; k < count; k++)
			m_Placed[k] = place(piece.Outline[k], 0.0f);
		const glm::vec4 face(piece.Invert, r[5], shade, piece.Debris ? 2.0f : 0.0f);
		for (size_t t = 0; t + 2 < piece.Triangles.size(); t += 3)
		{
			const uint16_t corners[3] = { piece.Triangles[t], piece.Triangles[t + 1], piece.Triangles[t + 2] };
			uint32_t mask = 0;
			for (uint32_t e = 0; e < 3; e++)
			{
				const size_t p = corners[(e + 1) % 3];
				const size_t q = corners[(e + 2) % 3];
				const size_t gap = p > q ? p - q : q - p;
				if (gap == 1 || gap == count - 1)
					mask |= 1u << e;
			}
			for (uint32_t e = 0; e < 3; e++)
				m_Vertices.push_back({ m_Placed[corners[e]], glm::vec4(uvOf(piece.Outline[corners[e]]), float(mask), float(e)), face });
		}
		if (!sides)
			return;
		for (size_t i = 0; i < count; i++)
		{
			const size_t j = (i + 1) % count;
			const glm::vec2 a = piece.Outline[i];
			const glm::vec2 b = piece.Outline[j];
			glm::vec2 normal(b.y - a.y, a.x - b.x);
			if (glm::dot(normal, (a + b) * 0.5f - piece.Centroid) < 0.0f)
				normal = -normal;
			const glm::vec3 facing = rotation * glm::vec3(normal, 0.0f);
			const float heading = std::atan2(facing.y, facing.x / m_Aspect) / TwoPi;
			const glm::vec4 edge(heading - std::floor(heading), r[5], shade, 1.0f);
			const glm::vec4 backA = place(a, piece.Debris ? -0.25f * Thickness : -Thickness);
			const glm::vec4 backB = place(b, piece.Debris ? -0.25f * Thickness : -Thickness);
			m_Vertices.push_back({ m_Placed[i], glm::vec4(uvOf(a), 0.0f, 3.0f), edge });
			m_Vertices.push_back({ m_Placed[j], glm::vec4(uvOf(b), 0.0f, 3.0f), edge });
			m_Vertices.push_back({ backB, glm::vec4(uvOf(b), 1.0f, 3.0f), edge });
			m_Vertices.push_back({ m_Placed[i], glm::vec4(uvOf(a), 0.0f, 3.0f), edge });
			m_Vertices.push_back({ backB, glm::vec4(uvOf(b), 1.0f, 3.0f), edge });
			m_Vertices.push_back({ backA, glm::vec4(uvOf(a), 1.0f, 3.0f), edge });
		}
	}

	void RealityFracture::Build(const FractureView& view)
	{
		m_Vertices.clear();
		for (const Piece& piece : m_Pieces)
		{
			float separate = view.Separate;
			if (piece.Debris)
				separate *= 1.0f - Smooth(view.Settle * 1.6f);
			else if (view.Settle > 0.0f && view.Settle < 1.0f)
			{
				const float delay = 0.3f * (0.6f * piece.Random[4] + 0.4f * piece.Small);
				const float local = std::clamp((view.Settle - delay) / (1.0f - delay), 0.0f, 1.0f);
				const float swell = 1.0f + ReformSwell * std::sin(3.14159265f * std::min(local / ReformHold, 1.0f));
				const float snap = local <= ReformHold ? 0.0f : std::pow((local - ReformHold) / (1.0f - ReformHold), 3.0f);
				separate *= swell * (1.0f - snap);
			}
			Emit(piece, separate, view.Time);
		}
	}

	void RealityFracture::Render(Rdn::RenderGraph& graph, Rdn::RGImage source, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex, const FractureView& view)
	{
		if (!IsReady())
			return;
		const float aspect = float(extent.Width) / float(std::max(extent.Height, 1u));
		if (view.Seed != m_Seed || std::abs(aspect - m_Aspect) > 1e-3f)
			Shatter(view.Seed, aspect, view.Center);
		Build(view);
		const uint32_t vertices = uint32_t(m_Vertices.size());
		if (vertices > 0)
			std::memcpy(static_cast<uint8_t*>(m_VertexBuffer->GetMappedPtr()) + m_VertexBuffer->GetOffset(frameIndex), m_Vertices.data(), vertices * sizeof(VertexGpu));
		const Constants constants{
			glm::vec4(view.Time, view.Invert, view.Aberration, view.Separate),
			glm::vec4(view.Center, aspect, view.Residue),
			glm::vec4(view.Flash, view.Implode, view.Core, 0.0f),
		};
		const bool overlay = view.Flash > 0.0f || view.Implode > 0.0f || view.Core > 0.0f;
		const Rdn::RGImage depth = graph.CreateImage("Fracture depth", Rdn::RGImageDesc{ .Size = { extent.Width, extent.Height, 1 }, .Format = DepthFormat });
		graph.AddPass("Reality fracture", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(target, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
				builder.SetDepthAttachment(depth, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::DontCare);
				builder.UseImage(source, Rdn::RGImageUsage::Sampled);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				cmd.BindPipeline(m_Void->GetHandle());
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Void->GetLayout(), &constants, sizeof(constants));
				cmd.Draw(3, 1, 0, 0);
				if (vertices > 0)
				{
					cmd.BindPipeline(m_Shards->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Shards->GetLayout(), 0, Rdn::DescriptorWrite()
						.AddWrite(Rdn::BufferWrite(0, Rdn::DescriptorType::StorageBuffer, m_VertexBuffer->GetHandle(), m_VertexBuffer->GetOffset(frameIndex), uint64_t(vertices) * sizeof(VertexGpu)))
						.AddWrite(Rdn::ImageWrite(1, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(source), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_Sampler->GetHandle())));
					cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Shards->GetLayout(), &constants, sizeof(constants));
					cmd.Draw(vertices, 1, 0, 0);
				}
				if (overlay)
				{
					cmd.BindPipeline(m_Flash->GetHandle());
					cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Flash->GetLayout(), &constants, sizeof(constants));
					cmd.Draw(3, 1, 0, 0);
				}
			});
	}
}
