#include "MenuBackdrop.h"
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Core/Timer.h>
#include <RadianceEngine/Graphics/ShaderCompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Game
{
	namespace
	{
		constexpr float PH = 1.6f;
		constexpr float SimDt = 0.004f;
		constexpr float BaseOm = 24.0f;
		constexpr float ShockSpeed = 0.45f;
		constexpr float ShapeEvery = 14.0f;
		constexpr float PullK = 1.5f;
		constexpr float HMax = 0.035f;
		constexpr float Fov = 0.62f;
		constexpr float Near = 0.05f;
		constexpr float Far = 12.0f;
		constexpr uint32_t Hres = 2048;
		constexpr uint32_t WaveCells = 256 * 256;
		constexpr uint32_t StatueSlots = 1024 * 256;
		constexpr uint32_t DustCount = 9000;
		constexpr Rdn::Extent2D ShadowSize{ 2048, 1024 };
		constexpr float StatueScale = 0.5f;
		constexpr float StatueBuild = 4.5f;
		constexpr float FigureScale = 0.34f;
		constexpr uint32_t CausticRes = 256;

		constexpr std::array<float, 5> IdleStation{ 0.0f, 0.88f, 1.5f, 0.32f, 0.0f };
		constexpr std::array<float, 5> Stations[] = {
			{ 0.15f, 1.08f, 1.22f, 0.22f, -0.05f },
			{ 0.55f, 0.80f, 1.42f, 0.34f, 0.25f },
			{ -0.5f, 0.94f, 1.32f, 0.30f, 0.35f },
			{ 0.95f, 0.76f, 1.55f, 0.36f, -0.2f },
			{ -0.85f, 1.0f, 1.4f, 0.30f, 0.15f },
			{ 0.25f, 0.68f, 1.8f, 0.38f, 0.1f },
		};
		constexpr glm::vec2 IdleMotion{ 0.006f, 1.0f };
		constexpr glm::vec2 Motions[] = { { 0.016f, 1.0f }, { -0.016f, 1.0f }, { 0.024f, 1.0f }, { -0.024f, 1.0f }, { 0.01f, 1.0f }, { 0.0f, 0.15f } };
		constexpr float ShapeList[] = { 0.818f, 1.046f, 0.913f, 1.198f, 0.970f, 1.312f };
		constexpr glm::vec2 StatueHeights[] = { { 0.12f, 1.08f }, { 0.0f, 1.19f }, { 0.06f, 0.94f }, { 0.09f, 1.03f }, { 0.1f, 1.06f }, { 0.0f, 1.08f }, { 0.13f, 1.03f }, { 0.0f, 0.98f }, { 0.06f, 1.06f }, { 0.12f, 0.98f }, { 0.28f, 0.72f } };
		constexpr int StatueOrder[] = { 8, 2, 6, 9, 10, 4, 0, 3, 5, 1, 7 };
		constexpr int FigureOrder[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
		constexpr int WaveOrder[] = { 0, 1, 2, 3, 4, 5, 6 };
		constexpr int EvenWave = 7;
		constexpr int EvenMinGap = 4;
		constexpr float EvenChance = 1.0f / 7.0f;

		struct WaveStep
		{
			float S1;
			float S2;
			float C1;
			float C2;
			uint32_t Read;
		};

		float Smooth(float e0, float e1, float x)
		{
			const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
			return t * t * (3.0f - 2.0f * t);
		}

		float Damp(float dt, float rate)
		{
			return 1.0f - std::exp(-dt * rate);
		}

		Rdn::BufferWrite Storage(uint32_t binding, const Rdn::GpuBuffer& buffer)
		{
			return Rdn::BufferWrite(binding, Rdn::DescriptorType::StorageBuffer, buffer.GetHandle(), 0, buffer.GetSize());
		}

		Rdn::ImageWrite StorageImage(uint32_t binding, const Rdn::PassContext& context, Rdn::RGImage image)
		{
			return Rdn::ImageWrite(binding, Rdn::DescriptorType::StorageImage, context.GetImageView(image), Rdn::ImageLayout::General);
		}
	}

	MenuBackdrop::MenuBackdrop(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format targetFormat, bool lite, uint32_t grainWidth)
		: m_Device(device), m_Allocator(allocator), m_Format(targetFormat), m_Lite(lite)
	{
		if (lite)
		{
			m_Tier = 1;
			grainWidth = grainWidth > 0 ? grainWidth : 512;
		}
		if (device.GetProperties().Integrated)
		{
			if (!lite)
				m_GrainWidth = 724;
			m_Scale = 0.75f;
			m_MaxScale = 0.75f;
			m_Tier = lite ? 1 : 0;
		}
		if (grainWidth > 0)
		{
			m_GrainWidth = grainWidth;
			m_GrainRadius = 1024.0f / float(grainWidth);
		}
		RDN_LOG("Menu backdrop uses {}x{} grains{}", m_GrainWidth, m_GrainWidth, lite ? " with light shading" : "");
		m_Station = IdleStation;
		m_LockRate = SimDt / 1.5f;
		RollOpening();

		const Rdn::Timer timer;
		m_Seed = CreateCompute("res/Shaders/Game/TableSeed.comp");
		m_Wave = CreateCompute("res/Shaders/Game/TableWave.comp");
		m_Amp = CreateCompute("res/Shaders/Game/TableAmp.comp");
		m_Norm = CreateCompute("res/Shaders/Game/TableNorm.comp");
		m_Figure = CreateCompute("res/Shaders/Game/TableFigure.comp");
		m_Sim = CreateCompute("res/Shaders/Game/TableSim.comp");
		m_Splat = CreateCompute("res/Shaders/Game/TableSplat.comp");
		m_BlurX = CreateCompute("res/Shaders/Game/TableBlurX.comp");
		m_BlurY = CreateCompute("res/Shaders/Game/TableBlurY.comp");
		m_Down = CreateCompute("res/Shaders/Game/TableDown.comp");
		m_StatueBake = CreateCompute("res/Shaders/Game/TableStatue.comp");
		m_GrainPrep = CreateCompute("res/Shaders/Game/TableGrainPrep.comp");
		m_CausticPass = CreateCompute("res/Shaders/Game/TableCaustic.comp");
		const char* screen = "res/Shaders/Game/Composite.vert";
		m_Shadow = CreatePipeline("res/Shaders/Game/TableShadow.vert", "res/Shaders/Game/TableShadow.frag", {}, Rdn::BlendMode::Opaque, DepthFormat);
		m_StatueShadow = CreatePipeline("res/Shaders/Game/TableStatueShadow.vert", "res/Shaders/Game/TableStatueShadow.frag", {}, Rdn::BlendMode::Opaque, DepthFormat);
		m_Plate = CreatePipeline(screen, "res/Shaders/Game/TablePlate.frag", { HdrFormat }, Rdn::BlendMode::Opaque, DepthFormat, Rdn::CompareOperation::Always);
		m_StatueBack = CreatePipeline(screen, "res/Shaders/Game/TableStatueBack.frag", { HdrFormat }, Rdn::BlendMode::Opaque, DepthFormat);
		m_Grain = lite ? CreatePipeline("res/Shaders/Game/TableGrainLite.vert", "res/Shaders/Game/TableGrainLite.frag", { HdrFormat }, Rdn::BlendMode::Opaque, DepthFormat)
			: CreatePipeline("res/Shaders/Game/TableGrain.vert", "res/Shaders/Game/TableGrain.frag", { HdrFormat }, Rdn::BlendMode::Opaque, DepthFormat);
		m_DofPrep = CreatePipeline(screen, "res/Shaders/Game/TableDofPrep.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_DofGather = CreatePipeline(screen, "res/Shaders/Game/TableDofGather.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_Taa = CreatePipeline(screen, "res/Shaders/Game/TableTaa.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_DofComp = CreatePipeline(screen, "res/Shaders/Game/TableDofComp.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_Dust = CreatePipeline("res/Shaders/Game/TableDust.vert", "res/Shaders/Game/TableDust.frag", { HdrFormat }, Rdn::BlendMode::Additive);
		m_Vol = CreatePipeline(screen, "res/Shaders/Game/TableVol.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_VolComp = CreatePipeline(screen, "res/Shaders/Game/TableVolComp.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_Reflect = CreatePipeline(screen, "res/Shaders/Game/TableReflect.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_BloomDown = CreatePipeline(screen, "res/Shaders/Game/TableBloomDown.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_BloomUp = CreatePipeline(screen, "res/Shaders/Game/TableBloomUp.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_Composite = CreatePipeline(screen, "res/Shaders/Game/TableComposite.frag", { targetFormat }, Rdn::BlendMode::Opaque);
		m_LightPass = CreatePipeline(screen, "res/Shaders/Game/TableLight.frag", { LightFormat }, Rdn::BlendMode::Opaque);
		m_LightBlur = CreatePipeline(screen, "res/Shaders/Game/TableLightBlur.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		m_LightResolve = CreatePipeline(screen, "res/Shaders/Game/TableLightResolve.frag", { LightFormat }, Rdn::BlendMode::Opaque);
		m_Veil = CreatePipeline(screen, "res/Shaders/Game/CosmosVeil.frag", { HdrFormat }, Rdn::BlendMode::Opaque);
		RDN_LOG("Menu backdrop shaders ready in {:.0f} ms", timer.ElapsedMilliseconds());
		const bool computes = m_Seed && m_Wave && m_Amp && m_Norm && m_Figure && m_Sim && m_Splat && m_BlurX && m_BlurY && m_Down && m_StatueBake && m_GrainPrep && m_CausticPass;
		const bool graphics = m_Shadow && m_StatueShadow && m_Plate && m_StatueBack && m_Grain && m_DofPrep && m_DofGather && m_Taa && m_DofComp && m_Dust && m_Vol && m_VolComp && m_Reflect && m_BloomDown && m_BloomUp && m_Composite && m_LightPass && m_LightBlur && m_LightResolve && m_Veil;
		if (!computes || !graphics)
		{
			RDN_LOG_ERROR("The sand table shaders failed to compile, the menu falls back to a flat background");
			return;
		}

		m_Linear = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_Linear.get(), Rdn::SamplerDesc{ .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		m_Nearest = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_Nearest.get(), Rdn::SamplerDesc{ .MinFilter = Rdn::Filter::Nearest, .MagFilter = Rdn::Filter::Nearest, .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		m_FrameBuffer = std::make_unique<Rdn::GpuRingBuffer>();
		m_Allocator.CreateGpuRingBuffer(m_FrameBuffer.get(), Rdn::GpuRingBufferDesc{
			.ElementSize = uint32_t(sizeof(Frame)),
			.ElementCount = m_Device.GetFramesInFlightCount(),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer,
			.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
			.Mapped = true,
		});
		m_MirrorFrame = std::make_unique<Rdn::GpuRingBuffer>();
		m_Allocator.CreateGpuRingBuffer(m_MirrorFrame.get(), Rdn::GpuRingBufferDesc{
			.ElementSize = uint32_t(sizeof(Frame)),
			.ElementCount = m_Device.GetFramesInFlightCount(),
			.UsageFlags = Rdn::BufferUsage::StorageBuffer,
			.MemoryProperty = Rdn::MemoryProperty::HostVisible | Rdn::MemoryProperty::HostCoherent,
			.Mapped = true,
		});
		const uint64_t grains = uint64_t(m_GrainWidth) * m_GrainWidth;
		const auto buffer = [&](std::unique_ptr<Rdn::GpuBuffer>& target, uint64_t size)
		{
			target = std::make_unique<Rdn::GpuBuffer>();
			m_Allocator.CreateGpuBuffer(target.get(), Rdn::GpuBufferDesc{ .Size = size, .UsageFlags = Rdn::BufferUsage::StorageBuffer | Rdn::BufferUsage::TransferDst, .MemoryProperty = Rdn::MemoryProperty::DeviceLocal });
		};
		buffer(m_Grains, grains * 2 * sizeof(glm::vec4));
		buffer(m_Draws, grains * 3 * sizeof(glm::vec4));
		buffer(m_Orient, grains * sizeof(glm::vec4));
		buffer(m_Visible, grains * 2 * sizeof(uint32_t));
		m_DrawArgs = std::make_unique<Rdn::GpuBuffer>();
		m_Allocator.CreateGpuBuffer(m_DrawArgs.get(), Rdn::GpuBufferDesc{ .Size = 2 * sizeof(Rdn::DrawIndirectCommand), .UsageFlags = Rdn::BufferUsage::StorageBuffer | Rdn::BufferUsage::IndirectBuffer | Rdn::BufferUsage::TransferDst, .MemoryProperty = Rdn::MemoryProperty::DeviceLocal });
		buffer(m_WaveState, uint64_t(WaveCells) * 3 * sizeof(glm::vec4));
		buffer(m_Globals, sizeof(glm::vec4));
		buffer(m_Splats, uint64_t(Hres) * Hres * sizeof(uint32_t));
		buffer(m_Blur, uint64_t(Hres) * Hres * sizeof(float));
		buffer(m_Statue, uint64_t(StatueSlots) * 2 * sizeof(glm::vec4));
		buffer(m_Caustic, uint64_t(CausticRes) * CausticRes * 3 * sizeof(uint32_t));
		const auto image = [&](std::unique_ptr<Rdn::GpuImage>& target, uint32_t size, Rdn::Format format)
		{
			target = std::make_unique<Rdn::GpuImage>();
			m_Allocator.CreateGpuImage(target.get(), Rdn::GpuImageDesc{ .ImageSize = { size, size, 1 }, .Format = format, .UsageFlags = Rdn::ImageUsage::Storage | Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst });
		};
		image(m_AmpImage, 64, Rdn::Format::R32_Sfloat);
		image(m_FigureImage, 256, Rdn::Format::R16G16_Sfloat);
		image(m_Height[0], Hres, Rdn::Format::R16_Sfloat);
		image(m_Height[1], Hres / 2, Rdn::Format::R16_Sfloat);
		image(m_Height[2], Hres / 16, Rdn::Format::R16_Sfloat);
		m_Ready = true;
	}

	MenuBackdrop::~MenuBackdrop()
	{
		m_Device.WaitIdle();
		for (const std::unique_ptr<Rdn::Pipeline>& pipeline : m_Pipelines)
			m_Allocator.ReleaseResource(pipeline.get());
		for (const std::unique_ptr<Rdn::ComputePipeline>& pipeline : m_Computes)
			m_Allocator.ReleaseResource(pipeline.get());
		for (const std::unique_ptr<Rdn::Shader>& shader : m_Shaders)
			m_Allocator.ReleaseResource(shader.get());
		for (Rdn::Sampler* sampler : { m_Linear.get(), m_Nearest.get() })
			if (sampler)
				m_Allocator.ReleaseResource(sampler);
		if (m_FrameBuffer)
			m_Allocator.ReleaseResource(m_FrameBuffer.get());
		if (m_MirrorFrame)
			m_Allocator.ReleaseResource(m_MirrorFrame.get());
		for (Rdn::GpuBuffer* buffer : { m_Grains.get(), m_Draws.get(), m_WaveState.get(), m_Globals.get(), m_Splats.get(), m_Blur.get(), m_Statue.get(), m_Caustic.get(), m_Orient.get(), m_Visible.get(), m_DrawArgs.get() })
			if (buffer)
				m_Allocator.ReleaseResource(buffer);
		for (Rdn::GpuImage* image : { m_AmpImage.get(), m_FigureImage.get(), m_Height[0].get(), m_Height[1].get(), m_Height[2].get(), m_History[0].get(), m_History[1].get(), m_LightHistory[0].get(), m_LightHistory[1].get() })
			if (image)
				m_Allocator.ReleaseResource(image);
	}

	Rdn::Pipeline* MenuBackdrop::CreatePipeline(const char* vertex, const char* fragment, std::vector<Rdn::Format> formats, Rdn::BlendMode blend, Rdn::Format depth, Rdn::CompareOperation compare)
	{
		Rdn::ShaderDesc vertexDesc;
		Rdn::ShaderDesc fragmentDesc;
		if (!Rdn::ShaderCompiler::Compile(vertex, vertexDesc) || !Rdn::ShaderCompiler::Compile(fragment, fragmentDesc))
			return nullptr;
		Rdn::Shader* stages[2];
		for (Rdn::ShaderDesc* desc : { &vertexDesc, &fragmentDesc })
		{
			m_Shaders.push_back(std::make_unique<Rdn::Shader>());
			m_Allocator.CreateShader(m_Shaders.back().get(), *desc);
			stages[desc == &vertexDesc ? 0 : 1] = m_Shaders.back().get();
		}
		m_Pipelines.push_back(std::make_unique<Rdn::Pipeline>());
		const bool veil = std::string_view(fragment).find("CosmosVeil") != std::string_view::npos;
		m_Allocator.CreatePipeline(m_Pipelines.back().get(), Rdn::PipelineDesc{
			.ShaderStages = { stages[0], stages[1] },
			.CullMode = Rdn::CullMode::None,
			.DepthTest = depth != Rdn::Format::Undefined,
			.DepthWrite = depth != Rdn::Format::Undefined,
			.DepthCompareOp = compare,
			.Blend = blend,
			.ColorAttachmentFormats = std::move(formats),
			.DepthAttachmentFormat = depth,
			.PushDescriptorSets = veil ? std::vector<uint32_t>{} : std::vector<uint32_t>{ 0 },
		});
		return m_Pipelines.back().get();
	}

	Rdn::ComputePipeline* MenuBackdrop::CreateCompute(const char* path)
	{
		Rdn::ShaderDesc desc;
		if (!Rdn::ShaderCompiler::Compile(path, desc))
			return nullptr;
		m_Shaders.push_back(std::make_unique<Rdn::Shader>());
		m_Allocator.CreateShader(m_Shaders.back().get(), desc);
		m_Computes.push_back(std::make_unique<Rdn::ComputePipeline>());
		m_Allocator.CreateComputePipeline(m_Computes.back().get(), Rdn::ComputePipelineDesc{ .ComputeShader = m_Shaders.back().get(), .PushDescriptorSets = { 0 } });
		return m_Computes.back().get();
	}

	void MenuBackdrop::CreateHistory(Rdn::Extent2D size)
	{
		if (m_History[0] && m_HistorySize == size)
			return;
		if (m_History[0])
		{
			m_Device.WaitIdle();
			for (std::unique_ptr<Rdn::GpuImage>& image : m_History)
				m_Allocator.ReleaseResource(image.get());
		}
		for (std::unique_ptr<Rdn::GpuImage>& image : m_History)
		{
			image = std::make_unique<Rdn::GpuImage>();
			m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{ .ImageSize = { size.Width, size.Height, 1 }, .Format = HdrFormat, .UsageFlags = Rdn::ImageUsage::ColorAttachment | Rdn::ImageUsage::Sampled });
		}
		m_HistorySize = size;
		m_HistoryValid = false;
	}

	void MenuBackdrop::CreateLightHistory(Rdn::Extent2D size)
	{
		if (m_LightHistory[0] && m_LightHistorySize == size)
			return;
		if (m_LightHistory[0])
		{
			m_Device.WaitIdle();
			for (std::unique_ptr<Rdn::GpuImage>& image : m_LightHistory)
				m_Allocator.ReleaseResource(image.get());
		}
		for (std::unique_ptr<Rdn::GpuImage>& image : m_LightHistory)
		{
			image = std::make_unique<Rdn::GpuImage>();
			m_Allocator.CreateGpuImage(image.get(), Rdn::GpuImageDesc{ .ImageSize = { size.Width, size.Height, 1 }, .Format = LightFormat, .UsageFlags = Rdn::ImageUsage::ColorAttachment | Rdn::ImageUsage::Sampled });
		}
		m_LightHistorySize = size;
		m_LightValid = false;
	}

	void MenuBackdrop::RenderVeil(Rdn::RenderGraph& graph, Rdn::Extent2D extent, float time)
	{
		m_Light = {};
		if (!m_Ready || extent.Width == 0 || extent.Height == 0)
			return;
		const Rdn::RGImage veil = graph.CreateImage("Pause veil", Rdn::RGImageDesc{ .Size = { std::max(extent.Width / 4u, 1u), std::max(extent.Height / 4u, 1u), 1 }, .Format = HdrFormat });
		const glm::vec4 constants(time, float(extent.Width) / float(extent.Height), m_Tier >= 2 ? 1.0f : 0.0f, 0.0f);
		graph.AddPass("Pause veil", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(veil, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
			},
			[this, constants](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindPipeline(m_Veil->GetHandle());
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Veil->GetLayout(), &constants, sizeof(constants));
				cmd.Draw(3, 1, 0, 0);
			});
		m_Light = veil;
	}

	void MenuBackdrop::Prebake(Rdn::RenderGraph&)
	{
	}

	void MenuBackdrop::Trigger(BackdropEvent event)
	{
		Event pending;
		if (event == BackdropEvent::Even)
			m_ForceWave = EvenWave;
		if (event >= BackdropEvent::Cube && event <= BackdropEvent::Vortex)
			pending.Figure = int(event) - int(BackdropEvent::Cube);
		else if (event >= BackdropEvent::Mandelbulb)
			pending.Statue = int(event) - int(BackdropEvent::Mandelbulb);
		m_Triggers.push_back(pending);
	}

	MenuBackdrop::Camera MenuBackdrop::MakeCamera(float aspect, bool rest) const
	{
		const float re = !rest && m_RiftTime >= 0.0f ? Smooth(0.0f, 1.0f, std::min((m_Clock - m_RiftTime) / 3.4f, 1.0f)) : 0.0f;
		const auto [yo, pitch0, dist0, shift, far] = rest ? IdleStation : m_Station;
		const glm::vec2 look = rest ? glm::vec2(0.6f, 0.5f) : m_MouseScreen;
		const float t = m_Clock;
		const float base = 0.6f + t * 0.012f;
		const float yaw = base + yo + (look.x - 0.6f) * 0.03f;
		const float pitch = pitch0 + (look.y - 0.5f) * 0.02f + re * (1.3f - pitch0);
		const float distance = std::lerp(dist0, 0.45f, re);
		const glm::vec3 up(0.0f, 1.0f, 0.0f);
		const glm::vec3 dir(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw));
		const glm::vec3 right0 = glm::normalize(glm::cross(-dir, up));
		const glm::vec3 back = glm::normalize(glm::vec3(-dir.x, 0.0f, -dir.z));
		const glm::vec3 target = !rest && m_RiftTime >= 0.0f ? glm::vec3(m_DiveFocus.x, 0.0f, m_DiveFocus.y) * PH : right0 * -shift + back * far;
		Camera camera;
		camera.Pos = target + dir * distance;
		camera.Fwd = glm::normalize(target - camera.Pos);
		camera.Right = glm::normalize(glm::cross(camera.Fwd, up));
		camera.Up = glm::cross(camera.Right, camera.Fwd);
		const float ty = std::tan(Fov * 0.5f);
		camera.Tan = glm::vec2(ty * aspect, ty);
		const float ly = base + yo * 0.5f + 0.35f * std::sin(t * 0.1f);
		const glm::vec3 lightBack(-std::sin(ly), 0.0f, -std::cos(ly));
		const glm::vec3 lightRight = glm::normalize(glm::cross(lightBack, up));
		const float fromBack = 3.14159265f - m_LightAzimuth;
		const glm::vec3 keyFlat = lightBack * std::cos(fromBack) + lightRight * std::sin(fromBack);
		camera.Light = keyFlat * std::cos(m_LightElevation) + glm::vec3(0.0f, std::sin(m_LightElevation), 0.0f);
		camera.Fill = glm::normalize(keyFlat * -0.78f + glm::vec3(0.0f, 0.6f, 0.0f));
		camera.Pool = glm::vec2(target.x + keyFlat.x * 0.32f, target.z + keyFlat.z * 0.32f);
		camera.Distance = distance;
		return camera;
	}

	std::optional<MenuBackdrop::Hit> MenuBackdrop::ScreenHit(const Camera& camera, glm::vec2 screen) const
	{
		const glm::vec2 n(screen.x * 2.0f - 1.0f, 1.0f - screen.y * 2.0f);
		const glm::vec3 rd = glm::normalize(camera.Fwd + camera.Right * (n.x * camera.Tan.x) + camera.Up * (n.y * camera.Tan.y));
		if (rd.y > -0.01f)
			return std::nullopt;
		const glm::vec3 p = camera.Pos + rd * (-camera.Pos.y / rd.y);
		return Hit{ glm::vec2(p.x, p.z) / PH, glm::dot(p - camera.Pos, camera.Fwd) };
	}

	void MenuBackdrop::Intro()
	{
		m_NeedSeed = true;
		m_SeedCount++;
		m_IntroTime = m_Clock;
		m_InOpening = true;
		m_Energy = 0.0f;
		m_Shape.Timer = 0.0f;
		m_Stat.Mode = 0;
		m_Shocks.clear();
	}

	void MenuBackdrop::AddShock(glm::vec2 at, float strength, float decay)
	{
		m_Shocks.push_back({ at, 0.0f, strength, decay });
		if (m_Shocks.size() > 4)
			m_Shocks.erase(m_Shocks.begin());
	}

	int MenuBackdrop::DrawFromBag(std::vector<int>& bag, std::span<const int> order, int& last)
	{
		if (bag.empty())
		{
			bag.assign(order.begin(), order.end());
			std::shuffle(bag.begin(), bag.end(), m_Rng);
			if (bag.size() > 1 && bag.back() == last)
				std::swap(bag.front(), bag.back());
		}
		last = bag.back();
		bag.pop_back();
		return last;
	}

	void MenuBackdrop::NextShape(const Event* force)
	{
		if (m_Shape.Phase != 0 || m_RiftTime >= 0.0f)
			return;
		m_InOpening = false;
		const bool busy = m_Fig.Target > 0.0f || m_Stat.Mode == 1;
		m_Shape.Structure = force ? true : busy || m_ForceWave >= 0 ? false : ++m_Shape.Count % 3 == 0;
		if (m_Shape.Structure)
		{
			if (force)
				m_Shape.Pending = *force;
			else if ((m_NextStatue = !m_NextStatue))
				m_Shape.Pending = Event{ -1, DrawFromBag(m_StatueBag, StatueOrder, m_LastStatue) };
			else
				m_Shape.Pending = Event{ DrawFromBag(m_FigureBag, FigureOrder, m_LastFigure), -1 };
		}
		else
		{
			m_Shape.Index = (m_Shape.Index + 1) % int(std::size(ShapeList));
			m_Shape.Target = ShapeList[m_Shape.Index];
		}
		m_Shape.Phase = 1;
		m_Shape.Start = m_Clock;
		m_Shape.Timer = 0.0f;
	}

	void MenuBackdrop::StepShape(float dt)
	{
		m_Surge = 0.0f;
		m_Gamma = 0.2f;
		m_LockRate = SimDt / 1.5f;
		m_PullK = PullK;
		m_Fig.K = std::lerp(m_Fig.K, m_Fig.Target, Damp(dt, 2.5f));
		if (m_Stat.Mode == 2 && m_Clock - m_Stat.Collapse > 5.5f)
			m_Stat.Mode = 0;
		const float hold = m_Fig.Target > 0.0f ? 1.2f : m_Stat.Mode == 1 ? 1.3f : 1.0f;
		if (m_Shape.Phase == 0)
		{
			m_Shape.Timer += dt;
			if (m_Shape.Timer > ShapeEvery * hold && m_Clock - m_IntroTime > 6.0f)
				NextShape(nullptr);
			return;
		}
		const float s = m_Clock - m_Shape.Start;
		if (m_Shape.Phase == 1)
		{
			m_Surge = Smooth(0.0f, 0.35f, s);
			m_Gamma = std::lerp(0.2f, 1.6f, Smooth(0.0f, 0.4f, s));
			m_LockRate = SimDt / 0.4f;
			if (s > 0.6f)
			{
				if (m_Shape.Structure && m_Shape.Pending.Figure >= 0)
				{
					m_Fig.Target = 1.0f;
					m_Fig.Kind = m_Shape.Pending.Figure;
					m_Fig.Start = m_Clock;
				}
				else if (m_Shape.Structure)
				{
					m_BakeKind = m_Shape.Pending.Statue;
					m_Stat.Mode = 1;
					m_Sounds |= BackdropSound::Rise;
					m_Stat.Start = m_Clock;
					m_Stat.Kind = m_Shape.Pending.Statue;
				}
				else
				{
					m_Om = m_Shape.Target;
					RollWave();
					m_Fig.Target = 0.0f;
					if (m_Stat.Mode == 1)
					{
						m_Stat.Mode = 2;
						m_Sounds |= BackdropSound::Fall;
						m_Stat.Collapse = m_Clock;
					}
				}
				m_Shape.Phase = 2;
			}
		}
		else
		{
			const float u = s - 0.6f;
			m_Surge = 1.0f - Smooth(0.0f, 0.7f, u);
			m_Gamma = std::lerp(1.6f, 0.2f, Smooth(0.3f, 2.6f, u));
			m_LockRate = SimDt / std::lerp(0.4f, 1.5f, Smooth(0.5f, 3.0f, u));
			m_PullK = std::lerp(3.5f, PullK, Smooth(0.8f, 3.4f, u));
			if (u > 3.4f)
				m_Shape.Phase = 0;
		}
	}

	void MenuBackdrop::RollOpening()
	{
		const float roll = std::uniform_real_distribution<float>(0.0f, 1.0f)(m_Rng);
		m_Palette = roll < 0.75f ? 0 : std::min(1 + int((roll - 0.75f) * 12.0f), 3);
		RDN_LOG("Menu sand palette {} (roll {:.3f})", m_Palette, roll);
		m_Shape.Index = int(m_Rng() % uint32_t(std::size(ShapeList)));
		m_Shape.Target = m_Om = ShapeList[m_Shape.Index];
		const int forced = std::exchange(m_ForceWave, -1);
		RollWave();
		m_ForceWave = forced;
		m_SinceEven = 0;
		m_SwirlAngle = std::uniform_real_distribution<float>(0.0f, 6.2831853f)(m_Rng);
		m_SeedSalt = uint32_t(m_Rng());
	}

	void MenuBackdrop::RollWave()
	{
		std::uniform_real_distribution<float> u(0.0f, 1.0f);
		if (m_ForceWave >= 0)
			m_WaveStyle = std::exchange(m_ForceWave, -1);
		else if (m_SinceEven >= EvenMinGap && u(m_Rng) < EvenChance)
			m_WaveStyle = EvenWave;
		else
			m_WaveStyle = DrawFromBag(m_WaveBag, WaveOrder, m_LastWave);
		m_SinceEven = m_WaveStyle == EvenWave ? 0 : m_SinceEven + 1;
		const bool symmetric = m_WaveStyle == 2 || m_WaveStyle == 4;
		m_WaveNoise = glm::vec3(u(m_Rng) * 40.0f, 1.8f + 1.8f * u(m_Rng), symmetric ? 0.08f + 0.1f * u(m_Rng) : 0.2f + 0.2f * u(m_Rng));
		m_WaveSpin = 0.0f;
		RDN_LOG("Menu wave style {} (noise {:.1f} {:.2f} {:.2f})", m_WaveStyle, m_WaveNoise.x, m_WaveNoise.y, m_WaveNoise.z);
	}

	void MenuBackdrop::SetSeed(uint32_t seed)
	{
		m_Rng.seed(seed);
		RollOpening();
	}

	void MenuBackdrop::Govern(float dt, bool throttled)
	{
		if (m_TierLocked)
			return;
		m_Governing = true;
		const float gpu = std::exchange(m_GpuMs, -1.0f);
		if (throttled)
			m_GovernHold = m_Clock + 3.0f;
		if (m_Clock < m_GovernHold || m_Clock - m_IntroTime < 1.5f)
		{
			m_GovernTime = 0.0f;
			m_GovernFrames = 0;
			m_GovernGpu = 0.0f;
			m_GovernGpuFrames = 0;
			return;
		}
		m_GovernTime += dt;
		m_GovernFrames++;
		if (gpu >= 0.0f)
		{
			m_GovernGpu += gpu;
			m_GovernGpuFrames++;
		}
		const bool timed = m_GovernGpuFrames > 0;
		if (m_GovernTime < (timed ? 0.25f : 2.5f))
			return;
		const float window = m_GovernTime;
		const float fps = float(m_GovernFrames) / m_GovernTime;
		const float gpuMs = timed ? m_GovernGpu / float(m_GovernGpuFrames) : -1.0f;
		m_GovernTime = 0.0f;
		m_GovernFrames = 0;
		m_GovernGpu = 0.0f;
		m_GovernGpuFrames = 0;
		if (!timed)
		{
			if (fps < 48.0f && m_Tier > 0 && m_Clock - m_IntroTime > 5.0f)
			{
				m_Tier--;
				RDN_LOG("Menu backdrop runs at {:.0f} fps, atmosphere lowered to tier {}", fps, m_Tier);
			}
			return;
		}
		constexpr float Budget = 1000.0f / 60.0f * 0.85f;
		constexpr float Step = 0.1f;
		const float minScale = std::min(MinScale, m_MaxScale);
		if (gpuMs > Budget)
		{
			m_UnderTime = 0.0f;
			if (m_Scale > minScale + 1e-3f)
			{
				const float wanted = m_Scale * std::sqrt(Budget * 0.9f / gpuMs);
				const float steps = std::ceil((m_MaxScale - wanted) / Step - 1e-3f);
				const float scale = std::max(std::min(m_MaxScale - steps * Step, m_Scale - Step), minScale);
				RDN_LOG("Menu backdrop needs {:.1f} ms of GPU work, rendering at {:.0f}% instead of {:.0f}%", gpuMs, scale * 100.0f, m_Scale * 100.0f);
				m_Scale = scale;
				m_GovernHold = m_Clock + 0.5f;
				m_OverTime = 0.0f;
			}
			else if ((m_OverTime += window) >= 2.5f && m_Tier > 0)
			{
				m_Tier--;
				m_OverTime = 0.0f;
				m_GovernHold = m_Clock + 0.5f;
				RDN_LOG("Menu backdrop still needs {:.1f} ms of GPU work at {:.0f}%, atmosphere lowered to tier {}", gpuMs, m_Scale * 100.0f, m_Tier);
			}
			return;
		}
		m_OverTime = 0.0f;
		if (m_Scale >= m_MaxScale - 1e-3f)
			return;
		const float up = std::min(m_Scale + Step, m_MaxScale);
		const float predicted = gpuMs * (up / m_Scale) * (up / m_Scale);
		m_UnderTime = predicted < Budget * 0.8f ? m_UnderTime + window : 0.0f;
		if (m_UnderTime >= 3.0f)
		{
			RDN_LOG("Menu backdrop has room ({:.1f} ms of GPU work), rendering at {:.0f}%", gpuMs, up * 100.0f);
			m_Scale = up;
			m_UnderTime = 0.0f;
			m_GovernHold = m_Clock + 0.5f;
		}
	}

	void MenuBackdrop::Update(float dt, const Camera& camera, const BackdropView& view, Rdn::Extent2D extent)
	{
		m_LastCamera = camera;
		Govern(dt, view.Throttled);
		const int station = view.Station >= 0 && view.Station < int(std::size(Stations)) ? view.Station : -1;
		const std::array<float, 5>& goal = station >= 0 ? Stations[station] : IdleStation;
		const glm::vec2 motion = station >= 0 ? Motions[station] : IdleMotion;
		constexpr float W = 1.4f;
		for (size_t k = 0; k < 5; k++)
		{
			m_StationVelocity[k] += ((goal[k] - m_Station[k]) * W * W - 2.0f * W * m_StationVelocity[k]) * dt;
			m_Station[k] += m_StationVelocity[k] * dt;
		}
		m_Swirl = std::lerp(m_Swirl, motion.x, Damp(dt, 0.6f));
		m_SwirlAngle += m_Swirl * dt;
		StepShape(dt);
		if (const std::optional<Hit> hit = m_Stat.Mode != 0 ? RestHit({ 0.6f, 0.66f }) : std::nullopt)
			m_Stat.Base = glm::vec3(hit->Plate.x * PH, 0.0f, hit->Plate.y * PH);
		if (const std::optional<Hit> hit = m_Fig.Target > 0.0f || m_Fig.K > 1e-3f ? RestHit({ 0.63f, 0.55f }) : std::nullopt)
			m_Fig.Centre = hit->Plate;
		const float t = m_Clock;
		const float introEnergy = Smooth(1.0f, 4.5f, t - m_IntroTime);
		m_Beat = 0.85f + 0.15f * std::exp(-std::fmod(t, 2.4f) * 2.2f);
		m_Opening = std::lerp(m_Opening, m_InOpening ? 1.0f : 0.0f, Damp(dt, 0.4f));
		m_Energy = std::lerp(m_Energy, motion.y * introEnergy, Damp(dt, 1.5f));
		const auto ring = [](float r, float angle, float amp) { return glm::vec4(r * std::cos(angle), r * std::sin(angle), amp, 0.0f); };
		const float sw = m_SwirlAngle, pi = 3.14159265f;
		m_WaveSpin += dt * 0.06f;
		m_Even = std::lerp(m_Even, m_WaveStyle == EvenWave ? 1.0f : 0.0f, Damp(dt, 0.6f));
		m_Sources.fill(glm::vec4(0.0f));
		const glm::vec4 centre(0.06f * std::sin(t * 0.007f), 0.06f * std::cos(t * 0.006f), 1.0f, 0.0f);
		switch (m_WaveStyle)
		{
		case 1:
			m_Sources[0] = centre;
			break;
		case 2:
			for (int i = 0; i < 3; i++)
				m_Sources[i] = ring(0.42f, sw + float(i) * 2.0943951f, 0.7f);
			break;
		case 3:
			m_Sources[0] = ring(0.45f, sw, 0.8f);
			m_Sources[1] = ring(0.45f, sw + pi, -0.8f);
			break;
		case 4:
			for (int i = 0; i < 4; i++)
				m_Sources[i] = ring(0.5f, sw + float(i) * pi * 0.5f, i % 2 ? -0.6f : 0.6f);
			break;
		case 5:
			m_Sources[0] = ring(0.32f, sw + m_WaveSpin, 0.8f);
			m_Sources[1] = ring(0.32f, sw + m_WaveSpin + pi, 0.8f);
			break;
		case 6:
			m_Sources[0] = ring(0.62f, sw, 1.0f);
			m_Sources[1] = ring(0.3f, sw + pi, 0.3f);
			break;
		default:
			m_Sources[0] = centre;
			for (int i = 1; i < 4; i++)
				m_Sources[i] = ring(0.55f, sw + float(i) * 2.1f + 0.3f * std::sin(t * 0.005f * float(i) + float(i)), 0.24f);
			break;
		}
		m_WaveSteps.clear();
		m_WaveDebt += dt * 60.0f * 20.0f;
		const int steps = std::min(int(m_WaveDebt / 2.0f) * 2, 30);
		m_WaveDebt = std::min(m_WaveDebt - float(steps), 2.0f);
		for (int s = 0; s < steps; s++)
		{
			m_Phase1 += double(BaseOm * m_Om * SimDt);
			m_Phase2 += double(BaseOm * m_Om * 1.5f * SimDt);
			m_WaveSteps.push_back(glm::vec4(float(std::sin(m_Phase1)), float(std::sin(m_Phase2)), float(std::cos(m_Phase1)), float(std::cos(m_Phase2))));
		}

		const std::optional<Hit> hit = ScreenHit(camera, m_MouseScreen);
		const std::optional<Hit> previous = ScreenHit(camera, m_PloughScreen);
		m_PloughScreen = m_MouseScreen;
		if (hit)
		{
			m_Plough = hit->Plate;
			glm::vec2 velocity(0.0f);
			if (previous)
				velocity = (hit->Plate - previous->Plate) / std::max(dt, 1e-3f);
			const float speed = glm::length(velocity);
			if (speed > 1.5f)
				velocity *= 1.5f / speed;
			m_PloughVelocity = glm::mix(m_PloughVelocity, velocity, Damp(dt, 12.0f));
		}
		const bool attract = view.Attract && hit && m_RiftTime < 0.0f;
		m_Attract = std::lerp(m_Attract, attract ? 1.0f : 0.0f, Damp(dt, attract ? 3.0f : 6.0f));
		m_AttractHold = attract ? m_AttractHold + dt : (m_Attract < 0.05f ? 0.0f : m_AttractHold);
		m_PloughStrength = std::lerp(m_PloughStrength, hit && m_MouseInside && m_Clock - m_LastMove < 0.2f ? 1.0f - m_Attract : 0.0f, Damp(dt, 10.0f));
		if (view.Click && hit && m_RiftTime < 0.0f)
		{
			AddShock(m_Plough, 0.55f, 3.2f);
			m_Sounds |= BackdropSound::Shock;
		}

		if (m_RiftTime >= 0.0f)
		{
			const float rt = m_Clock - m_RiftTime;
			m_Levitate = Smooth(0.3f, 2.0f, rt) * (1.0f - Smooth(3.6f, 3.9f, rt));
			m_Flare = Smooth(2.4f, 3.4f, rt) * (1.0f - Smooth(3.9f, 4.9f, rt));
			m_PullK *= 1.0f - Smooth(0.0f, 0.4f, rt) * (1.0f - Smooth(3.9f, 4.9f, rt));
			if (rt > 3.9f && rt - dt <= 3.9f)
				Intro();
			if (rt > 4.9f)
			{
				m_RiftTime = -1.0f;
				m_Flare = 0.0f;
				m_Levitate = 0.0f;
			}
		}
		for (Shock& shock : m_Shocks)
			shock.Age += std::min(dt, 1.0f / 30.0f);
		std::erase_if(m_Shocks, [](const Shock& shock) { return shock.Strength * std::exp(-shock.Age * shock.Decay) < 0.04f; });
		m_ShockData = {};
		for (size_t i = 0; i < m_Shocks.size(); i++)
		{
			const float age = m_Shocks[i].Age;
			m_ShockData[i] = glm::vec4(m_Shocks[i].At, ShockSpeed * age, m_Shocks[i].Strength * std::exp(-age * m_Shocks[i].Decay));
		}

		const bool rested = m_Clock - m_LastMove > 0.4f;
		if (hit && m_MouseInside)
		{
			if (rested)
				m_FocusTarget = hit->Depth;
		}
		else
			m_FocusTarget = camera.Distance;
		if (m_Stat.Mode == 1 && m_Clock - m_Stat.Start > 1.0f)
		{
			const glm::vec2 heights = StatueHeights[m_Stat.Kind];
			const float y = 0.5f * (heights.x + heights.y) * StatueScale;
			m_FocusTarget = glm::dot(glm::vec3(m_Stat.Base.x, y, m_Stat.Base.z) - camera.Pos, camera.Fwd);
		}
		m_FocusZ = std::lerp(m_FocusZ, m_FocusTarget, Damp(dt, 1.4f));

		m_RectCount = 0;
		if (m_RiftTime < 0.0f && m_Dive <= 0.0f)
		{
			const glm::vec2 scale = glm::vec2(view.UiScale) / glm::vec2(float(extent.Width), float(extent.Height));
			for (const BackdropAvoid& avoid : view.Avoid)
			{
				if (m_RectCount >= m_Rects.size())
					break;
				const glm::vec2 low = glm::vec2(avoid.Rect.X, avoid.Rect.Y) * scale;
				const glm::vec2 high = glm::vec2(avoid.Rect.X + avoid.Rect.W, avoid.Rect.Y + avoid.Rect.H) * scale;
				m_Rects[m_RectCount] = glm::vec4(low.x, 1.0f - high.y, high.x, 1.0f - low.y);
				m_Pads[m_RectCount] = avoid.Pad;
				m_RectCount++;
			}
		}
		m_GlowK = m_Beat * (0.6f + 0.4f * m_Energy) * (1.0f + 0.4f * m_Levitate);
	}

	bool MenuBackdrop::Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex, const BackdropView& view)
	{
		m_Light = {};
		if (!m_Ready || extent.Width == 0 || extent.Height == 0)
			return false;
		const bool resumed = view.Entered && m_LastTime >= 0.0f && view.Time - m_LastTime > 1.0f;
		const float dt = m_LastTime < 0.0f ? 1.0f / 60.0f : std::clamp(view.Time - m_LastTime, 0.0f, 0.1f);
		m_LastTime = view.Time;
		m_Clock += dt;
		if (resumed || m_SeedCount == 0)
		{
			m_LightValid = false;
			Intro();
			m_RiftTime = -1.0f;
			m_Flare = 0.0f;
			m_Levitate = 0.0f;
			m_Shape.Phase = 0;
		}

		const bool mouseValid = view.Mouse.x > -1e3f;
		if (mouseValid)
		{
			if (view.MouseFree && m_MouseRaw.x > -1e3f && glm::length(view.Mouse - m_MouseRaw) > 0.5f)
				m_LastMove = m_Clock;
			m_MouseScreen = view.Mouse * view.UiScale / glm::vec2(float(extent.Width), float(extent.Height));
		}
		m_MouseRaw = view.Mouse;
		m_MouseInside = mouseValid && view.MouseFree;
		if (view.Dive > 0.0f && m_Dive <= 0.0f && m_RiftTime < 0.0f)
		{
			const std::optional<Hit> centre = ScreenHit(MakeCamera(float(extent.Width) / float(extent.Height)), { 0.5f, 0.5f });
			m_RiftTime = m_Clock - view.Dive;
			m_Shape.Phase = 0;
			m_DiveFocus = centre && glm::length(centre->Plate) < 0.8f ? centre->Plate : glm::vec2(0.0f);
			AddShock(m_DiveFocus, 1.6f, 0.45f);
		}
		else if (view.Dive <= 0.0f && m_Dive > 0.0f)
		{
			m_RiftTime = -1.0f;
			m_Flare = 0.0f;
			m_Levitate = 0.0f;
		}
		m_Dive = view.Dive;
		if (view.Pulse)
			NextShape(nullptr);
		if (!m_Triggers.empty() && m_Shape.Phase == 0 && m_RiftTime < 0.0f)
		{
			const Event event = m_Triggers.front();
			m_Triggers.erase(m_Triggers.begin());
			NextShape(event.Figure < 0 && event.Statue < 0 ? nullptr : &event);
		}

		const Rdn::Extent2D size{ std::max(uint32_t(float(extent.Width) * m_Scale), 16u), std::max(uint32_t(float(extent.Height) * m_Scale), 16u) };
		const Rdn::Extent2D half{ std::max(size.Width / 2u, 1u), std::max(size.Height / 2u, 1u) };
		CreateHistory(half);
		const float aspect = float(size.Width) / float(size.Height);
		m_Aspect = aspect;
		const Camera camera = MakeCamera(aspect);
		Update(dt, camera, view, extent);

		const uint32_t grainCount = m_GrainWidth * m_GrainWidth;
		const glm::vec3 lightRight = glm::normalize(glm::cross(camera.Light, glm::vec3(0.0f, 1.0f, 0.0f)));
		const glm::vec3 lightUp = glm::cross(lightRight, camera.Light);
		constexpr float Reach = 1.62f;
		const glm::vec3 lightExtent(Reach,
			Reach * std::hypot(lightUp.x, lightUp.z) + 0.15f * std::abs(lightUp.y) + 0.02f,
			Reach * std::hypot(camera.Light.x, camera.Light.z) + 0.15f * std::abs(camera.Light.y) + 0.05f);
		const float shadowPixels = std::sqrt(float(ShadowSize.Width) / (2.0f * lightExtent.x) * float(ShadowSize.Height) / (2.0f * lightExtent.y));
		const float sc = float(size.Height) / 900.0f;
		const float lightK = 7.5f * Smooth(0.0f, 1.6f, m_Clock - m_IntroTime);
		const float pixelFocal = float(size.Height) / (2.0f * std::tan(Fov * 0.5f));
		const Camera& previous = m_HistoryValid ? m_PreviousCamera : camera;
		const bool statueEvent = m_Shape.Structure && m_Shape.Pending.Statue >= 0;
		const glm::vec2 statueHeights = StatueHeights[std::clamp(m_Stat.Kind, 0, int(std::size(StatueHeights)) - 1)];
		const float statueAge = m_Clock - m_Stat.Start;
		const float backHeight = m_Stat.Mode == 1 ? (statueAge - 3.0f) / StatueBuild : 1.0f - (m_Clock - m_Stat.Collapse) / 1.6f - 0.15f;
		const bool statueVisible = m_Stat.Mode != 0 && backHeight > 0.0f;
		const float causticK = statueVisible ? Smooth(2.0f, 3.0f + StatueBuild, statueAge) * (m_Stat.Mode == 2 ? 1.0f - Smooth(0.0f, 1.2f, m_Clock - m_Stat.Collapse) : 1.0f) : 0.0f;
		const float figureK = m_Fig.K > 0.002f ? m_Fig.K : 0.0f;
		const bool mirrorOn = m_Tier >= 2 && m_Stat.Mode != 0;
		const float mirrorK = m_Stat.Mode == 2 ? 1.0f - Smooth(2.0f, 4.5f, m_Clock - m_Stat.Collapse) : 1.0f;
		m_FrameCount++;

		Frame frame{};
		frame.CamPos = glm::vec4(camera.Pos, m_Clock);
		frame.CamRight = glm::vec4(camera.Right, camera.Tan.x);
		frame.CamUp = glm::vec4(camera.Up, camera.Tan.y);
		frame.CamFwd = glm::vec4(camera.Fwd, aspect);
		frame.PrevPos = glm::vec4(previous.Pos, m_HistoryValid ? 1.0f : 0.0f);
		frame.PrevRight = glm::vec4(previous.Right, previous.Tan.x);
		frame.PrevUp = glm::vec4(previous.Up, previous.Tan.y);
		frame.PrevFwd = glm::vec4(previous.Fwd, pixelFocal);
		frame.LightDir = glm::vec4(camera.Light, 0.8f * m_GlowK);
		frame.LightCol = glm::vec4(lightK, lightK * 0.83f, lightK * 0.64f, 1.0f);
		frame.FillDir = glm::vec4(camera.Fill, Near);
		frame.FillCol = glm::vec4(0.47f, 0.5f, 0.57f, Far);
		frame.Pool = glm::vec4(camera.Pool, HMax, 0.175f * (1024.0f * 1024.0f) / float(grainCount));
		const bool shadowOn = m_Tier >= 1 && (!m_Lite || statueVisible);
		frame.Lr = glm::vec4(lightRight, shadowOn ? 1.0f : 0.0f);
		frame.Lu = glm::vec4(lightUp, m_Tier >= 2 ? 0.5f : 0.0f);
		frame.LExt = glm::vec4(lightExtent, 20.0f);
		frame.Dof = glm::vec4(m_FocusZ, 26.0f * sc, 18.0f * sc, 0.1f);
		frame.Post = glm::vec4(m_Flare, std::fmod(float(m_FrameCount) * 0.618034f, 1.0f), 1.0f, 0.9f);
		frame.Dust = glm::vec4(camera.Pos + camera.Fwd * camera.Distance, 0.035f);
		frame.Grains = glm::vec4(float(m_GrainWidth), float(grainCount), shadowPixels, float(m_Palette));
		frame.Grains2 = glm::vec4(m_GrainRadius, m_Lite ? 1.0f : 0.0f, 0.0f, 0.0f);
		frame.Sim0 = glm::vec4(std::min(dt, 1.0f / 30.0f), m_Energy * m_Beat, m_Levitate, m_Surge * (statueEvent ? 0.3f : 1.0f) * 0.7f);
		frame.Sim1 = glm::vec4(0.5f, 0.75f, figureK, m_PullK);
		frame.Sim2 = glm::vec4(2.0f, 0.6f, 0.0006f, 0.75f);
		frame.Sim3 = glm::vec4(0.2f, ShockSpeed, float(m_FrameCount), float(m_RectCount));
		frame.Mouse = glm::vec4(m_Plough, m_PloughStrength, 0.04f);
		frame.MouseVel = glm::vec4(m_PloughVelocity, m_Opening, m_Polish ? 1.0f : 0.0f);
		for (int i = 0; i < 4; i++)
			frame.Shock[i] = m_ShockData[i];
		for (uint32_t i = 0; i < m_RectCount; i++)
		{
			frame.Rects[i] = m_Rects[i];
			frame.Pads[i / 4][i % 4] = m_Pads[i];
		}
		frame.Stat0 = glm::vec4(float(m_Stat.Mode), statueAge, m_Stat.Mode == 2 ? m_Clock - m_Stat.Collapse : 0.0f, StatueBuild);
		frame.Stat1 = glm::vec4(m_Stat.Base, StatueScale);
		frame.Stat2 = glm::vec4(0.5f + 0.1f * statueAge, 256.0f, float(m_Stat.Kind), backHeight);
		frame.Stat3 = glm::vec4(statueHeights, Smooth(0.6f, 4.5f, m_Clock - m_IntroTime), causticK);
		frame.Fig0 = glm::vec4(float(m_Fig.Kind), m_Fig.Centre, FigureScale);
		frame.Fig1 = glm::vec4(mirrorOn ? mirrorK : 0.0f, 1.0f, m_Clock - m_Fig.Start, 0.018f);
		for (int i = 0; i < 4; i++)
			frame.Src[i] = m_Sources[i];
		frame.Wave = glm::vec4(m_Gamma, 400.0f, m_LockRate, SimDt);
		frame.Attract = glm::vec4(m_Plough, m_Attract, 0.025f + 0.04f * Smooth(0.0f, 6.0f, m_AttractHold));
		frame.Wave2 = glm::vec4(m_WaveNoise, m_Even);
		const float heightK = m_ResetHeight ? 1.0f : 1.0f - std::pow(0.8f, dt * 60.0f);
		m_ResetHeight = false;
		m_FrameBuffer->Write(frameIndex, &frame, sizeof(frame));
		const Rdn::BufferWrite frameWrite(0, Rdn::DescriptorType::StorageBuffer, m_FrameBuffer->GetHandle(), m_FrameBuffer->GetOffset(frameIndex), sizeof(Frame));
		Frame mirror = frame;
		const glm::vec3 flip(1.0f, -1.0f, 1.0f);
		mirror.CamPos = glm::vec4(camera.Pos * flip, m_Clock);
		mirror.CamRight = glm::vec4(camera.Right * flip, camera.Tan.x);
		mirror.CamUp = glm::vec4(camera.Up * flip, camera.Tan.y);
		mirror.CamFwd = glm::vec4(camera.Fwd * flip, aspect);
		m_MirrorFrame->Write(frameIndex, &mirror, sizeof(mirror));
		const Rdn::BufferWrite mirrorWrite(0, Rdn::DescriptorType::StorageBuffer, m_MirrorFrame->GetHandle(), m_MirrorFrame->GetOffset(frameIndex), sizeof(Frame));

		const Rdn::RGBuffer grains = graph.ImportBuffer("Table grains", m_Grains.get());
		const Rdn::RGBuffer draws = graph.ImportBuffer("Table grain draws", m_Draws.get());
		const Rdn::RGBuffer orient = graph.ImportBuffer("Table grain orientation", m_Orient.get());
		const Rdn::RGBuffer visible = graph.ImportBuffer("Table visible grains", m_Visible.get());
		const Rdn::RGBuffer drawArgs = graph.ImportBuffer("Table grain draw args", m_DrawArgs.get());
		const Rdn::RGBuffer wave = graph.ImportBuffer("Table wave", m_WaveState.get());
		const Rdn::RGBuffer globals = graph.ImportBuffer("Table globals", m_Globals.get());
		const Rdn::RGBuffer splats = graph.ImportBuffer("Table splats", m_Splats.get());
		const Rdn::RGBuffer blur = graph.ImportBuffer("Table blur", m_Blur.get());
		const Rdn::RGBuffer statue = graph.ImportBuffer("Table statue", m_Statue.get());
		const Rdn::RGBuffer caustic = graph.ImportBuffer("Table caustic", m_Caustic.get());
		const Rdn::RGImage amp = graph.ImportImage("Table amplitude", m_AmpImage.get());
		const Rdn::RGImage figure = graph.ImportImage("Table figure", m_FigureImage.get());
		const Rdn::RGImage height0 = graph.ImportImage("Table height", m_Height[0].get());
		const Rdn::RGImage height1 = graph.ImportImage("Table height half", m_Height[1].get());
		const Rdn::RGImage height4 = graph.ImportImage("Table height coarse", m_Height[2].get());
		const Rdn::RGImage history = graph.ImportImage("Table history", m_History[m_HistoryIndex].get());
		const Rdn::RGImage historyPrevious = graph.ImportImage("Table history previous", m_History[1 - m_HistoryIndex].get());
		m_HistoryIndex = 1 - m_HistoryIndex;

		const auto heightWrites = [=, this](Rdn::DescriptorWrite& writes, const Rdn::PassContext& context)
		{
			writes.AddWrite(Rdn::ImageWrite(1, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(height0), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_Linear->GetHandle()))
				.AddWrite(Rdn::ImageWrite(2, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(height1), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_Linear->GetHandle()))
				.AddWrite(Rdn::ImageWrite(3, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(height4), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_Linear->GetHandle()));
		};
		const auto useHeights = [=](Rdn::PassBuilder& builder)
		{
			builder.UseImage(height0, Rdn::RGImageUsage::Sampled);
			builder.UseImage(height1, Rdn::RGImageUsage::Sampled);
			builder.UseImage(height4, Rdn::RGImageUsage::Sampled);
		};
		const auto sampled = [this](uint32_t binding, const Rdn::PassContext& context, Rdn::RGImage image, bool nearest = false)
		{
			return Rdn::ImageWrite(binding, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(image), Rdn::ImageLayout::ShaderReadOnlyOptimal, (nearest ? m_Nearest : m_Linear)->GetHandle());
		};

		if (m_NeedSeed)
		{
			m_NeedSeed = false;
			const bool first = m_SeedCount == 1;
			if (first)
			{
				graph.AddPass("Table clear", Rdn::PassType::Transfer,
					[&](Rdn::PassBuilder& builder)
					{
						builder.UseBuffer(wave, Rdn::RGBufferUsage::TransferDst);
						builder.UseBuffer(splats, Rdn::RGBufferUsage::TransferDst);
						builder.UseBuffer(orient, Rdn::RGBufferUsage::TransferDst);
						for (Rdn::RGImage image : { height0, height1, height4, figure })
							builder.UseImage(image, Rdn::RGImageUsage::TransferDst);
						builder.NeverCull();
					},
					[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
					{
						cmd.FillBuffer(m_WaveState->GetHandle(), 0u);
						cmd.FillBuffer(m_Splats->GetHandle(), 0u);
						cmd.FillBuffer(m_Orient->GetHandle(), 0u);
						for (Rdn::RGImage image : { height0, height1, height4, figure })
							cmd.ClearColorImage(context.GetImage(image), { 0.0f, 0.0f, 0.0f, 0.0f }, Rdn::ImageLayout::TransferDstOptimal);
					});
			}
			const uint32_t seed = m_SeedCount * 2654435761u + 977u + m_SeedSalt;
			graph.AddPass("Table seed", Rdn::PassType::Compute,
				[&](Rdn::PassBuilder& builder)
				{
					builder.UseBuffer(grains, Rdn::RGBufferUsage::StorageWrite);
					builder.NeverCull();
				},
				[this, frameWrite, seed, grainCount](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
				{
					const uint32_t constants[2] = { seed, grainCount };
					cmd.BindComputePipeline(m_Seed->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Seed->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(6, *m_Grains)));
					cmd.PushConstants(Rdn::ShaderStage::Compute, m_Seed->GetLayout(), constants, sizeof(constants));
					cmd.DispatchThreads(m_Seed, grainCount);
				});
		}

		if (m_BakeKind >= 0 && m_BakeKind != m_BakedKind)
		{
			const int kind = m_BakeKind;
			m_BakedKind = kind;
			graph.AddPass("Table statue bake", Rdn::PassType::Compute,
				[&](Rdn::PassBuilder& builder)
				{
					builder.UseBuffer(statue, Rdn::RGBufferUsage::StorageWrite);
					builder.NeverCull();
				},
				[this, frameWrite, kind](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
				{
					struct { int Kind; float Ymin; float Ymax; } constants{ kind, StatueHeights[kind].x, StatueHeights[kind].y };
					cmd.BindComputePipeline(m_StatueBake->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_StatueBake->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(7, *m_Statue)));
					cmd.PushConstants(Rdn::ShaderStage::Compute, m_StatueBake->GetLayout(), &constants, sizeof(constants));
					cmd.DispatchThreads(m_StatueBake, 1024, 256);
				});
		}

		std::vector<glm::vec4> steps = m_WaveSteps;
		graph.AddPass("Table wave", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(wave, Rdn::RGBufferUsage::StorageReadWrite);
				builder.NeverCull();
			},
			[this, frameWrite, steps](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindComputePipeline(m_Wave->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Wave->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(7, *m_WaveState)));
				const Rdn::GlobalBarrier barrier{ Rdn::PipelineStage::ComputeShader, Rdn::PipelineStage::ComputeShader, Rdn::AccessMask::ShaderWrite, Rdn::AccessMask::ShaderRead | Rdn::AccessMask::ShaderWrite };
				for (size_t i = 0; i < steps.size(); i++)
				{
					const WaveStep step{ steps[i].x, steps[i].y, steps[i].z, steps[i].w, uint32_t(i & 1) };
					if (i > 0)
						cmd.Barrier(barrier);
					cmd.PushConstants(Rdn::ShaderStage::Compute, m_Wave->GetLayout(), &step, sizeof(step));
					cmd.DispatchThreads(m_Wave, 256, 256);
				}
			});
		graph.AddPass("Table amplitude", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(wave, Rdn::RGBufferUsage::StorageRead);
				builder.UseImage(amp, Rdn::RGImageUsage::StorageWrite);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				cmd.BindComputePipeline(m_Amp->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Amp->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(Storage(7, *m_WaveState)).AddWrite(StorageImage(8, context, amp)));
				cmd.DispatchThreads(m_Amp, 64, 64);
			});
		graph.AddPass("Table amplitude norm", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseImage(amp, Rdn::RGImageUsage::StorageRead);
				builder.UseBuffer(globals, Rdn::RGBufferUsage::StorageWrite);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				cmd.BindComputePipeline(m_Norm->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Norm->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(StorageImage(8, context, amp)).AddWrite(Storage(9, *m_Globals)));
				cmd.DispatchThreads(m_Norm, 256);
			});
		if (figureK > 0.0f)
		{
			graph.AddPass("Table figure", Rdn::PassType::Compute,
				[&](Rdn::PassBuilder& builder)
				{
					builder.UseImage(figure, Rdn::RGImageUsage::StorageWrite);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					cmd.BindComputePipeline(m_Figure->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Figure->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(StorageImage(7, context, figure)));
					cmd.DispatchThreads(m_Figure, 256, 256);
				});
		}
		graph.AddPass("Table sim", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(grains, Rdn::RGBufferUsage::StorageReadWrite);
				builder.UseBuffer(statue, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(globals, Rdn::RGBufferUsage::StorageRead);
				builder.UseImage(amp, Rdn::RGImageUsage::Sampled);
				builder.UseImage(figure, Rdn::RGImageUsage::Sampled);
				useHeights(builder);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				Rdn::DescriptorWrite writes;
				writes.AddWrite(frameWrite).AddWrite(Storage(5, *m_Statue)).AddWrite(Storage(6, *m_Grains)).AddWrite(sampled(8, context, amp)).AddWrite(Storage(9, *m_Globals)).AddWrite(sampled(10, context, figure));
				heightWrites(writes, context);
				cmd.BindComputePipeline(m_Sim->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Sim->GetLayout(), 0, writes);
				cmd.DispatchThreads(m_Sim, grainCount);
			});
		graph.AddPass("Table splat", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(grains, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(splats, Rdn::RGBufferUsage::StorageReadWrite);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindComputePipeline(m_Splat->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Splat->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(6, *m_Grains)).AddWrite(Storage(7, *m_Splats)));
				cmd.DispatchThreads(m_Splat, grainCount);
			});
		graph.AddPass("Table blur x", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(splats, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(blur, Rdn::RGBufferUsage::StorageWrite);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindComputePipeline(m_BlurX->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_BlurX->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(Storage(7, *m_Splats)).AddWrite(Storage(8, *m_Blur)));
				cmd.DispatchThreads(m_BlurX, Hres, Hres);
			});
		graph.AddPass("Table blur y", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(splats, Rdn::RGBufferUsage::StorageWrite);
				builder.UseBuffer(blur, Rdn::RGBufferUsage::StorageRead);
				builder.UseImage(height0, Rdn::RGImageUsage::StorageReadWrite);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				cmd.BindComputePipeline(m_BlurY->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_BlurY->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(Storage(7, *m_Splats)).AddWrite(Storage(8, *m_Blur)).AddWrite(StorageImage(9, context, height0)));
				cmd.PushConstants(Rdn::ShaderStage::Compute, m_BlurY->GetLayout(), &heightK, sizeof(heightK));
				cmd.DispatchThreads(m_BlurY, Hres, Hres);
			});
		const auto downPass = [&](const char* name, Rdn::RGImage source, Rdn::RGImage destination, int factor, uint32_t extentOut)
		{
			graph.AddPass(name, Rdn::PassType::Compute,
				[&](Rdn::PassBuilder& builder)
				{
					builder.UseImage(source, Rdn::RGImageUsage::StorageRead);
					builder.UseImage(destination, Rdn::RGImageUsage::StorageWrite);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					cmd.BindComputePipeline(m_Down->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_Down->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(StorageImage(7, context, source)).AddWrite(StorageImage(8, context, destination)));
					cmd.PushConstants(Rdn::ShaderStage::Compute, m_Down->GetLayout(), &factor, sizeof(factor));
					cmd.DispatchThreads(m_Down, extentOut, extentOut);
				});
		};
		downPass("Table height half", height0, height1, 2, Hres / 2);
		downPass("Table height coarse", height1, height4, 8, Hres / 16);

		Rdn::RGImage shadow = height4;
		bool nearestShadow = false;
		if (shadowOn)
		{
			shadow = graph.CreateImage("Table shadow", Rdn::RGImageDesc{ .Size = { ShadowSize.Width, ShadowSize.Height, 1 }, .Format = DepthFormat });
			nearestShadow = true;
			graph.AddPass("Table shadow", Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.SetDepthAttachment(shadow, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store, 1.0f);
					builder.UseBuffer(grains, Rdn::RGBufferUsage::StorageRead);
					builder.UseBuffer(statue, Rdn::RGBufferUsage::StorageRead);
					useHeights(builder);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					Rdn::DescriptorWrite writes;
					writes.AddWrite(frameWrite).AddWrite(Storage(5, *m_Statue)).AddWrite(Storage(6, *m_Grains));
					heightWrites(writes, context);
					if (!m_Lite)
					{
						cmd.BindPipeline(m_Shadow->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Shadow->GetLayout(), 0, writes);
						cmd.Draw(6, grainCount, 0, 0);
					}
					if (statueVisible)
					{
						cmd.BindPipeline(m_StatueShadow->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_StatueShadow->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite));
						cmd.Draw(6, 1, 0, 0);
					}
				});
		}
		const auto shadowWrite = [=, this](const Rdn::PassContext& context)
		{
			return Rdn::ImageWrite(4, Rdn::DescriptorType::CombinedImageSampler, context.GetImageView(shadow), Rdn::ImageLayout::ShaderReadOnlyOptimal, (nearestShadow ? m_Nearest : m_Linear)->GetHandle());
		};
		if (m_Palette != 0)
		{
			graph.AddPass("Table caustic clear", Rdn::PassType::Transfer,
				[&](Rdn::PassBuilder& builder)
				{
					builder.UseBuffer(caustic, Rdn::RGBufferUsage::TransferDst);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
				{
					cmd.FillBuffer(m_Caustic->GetHandle(), 0u);
				});
			if (statueVisible)
				graph.AddPass("Table caustic", Rdn::PassType::Compute,
					[&](Rdn::PassBuilder& builder)
					{
						builder.UseBuffer(draws, Rdn::RGBufferUsage::StorageRead);
						builder.UseBuffer(caustic, Rdn::RGBufferUsage::StorageReadWrite);
					},
					[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
					{
						cmd.BindComputePipeline(m_CausticPass->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_CausticPass->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(7, *m_Draws)).AddWrite(Storage(8, *m_Caustic)));
						cmd.DispatchThreads(m_CausticPass, std::min(grainCount, StatueSlots));
					});
		}
		graph.AddPass("Table draw reset", Rdn::PassType::Transfer,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(drawArgs, Rdn::RGBufferUsage::TransferDst);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				constexpr uint64_t Stride = sizeof(Rdn::DrawIndirectCommand);
				for (uint64_t i = 0; i < 2; i++)
				{
					cmd.FillBuffer(m_DrawArgs->GetHandle(), 6u, i * Stride, 4);
					cmd.FillBuffer(m_DrawArgs->GetHandle(), 0u, i * Stride + 4, Stride - 4);
				}
			});
		graph.AddPass("Table grain prep", Rdn::PassType::Compute,
			[&](Rdn::PassBuilder& builder)
			{
				builder.UseBuffer(grains, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(draws, Rdn::RGBufferUsage::StorageReadWrite);
				builder.UseBuffer(orient, Rdn::RGBufferUsage::StorageReadWrite);
				builder.UseBuffer(visible, Rdn::RGBufferUsage::StorageWrite);
				builder.UseBuffer(drawArgs, Rdn::RGBufferUsage::StorageReadWrite);
				builder.UseBuffer(statue, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(caustic, Rdn::RGBufferUsage::StorageRead);
				useHeights(builder);
				if (shadow.Index != height4.Index)
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				Rdn::DescriptorWrite writes;
				writes.AddWrite(frameWrite).AddWrite(shadowWrite(context)).AddWrite(Storage(5, *m_Statue)).AddWrite(Storage(6, *m_Grains)).AddWrite(Storage(7, *m_Draws)).AddWrite(Storage(8, *m_Caustic)).AddWrite(Storage(9, *m_Orient)).AddWrite(Storage(10, *m_Visible)).AddWrite(Storage(11, *m_DrawArgs));
				heightWrites(writes, context);
				cmd.BindComputePipeline(m_GrainPrep->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Compute, m_GrainPrep->GetLayout(), 0, writes);
				cmd.DispatchThreads(m_GrainPrep, grainCount);
			});

		const Rdn::RGImageDesc full{ .Size = { size.Width, size.Height, 1 }, .Format = HdrFormat };
		const Rdn::RGImage raw = graph.CreateImage("Table scene", full);
		const Rdn::RGImage depth = graph.CreateImage("Table depth", Rdn::RGImageDesc{ .Size = { size.Width, size.Height, 1 }, .Format = DepthFormat });
		graph.AddPass("Table plate", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(raw, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
				builder.SetDepthAttachment(depth, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store, 1.0f);
				useHeights(builder);
				builder.UseBuffer(caustic, Rdn::RGBufferUsage::StorageRead);
				if (shadow.Index != height4.Index)
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				Rdn::DescriptorWrite writes;
				writes.AddWrite(frameWrite).AddWrite(shadowWrite(context)).AddWrite(Storage(8, *m_Caustic));
				heightWrites(writes, context);
				cmd.BindPipeline(m_Plate->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Plate->GetLayout(), 0, writes);
				cmd.Draw(3, 1, 0, 0);
			});
		if (statueVisible)
		{
			graph.AddPass("Table statue", Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.AddColorAttachment(raw, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
					builder.SetDepthAttachment(depth, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					cmd.BindPipeline(m_StatueBack->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_StatueBack->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(shadowWrite(context)));
					cmd.Draw(3, 1, 0, 0);
				});
		}
		graph.AddPass("Table grains", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(raw, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
				builder.SetDepthAttachment(depth, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::DontCare);
				builder.UseBuffer(orient, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(draws, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(visible, Rdn::RGBufferUsage::StorageRead);
				builder.UseBuffer(drawArgs, Rdn::RGBufferUsage::Indirect);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindPipeline(m_Grain->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Grain->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(Storage(7, *m_Draws)).AddWrite(Storage(9, *m_Orient)).AddWrite(Storage(10, *m_Visible)));
				cmd.DrawIndirect(m_DrawArgs->GetHandle(), 0);
			});
		Rdn::RGImage mirrorImage = raw;
		if (mirrorOn)
		{
			mirrorImage = graph.CreateImage("Table mirror", Rdn::RGImageDesc{ .Size = { size.Width, size.Height, 1 }, .Format = HdrFormat });
			const Rdn::RGImage mirrorDepth = graph.CreateImage("Table mirror depth", Rdn::RGImageDesc{ .Size = { size.Width, size.Height, 1 }, .Format = DepthFormat });
			graph.AddPass("Table mirror", Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.AddColorAttachment(mirrorImage, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::Store, { 0.0f, 0.0f, 0.0f, 0.0f });
					builder.SetDepthAttachment(mirrorDepth, Rdn::AttachmentLoadOp::Clear, Rdn::AttachmentStoreOp::DontCare, 1.0f);
					builder.UseBuffer(orient, Rdn::RGBufferUsage::StorageRead);
					builder.UseBuffer(draws, Rdn::RGBufferUsage::StorageRead);
					builder.UseBuffer(visible, Rdn::RGBufferUsage::StorageRead);
					builder.UseBuffer(drawArgs, Rdn::RGBufferUsage::Indirect);
					if (statueVisible)
						builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					if (statueVisible)
					{
						cmd.BindPipeline(m_StatueBack->GetHandle());
						cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_StatueBack->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(mirrorWrite).AddWrite(shadowWrite(context)));
						cmd.Draw(3, 1, 0, 0);
					}
					cmd.BindPipeline(m_Grain->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Grain->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(mirrorWrite).AddWrite(Storage(7, *m_Draws)).AddWrite(Storage(9, *m_Orient)).AddWrite(Storage(10, *m_Visible)));
					cmd.DrawIndirect(m_DrawArgs->GetHandle(), sizeof(Rdn::DrawIndirectCommand));
				});
		}
		const Rdn::RGImage scene = graph.CreateImage("Table reflected", full);
		graph.AddPass("Table reflect", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(scene, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
				builder.UseImage(raw, Rdn::RGImageUsage::Sampled);
				if (mirrorOn)
					builder.UseImage(mirrorImage, Rdn::RGImageUsage::Sampled);
				useHeights(builder);
				if (shadow.Index != height4.Index)
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
			},
			[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				Rdn::DescriptorWrite writes;
				writes.AddWrite(frameWrite).AddWrite(shadowWrite(context)).AddWrite(sampled(7, context, raw, true)).AddWrite(sampled(8, context, mirrorImage));
				heightWrites(writes, context);
				cmd.BindPipeline(m_Reflect->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Reflect->GetLayout(), 0, writes);
				cmd.Draw(3, 1, 0, 0);
			});

		const auto screenPass =[&](const char* name, Rdn::Pipeline* pipeline, Rdn::RGImage output, std::vector<std::pair<uint32_t, Rdn::RGImage>> inputs, bool usesFrame = true)
		{
			graph.AddPass(name, Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.AddColorAttachment(output, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
					for (const auto& [binding, image] : inputs)
						builder.UseImage(image, Rdn::RGImageUsage::Sampled);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					Rdn::DescriptorWrite writes;
					if (usesFrame)
						writes.AddWrite(frameWrite);
					for (const auto& [binding, image] : inputs)
						writes.AddWrite(sampled(binding, context, image));
					cmd.BindPipeline(pipeline->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, pipeline->GetLayout(), 0, writes);
					cmd.Draw(3, 1, 0, 0);
				});
		};
		const Rdn::RGImageDesc halfDesc{ .Size = { half.Width, half.Height, 1 }, .Format = HdrFormat };
		const Rdn::RGImage dofA = graph.CreateImage("Table dof prep", halfDesc);
		const Rdn::RGImage dofB = graph.CreateImage("Table dof gather", halfDesc);
		const Rdn::RGImage composed = graph.CreateImage("Table dof", full);
		screenPass("Table dof prep", m_DofPrep, dofA, { { 1, scene } });
		screenPass("Table dof gather", m_DofGather, dofB, { { 1, dofA } });
		screenPass("Table dof history", m_Taa, history, { { 1, dofB }, { 2, historyPrevious }, { 3, scene } });
		screenPass("Table dof composite", m_DofComp, composed, { { 1, scene }, { 2, history } });
		Rdn::RGImage lit = composed;
		if (m_Tier >= 2)
		{
			graph.AddPass("Table dust", Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.AddColorAttachment(composed, Rdn::AttachmentLoadOp::Load, Rdn::AttachmentStoreOp::Store);
					builder.UseImage(scene, Rdn::RGImageUsage::Sampled);
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					cmd.BindPipeline(m_Dust->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Dust->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(shadowWrite(context)).AddWrite(sampled(7, context, scene, true)));
					cmd.Draw(6, DustCount, 0, 0);
				});
			const Rdn::RGImage volume = graph.CreateImage("Table volume", Rdn::RGImageDesc{ .Size = { std::max(size.Width / 4u, 1u), std::max(size.Height / 4u, 1u), 1 }, .Format = HdrFormat });
			graph.AddPass("Table volume", Rdn::PassType::Graphics,
				[&](Rdn::PassBuilder& builder)
				{
					builder.AddColorAttachment(volume, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
					builder.UseImage(scene, Rdn::RGImageUsage::Sampled);
					builder.UseImage(shadow, Rdn::RGImageUsage::Sampled);
				},
				[=, this](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
				{
					cmd.BindPipeline(m_Vol->GetHandle());
					cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Vol->GetLayout(), 0, Rdn::DescriptorWrite().AddWrite(frameWrite).AddWrite(shadowWrite(context)).AddWrite(sampled(7, context, scene)));
					cmd.Draw(3, 1, 0, 0);
				});
			lit = graph.CreateImage("Table lit", full);
			screenPass("Table volume composite", m_VolComp, lit, { { 1, composed }, { 2, volume } }, false);
		}

		Rdn::RGImage down[6];
		Rdn::Extent2D levelSize = size;
		for (int i = 0; i < 6; i++)
		{
			levelSize = { std::max(levelSize.Width / 2u, 1u), std::max(levelSize.Height / 2u, 1u) };
			down[i] = graph.CreateImage("Table bloom down", Rdn::RGImageDesc{ .Size = { levelSize.Width, levelSize.Height, 1 }, .Format = HdrFormat });
			screenPass("Table bloom down", m_BloomDown, down[i], { { 1, i == 0 ? lit : down[i - 1] } }, false);
		}
		Rdn::RGImage bloom = down[5];
		for (int i = 4; i >= 0; i--)
		{
			const Rdn::Extent3D levelExtent{ std::max(size.Width >> (i + 1), 1u), std::max(size.Height >> (i + 1), 1u), 1 };
			const Rdn::RGImage up = graph.CreateImage("Table bloom up", Rdn::RGImageDesc{ .Size = levelExtent, .Format = HdrFormat });
			screenPass("Table bloom up", m_BloomUp, up, { { 1, down[i] }, { 2, bloom } }, false);
			bloom = up;
		}
		screenPass("Table composite", m_Composite, target, { { 1, lit }, { 2, bloom } });
		const Rdn::Extent3D lightSize{ std::max(extent.Width / 4u, 1u), std::max(extent.Height / 4u, 1u), 1 };
		const Rdn::RGImage lightBlur = graph.CreateImage("Table light blur", Rdn::RGImageDesc{ .Size = lightSize, .Format = HdrFormat });
		screenPass("Table light blur", m_LightBlur, lightBlur, { { 1, down[1] } }, false);
		const Rdn::RGImage lightNow = graph.CreateImage("Table light now", Rdn::RGImageDesc{ .Size = lightSize, .Format = LightFormat });
		screenPass("Table light", m_LightPass, lightNow, { { 1, lightBlur } }, false);
		CreateLightHistory({ lightSize.Width, lightSize.Height });
		const Rdn::RGImage light = graph.ImportImage("Table light", m_LightHistory[m_LightIndex].get());
		const Rdn::RGImage lightPrevious = m_LightValid ? graph.ImportImage("Table light previous", m_LightHistory[1 - m_LightIndex].get()) : lightNow;
		screenPass("Table light resolve", m_LightResolve, light, { { 1, lightNow }, { 2, lightPrevious } });
		m_LightIndex = 1 - m_LightIndex;
		m_LightValid = true;
		m_Light = light;

		m_PreviousCamera = camera;
		m_HistoryValid = true;
		return true;
	}
}
