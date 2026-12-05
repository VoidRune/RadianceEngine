#pragma once
#include <RadianceEngine/Graphics/Device.h>
#include <RadianceEngine/Graphics/RenderGraph.h>
#include <RadianceEngine/Graphics/ResourceAllocator.h>
#include <glm/glm.hpp>
#include <memory>
#include <vector>

namespace Game
{
	struct SplashView
	{
		glm::vec2 Center{ 0.0f };
		float Scale = 1.0f;
		float Fade = 0.0f;
		float Time = 0.0f;
		float Sky = 0.0f;
		float Mark = 0.0f;
		float Word = 0.0f;
		float Flare = 0.0f;
		float Sweep = -1000.0f;
	};

	class SplashRenderer
	{
	public:
		static constexpr glm::vec2 LogoSize{ 1600.0f, 1000.0f };

		SplashRenderer(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format format);
		~SplashRenderer();
		SplashRenderer(const SplashRenderer&) = delete;
		SplashRenderer& operator=(const SplashRenderer&) = delete;

		bool IsReady() const { return m_Pipeline != nullptr && m_Logo != nullptr; }
		void Render(Rdn::RenderGraph& graph, Rdn::RGImage target, const SplashView& view);

	private:
		bool LoadLogo();

		Rdn::Device& m_Device;
		Rdn::ResourceAllocator& m_Allocator;
		std::vector<std::unique_ptr<Rdn::Shader>> m_Shaders;
		std::unique_ptr<Rdn::Pipeline> m_Pipeline;
		std::unique_ptr<Rdn::GpuImage> m_Logo;
		std::unique_ptr<Rdn::Sampler> m_Sampler;
	};
}
