#pragma once
#include "UI/UiTypes.h"
#include <RadianceEngine/Graphics/RenderGraph.h>
#include <RadianceEngine/Graphics/ResourceAllocator.h>
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace Game
{
	struct BackdropAvoid
	{
		UiRect Rect;
		float Pad = 0.016f;
	};

	struct BackdropView
	{
		float Time = 0.0f;
		int Station = -1;
		glm::vec2 Mouse{ -1e4f };
		bool MouseFree = true;
		bool Click = false;
		bool Attract = false;
		bool Pulse = false;
		bool Entered = false;
		bool Throttled = false;
		float Dive = 0.0f;
		float UiScale = 1.0f;
		std::span<const BackdropAvoid> Avoid;
	};

	namespace BackdropSound
	{
		constexpr uint32_t Shock = 1u;
		constexpr uint32_t Rise = 2u;
		constexpr uint32_t Fall = 4u;
	}

	enum class BackdropEvent : uint8_t
	{
		Shape,
		Even,
		Cube,
		Tesseract,
		Snowflake,
		Galaxy,
		Phyllotaxis,
		Icosahedron,
		Knot,
		Orbits,
		Spirograph,
		Topo,
		Pyramids,
		Mountains,
		Vortex,
		Mandelbulb,
		Spire,
		Lattice,
		Frame,
		Armillary,
		Helix,
		Twist,
		Gate,
		Hypercube,
		Trefoil,
		Flake,
	};

	class MenuBackdrop
	{
	public:
		MenuBackdrop(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format targetFormat, bool lite, uint32_t grainWidth = 0);
		~MenuBackdrop();
		MenuBackdrop(const MenuBackdrop&) = delete;
		MenuBackdrop& operator=(const MenuBackdrop&) = delete;

		bool Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex, const BackdropView& view);
		void RenderVeil(Rdn::RenderGraph& graph, Rdn::Extent2D extent, float time);
		Rdn::RGImage TakeLight() { return std::exchange(m_Light, Rdn::RGImage{}); }
		void Prebake(Rdn::RenderGraph& graph);
		void Trigger(BackdropEvent event);
		uint32_t TakeSounds() { return std::exchange(m_Sounds, 0u); }
		void SetPalette(int palette) { m_Palette = palette; }
		void SetLight(float azimuthDegrees, float elevationDegrees) { m_LightAzimuth = glm::radians(azimuthDegrees); m_LightElevation = glm::radians(elevationDegrees); }
		void SetSeed(uint32_t seed);
		void SetPolish(bool polish) { m_Polish = polish; }
		bool TakeGoverning() { return std::exchange(m_Governing, false); }
		void RecordGpu(float milliseconds) { m_GpuMs = milliseconds; }

	private:
		struct Frame
		{
			glm::vec4 CamPos;
			glm::vec4 CamRight;
			glm::vec4 CamUp;
			glm::vec4 CamFwd;
			glm::vec4 PrevPos;
			glm::vec4 PrevRight;
			glm::vec4 PrevUp;
			glm::vec4 PrevFwd;
			glm::vec4 LightDir;
			glm::vec4 LightCol;
			glm::vec4 FillDir;
			glm::vec4 FillCol;
			glm::vec4 Pool;
			glm::vec4 Lr;
			glm::vec4 Lu;
			glm::vec4 LExt;
			glm::vec4 Dof;
			glm::vec4 Post;
			glm::vec4 Dust;
			glm::vec4 Grains;
			glm::vec4 Sim0;
			glm::vec4 Sim1;
			glm::vec4 Sim2;
			glm::vec4 Sim3;
			glm::vec4 Mouse;
			glm::vec4 MouseVel;
			glm::vec4 Shock[4];
			glm::vec4 Rects[8];
			glm::vec4 Pads[2];
			glm::vec4 Stat0;
			glm::vec4 Stat1;
			glm::vec4 Stat2;
			glm::vec4 Stat3;
			glm::vec4 Fig0;
			glm::vec4 Fig1;
			glm::vec4 Src[4];
			glm::vec4 Wave;
			glm::vec4 Attract;
			glm::vec4 Wave2;
			glm::vec4 Grains2;
		};

		struct Camera
		{
			glm::vec3 Pos{ 0.0f };
			glm::vec3 Fwd{ 0.0f, 0.0f, -1.0f };
			glm::vec3 Right{ 1.0f, 0.0f, 0.0f };
			glm::vec3 Up{ 0.0f, 1.0f, 0.0f };
			glm::vec2 Tan{ 1.0f };
			glm::vec3 Light{ 0.0f, 1.0f, 0.0f };
			glm::vec3 Fill{ 0.0f, 1.0f, 0.0f };
			glm::vec2 Pool{ 0.0f };
			float Distance = 1.0f;
		};

		struct Hit
		{
			glm::vec2 Plate{ 0.0f };
			float Depth = 0.0f;
		};

		struct Event
		{
			int Figure = -1;
			int Statue = -1;
		};

		struct Shock
		{
			glm::vec2 At{ 0.0f };
			float Age = 0.0f;
			float Strength = 0.0f;
			float Decay = 1.0f;
		};

		static constexpr Rdn::Format HdrFormat = Rdn::Format::R16G16B16A16_Sfloat;
		static constexpr Rdn::Format LightFormat = Rdn::Format::R16G16B16A16_Sfloat;
		static constexpr Rdn::Format DepthFormat = Rdn::Format::D32_Sfloat;
		static constexpr float MinScale = 0.6f;

		Rdn::Pipeline* CreatePipeline(const char* vertex, const char* fragment, std::vector<Rdn::Format> formats, Rdn::BlendMode blend, Rdn::Format depth = Rdn::Format::Undefined, Rdn::CompareOperation compare = Rdn::CompareOperation::Less);
		Rdn::ComputePipeline* CreateCompute(const char* path);
		void CreateHistory(Rdn::Extent2D size);
		void CreateLightHistory(Rdn::Extent2D size);
		Camera MakeCamera(float aspect, bool rest = false) const;
		std::optional<Hit> RestHit(glm::vec2 screen) const { return ScreenHit(MakeCamera(m_Aspect, true), screen); }
		std::optional<Hit> ScreenHit(const Camera& camera, glm::vec2 screen) const;
		void Intro();
		void NextShape(const Event* force);
		int DrawFromBag(std::vector<int>& bag, std::span<const int> order, int& last);
		void StepShape(float dt);
		void AddShock(glm::vec2 at, float strength, float decay);
		void RollOpening();
		void RollWave();
		void Govern(float dt, bool throttled);
		void Update(float dt, const Camera& camera, const BackdropView& view, Rdn::Extent2D extent);

		Rdn::Device& m_Device;
		Rdn::ResourceAllocator& m_Allocator;
		Rdn::Format m_Format;
		std::vector<std::unique_ptr<Rdn::Shader>> m_Shaders;
		std::vector<std::unique_ptr<Rdn::Pipeline>> m_Pipelines;
		std::vector<std::unique_ptr<Rdn::ComputePipeline>> m_Computes;
		Rdn::ComputePipeline* m_Seed = nullptr;
		Rdn::ComputePipeline* m_Wave = nullptr;
		Rdn::ComputePipeline* m_Amp = nullptr;
		Rdn::ComputePipeline* m_Norm = nullptr;
		Rdn::ComputePipeline* m_Figure = nullptr;
		Rdn::ComputePipeline* m_Sim = nullptr;
		Rdn::ComputePipeline* m_Splat = nullptr;
		Rdn::ComputePipeline* m_BlurX = nullptr;
		Rdn::ComputePipeline* m_BlurY = nullptr;
		Rdn::ComputePipeline* m_Down = nullptr;
		Rdn::ComputePipeline* m_StatueBake = nullptr;
		Rdn::ComputePipeline* m_GrainPrep = nullptr;
		Rdn::ComputePipeline* m_CausticPass = nullptr;
		Rdn::Pipeline* m_Shadow = nullptr;
		Rdn::Pipeline* m_StatueShadow = nullptr;
		Rdn::Pipeline* m_Plate = nullptr;
		Rdn::Pipeline* m_StatueBack = nullptr;
		Rdn::Pipeline* m_Grain = nullptr;
		Rdn::Pipeline* m_DofPrep = nullptr;
		Rdn::Pipeline* m_DofGather = nullptr;
		Rdn::Pipeline* m_Taa = nullptr;
		Rdn::Pipeline* m_DofComp = nullptr;
		Rdn::Pipeline* m_Dust = nullptr;
		Rdn::Pipeline* m_Vol = nullptr;
		Rdn::Pipeline* m_VolComp = nullptr;
		Rdn::Pipeline* m_Reflect = nullptr;
		Rdn::Pipeline* m_BloomDown = nullptr;
		Rdn::Pipeline* m_BloomUp = nullptr;
		Rdn::Pipeline* m_Composite = nullptr;
		Rdn::Pipeline* m_LightPass = nullptr;
		Rdn::Pipeline* m_LightBlur = nullptr;
		Rdn::Pipeline* m_LightResolve = nullptr;
		Rdn::Pipeline* m_Veil = nullptr;

		std::unique_ptr<Rdn::Sampler> m_Linear;
		std::unique_ptr<Rdn::Sampler> m_Nearest;
		std::unique_ptr<Rdn::GpuRingBuffer> m_FrameBuffer;
		std::unique_ptr<Rdn::GpuRingBuffer> m_MirrorFrame;
		std::unique_ptr<Rdn::GpuBuffer> m_Grains;
		std::unique_ptr<Rdn::GpuBuffer> m_Draws;
		std::unique_ptr<Rdn::GpuBuffer> m_WaveState;
		std::unique_ptr<Rdn::GpuBuffer> m_Globals;
		std::unique_ptr<Rdn::GpuBuffer> m_Splats;
		std::unique_ptr<Rdn::GpuBuffer> m_Blur;
		std::unique_ptr<Rdn::GpuBuffer> m_Statue;
		std::unique_ptr<Rdn::GpuBuffer> m_Caustic;
		std::unique_ptr<Rdn::GpuBuffer> m_Orient;
		std::unique_ptr<Rdn::GpuBuffer> m_Visible;
		std::unique_ptr<Rdn::GpuBuffer> m_DrawArgs;
		std::unique_ptr<Rdn::GpuImage> m_AmpImage;
		std::unique_ptr<Rdn::GpuImage> m_FigureImage;
		std::array<std::unique_ptr<Rdn::GpuImage>, 3> m_Height;
		std::array<std::unique_ptr<Rdn::GpuImage>, 2> m_History;
		Rdn::Extent2D m_HistorySize{};
		uint32_t m_HistoryIndex = 0;
		std::array<std::unique_ptr<Rdn::GpuImage>, 2> m_LightHistory;
		Rdn::Extent2D m_LightHistorySize{};
		uint32_t m_LightIndex = 0;
		bool m_LightValid = false;
		bool m_Ready = false;

		uint32_t m_GrainWidth = 1024;
		float m_GrainRadius = 1.0f;
		float m_Scale = 1.0f;
		float m_MaxScale = 1.0f;
		float m_OverTime = 0.0f;
		float m_UnderTime = 0.0f;
		int m_Tier = 2;
		bool m_TierLocked = false;
		bool m_Lite = false;
		float m_GovernTime = 0.0f;
		uint32_t m_GovernFrames = 0;
		float m_GovernHold = 0.0f;
		bool m_Governing = false;
		bool m_Polish = true;
		float m_LightAzimuth = glm::radians(115.0f);
		float m_LightElevation = glm::radians(32.0f);
		float m_GpuMs = -1.0f;
		float m_GovernGpu = 0.0f;
		uint32_t m_GovernGpuFrames = 0;

		bool m_NeedSeed = true;
		bool m_ResetHeight = true;
		uint32_t m_SeedCount = 0;
		uint32_t m_Sounds = 0;
		int m_BakeKind = -1;
		int m_BakedKind = -1;

		float m_Clock = 0.0f;
		float m_LastTime = -1.0f;
		std::array<float, 5> m_Station{};
		std::array<float, 5> m_StationVelocity{};
		float m_Swirl = 0.006f;
		float m_SwirlAngle = 0.0f;
		uint32_t m_SeedSalt = 0;
		double m_Phase1 = 0.0;
		double m_Phase2 = 0.0;
		float m_Om = 1.0f;
		float m_Energy = 0.0f;
		float m_IntroTime = 0.0f;
		float m_RiftTime = -1.0f;
		glm::vec2 m_DiveFocus{ 0.0f };
		float m_Flare = 0.0f;
		float m_Levitate = 0.0f;
		float m_FocusZ = 1.5f;
		float m_FocusTarget = 1.5f;
		float m_Surge = 0.0f;
		float m_Gamma = 0.2f;
		float m_LockRate = 0.0f;
		float m_PullK = 1.5f;
		float m_GlowK = 1.0f;
		float m_Beat = 1.0f;
		uint32_t m_FrameCount = 0;
		bool m_HistoryValid = false;
		Camera m_PreviousCamera;
		Camera m_LastCamera;
		float m_Aspect = 16.0f / 9.0f;
		bool m_HasCamera = false;

		struct
		{
			float K = 0.0f;
			float Target = 0.0f;
			int Kind = 0;
			glm::vec2 Centre{ 0.0f };
			float Start = 0.0f;
		} m_Fig;

		struct
		{
			int Index = -1;
			int Phase = 0;
			float Start = 0.0f;
			float Timer = 0.0f;
			float Target = 1.0f;
			uint32_t Count = 0;
			bool Structure = false;
			Event Pending;
		} m_Shape;

		struct
		{
			int Mode = 0;
			float Start = 0.0f;
			float Collapse = 0.0f;
			int Kind = 0;
			glm::vec3 Base{ 0.0f };
		} m_Stat;

		std::vector<Shock> m_Shocks;
		std::array<glm::vec4, 4> m_ShockData{};
		std::vector<Event> m_Triggers;
		std::mt19937 m_Rng{ std::random_device{}() };
		std::vector<int> m_StatueBag;
		std::vector<int> m_FigureBag;
		int m_LastStatue = -1;
		int m_LastFigure = -1;
		bool m_NextStatue = false;
		std::vector<int> m_WaveBag;
		int m_LastWave = -1;
		int m_SinceEven = 0;
		int m_WaveStyle = 0;
		glm::vec3 m_WaveNoise{ 0.5f, 2.6f, 0.32f };
		float m_WaveSpin = 0.0f;
		float m_Even = 0.0f;
		float m_Opening = 1.0f;
		bool m_InOpening = true;
		int m_ForceWave = -1;
		int m_Palette = 0;

		glm::vec2 m_MouseScreen{ 0.6f, 0.5f };
		glm::vec2 m_MouseRaw{ -1e4f };
		float m_LastMove = -100.0f;
		bool m_MouseInside = false;
		glm::vec2 m_Plough{ 0.0f };
		glm::vec2 m_PloughVelocity{ 0.0f };
		glm::vec2 m_PloughScreen{ 0.6f, 0.5f };
		float m_PloughStrength = 0.0f;
		float m_Attract = 0.0f;
		float m_AttractHold = 0.0f;
		float m_Dive = 0.0f;

		std::array<glm::vec4, 4> m_Sources{};
		float m_WaveDebt = 0.0f;
		std::vector<glm::vec4> m_WaveSteps;
		std::array<glm::vec4, 8> m_Rects{};
		std::array<float, 8> m_Pads{};
		uint32_t m_RectCount = 0;
		Rdn::RGImage m_Light;
	};
}
