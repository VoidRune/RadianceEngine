#include "SettingsUi.h"
#include "App/GameApp.h"
#include "App/Version.h"
#include "UI/Ui.h"
#include "UI/UiAssets.h"
#include <GameShared/Net/Protocol.h>
#include <GameShared/Net/Transport.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>
#include <iterator>
#include <string>
#include <vector>

namespace Game
{
	namespace
	{
		constexpr const char* ShadowOptions[] = { "Off", "Low", "High" };
		constexpr const char* GiOptions[] = { "Off", "Low", "Medium", "High" };
		constexpr const char* AntiAliasingOptions[] = { "Off", "SMAA", "SSAA 1.5x", "SSAA 2x" };
		constexpr const char* GrassOptions[] = { "Off", "Low", "High" };
		constexpr const char* TextureOptions[] = { "Low", "Medium", "High", "Ultra" };
		constexpr const char* DisplayModeOptions[] = { "Windowed", "Borderless", "Fullscreen" };
		constexpr const char* UiScaleOptions[] = { "80%", "90%", "100%", "110%", "120%" };
		constexpr uint32_t UiScaleValues[] = { 80, 90, 100, 110, 120 };
		constexpr const char* TabNames[] = { "Display", "Graphics", "Sound", "Controls" };
		static_assert(std::size(ShadowOptions) == size_t(ShadowQuality::Count) && std::size(GiOptions) == size_t(GiQuality::Count) && std::size(AntiAliasingOptions) == size_t(AntiAliasing::Count));
		static_assert(std::size(GrassOptions) == size_t(GrassQuality::Count) && std::size(UiScaleOptions) == std::size(UiScaleValues));
		static_assert(std::size(TextureOptions) == size_t(TextureQuality::Count));
		constexpr float LabelWidth = 170.0f;
		constexpr float BlackHidden = 0.012f;
		constexpr float BlackBarely = 0.035f;

		struct SettingsView
		{
			int Tab = 0;
			bool Calibrating = false;
			std::array<float, std::size(TabNames)> Heights{};
		};

		SettingsView s_View;

		class Rows
		{
		public:
			Rows(Ui& ui, UiRect& area) : m_Ui(ui), m_Area(area) {}

			UiRect Row(std::string_view label, float height = 36.0f)
			{
				UiRect line = m_Area.CutTop(height);
				m_Ui.Draw().TextAligned(line.CutLeft(LabelWidth), label, Theme::Body(16.0f, Theme::Text), { 0.0f, 0.5f });
				return line;
			}

			void Section(std::string_view title)
			{
				if (!m_First)
					m_Area.CutTop(14.0f);
				m_First = false;
				m_Ui.Separator(m_Area.CutTop(22.0f), title);
				m_Area.CutTop(6.0f);
			}

			UiRect& Area() { return m_Area; }

		private:
			Ui& m_Ui;
			UiRect& m_Area;
			bool m_First = true;
		};

		std::string Percent(float value)
		{
			return std::format("{:.0f}%", double(value) * 100.0);
		}

		std::string ModeLabel(const Rdn::VideoMode& mode, bool refresh)
		{
			return refresh && mode.RefreshRate > 0 ? std::format("{} \xC3\x97 {}  {} Hz", mode.Width, mode.Height, mode.RefreshRate) : std::format("{} \xC3\x97 {}", mode.Width, mode.Height);
		}

		float BrightnessLevel(float level, float brightness)
		{
			return std::pow(level, 1.0f / brightness);
		}

		void DrawCalibration(Ui& ui, GameApp& app, Rows& rows)
		{
			Settings& settings = app.GetSettings();
			UiDrawList& draw = ui.Draw();
			UiRect& area = rows.Area();
			rows.Section("BRIGHTNESS");
			draw.TextWrapped(area.CutTop(64.0f), "Move the slider until the left sigil is barely visible while the right one stays hidden. Then press Done.", Theme::Body(15.0f, Theme::Muted));
			area.CutTop(8.0f);
			const UiRect box = area.CutTop(190.0f);
			draw.Rect(box, { .Fill = Rgba(0.0f, 0.0f, 0.0f, 1.0f), .Border = WithAlpha(Theme::Edge, 0.6f), .BorderWidth = 1.0f, .Chamfer = 8.0f });
			const auto mark = [&](float x, float level)
			{
				const float value = BrightnessLevel(level, settings.Brightness);
				const UiColor color = Rgba(value, value, value, 1.0f);
				const glm::vec2 center(box.X + box.W * x, box.Center().y);
				draw.Diamond(center, 88.0f, color);
				draw.Icon(UiIcon::MagicPortal, UiRect::Centered(center, glm::vec2(46.0f)), { .Color = Rgba(0.0f, 0.0f, 0.0f, 1.0f), .ColorBottom = Rgba(0.0f, 0.0f, 0.0f, 1.0f) });
			};
			mark(0.3f, BlackBarely);
			mark(0.7f, BlackHidden);
			area.CutTop(16.0f);
			float brightness = settings.Brightness;
			if (ui.Slider(Ui::MakeId("settings.brightness.calibrate"), rows.Row("Brightness"), brightness, MinBrightness, MaxBrightness, Percent(brightness)))
			{
				settings.Brightness = std::round(brightness * 50.0f) / 50.0f;
				app.ApplyVisualSettings();
				app.RememberSettings(SettingsGroup::Visuals);
			}
			area.CutTop(12.0f);
			UiRect buttons = area.CutTop(42.0f);
			if (ui.Button(Ui::MakeId("settings.brightness.done"), buttons.CutLeft(150.0f), "Done", ButtonKind::Primary))
				s_View.Calibrating = false;
			buttons.CutLeft(12.0f);
			if (ui.Button(Ui::MakeId("settings.brightness.default"), buttons.CutLeft(150.0f), "Default"))
			{
				settings.Brightness = 1.0f;
				app.ApplyVisualSettings();
				app.RememberSettings(SettingsGroup::Visuals);
			}
		}

		void DrawDisplayTab(Ui& ui, GameApp& app, Rows& rows)
		{
			if (s_View.Calibrating)
				return DrawCalibration(ui, app, rows);
			Settings& settings = app.GetSettings();
			UiDrawList& draw = ui.Draw();
			const std::vector<Rdn::MonitorInfo>& monitors = app.GetMonitors();
			Rdn::DisplaySettings display = settings.Display;
			bool displayChanged = false;

			rows.Section("SCREEN");
			int mode = int(display.Mode);
			if (ui.Choice(Ui::MakeId("settings.displaymode"), rows.Row("Display mode").CutLeft(230.0f), mode, DisplayModeOptions))
			{
				display.Mode = Rdn::DisplayMode(mode);
				display.Resolution = {};
				displayChanged = true;
			}
			if (monitors.size() > 1 && display.Mode != Rdn::DisplayMode::Windowed)
			{
				std::vector<std::string> names;
				for (size_t i = 0; i < monitors.size(); i++)
					names.push_back(std::format("{}  {}", i + 1, monitors[i].Name));
				std::vector<const char*> options;
				for (const std::string& name : names)
					options.push_back(name.c_str());
				int monitor = int(std::min<size_t>(display.Monitor, monitors.size() - 1));
				if (ui.Choice(Ui::MakeId("settings.monitor"), rows.Row("Monitor").CutLeft(230.0f), monitor, options))
				{
					display.Monitor = uint32_t(monitor);
					display.Resolution = {};
					displayChanged = true;
				}
			}
			const Rdn::MonitorInfo* screen = monitors.empty() ? nullptr : &monitors[std::min<size_t>(display.Monitor, monitors.size() - 1)];
			const UiRect resolutionRow = rows.Row("Resolution");
			if (display.Mode == Rdn::DisplayMode::Borderless || !screen)
				draw.TextAligned(resolutionRow, screen ? "Desktop, " + ModeLabel(screen->Current, false) : std::string("Desktop"), Theme::Body(15.0f, Theme::Muted), { 0.0f, 0.5f });
			else
			{
				const bool fullscreen = display.Mode == Rdn::DisplayMode::Fullscreen;
				std::vector<Rdn::VideoMode> modes{ Rdn::VideoMode{} };
				for (const Rdn::VideoMode& candidate : screen->Modes)
				{
					Rdn::VideoMode entry = candidate;
					if (!fullscreen)
					{
						entry.RefreshRate = 0;
						if (entry.Width > screen->WorkArea.Width || entry.Height > screen->WorkArea.Height || entry.Width < 800)
							continue;
					}
					if (std::find(modes.begin(), modes.end(), entry) == modes.end())
						modes.push_back(entry);
				}
				std::vector<std::string> labels;
				for (const Rdn::VideoMode& entry : modes)
					labels.push_back(entry.Width == 0 ? (fullscreen ? "Desktop, " + ModeLabel(screen->Current, true) : std::string("Remembered size")) : ModeLabel(entry, fullscreen));
				std::vector<const char*> options;
				for (const std::string& label : labels)
					options.push_back(label.c_str());
				const auto found = std::find(modes.begin(), modes.end(), display.Resolution);
				int index = found == modes.end() ? 0 : int(found - modes.begin());
				if (ui.Choice(Ui::MakeId("settings.resolution"), UiRect(resolutionRow).CutLeft(std::min(resolutionRow.W, 290.0f)), index, options))
				{
					display.Resolution = modes[size_t(index)];
					displayChanged = true;
				}
			}
			if (displayChanged)
				app.ChangeDisplay(display);

			bool visuals = false;
			visuals |= ui.Checkbox(Ui::MakeId("settings.vsync"), rows.Row("Vsync", 34.0f), "Wait for the monitor's refresh", settings.Vsync);
			const UiRect cap = rows.Row("Frame cap");
			if (settings.Vsync)
				draw.TextAligned(cap, "Turn vsync off to cap the frame rate", Theme::Body(15.0f, Theme::Faint), { 0.0f, 0.5f });
			else
			{
				float frames = float(settings.FrameCap);
				if (ui.Slider(Ui::MakeId("settings.framecap"), cap, frames, float(MinFrameCap), float(MaxFrameCap), std::format("{} fps", settings.FrameCap)))
				{
					settings.FrameCap = uint32_t(std::lround(frames));
					visuals = true;
				}
			}

			rows.Section("INTERFACE");
			const auto scaleAt = std::find(std::begin(UiScaleValues), std::end(UiScaleValues), settings.UiScale);
			int scale = scaleAt == std::end(UiScaleValues) ? 2 : int(scaleAt - std::begin(UiScaleValues));
			if (ui.Choice(Ui::MakeId("settings.uiscale"), rows.Row("Interface size").CutLeft(230.0f), scale, UiScaleOptions))
			{
				settings.UiScale = UiScaleValues[size_t(scale)];
				visuals = true;
			}
			UiRect brightnessRow = rows.Row("Brightness");
			const UiRect calibrate = brightnessRow.CutRight(104.0f);
			brightnessRow.CutRight(10.0f);
			float brightness = settings.Brightness;
			if (ui.Slider(Ui::MakeId("settings.brightness"), brightnessRow, brightness, MinBrightness, MaxBrightness, Percent(brightness)))
			{
				settings.Brightness = std::round(brightness * 50.0f) / 50.0f;
				visuals = true;
			}
			if (ui.Button(Ui::MakeId("settings.calibrate"), calibrate.Shrink(0.0f, 3.0f), "Calibrate"))
				s_View.Calibrating = true;
			if (ui.Slider(Ui::MakeId("settings.shake"), rows.Row("Screen shake"), settings.ScreenShake, 0.0f, 1.0f, Percent(settings.ScreenShake)))
			{
				settings.ScreenShake = std::round(settings.ScreenShake * 20.0f) / 20.0f;
				visuals = true;
			}
			visuals |= ui.Checkbox(Ui::MakeId("settings.controls"), rows.Row("Hints", 34.0f), "Show the controls in a corner", settings.ShowControls);
			if (visuals)
			{
				app.ApplyVisualSettings();
				app.RememberSettings(SettingsGroup::Visuals);
			}
		}

		void DrawGraphicsTab(Ui& ui, GameApp& app, Rows& rows)
		{
			Settings& settings = app.GetSettings();
			UiDrawList& draw = ui.Draw();
			rows.Section("QUALITY");
			bool visuals = false;
			const Rdn::Extent2D extent = app.GetExtent();
			const GraphicsCost cost = EstimateGraphicsCost(settings.Shadows, settings.Gi, settings.Grass, settings.Aa, settings.RenderScale, app.GetGpuRating().Score, extent.Width, extent.Height);
			const auto costHint = [&](UiRect row, float ms)
			{
				if (ms >= 0.05f)
					draw.TextAligned(UiRect{ row.X - 100.0f, row.Y, 88.0f, row.H }, std::format("+{:.1f} ms", ms), Theme::Body(13.5f, ms >= 6.0f ? Theme::Danger : ms >= 3.0f ? Theme::Warning : Theme::Faint), { 1.0f, 0.5f });
			};
			int shadows = int(settings.Shadows);
			UiRect shadowRow = rows.Row("Shadows");
			costHint(shadowRow, cost.Shadows);
			if (ui.Choice(Ui::MakeId("settings.shadows"), shadowRow.CutLeft(230.0f), shadows, ShadowOptions))
			{
				settings.Shadows = ShadowQuality(shadows);
				visuals = true;
			}
			int gi = int(settings.Gi);
			UiRect giRow = rows.Row("Dynamic lighting");
			costHint(giRow, cost.Gi);
			if (ui.Choice(Ui::MakeId("settings.gi"), giRow.CutLeft(230.0f), gi, GiOptions))
			{
				settings.Gi = GiQuality(gi);
				visuals = true;
			}
			int grass = int(settings.Grass);
			UiRect grassRow = rows.Row("Grass");
			costHint(grassRow, cost.Grass);
			if (ui.Choice(Ui::MakeId("settings.grass"), grassRow.CutLeft(230.0f), grass, GrassOptions))
			{
				settings.Grass = GrassQuality(grass);
				visuals = true;
			}
			int textures = int(settings.Textures);
			UiRect textureRow = rows.Row("Textures");
			if (const uint64_t bytes = app.GetTextureBytes(settings.Textures); bytes > 0)
			{
				const std::string memory = bytes >= (1ull << 30) ? std::format("{:.1f} GB", double(bytes) / double(1ull << 30)) : std::format("{} MB", bytes >> 20);
				draw.TextAligned(UiRect{ textureRow.X - 100.0f, textureRow.Y, 88.0f, textureRow.H }, memory, Theme::Body(13.5f, Theme::Faint), { 1.0f, 0.5f });
			}
			if (ui.Choice(Ui::MakeId("settings.textures"), textureRow.CutLeft(230.0f), textures, TextureOptions))
			{
				settings.Textures = TextureQuality(textures);
				visuals = true;
			}
			if (settings.Textures != app.GetLoadedTextures())
				draw.TextAligned(textureRow.Shrink(12.0f, 0.0f), "After a restart", Theme::Body(13.5f, Theme::Warning), { 0.0f, 0.5f });
			int aa = int(settings.Aa);
			UiRect aaRow = rows.Row("Anti-aliasing");
			costHint(aaRow, cost.Aa);
			if (ui.Choice(Ui::MakeId("settings.aa"), aaRow.CutLeft(230.0f), aa, AntiAliasingOptions))
			{
				settings.Aa = AntiAliasing(aa);
				visuals = true;
			}
			if (SupersampleFactors[size_t(settings.Aa)] > 1.0f)
				draw.TextAligned(aaRow.Shrink(12.0f, 0.0f), "+ SMAA", Theme::Body(13.5f, Theme::Faint), { 0.0f, 0.5f });
			float scale = float(settings.RenderScale);
			if (ui.Slider(Ui::MakeId("settings.renderscale"), rows.Row("Render scale"), scale, float(MinRenderScale), float(MaxRenderScale), std::format("{}%", settings.RenderScale)))
			{
				settings.RenderScale = uint32_t(std::lround(scale / 5.0f) * 5.0f);
				visuals = true;
			}
			if (visuals)
			{
				app.ApplyVisualSettings();
				app.RememberSettings(SettingsGroup::Visuals);
			}
			rows.Area().CutTop(8.0f);
			UiRect recommend = rows.Area().CutTop(40.0f);
			if (ui.Button(Ui::MakeId("settings.recommended"), recommend.CutLeft(250.0f), "Recommended for this GPU"))
				app.ApplyRecommendedGraphics();
			recommend.CutLeft(14.0f);
			draw.TextAligned(recommend, std::format("{} tier", GraphicsTierNames[size_t(app.GetRecommendedGraphics())]), Theme::Body(14.0f, Theme::Faint), { 0.0f, 0.5f });
			const float total = cost.Total();
			draw.TextAligned(rows.Area().CutTop(30.0f), std::format("Estimated GPU time on this GPU: about {:.1f} ms per frame", total), Theme::Body(14.0f, total >= 16.0f ? Theme::Warning : Theme::Faint), { 0.0f, 0.5f });

			rows.Section("DIAGNOSTICS");
			ui.Checkbox(Ui::MakeId("settings.performance"), rows.Row("Performance", 34.0f), "Show frame and GPU timings (F2)", settings.ShowPerformance);
			bool network = false;
			float lag = float(settings.Simulation.LagMs);
			if (ui.Slider(Ui::MakeId("settings.lag"), rows.Row("Added lag"), lag, 0.0f, 500.0f, std::format("{:.0f} ms", double(lag))))
			{
				settings.Simulation.LagMs = int32_t(std::round(lag / 5.0f) * 5.0f);
				network = true;
			}
			float loss = settings.Simulation.LossPercent;
			if (ui.Slider(Ui::MakeId("settings.loss"), rows.Row("Packet loss"), loss, 0.0f, 25.0f, std::format("{:.1f}%", double(loss))))
			{
				settings.Simulation.LossPercent = std::round(loss * 2.0f) * 0.5f;
				network = true;
			}
			if (network)
				NetLibrary::SetSimulation(settings.Simulation);
		}

		void DrawSoundTab(Ui& ui, GameApp& app, Rows& rows)
		{
			Settings& settings = app.GetSettings();
			rows.Section("VOLUME");
			bool audio = ui.Slider(Ui::MakeId("settings.volume"), rows.Row("Master"), settings.Volume, 0.0f, 1.0f, Percent(settings.Volume));
			audio |= ui.Slider(Ui::MakeId("settings.music"), rows.Row("Music"), settings.MusicVolume, 0.0f, 1.0f, Percent(settings.MusicVolume));
			audio |= ui.Slider(Ui::MakeId("settings.effects"), rows.Row("Effects"), settings.EffectsVolume, 0.0f, 1.0f, Percent(settings.EffectsVolume));
			audio |= ui.Checkbox(Ui::MakeId("settings.mute"), rows.Row("Silence", 34.0f), settings.Muted ? "All sound is muted" : "Sound is on", settings.Muted);
			if (audio)
			{
				app.ApplyAudioSettings();
				app.RememberSettings(SettingsGroup::Audio);
			}
		}

		bool BindingCell(Ui& ui, UiId id, const UiRect& rect, const std::string& label, bool listening, bool& cleared)
		{
			UiDrawList& draw = ui.Draw();
			const UiInteraction interaction = ui.Interact(id, rect);
			const float hover = ui.Animate(id, interaction.Hovered || listening);
			const UiRect cell = rect.Shrink(3.0f, 3.0f);
			draw.Rect(cell, { .Fill = Hex(0x08080F, 0.8f), .FillBottom = Hex(0x111220, 0.8f), .Radius = 2.0f, .Border = WithAlpha(glm::mix(Theme::Edge, Theme::Astral, hover), listening ? 1.0f : 0.7f), .BorderWidth = listening ? 1.5f : 1.0f });
			if (listening)
			{
				const float pulse = 0.65f + 0.35f * std::sin(ui.GetTime() * 6.0f);
				draw.TextFit(cell.Shrink(6.0f, 0.0f), "Press...", Theme::Bold(13.5f, WithAlpha(Theme::Astral, pulse)), { 0.5f, 0.5f });
			}
			else if (label.empty())
				draw.TextFit(cell.Shrink(6.0f, 0.0f), "\xE2\x80\x94", Theme::Body(14.0f, Theme::Faint), { 0.5f, 0.5f });
			else
				draw.TextFit(cell.Shrink(6.0f, 0.0f), label, Theme::Bold(14.0f, glm::mix(Theme::Text, Theme::AccentLight, hover)), { 0.5f, 0.5f });
			cleared = interaction.RightClicked && !listening;
			return interaction.Clicked;
		}

		void DrawControlsTab(Ui& ui, GameApp& app, Rows& rows)
		{
			Controls& controls = app.GetControls();
			const Bindings& bindings = app.GetSettings().KeyBindings;
			UiDrawList& draw = ui.Draw();
			UiRect& area = rows.Area();
			draw.TextWrapped(area.CutTop(40.0f), "Click a slot and press a key, mouse button or controller button. Esc cancels, right-click clears.", Theme::Body(14.0f, Theme::Muted));
			const std::string& notice = controls.GetNotice();
			draw.TextAligned(area.CutTop(22.0f), notice, Theme::Body(14.0f, Theme::Warning), { 0.0f, 0.5f });
			constexpr float NameWidth = 150.0f;
			const float cellWidth = (area.W - NameWidth) / 3.0f;
			UiRect header = area.CutTop(24.0f);
			header.CutLeft(NameWidth);
			for (const char* title : { "KEY", "ALTERNATE", "CONTROLLER" })
				draw.TextAligned(header.CutLeft(cellWidth), title, Theme::Caps(11.5f, Theme::Faint, 1.4f), { 0.5f, 0.5f });
			const char* group = nullptr;
			for (size_t i = 0; i < size_t(Action::Count); i++)
			{
				const Action action = Action(i);
				const ActionDef& def = GetActionDef(action);
				if (!group || std::string_view(group) != def.Group)
				{
					group = def.Group;
					rows.Section(group);
				}
				UiRect line = area.CutTop(34.0f);
				draw.TextFit(line.CutLeft(NameWidth).Shrink(0.0f, 0.0f), def.Name, Theme::Body(15.0f, Theme::Text), { 0.0f, 0.5f });
				const Binding& binding = bindings[i];
				for (uint8_t slot = 0; slot <= PadSlot; slot++)
				{
					const std::string label = slot == PadSlot ? ButtonLabel(binding.Pad) : KeyLabel(binding.Keys[slot]);
					bool cleared = false;
					if (BindingCell(ui, Ui::MakeId("settings.bind", i * 4 + slot), line.CutLeft(cellWidth), label, controls.IsListening(action, slot), cleared))
						controls.Listen(action, slot);
					if (cleared)
						controls.Clear(action, slot);
				}
			}
			rows.Section("CONTROLLER");
			const std::string pad = Rdn::Input::IsGamepadConnected() ? Rdn::Input::GetGamepadName() + " is connected." : std::string("No controller is connected.");
			draw.TextWrapped(area.CutTop(24.0f), pad, Theme::Body(14.5f, Theme::Text));
			const std::string help = std::format("The left stick moves and the right stick aims. In menus the left stick moves the pointer, {} clicks, {} goes back and the right stick scrolls. {} opens the menu.",
				ButtonLabel(Rdn::GamepadButton::A), ButtonLabel(Rdn::GamepadButton::B), ButtonLabel(Rdn::GamepadButton::Start));
			const float used = draw.TextWrapped({ area.X, area.Y, area.W, 400.0f }, help, Theme::Body(14.0f, Theme::Muted));
			area.CutTop(used + 14.0f);
			if (ui.Button(Ui::MakeId("settings.bind.reset"), area.CutTop(40.0f).CutLeft(220.0f), "Reset to defaults"))
				controls.Reset();
		}
	}

	std::string VersionLabel()
	{
		std::string date = GameBuildDate;
		if (const size_t gap = date.find("  "); gap != std::string::npos)
			date.erase(gap, 1);
		std::string label = std::format("v{}", GameVersion);
		if (*GameBuildKind)
			label += std::format("  \xC2\xB7  {}", GameBuildKind);
		return label + std::format("  \xC2\xB7  {}  \xC2\xB7  protocol {}", date, ProtocolVersion);
	}

	void DrawSettings(Ui& ui, GameApp& app, UiRect area)
	{
		UiDrawList& draw = ui.Draw();
		int tab = s_View.Tab;
		if (ui.Tabs(Ui::MakeId("settings.tabs"), area.CutTop(38.0f), tab, TabNames))
		{
			s_View.Tab = tab;
			s_View.Calibrating = false;
			app.GetControls().Cancel();
		}
		if (s_View.Tab != 3 && app.GetControls().IsListening())
			app.GetControls().Cancel();
		area.CutTop(12.0f);
		float& height = s_View.Heights[size_t(s_View.Tab)];
		const UiId scrollId = Ui::MakeId("settings.scroll", uint64_t(s_View.Tab));
		const float offset = ui.Scroll(scrollId, area, height);
		draw.PushClip(area);
		UiRect content{ area.X, area.Y - offset, area.W - (height > area.H ? 18.0f : 0.0f), 100000.0f };
		const float top = content.Y;
		Rows rows(ui, content);
		switch (s_View.Tab)
		{
		case 0:
			DrawDisplayTab(ui, app, rows);
			break;
		case 1:
			DrawGraphicsTab(ui, app, rows);
			break;
		case 2:
			DrawSoundTab(ui, app, rows);
			break;
		default:
			DrawControlsTab(ui, app, rows);
			break;
		}
		height = content.Y - top + 8.0f;
		draw.PopClip();
		if (app.GetControls().IsListening())
		{
			const UiLayer layer = ui.GetLayer();
			ui.SetLayer(UiLayer::Overlay);
			ui.Block(ui.GetScreen());
			ui.SetLayer(layer);
		}
	}

	template <typename T, size_t N>
	bool DrawCosmeticPicker(Ui& ui, UiRect row, const char* name, const CosmeticDef<T> (&defs)[N], T& value)
	{
		UiDrawList& draw = ui.Draw();
		constexpr float Gap = 12.0f;
		const float count = float(N);
		const float width = (row.W - Gap * (count - 1.0f)) / count;
		bool stacked = false;
		for (const CosmeticDef<T>& def : defs)
			stacked |= draw.MeasureWidth(def.Name, Theme::Caps(12.5f, Theme::Text, 1.0f)) > width - 56.0f;
		bool changed = false;
		for (const CosmeticDef<T>& def : defs)
		{
			const UiRect card = row.CutLeft(width);
			row.CutLeft(Gap);
			const UiId id = Ui::MakeId(name, uint64_t(def.Id));
			const UiInteraction interaction = ui.Interact(id, card);
			const bool selected = value == def.Id;
			const float hover = ui.Animate(id, interaction.Hovered);
			const float chosen = ui.Animate(id ^ 0x4EAD3EA7ull, selected, 10.0f);
			if (interaction.Clicked && !selected)
			{
				value = def.Id;
				changed = true;
			}
			ui.Card(card, hover, chosen, Theme::Gold);
			const float lit = std::max(chosen, hover * 0.7f);
			const UiColor tone = chosen > 0.5f ? Theme::Gold : Theme::Accent;
			const UiRect icon = stacked ? UiRect{ card.Center().x - 12.0f, card.Y + 6.0f, 24.0f, 24.0f } : UiRect{ card.X + 12.0f, card.Center().y - 16.0f, 32.0f, 32.0f };
			draw.Icon(IconFor(def.Id), icon, { .Color = glm::mix(Theme::Muted, chosen > 0.5f ? Theme::GoldLight : Theme::AccentLight, lit), .ColorBottom = glm::mix(Theme::Faint, tone, lit),
				.ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.7f), .GlowColor = WithAlpha(tone, 0.35f * lit) });
			const TextStyle label = Theme::Caps(stacked ? 11.5f : 12.5f, glm::mix(Theme::Text, Theme::GoldLight, chosen), 1.0f);
			if (stacked)
				draw.TextFit({ card.X + 4.0f, card.Y + 32.0f, card.W - 8.0f, card.H - 34.0f }, def.Name, label, { 0.5f, 0.5f });
			else
				draw.TextAligned({ card.X + 52.0f, card.Y, card.W - 56.0f, card.H }, def.Name, label, { 0.0f, 0.5f });
		}
		return changed;
	}

	bool DrawOutfitPicker(Ui& ui, UiRect row, Outfit& outfit)
	{
		return DrawCosmeticPicker(ui, row, "outfit", Outfits, outfit);
	}

	bool DrawFocusPicker(Ui& ui, UiRect row, Focus& focus)
	{
		return DrawCosmeticPicker(ui, row, "focus", Foci, focus);
	}

	bool DrawAuraPicker(Ui& ui, UiRect row, Aura& aura)
	{
		return DrawCosmeticPicker(ui, row, "aura", Auras, aura);
	}

	bool DrawHeadpiecePicker(Ui& ui, UiRect row, Headpiece& headpiece)
	{
		return DrawCosmeticPicker(ui, row, "headpiece", Headpieces, headpiece);
	}
}
