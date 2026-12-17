#pragma once
#include "App/AppState.h"
#include "App/Controls.h"
#include "App/GraphicsTier.h"
#include "App/LaunchOptions.h"
#include "App/UserData.h"
#include "Rendering/Lighting.h"
#include "UI/PerformanceWindow.h"
#include "UI/UiTypes.h"
#include <GameShared/Content/Definitions.h>
#include <GameShared/Net/Protocol.h>
#include <GameShared/Save/CharacterProfile.h>
#include <RadianceEngine/Core/FrameLimiter.h>
#include <RadianceEngine/Core/FramePacer.h>
#include <RadianceEngine/Core/Timer.h>
#include <RadianceEngine/Graphics/Device.h>
#include <RadianceEngine/Graphics/PresentQueue.h>
#include <RadianceEngine/Graphics/RenderGraph.h>
#include <RadianceEngine/Graphics/ResourceAllocator.h>
#include <RadianceEngine/Window/Window.h>
#include <TimbreAudio/AudioEngine.h>
#include <future>
#include <memory>
#include <optional>
#include <vector>
#include <string>

namespace Game
{
	class GameAudio;
	class ImGuiLayer;
	class MenuBackdrop;
	class SteamPlatform;
	struct LobbyJoin;
	class Ui;
	class UiAssets;
	class UiRenderer;
	class WorldRenderer;

	struct Settings
	{
		std::string PlayerName = "Player";
		std::string JoinAddress = "127.0.0.1";
		uint16_t Port = DefaultPort;
		bool FriendsCanJoin = true;
		bool SaveProfiles = true;
		float Volume = 0.8f;
		float MusicVolume = 0.8f;
		float EffectsVolume = 1.0f;
		bool Muted = false;
		ShadowQuality Shadows = ShadowQuality::High;
		GiQuality Gi = GiQuality::Medium;
		Rdn::DisplaySettings Display;
		bool Vsync = true;
		uint32_t FrameCap = GraphicsPreset{}.FrameCap;
		uint32_t RenderScale = GraphicsPreset{}.RenderScale;
		AntiAliasing Aa = GraphicsPreset{}.Aa;
		GrassQuality Grass = GraphicsPreset{}.Grass;
		TextureQuality Textures = TextureQuality::High;
		float ScreenShake = 1.0f;
		bool ShowControls = true;
		uint32_t UiScale = 100;
		float Brightness = 1.0f;
		Bindings KeyBindings = DefaultBindings();
		bool ShowPerformance = false;
		MapKind Map = MapKind::Hub;
		GameMode StartMode = GameMode::Hub;
		MatchRules Rules;
		RunRules Run;
		ShoreStep Shore = ShoreStep::Walk;
		bool Leviathan = false;
		std::optional<std::array<float, 6>> ShotCamera;
		bool ShotRelative = false;
		bool ArtStage = false;
		bool Distortion = true;
		bool Trails = true;
		uint8_t DistortionStage = 0;
		bool GrassStage = false;
		uint8_t FireStage = 0;
		uint8_t EmoteStage = 0;
		bool BasicStage = false;
		uint8_t RiftStage = 0;
		bool ShadeStage = false;
		bool GateStage = false;
		uint8_t OpenPanel = 0;
		bool ShadeStageUnseen = false;
		bool ApexStage = false;
		uint8_t AshlingStage = 0;
		uint8_t ChronoStage = 0;
		float StageTime = -1.0f;
		NetworkSimulation Simulation;
	};

	enum class SettingsGroup : uint8_t
	{
		Audio,
		Visuals,
		Identity,
		Display,
		Controls,
	};

	inline constexpr uint32_t MinUiScale = 80;
	inline constexpr uint32_t MaxUiScale = 120;
	inline constexpr float MinBrightness = 0.6f;
	inline constexpr float MaxBrightness = 1.6f;

	class GameApp
	{
	public:
		explicit GameApp(const LaunchOptions& options);
		~GameApp();
		GameApp(const GameApp&) = delete;
		GameApp& operator=(const GameApp&) = delete;

		int Run();
		void ChangeState(std::unique_ptr<AppState> state);
		std::unique_ptr<AppState> CreateStartState();
		bool IsWorldReady() const { return m_WorldRenderer != nullptr; }
		void EnsureWorld();
		void FadeFromBlack(float seconds);
		Rdn::Device& GetDevice() { return *m_Device; }
		Rdn::ResourceAllocator& GetAllocator() { return *m_Allocator; }
		void Quit() { m_Running = false; }

		Rdn::Window& GetWindow() { return *m_Window; }
		Ui& GetUi() { return *m_Ui; }
		ImGuiLayer& GetDebugUi() { return *m_DebugUi; }
		bool UiWantsMouse() const;
		bool UiWantsKeyboard() const;
		uint32_t GetUiPrimitiveCount() const { return uint32_t(m_UiPrimitives.size()); }
		WorldRenderer& GetWorldRenderer() { return *m_WorldRenderer; }
		MenuBackdrop& GetMenuBackdrop() { return *m_MenuBackdrop; }
		Timbre::AudioEngine& GetAudio() { return *m_Audio; }
		GameAudio& GetGameAudio() { return *m_GameAudio; }
		SteamPlatform& GetSteam() { return *m_Steam; }
		Settings& GetSettings() { return m_Settings; }
		const LaunchOptions& GetLaunchOptions() const { return m_Launch; }
		const UserPaths& GetPaths() const { return m_Paths; }
		Controls& GetControls() { return *m_Controls; }
		const Controls& GetControls() const { return *m_Controls; }
		bool IsPadPointer() const { return m_PadPointer; }
		const std::vector<Rdn::MonitorInfo>& GetMonitors();
		void ChangeDisplay(const Rdn::DisplaySettings& display);
		bool IsConfirmingDisplay() const { return m_DisplayRevert.has_value(); }
		void ApplyAudioSettings();
		void ApplyVisualSettings();
		void RememberSettings(SettingsGroup group);
		const Rdn::DeviceProperties& GetDeviceProperties() const { return m_Device->GetProperties(); }
		Rdn::PresentMode GetPresentMode() const { return m_PresentQueue->GetPresentMode(); }
		const Rdn::FramePacer& GetPacer() const { return m_Pacer; }
		const Rdn::PresentQueue& GetPresentQueue() const { return *m_PresentQueue; }
		Rdn::Extent2D GetExtent() const { return m_PresentQueue->GetExtent(); }
		Rdn::MemoryUsage GetMemoryUsage() const { return m_Allocator->GetDeviceLocalUsage(); }
		GraphicsTier GetRecommendedGraphics() const { return m_RecommendedGraphics; }
		const GpuRating& GetGpuRating() const { return m_GpuRating; }
		TextureQuality GetLoadedTextures() const { return m_LoadedTextures; }
		uint64_t GetTextureBytes(TextureQuality quality) const;
		std::pair<uint64_t, uint64_t> GetTextureResidency() const;
		GraphicsPreset GetRecommendedPreset();
		uint64_t GetDisplayPixels();
		void ApplyRecommendedGraphics();
		CharacterProfile LoadCharacter(const std::string& name, bool fresh) const;
		void SaveCharacter(const CharacterProfile& profile) const;

	private:
		struct LoadedWorld
		{
			std::unique_ptr<WorldRenderer> Renderer;
			std::string Error;
		};

		static LoadedWorld LoadWorld(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format format, TextureQuality textures, uint64_t textureBudget);
		void AdoptWorld(LoadedWorld world);
		void Frame(float dt, bool minimized);
		void RenderFrame();
		void CaptureFrame(Rdn::RGImage backbuffer, Rdn::Extent2D extent);
		void SaveCapture();
		void CaptureAudio(float dt);
		void SaveAudioCapture() const;
		void ProfileGpu();

		void LoadPreferences();
		void SavePreferences();
		void AdoptGraphicsTier();
		void JoinFriend(const LobbyJoin& join);
		void UpdatePad(float dt);
		void DrawDisplayPrompt(float dt);

		LaunchOptions m_Launch;
		UserPaths m_Paths;
		Settings m_Settings;
		Settings m_Stored;
		std::unique_ptr<Controls> m_Controls;
		bool m_PadPointer = false;
		bool m_PadClick = false;
		std::optional<Rdn::DisplaySettings> m_DisplayRevert;
		float m_DisplayCountdown = 0.0f;
		std::vector<Rdn::MonitorInfo> m_Monitors;
		double m_MonitorsChecked = -10.0;
		bool m_NamedInSettings = false;
		std::unique_ptr<SteamPlatform> m_Steam;
		bool m_PreferencesDirty = false;
		float m_PreferencesDelay = 0.0f;
		GraphicsTier m_RecommendedGraphics = GraphicsTier::High;
		std::string m_GraphicsGpu;
		std::optional<GraphicsTier> m_GraphicsTier;
		std::optional<size_t> m_LegacyGraphicsTier;
		bool m_TexturesStored = false;
		TextureQuality m_RecommendedTextures = TextureQuality::High;
		TextureQuality m_LoadedTextures = TextureQuality::High;
		GpuRating m_GpuRating;
		Rdn::Timer m_Clock;
		Rdn::FrameLimiter m_Limiter;
		Rdn::FramePacer m_Pacer;
		uint32_t m_RefreshRate = 0;
		double m_RefreshCheck = -1.0;
		FrameTiming m_FrameTiming;
		std::unique_ptr<PerformanceWindow> m_Performance;
		std::unique_ptr<Rdn::Window> m_Window;
		std::unique_ptr<Rdn::Device> m_Device;
		std::unique_ptr<Rdn::PresentQueue> m_PresentQueue;
		std::unique_ptr<Rdn::ResourceAllocator> m_Allocator;
		std::unique_ptr<Rdn::RenderGraph> m_Graph;
		std::unique_ptr<Timbre::AudioEngine> m_Audio;
		std::unique_ptr<GameAudio> m_GameAudio;
		std::unique_ptr<ImGuiLayer> m_DebugUi;
		std::unique_ptr<UiRenderer> m_UiRenderer;
		std::unique_ptr<UiAssets> m_UiAssets;
		std::unique_ptr<Ui> m_Ui;
		std::vector<UiPrimitive> m_UiPrimitives;
		std::unique_ptr<WorldRenderer> m_WorldRenderer;
		std::future<LoadedWorld> m_Loading;
		std::unique_ptr<MenuBackdrop> m_MenuBackdrop;
		std::unique_ptr<AppState> m_State;
		std::unique_ptr<AppState> m_NextState;
		bool m_Running = true;
		float m_Curtain = 0.0f;
		float m_CurtainSeconds = 1.0f;
		std::string m_ScreenshotPath;
		uint32_t m_ScreenshotFrames = 0;
		uint32_t m_ScreenshotBurst = 1;
		double m_BurstInterval = 0.0;
		float m_ScreenshotDelay = 0.0f;
		uint32_t m_RenderedFrames = 0;
		double m_Uptime = 0.0;
		std::vector<std::unique_ptr<Rdn::GpuImage>> m_Captures;
		std::string m_AudioCapturePath;
		std::vector<float> m_AudioCapture;
		double m_AudioClock = 0.0;
		uint64_t m_AudioCaptured = 0;
		bool m_ProfileGpu = false;
		bool m_MenuGoverning = false;
		double m_ProfileStart = 0.0;
		uint32_t m_ProfileFrames = 0;
		std::vector<std::pair<std::string, double>> m_ProfileTotals;
	};
}
