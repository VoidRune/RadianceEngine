#pragma once
#include <RadianceEngine/Graphics/RenderGraph.h>
#include <RadianceEngine/Graphics/ResourceAllocator.h>
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace Game
{
	struct FractureView
	{
		bool Active = false;
		uint32_t Seed = 1;
		glm::vec2 Center{ 0.5f };
		float Time = 0.0f;
		float Separate = 0.0f;
		float Settle = 0.0f;
		float Invert = 0.0f;
		float Flash = 0.0f;
		float Aberration = 0.0f;
		float Implode = 0.0f;
		float Residue = 0.0f;
		float Core = 0.0f;
	};

	class RealityFracture
	{
	public:
		static constexpr uint32_t MaxVertices = 40960;

		RealityFracture(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format targetFormat);
		~RealityFracture();
		RealityFracture(const RealityFracture&) = delete;
		RealityFracture& operator=(const RealityFracture&) = delete;

		bool IsReady() const { return m_Shards && m_Void && m_Flash; }
		void Render(Rdn::RenderGraph& graph, Rdn::RGImage source, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex, const FractureView& view);

	private:
		struct VertexGpu
		{
			glm::vec4 Clip;
			glm::vec4 Source;
			glm::vec4 Shard;
		};

		struct Constants
		{
			glm::vec4 Params;
			glm::vec4 Center;
			glm::vec4 Effects;
		};

		struct Piece
		{
			std::vector<glm::vec2> Outline;
			std::vector<uint16_t> Triangles;
			glm::vec2 Centroid{ 0.0f };
			float Small = 0.0f;
			float Invert = 1.0f;
			std::array<float, 8> Random{};
			bool Debris = false;
			bool Border = false;
		};

		void Shatter(uint32_t seed, float aspect, glm::vec2 center);
		void Build(const FractureView& view);
		void Emit(const Piece& piece, float separate, float time);

		Rdn::Device& m_Device;
		Rdn::ResourceAllocator& m_Allocator;
		std::vector<std::unique_ptr<Rdn::Shader>> m_Shaders;
		std::unique_ptr<Rdn::Pipeline> m_Void;
		std::unique_ptr<Rdn::Pipeline> m_Shards;
		std::unique_ptr<Rdn::Pipeline> m_Flash;
		std::unique_ptr<Rdn::GpuRingBuffer> m_VertexBuffer;
		std::unique_ptr<Rdn::Sampler> m_Sampler;
		std::vector<Piece> m_Pieces;
		std::vector<VertexGpu> m_Vertices;
		std::vector<glm::vec4> m_Placed;
		uint32_t m_Seed = 0;
		float m_Aspect = 0.0f;
		glm::vec2 m_Center{ 0.0f };
	};
}
