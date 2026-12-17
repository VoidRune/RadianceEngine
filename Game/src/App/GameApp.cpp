#include "GameApp.h"
#include <RadianceEngine/Graphics/ShaderCompiler.h>
#include "Audio/GameAudio.h"
#include "Online/SteamPlatform.h"
#include "Rendering/MenuBackdrop.h"
#include "Rendering/ModelSources.h"
#include "Rendering/LevelArt.h"
#include "Rendering/SpellVisuals.h"
#include "Rendering/WorldRenderer.h"
#include "States/LightingTestState.h"
#include "States/MainMenuState.h"
#include "States/SessionState.h"
#include "States/SplashState.h"
#include "UI/ImGuiLayer.h"
#include "UI/Ui.h"
#include "UI/UiAssets.h"
#include "UI/UiRenderer.h"
#include <GameShared/Content/PropLibrary.h>
#include <GameShared/Net/Transport.h>
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Window/Input.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <thread>

#pragma warning(push, 0)
#pragma warning(disable : 4996)
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>
#pragma warning(pop)

namespace Game
{
	namespace
	{
		constexpr uint32_t AudioCaptureRate = 48000;
		constexpr double BackgroundFrameRate = 30.0;
		constexpr const char* DisplayModeNames[] = { "windowed", "borderless", "fullscreen" };
		constexpr float DisplayConfirmSeconds = 15.0f;
		constexpr float PadCursorSpeed = 1400.0f;
		constexpr float PadScrollSpeed = 14.0f;

		std::string PathText(const std::filesystem::path& path)
		{
			const std::u8string text = path.u8string();
			return std::string(text.begin(), text.end());
		}

		Rdn::PresentMode PresentModeFor(bool vsync)
		{
			return vsync ? Rdn::PresentMode::Fifo : Rdn::PresentMode::Mailbox;
		}

		template<typename T>
		bool ParseNumber(std::string_view text, T& value)
		{
			const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
			return error == std::errc() && end == text.data() + text.size();
		}

		template<typename T, size_t N>
		bool ParseName(std::string_view text, const char* const (&names)[N], T& value)
		{
			for (size_t i = 0; i < N; i++)
				if (text == names[i])
				{
					value = T(i);
					return true;
				}
			return false;
		}

		void ReadVolume(std::string_view text, float& value)
		{
			float parsed = 0.0f;
			if (ParseNumber(text, parsed))
				value = std::clamp(parsed, 0.0f, 1.0f);
		}

		void ParseResolution(std::string_view text, Rdn::VideoMode& mode)
		{
			const size_t cross = text.find('x');
			const size_t at = text.find('@');
			Rdn::VideoMode parsed;
			if (cross == std::string_view::npos || at == std::string_view::npos || at < cross)
				return;
			if (ParseNumber(text.substr(0, cross), parsed.Width) && ParseNumber(text.substr(cross + 1, at - cross - 1), parsed.Height) && ParseNumber(text.substr(at + 1), parsed.RefreshRate) && parsed.Width <= 16384 && parsed.Height <= 16384)
				mode = parsed;
		}

		std::string NameFromPersona(std::string_view persona)
		{
			constexpr size_t MaxName = 24;
			std::string name;
			for (const char c : persona)
				if (uint8_t(c) >= 32 && std::string_view("/\\:*?\"<>|").find(c) == std::string_view::npos)
					name += c;
			if (name.size() > MaxName)
			{
				size_t end = MaxName;
				while (end > 0 && (uint8_t(name[end]) & 0xC0u) == 0x80u)
					end--;
				name.resize(end);
			}
			return name;
		}
	}

	void GameApp::LoadPreferences()
	{
		std::ifstream file(m_Paths.Settings);
		std::string line;
		bool antiAliasing = false;
		bool grass = false;
		bool legacyFullscreen = false;
		bool displayMode = false;
		while (std::getline(file, line))
		{
			const size_t equals = line.find('=');
			if (equals == std::string::npos)
				continue;
			const std::string_view key = std::string_view(line).substr(0, equals);
			const std::string_view value = std::string_view(line).substr(equals + 1);
			if (key == "PlayerName" && !value.empty())
			{
				m_Settings.PlayerName = value;
				m_NamedInSettings = true;
			}
			else if (key == "JoinAddress")
				m_Settings.JoinAddress = value;
			else if (key == "FriendsCanJoin")
				m_Settings.FriendsCanJoin = value == "1";
			else if (uint16_t port = 0; key == "Port" && ParseNumber(value, port) && port >= 1024)
				m_Settings.Port = port;
			else if (key == "Volume")
				ReadVolume(value, m_Settings.Volume);
			else if (key == "MusicVolume")
				ReadVolume(value, m_Settings.MusicVolume);
			else if (key == "EffectsVolume")
				ReadVolume(value, m_Settings.EffectsVolume);
			else if (key == "Muted")
				m_Settings.Muted = value == "1";
			else if (key == "Shadows")
				ParseName(value, ShadowQualityNames, m_Settings.Shadows);
			else if (key == "Gi")
				ParseName(value, GiQualityNames, m_Settings.Gi);
			else if (key == "Fullscreen")
				legacyFullscreen = value == "1";
			else if (key == "DisplayMode")
				displayMode = ParseName(value, DisplayModeNames, m_Settings.Display.Mode);
			else if (uint32_t monitor = 0; key == "Monitor" && ParseNumber(value, monitor))
				m_Settings.Display.Monitor = monitor;
			else if (key == "Resolution")
				ParseResolution(value, m_Settings.Display.Resolution);
			else if (uint32_t uiScale = 0; key == "UiScale" && ParseNumber(value, uiScale))
				m_Settings.UiScale = std::clamp(uiScale, MinUiScale, MaxUiScale);
			else if (float brightness = 0.0f; key == "Brightness" && ParseNumber(value, brightness))
				m_Settings.Brightness = std::clamp(brightness, MinBrightness, MaxBrightness);
			else if (key.starts_with("Bind."))
			{
				for (size_t i = 0; i < size_t(Action::Count); i++)
					if (key.substr(5) == GetActionDef(Action(i)).Key)
						ParseBinding(value, m_Settings.KeyBindings[i]);
			}
			else if (key == "Vsync")
				m_Settings.Vsync = value == "1";
			else if (uint32_t cap = 0; key == "FrameCap" && ParseNumber(value, cap))
				m_Settings.FrameCap = std::clamp(cap, MinFrameCap, MaxFrameCap);
			else if (uint32_t scale = 0; key == "RenderScale" && ParseNumber(value, scale))
				m_Settings.RenderScale = std::clamp(scale, MinRenderScale, MaxRenderScale);
			else if (key == "Grass")
				grass = ParseName(value, GrassQualityNames, m_Settings.Grass);
			else if (key == "Textures")
				m_TexturesStored = ParseName(value, TextureQualityNames, m_Settings.Textures);
			else if (key == "AntiAliasing")
				antiAliasing = ParseName(value, AntiAliasingNames, m_Settings.Aa);
			else if (key == "ScreenShake")
				ReadVolume(value, m_Settings.ScreenShake);
			else if (key == "ShowControls")
				m_Settings.ShowControls = value == "1";
			else if (key == "Gpu")
				m_GraphicsGpu = value;
			else if (GraphicsTier tier{}; key == "Graphics" && ParseName(value, GraphicsTierNames, tier))
				m_GraphicsTier = tier;
			else if (size_t legacy = 0; key == "GraphicsTier" && ParseName(value, LegacyGraphicsTierNames, legacy))
				m_LegacyGraphicsTier = legacy;
		}
		if (!grass && m_LegacyGraphicsTier && !m_GraphicsTier)
			m_Settings.Grass = LegacyGraphicsPresets[*m_LegacyGraphicsTier].Grass;
		if (!antiAliasing && m_LegacyGraphicsTier && !m_GraphicsTier)
			m_Settings.Aa = LegacyGraphicsPresets[*m_LegacyGraphicsTier].Aa;
		if (!displayMode && legacyFullscreen)
			m_Settings.Display.Mode = Rdn::DisplayMode::Borderless;
	}

	void GameApp::RememberSettings(SettingsGroup group)
	{
		switch (group)
		{
		case SettingsGroup::Audio:
			m_Stored.Volume = m_Settings.Volume;
			m_Stored.MusicVolume = m_Settings.MusicVolume;
			m_Stored.EffectsVolume = m_Settings.EffectsVolume;
			m_Stored.Muted = m_Settings.Muted;
			break;
		case SettingsGroup::Visuals:
			m_Stored.Shadows = m_Settings.Shadows;
			m_Stored.Gi = m_Settings.Gi;
			m_Stored.Vsync = m_Settings.Vsync;
			m_Stored.UiScale = m_Settings.UiScale;
			m_Stored.Brightness = m_Settings.Brightness;
			m_Stored.FrameCap = m_Settings.FrameCap;
			m_Stored.RenderScale = m_Settings.RenderScale;
			m_Stored.Aa = m_Settings.Aa;
			m_Stored.Grass = m_Settings.Grass;
			m_Stored.Textures = m_Settings.Textures;
			m_Stored.ShowControls = m_Settings.ShowControls;
			m_Stored.ScreenShake = m_Settings.ScreenShake;
			break;
		case SettingsGroup::Identity:
			m_Stored.PlayerName = m_Settings.PlayerName;
			m_Stored.JoinAddress = m_Settings.JoinAddress;
			m_Stored.Port = m_Settings.Port;
			m_Stored.FriendsCanJoin = m_Settings.FriendsCanJoin;
			break;
		case SettingsGroup::Display:
			m_Stored.Display = m_Settings.Display;
			break;
		case SettingsGroup::Controls:
			m_Stored.KeyBindings = m_Settings.KeyBindings;
			break;
		}
		m_PreferencesDelay = 0.5f;
		m_PreferencesDirty = m_Settings.SaveProfiles;
	}

	void GameApp::SavePreferences()
	{
		m_PreferencesDirty = false;
		const Rdn::VideoMode& resolution = m_Stored.Display.Resolution;
		std::filesystem::path temporary = m_Paths.Settings;
		temporary += ".tmp";
		std::ofstream file(temporary, std::ios::trunc);
		file << "PlayerName=" << m_Stored.PlayerName << "\nJoinAddress=" << m_Stored.JoinAddress << "\nPort=" << m_Stored.Port << "\nFriendsCanJoin=" << (m_Stored.FriendsCanJoin ? 1 : 0)
			<< "\nVolume=" << m_Stored.Volume << "\nMusicVolume=" << m_Stored.MusicVolume << "\nEffectsVolume=" << m_Stored.EffectsVolume << "\nMuted=" << (m_Stored.Muted ? 1 : 0)
			<< "\nShadows=" << ShadowQualityNames[size_t(m_Stored.Shadows)] << "\nGi=" << GiQualityNames[size_t(m_Stored.Gi)] << "\nDisplayMode=" << DisplayModeNames[size_t(m_Stored.Display.Mode)]
			<< "\nMonitor=" << m_Stored.Display.Monitor << "\nResolution=" << resolution.Width << "x" << resolution.Height << "@" << resolution.RefreshRate << "\nVsync=" << (m_Stored.Vsync ? 1 : 0)
			<< "\nFrameCap=" << m_Stored.FrameCap << "\nRenderScale=" << m_Stored.RenderScale << "\nAntiAliasing=" << AntiAliasingNames[size_t(m_Stored.Aa)] << "\nGrass=" << GrassQualityNames[size_t(m_Stored.Grass)] << "\nTextures=" << TextureQualityNames[size_t(m_Stored.Textures)] << "\nShowControls=" << (m_Stored.ShowControls ? 1 : 0) << "\nScreenShake=" << m_Stored.ScreenShake
			<< "\nUiScale=" << m_Stored.UiScale << "\nBrightness=" << m_Stored.Brightness << "\n";
		for (size_t i = 0; i < size_t(Action::Count); i++)
			file << "Bind." << GetActionDef(Action(i)).Key << "=" << FormatBinding(m_Stored.KeyBindings[i]) << "\n";
		if (!m_GraphicsGpu.empty())
			file << "Gpu=" << m_GraphicsGpu << "\n";
		if (m_GraphicsTier)
			file << "Graphics=" << GraphicsTierNames[size_t(*m_GraphicsTier)] << "\n";
		file.close();
		std::error_code error;
		if (file)
			std::filesystem::rename(temporary, m_Paths.Settings, error);
		if (!file || error)
			RDN_LOG_ERROR("Can't save the settings to {}", PathText(m_Paths.Settings));
	}

	GameApp::GameApp(const LaunchOptions& options)
		: m_Launch(options), m_Paths(ResolveUserPaths(options.DataDirectory))
	{
		InstallCrashHandler(m_Paths.Crashes);
		m_Settings.SaveProfiles = options.SaveProfile;
		if (m_Settings.SaveProfiles)
		{
			OpenLogFile(m_Paths);
			if (options.DataDirectory.empty())
				MigrateLegacyData(m_Paths);
			LoadPreferences();
		}
		SetProfileDirectory(m_Paths.Saves);
		m_Controls = std::make_unique<Controls>(m_Settings.KeyBindings);
		m_Stored = m_Settings;
		if (!options.Name.empty())
			m_Settings.PlayerName = options.Name;
		m_Settings.Simulation = options.Simulation;
		if (options.JoinAddress)
			m_Settings.JoinAddress = *options.JoinAddress;
		if (options.HostPort)
			m_Settings.Port = *options.HostPort;
		if (options.Map)
			m_Settings.Map = *options.Map;
		if (options.Volume)
			m_Settings.Volume = *options.Volume;
		if (options.MusicVolume)
			m_Settings.MusicVolume = *options.MusicVolume;
		if (options.EffectsVolume)
			m_Settings.EffectsVolume = *options.EffectsVolume;
		if (options.Muted)
			m_Settings.Muted = true;
		m_Settings.Leviathan = options.Leviathan;
		m_Settings.ShotCamera = options.ShotCamera;
		m_Settings.ShotRelative = options.ShotRelative;
		m_Settings.ArtStage = options.ArtStage;
		m_Settings.Distortion = options.Distortion;
		m_Settings.Trails = options.Trails;
		m_Settings.DistortionStage = options.DistortionStage;
		m_Settings.GrassStage = options.GrassStage;
		m_Settings.FireStage = options.FireStage;
		m_Settings.EmoteStage = options.EmoteStage;
		m_Settings.BasicStage = options.BasicStage;
		m_Settings.RiftStage = options.RiftStage;
		m_Settings.ShadeStage = options.ShadeStage;
		m_Settings.GateStage = options.GateStage;
		m_Settings.OpenPanel = options.OpenPanel;
		m_Settings.ShadeStageUnseen = options.ShadeStageUnseen;
		m_Settings.ApexStage = options.ApexStage;
		m_Settings.AshlingStage = options.AshlingStage;
		m_Settings.ChronoStage = options.ChronoStage;
		m_Settings.StageTime = options.StageTime;
		m_Settings.StartMode = options.StartMode;
		m_Settings.Rules = options.Rules;
		m_Settings.Run = options.Run;
		m_Settings.Shore = options.Shore;
		m_ScreenshotPath = options.ScreenshotPath;
		m_ScreenshotFrames = std::max(options.ScreenshotFrames, 1u);
		m_ScreenshotBurst = std::max(options.ScreenshotBurst, 1u);
		m_BurstInterval = options.BurstInterval;
		m_ScreenshotDelay = options.ScreenshotDelay;
		m_AudioCapturePath = options.AudioCapturePath;
		NetLibrary::Initialize();
		NetLibrary::SetSimulation(m_Settings.Simulation);
		m_Steam = std::make_unique<SteamPlatform>(options.Steam);
		m_Steam->EnableAchievements(m_Settings.SaveProfiles);
		if (!m_NamedInSettings && options.Name.empty() && m_Steam->IsReady())
			if (const std::string persona = NameFromPersona(m_Steam->GetPersonaName()); !persona.empty())
				m_Settings.PlayerName = persona;
		if (options.ConnectLobby)
			m_Steam->JoinLobby(*options.ConnectLobby);

		std::string error;
		if (options.ExportProps)
		{
			if (SavePropLibrary(PropLibraryPath, error))
				RDN_LOG("Wrote the built-in prop definitions to {}", PropLibraryPath);
			else
				RDN_LOG_ERROR("Can't export the props: {}", error);
		}
		if (std::filesystem::exists(PropLibraryPath))
		{
			if (LoadPropLibrary(PropLibraryPath, error))
				RDN_LOG("Loaded {} prop definitions from {}", CountCustomProps(), PropLibraryPath);
			else
				RDN_LOG_ERROR("Using the built-in props because {} failed to load: {}", PropLibraryPath, error);
		}

		Rdn::WindowDescription windowDesc;
		windowDesc.Title = "Apex of Magic";
		windowDesc.Width = 1600;
		windowDesc.Height = 900;
		windowDesc.Display = &m_Settings.Display;
		m_Window = std::make_unique<Rdn::Window>(windowDesc);

		Rdn::DeviceConfig deviceConfig;
		deviceConfig.WindowHandle = m_Window->GetHandle();
		deviceConfig.InstanceExtensions = m_Window->GetInstanceExtensions();
		deviceConfig.FramesInFlight = 2;
		deviceConfig.EnableValidation = options.Validation;
		m_Device = std::make_unique<Rdn::Device>(deviceConfig);
		const Rdn::DeviceProperties& gpu = m_Device->GetProperties();
		m_GpuRating = RateGpu(gpu);
		m_RecommendedGraphics = TierForScore(m_GpuRating.Score);
		RDN_LOG("{} is {} with {} MB of device memory and {} shader units, scored {} from its {}{}, recommended graphics tier {}", gpu.Name,
			gpu.Discrete ? "a discrete GPU" : gpu.Integrated ? "an integrated GPU" : "not a GPU", gpu.DeviceLocalMemory >> 20, gpu.ShaderUnits, m_GpuRating.Score,
			GpuRatingSourceNames[size_t(m_GpuRating.Source)], m_GpuRating.Laptop ? " as a laptop part" : "", GraphicsTierNames[size_t(m_RecommendedGraphics)]);
		m_RecommendedTextures = RecommendTextures(gpu);
		const bool gpuChanged = m_GraphicsGpu != gpu.Name;
		if (m_Settings.SaveProfiles && (gpuChanged || !m_GraphicsTier))
			AdoptGraphicsTier();
		if (!m_TexturesStored || (m_Settings.SaveProfiles && gpuChanged))
		{
			m_Settings.Textures = m_TexturesStored ? std::min(m_Settings.Textures, m_RecommendedTextures) : m_RecommendedTextures;
			m_Stored.Textures = m_Settings.Textures;
			m_PreferencesDirty = m_Settings.SaveProfiles;
			m_PreferencesDelay = 0.0f;
			RDN_LOG("Texture quality for {} MB of device memory: {}", gpu.DeviceLocalMemory >> 20, TextureQualityNames[size_t(m_Settings.Textures)]);
		}
		if (options.Textures)
			m_Settings.Textures = TextureQuality(*options.Textures);
		m_LoadedTextures = m_Settings.Textures;
		if (options.Vsync)
			m_Settings.Vsync = *options.Vsync;
		if (options.FrameCap)
			m_Settings.FrameCap = *options.FrameCap;
		if (options.RenderScale)
			m_Settings.RenderScale = *options.RenderScale;
		if (options.Aa)
			m_Settings.Aa = AntiAliasing(*options.Aa);
		if (options.ScreenShake)
			m_Settings.ScreenShake = *options.ScreenShake;
		m_Settings.ShowPerformance = options.ShowPerformance;
		m_PresentQueue = std::make_unique<Rdn::PresentQueue>(m_Device.get(), PresentModeFor(m_Settings.Vsync));
		if (options.Latency)
			m_PresentQueue->SetLatencyMode(Rdn::LatencyMode(*options.Latency));
		if (options.ShaderCache)
			Rdn::ShaderCompiler::SetCacheDirectory(m_Paths.ShaderCache);
		m_Allocator = std::make_unique<Rdn::ResourceAllocator>(m_Device.get());
		m_Graph = std::make_unique<Rdn::RenderGraph>(m_Device.get(), m_Allocator.get());
		m_ProfileGpu = options.ProfileGpu;
		m_Graph->SetTimingEnabled(m_ProfileGpu);

		Timbre::AudioEngineConfig audioConfig;
		if (!m_AudioCapturePath.empty())
		{
			audioConfig.NoOutput = true;
			audioConfig.SampleRate = AudioCaptureRate;
		}
		audioConfig.Log =[](Timbre::LogLevel level, std::string_view message)
		{
			switch (level)
			{
			case Timbre::LogLevel::Info:
				RDN_LOG("Audio: {}", message);
				break;
			case Timbre::LogLevel::Warning:
				RDN_LOG_WARNING("Audio: {}", message);
				break;
			case Timbre::LogLevel::Error:
				RDN_LOG_ERROR("Audio: {}", message);
				break;
			}
		};
		m_Audio = std::make_unique<Timbre::AudioEngine>(audioConfig);
		m_GameAudio = std::make_unique<GameAudio>(*m_Audio);
		m_GameAudio->SetTrace(options.LogAudio);
		ApplyAudioSettings();

		m_DebugUi = std::make_unique<ImGuiLayer>(*m_Device, *m_Allocator, m_PresentQueue->GetSurfaceFormat());
		m_UiRenderer = std::make_unique<UiRenderer>(*m_Device, *m_Allocator, m_PresentQueue->GetSurfaceFormat());
		m_UiAssets = std::make_unique<UiAssets>();
		if (std::string uiError; !m_UiAssets->Load(*m_UiRenderer, uiError))
		{
			RDN_LOG_FATAL("Can't load the UI: {}", uiError);
			std::exit(1);
		}
		m_Ui = std::make_unique<Ui>(*m_UiAssets, *m_Window);
		m_Ui->SetUserScale(float(m_Settings.UiScale) / 100.0f);
		m_Performance = std::make_unique<PerformanceWindow>();
		const bool menuLite = options.MenuLite.value_or(m_GpuRating.Score < GraphicsTierScores[size_t(GraphicsTier::Medium)]);
		m_MenuBackdrop = std::make_unique<MenuBackdrop>(*m_Device, *m_Allocator, m_PresentQueue->GetSurfaceFormat(), menuLite, options.MenuGrains);
		if (options.MenuSeed)
			m_MenuBackdrop->SetSeed(*options.MenuSeed);
		if (options.MenuPalette >= 0)
			m_MenuBackdrop->SetPalette(options.MenuPalette);
		m_MenuBackdrop->SetPolish(options.MenuPolish);
		if (options.MenuLight)
			m_MenuBackdrop->SetLight((*options.MenuLight)[0], (*options.MenuLight)[1]);
		if (options.Shadows)
			m_Settings.Shadows = ShadowQuality(*options.Shadows);
		if (options.Grass)
			m_Settings.Grass = GrassQuality(*options.Grass);
		if (options.Gi)
			m_Settings.Gi = GiQuality(*options.Gi);

		const bool session = options.LightingTest || options.HostPort || options.JoinAddress;
		if (options.Splash.value_or(!session && m_ScreenshotPath.empty()))
		{
			m_Loading = std::async(std::launch::async, [&device = *m_Device, &allocator = *m_Allocator, format = m_PresentQueue->GetSurfaceFormat(), textures = m_LoadedTextures, budget = m_Launch.TextureBudget]
			{
				LowerThreadPriority();
				return LoadWorld(device, allocator, format, textures, budget);
			});
			m_State = std::make_unique<SplashState>(*this);
		}
		else
		{
			AdoptWorld(LoadWorld(*m_Device, *m_Allocator, m_PresentQueue->GetSurfaceFormat(), m_LoadedTextures, m_Launch.TextureBudget));
			m_State = CreateStartState();
		}
	}

	GameApp::LoadedWorld GameApp::LoadWorld(Rdn::Device& device, Rdn::ResourceAllocator& allocator, Rdn::Format format, TextureQuality textures, uint64_t textureBudget)
	{
		const Rdn::Timer timer;
		LoadedWorld world;
		world.Renderer = std::make_unique<WorldRenderer>(device, allocator, format);
		if (!world.Renderer->LoadModels(ModelPacks, textures, textureBudget, world.Error))
			return world;
		RegisterSpellMeshes(*world.Renderer);
		RegisterPeakMeshes(*world.Renderer);
		RegisterLakeMeshes(*world.Renderer);
		world.Renderer->FlushMeshes();
		RDN_LOG("Loaded the world in {:.0f} ms", timer.ElapsedMilliseconds());
		return world;
	}

	void GameApp::AdoptWorld(LoadedWorld world)
	{
		if (!world.Error.empty())
		{
			RDN_LOG_FATAL("Can't load the models: {}", world.Error);
			std::exit(1);
		}
		m_WorldRenderer = std::move(world.Renderer);
		m_WorldRenderer->SetDebugView(DebugView(m_Launch.DebugView));
		m_WorldRenderer->GetDistortion().Enabled = m_Settings.Distortion;
		m_WorldRenderer->GetTrails().Enabled = m_Settings.Trails;
		m_WorldRenderer->GetSun().Enabled = m_Launch.Sun;
		m_WorldRenderer->SetTranslucency(m_Launch.Translucency);
		m_WorldRenderer->SetPointLights(m_Launch.PointLights);
		m_WorldRenderer->SetCulling(m_Launch.Culling);
		m_WorldRenderer->SetLods(m_Launch.Lods);
		m_WorldRenderer->SetGlassModels(m_Launch.Refraction);
		m_WorldRenderer->SetShadowQuality(m_Settings.Shadows);
		m_WorldRenderer->SetGiQuality(m_Settings.Gi);
		m_WorldRenderer->SetGrassQuality(m_Settings.Grass);
		m_WorldRenderer->SetRenderScale(float(m_Settings.RenderScale) / 100.0f);
		m_WorldRenderer->SetAntiAliasing(m_Settings.Aa);
		m_WorldRenderer->SetLakeFullResolution(m_RecommendedGraphics != GraphicsTier::Minimum);
		PostProcess& post = m_WorldRenderer->GetPost();
		post.Brightness = m_Settings.Brightness;
		if (m_Launch.Tonemap)
			post.Tonemap = Tonemapper(*m_Launch.Tonemap);
		if (m_Launch.Exposure)
			post.Exposure = *m_Launch.Exposure;
		post.Grading = m_Launch.Grading;
		if (std::filesystem::exists(GradingLutPath))
		{
			if (std::string lutError; post.LoadGradingLut(GradingLutPath, lutError))
				RDN_LOG("Loaded the grading LUT {}", GradingLutPath);
			else
				RDN_LOG_ERROR("Using the built-in grade because {}", lutError);
		}
	}

	void GameApp::EnsureWorld()
	{
		if (!m_WorldRenderer && m_Loading.valid())
			AdoptWorld(m_Loading.get());
	}

	std::unique_ptr<AppState> GameApp::CreateStartState()
	{
		if (m_Launch.LightingTest || m_Launch.HostPort || m_Launch.JoinAddress)
			EnsureWorld();
		if (m_Launch.LightingTest)
			return std::make_unique<LightingTestState>(*this);
		if (m_Launch.HostPort || m_Launch.JoinAddress)
		{
			SessionConfig config;
			config.Host = m_Launch.HostPort.has_value();
			config.Port = m_Settings.Port;
			config.Address = m_Settings.JoinAddress;
			config.Map = m_Settings.Map;
			config.StartMode = m_Settings.StartMode;
			config.Shore = m_Settings.Shore;
			config.Profile = LoadCharacter(m_Settings.PlayerName, m_Launch.NewCharacter);
			if (m_Launch.Basic)
				config.Profile.Basic = *m_Launch.Basic;
			if (m_Launch.WornOutfit)
				config.Profile.Style.Body = *m_Launch.WornOutfit;
			if (m_Launch.CastFocus)
				config.Profile.Style.Cast = *m_Launch.CastFocus;
			if (m_Launch.WornAura)
				config.Profile.Style.Glow = *m_Launch.WornAura;
			if (m_Launch.WornHeadpiece)
				config.Profile.Style.Crown = *m_Launch.WornHeadpiece;
			return std::make_unique<SessionState>(*this, std::move(config));
		}
		return std::make_unique<MainMenuState>(*this, std::string(), m_Launch.MenuPage);
	}

	CharacterProfile GameApp::LoadCharacter(const std::string& name, bool fresh) const
	{
		if (!fresh && m_Settings.SaveProfiles)
		{
			std::string error;
			if (std::optional<CharacterProfile> profile = LoadProfile(GetProfilePath(name), error))
			{
				profile->Name = name;
				return *profile;
			}
			if (std::filesystem::exists(GetProfilePath(name)))
				RDN_LOG_ERROR("Starting a new character because the save didn't load: {}", error);
		}
		return MakeNewProfile(name);
	}

	void GameApp::JoinFriend(const LobbyJoin& join)
	{
		EnsureWorld();
		m_NextState.reset();
		m_State.reset();
		SessionConfig config;
		config.Host = false;
		config.RelayHost = join.Host;
		config.HostName = join.HostName;
		config.LobbyTicket = join.Ticket;
		config.Profile = LoadCharacter(m_Settings.PlayerName, false);
		m_GameAudio->PlayUi(Cue::MenuStart);
		m_State = std::make_unique<SessionState>(*this, std::move(config));
	}

	void GameApp::SaveCharacter(const CharacterProfile& profile) const
	{
		if (!m_Settings.SaveProfiles)
			return;
		std::string error;
		if (!SaveProfile(GetProfilePath(profile.Name), profile, error))
			RDN_LOG_ERROR("Can't save the character: {}", error);
	}

	GameApp::~GameApp()
	{
		if (m_PreferencesDirty)
			SavePreferences();
		if (m_Loading.valid())
			m_Loading.get();
		m_NextState.reset();
		m_State.reset();
		m_Steam.reset();
		m_Device->WaitIdle();
		m_MenuBackdrop.reset();
		m_WorldRenderer.reset();
		m_Ui.reset();
		m_UiAssets.reset();
		m_UiRenderer.reset();
		m_DebugUi.reset();
		m_Graph->ReleaseTransientResources();
		m_Allocator->FreeResources();
		m_GameAudio.reset();
		m_Audio.reset();
		NetLibrary::Shutdown();
	}

	void GameApp::ApplyAudioSettings()
	{
		m_Audio->GetMasterBus().SetVolume(m_Settings.Muted ? 0.0f : m_Settings.Volume);
		m_GameAudio->SetMix(m_Settings.MusicVolume, m_Settings.EffectsVolume);
	}

	void GameApp::ApplyVisualSettings()
	{
		if (m_WorldRenderer)
		{
			m_WorldRenderer->SetShadowQuality(m_Settings.Shadows);
			m_WorldRenderer->SetGiQuality(m_Settings.Gi);
			m_WorldRenderer->SetGrassQuality(m_Settings.Grass);
			m_WorldRenderer->SetRenderScale(float(m_Settings.RenderScale) / 100.0f);
			m_WorldRenderer->SetAntiAliasing(m_Settings.Aa);
			m_WorldRenderer->SetLakeFullResolution(m_RecommendedGraphics != GraphicsTier::Minimum);
			m_WorldRenderer->GetPost().Brightness = m_Settings.Brightness;
		}
		m_Ui->SetUserScale(float(m_Settings.UiScale) / 100.0f);
		m_PresentQueue->SetPresentMode(PresentModeFor(m_Settings.Vsync));
	}

	const std::vector<Rdn::MonitorInfo>& GameApp::GetMonitors()
	{
		if (m_Uptime - m_MonitorsChecked > 2.0)
		{
			m_Monitors = m_Window->GetMonitors();
			m_MonitorsChecked = m_Uptime;
		}
		return m_Monitors;
	}

	void GameApp::ChangeDisplay(const Rdn::DisplaySettings& display)
	{
		if (display == m_Settings.Display)
			return;
		if (!m_DisplayRevert)
			m_DisplayRevert = m_Settings.Display;
		m_DisplayCountdown = DisplayConfirmSeconds;
		m_Settings.Display = display;
		m_Window->SetDisplay(display);
		m_MonitorsChecked = -10.0;
		RDN_LOG("Display: {} on monitor {} at {}x{} {} Hz", DisplayModeNames[size_t(display.Mode)], display.Monitor, display.Resolution.Width, display.Resolution.Height, display.Resolution.RefreshRate);
	}

	void GameApp::DrawDisplayPrompt(float dt)
	{
		if (!m_DisplayRevert)
			return;
		if (*m_DisplayRevert == m_Settings.Display)
		{
			m_DisplayRevert.reset();
			return;
		}
		m_DisplayCountdown -= std::min(dt, 0.1f);
		Ui& ui = *m_Ui;
		const UiLayer layer = ui.GetLayer();
		ui.SetLayer(UiLayer::Overlay);
		UiDrawList& draw = ui.Draw();
		const UiRect screen = ui.GetScreen();
		draw.Veil(screen, 1.0f);
		ui.Block(screen);
		const UiRect panel = UiRect::Centered(screen.Center(), { 520.0f, 214.0f });
		ui.Panel(panel, 16.0f);
		UiRect content = panel.Shrink(32.0f, 26.0f);
		TextStyle title = Theme::Title(26.0f);
		title.Tracking = 2.0f;
		draw.Text({ content.X, content.Y }, "Keep these display settings?", title);
		content.CutTop(46.0f);
		const int seconds = std::max(int(std::ceil(m_DisplayCountdown)), 0);
		draw.TextWrapped(content.CutTop(44.0f), std::format("The previous settings come back in {} second{} unless you keep these.", seconds, seconds == 1 ? "" : "s"), Theme::Body(15.5f, Theme::Muted));
		UiRect buttons = content.CutBottom(46.0f);
		const bool keep = ui.Button(Ui::MakeId("display.keep"), buttons.CutLeft(buttons.W * 0.5f - 8.0f), "Keep", ButtonKind::Primary);
		buttons.CutLeft(16.0f);
		const bool revert = ui.Button(Ui::MakeId("display.revert"), buttons, "Revert") || m_DisplayCountdown <= 0.0f;
		ui.SetLayer(layer);
		if (keep)
		{
			m_DisplayRevert.reset();
			RememberSettings(SettingsGroup::Display);
		}
		else if (revert)
		{
			m_Settings.Display = *m_DisplayRevert;
			m_DisplayRevert.reset();
			m_Window->SetDisplay(m_Settings.Display);
			m_MonitorsChecked = -10.0;
		}
	}

	void GameApp::UpdatePad(float dt)
	{
		using Rdn::GamepadButton;
		const bool active = m_Controls->UsingGamepad() && !m_Controls->Captures() && m_Window->IsFocused();
		m_PadPointer = active && (m_State->WantsPointer() || m_DisplayRevert.has_value());
		const auto tap = [](Rdn::KeyCode key)
		{
			Rdn::Input::InjectKey(key, true);
			Rdn::Input::InjectKey(key, false);
		};
		if (m_PadClick && (!m_PadPointer || Rdn::Input::IsButtonReleased(GamepadButton::A) || !Rdn::Input::IsButtonDown(GamepadButton::A)))
		{
			Rdn::Input::InjectKey(Rdn::KeyCode::MouseLeft, false);
			m_PadClick = false;
		}
		if (!active)
			return;
		if (Rdn::Input::IsButtonPressed(GamepadButton::Start))
			tap(Rdn::KeyCode::Escape);
		if (!m_PadPointer)
			return;
		if (Rdn::Input::IsButtonPressed(GamepadButton::B))
			tap(Rdn::KeyCode::Escape);
		const glm::vec2 stick = m_Controls->Stick(false);
		const float push = glm::length(stick);
		const Rdn::Extent2D extent = m_PresentQueue->GetExtent();
		if (push > 0.0f && extent.Width > 0 && extent.Height > 0)
		{
			const float speed = PadCursorSpeed * m_Ui->GetScale() * (0.25f + 0.75f * push * push);
			const glm::vec2 mouse(Rdn::Input::GetMouseX(), Rdn::Input::GetMouseY());
			const glm::vec2 next = glm::clamp(mouse + stick * speed * dt, glm::vec2(0.0f), glm::vec2(float(extent.Width) - 1.0f, float(extent.Height) - 1.0f));
			m_Window->SetCursorPosition(next.x, next.y);
		}
		if (const float scroll = m_Controls->Stick(true).y; scroll != 0.0f)
			Rdn::Input::InjectScroll(0.0f, -scroll * PadScrollSpeed * dt);
		if (Rdn::Input::IsButtonPressed(GamepadButton::A))
		{
			Rdn::Input::InjectKey(Rdn::KeyCode::MouseLeft, true);
			m_PadClick = true;
		}
		if (Rdn::Input::IsButtonPressed(GamepadButton::X))
			tap(Rdn::KeyCode::MouseRight);
	}

	void GameApp::AdoptGraphicsTier()
	{
		const GraphicsPreset previous = m_GraphicsTier ? RecommendPreset(*m_GraphicsTier, GetDisplayPixels()) : m_LegacyGraphicsTier ? LegacyGraphicsPresets[*m_LegacyGraphicsTier] : GraphicsPreset{};
		const GraphicsPreset next = GetRecommendedPreset();
		if (m_Settings.Shadows == previous.Shadows)
			m_Settings.Shadows = next.Shadows;
		if (m_Settings.Gi == previous.Gi)
			m_Settings.Gi = next.Gi;
		if (m_Settings.FrameCap == previous.FrameCap)
			m_Settings.FrameCap = next.FrameCap;
		if (m_Settings.RenderScale == previous.RenderScale)
			m_Settings.RenderScale = next.RenderScale;
		if (m_Settings.Grass == previous.Grass)
			m_Settings.Grass = next.Grass;
		if (m_Settings.Aa == previous.Aa)
			m_Settings.Aa = next.Aa;
		m_Stored.Shadows = m_Settings.Shadows;
		m_Stored.Gi = m_Settings.Gi;
		m_Stored.FrameCap = m_Settings.FrameCap;
		m_Stored.RenderScale = m_Settings.RenderScale;
		m_Stored.Aa = m_Settings.Aa;
		m_Stored.Grass = m_Settings.Grass;
		m_GraphicsGpu = m_Device->GetProperties().Name;
		m_GraphicsTier = m_RecommendedGraphics;
		m_PreferencesDirty = true;
		m_PreferencesDelay = 0.0f;
		m_LegacyGraphicsTier.reset();
		RDN_LOG("Graphics for this GPU: dynamic lighting {}, shadows {}, frame cap {}, render scale {}%, anti-aliasing {}", GiQualityNames[size_t(m_Settings.Gi)], ShadowQualityNames[size_t(m_Settings.Shadows)], m_Settings.FrameCap, m_Settings.RenderScale,
			AntiAliasingNames[size_t(m_Settings.Aa)]);
	}

	uint64_t GameApp::GetDisplayPixels()
	{
		const Rdn::VideoMode& chosen = m_Settings.Display.Resolution;
		if (m_Settings.Display.Mode == Rdn::DisplayMode::Fullscreen && chosen.Width > 0)
			return uint64_t(chosen.Width) * chosen.Height;
		const std::vector<Rdn::MonitorInfo>& monitors = GetMonitors();
		if (const uint32_t index = m_Window->GetMonitorIndex(); index < monitors.size())
			return uint64_t(monitors[index].Current.Width) * monitors[index].Current.Height;
		return uint64_t(m_Window->Width()) * m_Window->Height();
	}

	uint64_t GameApp::GetTextureBytes(TextureQuality quality) const
	{
		return m_WorldRenderer ? m_WorldRenderer->GetTextureBytes(quality) : 0;
	}

	std::pair<uint64_t, uint64_t> GameApp::GetTextureResidency() const
	{
		return m_WorldRenderer ? std::pair(m_WorldRenderer->GetResidentTextureBytes(), m_WorldRenderer->GetTextureBudget()) : std::pair<uint64_t, uint64_t>();
	}

	GraphicsPreset GameApp::GetRecommendedPreset()
	{
		return RecommendPreset(m_RecommendedGraphics, GetDisplayPixels());
	}

	void GameApp::ApplyRecommendedGraphics()
	{
		const GraphicsPreset preset = GetRecommendedPreset();
		m_Settings.Shadows = preset.Shadows;
		m_Settings.Gi = preset.Gi;
		m_Settings.FrameCap = preset.FrameCap;
		m_Settings.RenderScale = preset.RenderScale;
		m_Settings.Aa = preset.Aa;
		m_Settings.Grass = preset.Grass;
		m_Settings.Textures = m_RecommendedTextures;
		ApplyVisualSettings();
		RememberSettings(SettingsGroup::Visuals);
	}

	void GameApp::ChangeState(std::unique_ptr<AppState> state)
	{
		m_NextState = std::move(state);
	}

	void GameApp::FadeFromBlack(float seconds)
	{
		m_Curtain = 1.0f;
		m_CurtainSeconds = std::max(seconds, 0.01f);
	}

	int GameApp::Run()
	{
		m_Clock.Reset();
		double previous = 0.0;
		while (m_Running && !m_Window->IsClosed())
		{
			if (!m_Window->IsMinimized())
				m_PresentQueue->WaitForLatency(double(m_RefreshRate));
			m_Window->PollEvents();
			NetLibrary::RunCallbacks();
			const double now = m_Clock.ElapsedSeconds();
			m_Uptime = now;
			const double interval = now - previous;
			previous = now;

			const bool minimized = m_Window->IsMinimized();
			const bool background = !minimized && !m_Window->IsFocused() && m_ScreenshotPath.empty() && !m_State->NeedsFullRate();
			if (now - m_RefreshCheck >= 1.0)
			{
				m_RefreshRate = m_Window->GetRefreshRate();
				m_RefreshCheck = now;
			}
			double paced = interval;
			if (m_Settings.Vsync && !minimized && !background && m_PresentQueue->GetPresentMode() == Rdn::PresentMode::Fifo)
				paced = m_Pacer.Pace(interval, double(m_RefreshRate));
			else
				m_Pacer.Reset();
			const float dt = float(std::min(paced, 0.25));
			Frame(dt, minimized);
			if (m_NextState)
				m_State = std::move(m_NextState);
			double slept = 0.0;
			if (minimized)
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
			else if (background)
				slept = m_Limiter.Wait(BackgroundFrameRate);
			else if (!m_Settings.Vsync)
				slept = m_Limiter.Wait(double(m_Settings.FrameCap));
			if (m_Settings.ShowPerformance && !minimized)
			{
				m_FrameTiming.Interval = float(interval * 1000.0);
				m_FrameTiming.Sleep = float(slept * 1000.0);
				m_Performance->Record(m_FrameTiming, m_Graph->GetPassTimings());
			}
		}
		if (!m_AudioCapturePath.empty())
			SaveAudioCapture();
		return 0;
	}

	void GameApp::CaptureAudio(float dt)
	{
		m_AudioClock += dt;
		const uint64_t due = uint64_t(m_AudioClock * double(AudioCaptureRate));
		if (due < m_AudioCaptured + 512)
			return;
		const uint32_t frames = uint32_t(due - m_AudioCaptured);
		const size_t offset = m_AudioCapture.size();
		m_AudioCapture.resize(offset + size_t(frames) * 2);
		m_Audio->Render(m_AudioCapture.data() + offset, frames);
		m_AudioCaptured = due;
	}

	void GameApp::SaveAudioCapture() const
	{
		std::ofstream file(m_AudioCapturePath, std::ios::binary);
		const auto write = [&](const auto& value) { file.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
		const uint32_t bytes = uint32_t(m_AudioCapture.size() * sizeof(float));
		file.write("RIFF", 4);
		write(uint32_t(36 + bytes));
		file.write("WAVEfmt ", 8);
		write(uint32_t(16));
		write(uint16_t(3));
		write(uint16_t(2));
		write(AudioCaptureRate);
		write(uint32_t(AudioCaptureRate * 2 * sizeof(float)));
		write(uint16_t(2 * sizeof(float)));
		write(uint16_t(32));
		file.write("data", 4);
		write(bytes);
		file.write(reinterpret_cast<const char*>(m_AudioCapture.data()), bytes);
		if (file)
			RDN_LOG("Audio capture saved to {} ({:.1f} s)", m_AudioCapturePath, double(m_AudioCapture.size() / 2) / double(AudioCaptureRate));
		else
			RDN_LOG_ERROR("Can't save the audio capture to {}", m_AudioCapturePath);
	}

	void GameApp::ProfileGpu()
	{
		const std::vector<Rdn::PassTiming>& timings = m_Graph->GetPassTimings();
		if (timings.empty())
			return;
		for (const Rdn::PassTiming& timing : timings)
		{
			const auto it = std::find_if(m_ProfileTotals.begin(), m_ProfileTotals.end(), [&](const auto& entry) { return entry.first == timing.Name; });
			if (it == m_ProfileTotals.end())
				m_ProfileTotals.emplace_back(timing.Name, timing.Milliseconds);
			else
				it->second += timing.Milliseconds;
		}
		m_ProfileFrames++;
		if (m_Uptime - m_ProfileStart < 2.0)
			return;
		std::string line;
		double total = 0.0;
		for (const auto& [name, sum] : m_ProfileTotals)
		{
			total += sum / m_ProfileFrames;
			line += std::format("{} {:.3f}, ", name, sum / m_ProfileFrames);
		}
		RDN_LOG("GPU ms over {} frames: {}total {:.3f}", m_ProfileFrames, line, total);
		m_ProfileTotals.clear();
		m_ProfileFrames = 0;
		m_ProfileStart = m_Uptime;
	}

	bool GameApp::UiWantsMouse() const
	{
		return m_Ui->WantsMouse() || m_DebugUi->WantsMouse();
	}

	bool GameApp::UiWantsKeyboard() const
	{
		return m_Ui->WantsKeyboard() || m_DebugUi->WantsKeyboard();
	}

	void GameApp::Frame(float dt, bool minimized)
	{
		const double start = m_Clock.ElapsedSeconds();
		if (m_Loading.valid() && m_Loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
			AdoptWorld(m_Loading.get());
		m_Controls->Update();
		UpdatePad(dt);
		if (Rdn::Input::IsKeyPressed(Rdn::KeyCode::F2) && !UiWantsKeyboard() && !m_Controls->Captures())
			m_Settings.ShowPerformance = !m_Settings.ShowPerformance;
		m_Graph->SetTimingEnabled(m_ProfileGpu || m_Settings.ShowPerformance || m_MenuGoverning);
		const Rdn::Extent2D extent = m_PresentQueue->GetExtent();
		m_DebugUi->BeginFrame(dt, extent);
		m_Ui->BeginFrame(dt, glm::vec2(float(extent.Width), float(extent.Height)), !m_DebugUi->WantsMouse());
		m_Steam->Update(dt);
		if (m_WorldRenderer)
			if (const std::optional<LobbyJoin> join = m_Steam->TakeJoin())
				JoinFriend(*join);
		m_State->Update(dt);
		m_State->DrawUi();
		DrawDisplayPrompt(dt);
		if (m_Controls->TakeChanged())
			RememberSettings(SettingsGroup::Controls);
		if (m_Curtain > 0.0f)
		{
			const glm::vec2 size = m_Ui->GetSize();
			m_Ui->Draw(UiLayer::Overlay).Rect({ 0.0f, 0.0f, size.x, size.y }, RectStyle{ .Fill = Rgba(0.0f, 0.0f, 0.0f, m_Curtain * m_Curtain * (3.0f - 2.0f * m_Curtain)) });
			m_Curtain = std::max(m_Curtain - dt / m_CurtainSeconds, 0.0f);
		}
		if (m_Settings.ShowPerformance)
			m_Performance->Draw(*this, m_Settings.ShowPerformance);
		m_Ui->EndFrame();
		m_DebugUi->EndFrame();
		if (m_Ui->TakeClicks() > 0)
			m_GameAudio->PlayClick();
		if (const int hover = m_Ui->TakeHover(); hover >= 0)
			m_GameAudio->PlayHover(hover);
		if (m_PreferencesDirty && (m_PreferencesDelay -= dt) <= 0.0f)
			SavePreferences();
		m_GameAudio->Update(dt);
		m_Audio->Update();
		if (!m_AudioCapturePath.empty())
			CaptureAudio(dt);
		m_FrameTiming.Update = float((m_Clock.ElapsedSeconds() - start) * 1000.0);
		if (!minimized)
			RenderFrame();
	}

	void GameApp::RenderFrame()
	{
		if (m_PresentQueue->NeedsRecreate() && !m_PresentQueue->Recreate())
			return;
		const double begin = m_Clock.ElapsedSeconds();
		std::optional<Rdn::FrameContext> frame = m_PresentQueue->BeginFrame();
		if (!frame)
			return;
		const double acquired = m_Clock.ElapsedSeconds();

		m_Graph->Reset();
		const Rdn::RGImage backbuffer = m_Graph->ImportBackbuffer(*frame);
		const bool drewScene = m_State->Render(*m_Graph, backbuffer, frame->PresentExtent, frame->FrameIndex);
		m_Ui->Collect(m_UiPrimitives);
		m_UiRenderer->Render(*m_Graph, backbuffer, frame->FrameIndex, m_UiPrimitives, m_Ui->GetSize(), m_Ui->GetScale(), m_Ui->GetTime(), !drewScene, m_MenuBackdrop->TakeLight(), m_Ui->GetOpacity());
		m_DebugUi->Render(*m_Graph, backbuffer, frame->FrameIndex, false);
		const double due = m_ScreenshotDelay + double(m_Captures.size()) * m_BurstInterval;
		const bool capture = !m_ScreenshotPath.empty() && ++m_RenderedFrames >= m_ScreenshotFrames && m_Uptime >= due && m_Captures.size() < m_ScreenshotBurst;
		if (capture)
			CaptureFrame(backbuffer, frame->PresentExtent);
		m_Graph->Execute(frame->Cmd, frame->FrameIndex);
		const double recorded = m_Clock.ElapsedSeconds();
		m_PresentQueue->Submit();
		const double presented = m_Clock.ElapsedSeconds();
		m_FrameTiming.Render = float((recorded - acquired) * 1000.0);
		m_FrameTiming.Wait = float((acquired - begin + presented - recorded) * 1000.0);
		if (m_ProfileGpu)
			ProfileGpu();
		m_MenuGoverning = m_MenuBackdrop->TakeGoverning();
		if (m_MenuGoverning && m_Graph->IsTimingEnabled())
			if (const std::vector<Rdn::PassTiming>& timings = m_Graph->GetPassTimings(); !timings.empty())
			{
				float span = 0.0f;
				for (const Rdn::PassTiming& timing : timings)
					span = std::max(span, timing.Start + timing.Milliseconds);
				m_MenuBackdrop->RecordGpu(span);
			}
		if (capture && m_Captures.size() == m_ScreenshotBurst)
			SaveCapture();
	}

	void GameApp::CaptureFrame(Rdn::RGImage backbuffer, Rdn::Extent2D extent)
	{
		auto& image = m_Captures.emplace_back(std::make_unique<Rdn::GpuImage>());
		m_Allocator->CreateGpuImage(image.get(), Rdn::GpuImageDesc{
			.ImageSize = { extent.Width, extent.Height, 1 },
			.Format = m_PresentQueue->GetSurfaceFormat(),
			.UsageFlags = Rdn::ImageUsage::TransferDst | Rdn::ImageUsage::TransferSrc,
		});
		const Rdn::RGImage target = m_Graph->ImportImage("Screenshot", image.get());
		m_Graph->AddPass("Screenshot", Rdn::PassType::Transfer,
			[=](Rdn::PassBuilder& builder)
			{
				builder.UseImage(backbuffer, Rdn::RGImageUsage::TransferSrc);
				builder.UseImage(target, Rdn::RGImageUsage::TransferDst);
				builder.NeverCull();
			},
			[=](Rdn::CommandBuffer& cmd, const Rdn::PassContext& context)
			{
				cmd.BlitImage(context.GetImage(backbuffer), context.GetImageExtent(backbuffer), context.GetImage(target), context.GetImageExtent(target), Rdn::Filter::Nearest);
			});
	}

	void GameApp::SaveCapture()
	{
		m_Device->WaitIdle();
		const std::filesystem::path base(m_ScreenshotPath);
		for (size_t index = 0; index < m_Captures.size(); index++)
		{
			Rdn::GpuImage& image = *m_Captures[index];
			std::vector<uint8_t> pixels = m_Allocator->GetImageData(&image);
			const Rdn::Extent3D size = image.GetImageSize();
			const Rdn::Format format = image.GetFormat();
			const bool swizzle = format == Rdn::Format::B8G8R8A8_Unorm || format == Rdn::Format::B8G8R8A8_Srgb;
			for (size_t i = 0; i + 3 < pixels.size(); i += 4)
			{
				if (swizzle)
					std::swap(pixels[i], pixels[i + 2]);
				pixels[i + 3] = 255;
			}
			const std::string path = m_Captures.size() == 1 ? m_ScreenshotPath
				: (base.parent_path() / (base.stem().string() + "_" + std::to_string(index) + base.extension().string())).string();
			if (!pixels.empty() && stbi_write_png(path.c_str(), int(size.Width), int(size.Height), 4, pixels.data(), int(size.Width) * 4))
				RDN_LOG("Screenshot saved to {} after {} frames", path, m_RenderedFrames - uint32_t(m_Captures.size() - 1 - index));
			else
				RDN_LOG_ERROR("Can't save the screenshot to {}", path);
			m_Allocator->ReleaseResource(&image);
		}
		m_Captures.clear();
		m_Running = false;
	}
}
