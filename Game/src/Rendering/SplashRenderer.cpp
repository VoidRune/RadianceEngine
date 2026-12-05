#include "SplashRenderer.h"
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Graphics/ShaderCompiler.h>
#include <algorithm>
#include <bit>

#pragma warning(push, 0)
#include <stb/stb_image.h>
#pragma warning(pop)

namespace Game
{
	namespace
	{
		constexpr const char* LogoPath = "res/Textures/Splash/SupervoidStudios.png";

		struct Constants
		{
			glm::vec4 Screen;
			glm::vec4 Placement;
			glm::vec4 Reveal;
		};
	}

	SplashRenderer::SplashRenderer(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format format)
		: m_Device(device), m_Allocator(allocator)
	{
		Rdn::ShaderDesc vertexDesc;
		Rdn::ShaderDesc fragmentDesc;
		if (!Rdn::ShaderCompiler::Compile("res/Shaders/Game/Composite.vert", vertexDesc) || !Rdn::ShaderCompiler::Compile("res/Shaders/Game/Splash.frag", fragmentDesc))
		{
			RDN_LOG_ERROR("The splash shaders failed to compile, the splash stays black");
			return;
		}
		Rdn::Shader* stages[2];
		for (Rdn::ShaderDesc* desc : { &vertexDesc, &fragmentDesc })
		{
			m_Shaders.push_back(std::make_unique<Rdn::Shader>());
			m_Allocator.CreateShader(m_Shaders.back().get(), *desc);
			stages[desc == &vertexDesc ? 0 : 1] = m_Shaders.back().get();
		}
		m_Pipeline = std::make_unique<Rdn::Pipeline>();
		m_Allocator.CreatePipeline(m_Pipeline.get(), Rdn::PipelineDesc{
			.ShaderStages = { stages[0], stages[1] },
			.CullMode = Rdn::CullMode::None,
			.DepthTest = false,
			.DepthWrite = false,
			.Blend = Rdn::BlendMode::Opaque,
			.ColorAttachmentFormats = { format },
			.PushDescriptorSets = { 0 },
		});
		m_Sampler = std::make_unique<Rdn::Sampler>();
		m_Allocator.CreateSampler(m_Sampler.get(), Rdn::SamplerDesc{ .AddressMode = Rdn::SamplerAddressMode::ClampToEdge });
		if (!LoadLogo())
			RDN_LOG_ERROR("Can't load the splash logo {}", LogoPath);
	}

	SplashRenderer::~SplashRenderer()
	{
		m_Device.WaitIdle();
		if (m_Logo)
			m_Allocator.ReleaseResource(m_Logo.get());
		if (m_Sampler)
			m_Allocator.ReleaseResource(m_Sampler.get());
		if (m_Pipeline)
			m_Allocator.ReleaseResource(m_Pipeline.get());
		for (const std::unique_ptr<Rdn::Shader>& shader : m_Shaders)
			m_Allocator.ReleaseResource(shader.get());
	}

	bool SplashRenderer::LoadLogo()
	{
		int width = 0;
		int height = 0;
		int channels = 0;
		stbi_uc* pixels = stbi_load(LogoPath, &width, &height, &channels, 4);
		if (!pixels)
			return false;
		const size_t count = size_t(width) * size_t(height);
		for (size_t i = 0; i < count; i++)
		{
			stbi_uc* pixel = pixels + i * 4;
			const uint32_t alpha = pixel[3];
			for (int c = 0; c < 3; c++)
				pixel[c] = stbi_uc((uint32_t(pixel[c]) * alpha + 127) / 255);
		}
		m_Logo = std::make_unique<Rdn::GpuImage>();
		m_Allocator.CreateGpuImage(m_Logo.get(), Rdn::GpuImageDesc{
			.ImageSize = { uint32_t(width), uint32_t(height), 1 },
			.Format = Rdn::Format::R8G8B8A8_Unorm,
			.UsageFlags = Rdn::ImageUsage::Sampled | Rdn::ImageUsage::TransferDst | Rdn::ImageUsage::TransferSrc,
			.MipLevels = uint32_t(std::bit_width(uint32_t(std::max(width, height)))),
		});
		m_Allocator.SetImageData(m_Logo.get(), pixels, count * 4, Rdn::ImageLayout::ShaderReadOnlyOptimal);
		stbi_image_free(pixels);
		return true;
	}

	void SplashRenderer::Render(Rdn::RenderGraph& graph, Rdn::RGImage target, const SplashView& view)
	{
		if (!IsReady())
			return;
		const Constants constants{
			.Screen = glm::vec4(0.0f, 0.0f, view.Time, view.Sky),
			.Placement = glm::vec4(view.Center, view.Scale, view.Fade),
			.Reveal = glm::vec4(view.Mark, view.Word, view.Flare, view.Sweep),
		};
		graph.AddPass("Splash", Rdn::PassType::Graphics,
			[&](Rdn::PassBuilder& builder)
			{
				builder.AddColorAttachment(target, Rdn::AttachmentLoadOp::DontCare, Rdn::AttachmentStoreOp::Store);
			},
			[this, constants](Rdn::CommandBuffer& cmd, const Rdn::PassContext&)
			{
				cmd.BindPipeline(m_Pipeline->GetHandle());
				cmd.PushDescriptorSets(Rdn::PipelineBindPoint::Graphics, m_Pipeline->GetLayout(), 0, Rdn::DescriptorWrite()
					.AddWrite(Rdn::ImageWrite(0, Rdn::DescriptorType::CombinedImageSampler, m_Logo->GetImageView(), Rdn::ImageLayout::ShaderReadOnlyOptimal, m_Sampler->GetHandle())));
				cmd.PushConstants(Rdn::ShaderStage::Vertex | Rdn::ShaderStage::Fragment, m_Pipeline->GetLayout(), &constants, sizeof(constants));
				cmd.Draw(3, 1, 0, 0);
			});
	}
}
