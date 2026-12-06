#include "MainMenuState.h"
#include "App/GameApp.h"
#include "Audio/GameAudio.h"
#include "Online/SteamPlatform.h"
#include "Rendering/MenuBackdrop.h"
#include "States/SessionState.h"
#include "UI/SettingsUi.h"
#include "UI/Ui.h"
#include <GameShared/Save/CharacterProfile.h>
#include <RadianceEngine/Window/Input.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace Game
{
	namespace
	{
		constexpr float TitleX = 0.062f;
		constexpr float TitleY = 0.11f;
		constexpr float MenuX = 0.064f;
		constexpr float MenuY = 0.34f;
		constexpr float EntryStep = 76.0f;
		constexpr float PageX = 648.0f;
		constexpr float PageWidth = 480.0f;
		constexpr float PageTop = 112.0f;
		constexpr float PageHeight = 676.0f;
		constexpr float SettingsPageHeight = 850.0f;

		bool NameCharacter(uint32_t codepoint)
		{
			return codepoint >= 32 && codepoint != '/' && codepoint != '\\' && codepoint != ':' && codepoint != '*' && codepoint != '?' && codepoint != '"' && codepoint != '<' && codepoint != '>' && codepoint != '|';
		}

		bool DigitCharacter(uint32_t codepoint)
		{
			return codepoint >= '0' && codepoint <= '9';
		}

		bool AddressCharacter(uint32_t codepoint)
		{
			return codepoint > 32 && codepoint < 127;
		}

		UiRect PageHeader(Ui& ui, UiRect area, std::string_view title, std::string_view subtitle)
		{
			UiDrawList& draw = ui.Draw();
			TextStyle style = Theme::Title(30.0f);
			style.Tracking = 2.5f;
			draw.Text({ area.X, area.Y }, title, style);
			draw.TextWrapped({ area.X, area.Y + 44.0f, area.W, 40.0f }, subtitle, Theme::Body(15.0f, Theme::Muted));
			ui.Separator({ area.X, area.Y + 78.0f, area.W, 10.0f });
			area.CutTop(104.0f);
			return area;
		}

		void FieldLabel(Ui& ui, UiRect& area, std::string_view text)
		{
			ui.Draw().Text({ area.X, area.Y }, text, Theme::Caps(13.0f, Theme::Accent, 1.6f));
			area.CutTop(24.0f);
		}
	}

	MainMenuState::MainMenuState(GameApp& app, std::string message, uint8_t page)
		: m_App(app), m_Message(std::move(message)), m_Page(Page(page))
	{
		const Settings& settings = app.GetSettings();
		m_Name = settings.PlayerName;
		m_Address = settings.JoinAddress;
		m_Port = std::to_string(settings.Port);
		m_FriendsCanJoin = settings.FriendsCanJoin;
		app.GetGameAudio().EnterMenu();
		app.GetMenuBackdrop().TakeSounds();
	}

	void MainMenuState::RefreshCharacter()
	{
		if (m_CheckedName == m_Name)
			return;
		m_CheckedName = m_Name;
		m_HasSave = false;
		if (!m_App.GetSettings().SaveProfiles)
			return;
		std::string error;
		if (const std::optional<CharacterProfile> profile = LoadProfile(GetProfilePath(m_CheckedName), error))
		{
			m_HasSave = true;
			m_Style = profile->Style;
		}
	}

	void MainMenuState::OpenPage(Page page)
	{
		if (page == m_Page)
			return;
		static constexpr float PageTones[] = { 1.0f, 1.0f, 0.8909f, 0.7492f, 0.6674f };
		if (page == Page::None)
			m_App.GetGameAudio().PlayUi(Cue::MenuClose);
		else
			m_App.GetGameAudio().PlayUi(Cue::MenuOpen, 1.0f, PageTones[size_t(page)]);
		m_Page = page;
		m_Reveal = 0.0f;
	}

	void MainMenuState::Update(float dt)
	{
		m_Time += dt;
		if (m_PendingStart >= 0 && m_App.IsWorldReady())
			StartSession(std::exchange(m_PendingStart, -1) == 1);
		SteamPlatform& steam = m_App.GetSteam();
		steam.SetPresence({});
		if (std::string error = steam.TakeError(); !error.empty())
			m_Message = std::move(error);
		const Ui& ui = m_App.GetUi();
		m_Reveal = std::min(m_Reveal + dt / 0.6f, 1.0f);
		const uint32_t sounds = m_App.GetMenuBackdrop().TakeSounds();
		GameAudio& audio = m_App.GetGameAudio();
		if (sounds & BackdropSound::Shock)
			audio.PlayUi(Cue::MenuShock);
		if (sounds & BackdropSound::Rise)
			audio.PlayUi(Cue::MenuRise);
		if (sounds & BackdropSound::Fall)
			audio.PlayUi(Cue::MenuFall);
		const bool open = m_Page != Page::None;
		m_PageShown += (float(open) - m_PageShown) * (1.0f - std::exp(-dt * (open ? 3.2f : 5.0f)));
		m_Click = Rdn::Input::IsKeyPressed(Rdn::KeyCode::MouseLeft) && !ui.WantsMouse();
		if (Rdn::Input::IsKeyPressed(Rdn::KeyCode::MouseRight) && !ui.WantsMouse())
			m_Attracting = true;
		if (!Rdn::Input::IsKeyDown(Rdn::KeyCode::MouseRight))
			m_Attracting = false;
		const int event = m_App.GetLaunchOptions().MenuEvent;
		if (event >= 0 && m_Time >= 1.0f && m_Time - dt < 1.0f)
			m_App.GetMenuBackdrop().Trigger(BackdropEvent(event));
	}

	bool MainMenuState::Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex)
	{
		static constexpr int PageStations[] = { -1, 0, 1, 4, 2 };
		static constexpr int EntryStations[] = { 0, 1, 4, 2, 5 };
		const Ui& ui = m_App.GetUi();
		BackdropView view;
		view.Time = ui.GetTime() + 30.0f;
		view.Station = m_Hovered >= 0 ? EntryStations[size_t(m_Hovered)] : PageStations[size_t(m_Page)];
		if (m_App.GetLaunchOptions().MenuHover >= 0)
			view.Station = m_App.GetLaunchOptions().MenuHover;
		view.Mouse = ui.GetMouse();
		view.MouseFree = !ui.WantsMouse();
		view.Click = std::exchange(m_Click, false);
		view.Attract = m_Attracting;
		if (const auto& at = m_App.GetLaunchOptions().MenuAttract)
		{
			view.Mouse = glm::vec2((*at)[0] * float(extent.Width), (*at)[1] * float(extent.Height)) / ui.GetScale();
			view.MouseFree = true;
			view.Attract = m_Time > 2.0f && m_Time < 9.0f;
		}
		view.Pulse = std::exchange(m_Pulse, false);
		view.Entered = !std::exchange(m_Rendered, true);
		view.Throttled = !m_App.GetWindow().IsFocused();
		view.UiScale = ui.GetScale();
		view.Avoid = m_Avoid;
		return m_App.GetMenuBackdrop().Render(graph, target, extent, frameIndex, view);
	}

	void MainMenuState::DrawUi()
	{
		RefreshCharacter();
		Ui& ui = m_App.GetUi();
		ui.SetMotion(1.0f);
		if (m_Page != Page::None && !ui.WantsKeyboard() && !m_App.GetControls().Captures() && Rdn::Input::IsKeyPressed(Rdn::KeyCode::Escape))
			OpenPage(Page::None);
		m_Avoid.clear();
		ui.SetLayer(UiLayer::Hud);
		DrawTitle(ui);
		DrawMenu(ui, {});
		if (m_Page != Page::None)
		{
			ui.SetLayer(UiLayer::Windows);
			DrawPage(ui);
			if (m_PageShown > 0.5f)
				m_Avoid.push_back({ m_PageRect, 0.01f });
		}
	}

	void MainMenuState::DrawTitle(Ui& ui)
	{
		UiDrawList& draw = ui.Draw();
		const glm::vec2 size = ui.GetSize();
		const UiRect titleRect{ size.x * TitleX, size.y * TitleY, 640.0f, 72.0f };
		TextStyle title = Theme::Title(64.0f);
		title.Tracking = 7.0f;
		title.ShadowColor = UiColor(0.0f);
		title.GlowColor = UiColor(0.0f);
		UiDrawList glyphs(draw.GetAssets());
		glyphs.Reset(ui.GetScale());
		glyphs.TextAligned(titleRect, "Apex of Magic", title, { 0.0f, 0.5f });
		m_Avoid.push_back({ UiRect{ titleRect.X, titleRect.Y, draw.MeasureWidth("Apex of Magic", title), titleRect.H }, 0.03f });
		m_TitleGlyphs = glyphs.GetPrimitives();
		m_TitleWarmth.resize(m_TitleGlyphs.size(), 0.0f);
		const float cooling = std::exp(-ui.GetDeltaTime() * 1.2f);
		for (size_t i = 0; i < m_TitleGlyphs.size(); i++)
		{
			UiPrimitive glyph = m_TitleGlyphs[i];
			const float progress = std::clamp((m_Time - 0.5f - 0.13f * float(i)) / 1.6f, 0.0f, 1.0f);
			const glm::vec2 offset = glm::vec2(glyph.Rect) - ui.GetMouse();
			m_TitleWarmth[i] = std::max(std::exp(-glm::dot(offset, offset) / (2.0f * 110.0f * 110.0f)), m_TitleWarmth[i] * cooling);
			if (progress <= 0.0f)
				continue;
			const float warmth = m_TitleWarmth[i];
			const float ease = 1.0f - (1.0f - progress) * (1.0f - progress) * (1.0f - progress);
			glyph.Rect.y += (1.0f - ease) * 12.0f;
			const float flare = std::sin(3.14159265f * std::min(progress * 1.3f, 1.0f));
			UiPrimitive halo = glyph;
			const UiColor haloColor = WithAlpha(glm::mix(Hex(0xE6AA5A), Hex(0xFFC27A), warmth), (0.45f * flare + 0.1f * ease + 0.3f * warmth) * ease);
			halo.Colors.x = PackColor(haloColor);
			halo.Colors.y = PackColor(haloColor);
			halo.Params = glm::vec4(0.0f, 0.0f, 9.0f, 0.0f);
			halo.Info.z = 0u;
			halo.Info.w = 255u;
			draw.Primitive(halo);
			const float alpha = glm::smoothstep(0.1f, 0.8f, progress);
			glyph.Colors.x = PackColor(WithAlpha(glm::mix(Hex(0xF4E2B4), Hex(0xFFDDA6), warmth), (0.9f + 0.1f * warmth) * alpha));
			glyph.Colors.y = PackColor(WithAlpha(glm::mix(Hex(0xD8B572), Hex(0xF5B860), warmth), (0.82f + 0.18f * warmth) * alpha));
			draw.Primitive(glyph);
		}
	}

	void MainMenuState::DrawMenu(Ui& ui, UiRect)
	{
		UiDrawList& draw = ui.Draw();
		const glm::vec2 size = ui.GetSize();
		struct Entry
		{
			Page Target;
			const char* Title;
			std::string Subtitle;
		};
		const Entry entries[] = {
			{ Page::Host, "Open a Rift", "Host a game for your party" },
			{ Page::Join, "Follow a Rift", "Join a game someone is hosting" },
			{ Page::Settings, "Options", "Display, sound and controls" },
			{ Page::Credits, "Credits", "The people behind the sound and art" },
			{ Page::None, "Depart", "Quit to desktop" },
		};
		const auto entryRect = [&](size_t index)
		{
			const float y = size.y * MenuY + float(index) * EntryStep + (index + 1 == std::size(entries) ? 14.0f : 0.0f);
			return UiRect{ size.x * MenuX - 34.0f, y, 430.0f, 72.0f };
		};

		m_Hovered = -1;
		for (size_t i = 0; i < std::size(entries); i++)
		{
			const Entry& entry = entries[i];
			const float appear = std::clamp((m_Time - 0.6f - 0.12f * float(i)) / 0.7f, 0.0f, 1.0f);
			const float ease = 1.0f - (1.0f - appear) * (1.0f - appear);
			const UiRect rect = entryRect(i);
			const bool hovered = rect.Contains(ui.GetMouse());
			if (hovered)
				m_Hovered = int(i);
			const TextStyle titleStyle = Theme::Caps(30.0f, Theme::Text, 2.5f);
			const float textWidth = std::max(draw.MeasureWidth(entry.Title, titleStyle) + 12.0f, draw.MeasureWidth(entry.Subtitle, Theme::Body(14.5f, Theme::Text)));
			m_Avoid.push_back({ UiRect{ rect.X + 34.0f, rect.Y + 9.0f, textWidth, 58.0f }, hovered ? 0.04f : 0.016f });
			draw.PushClip({ rect.X - 20.0f, rect.Y - 14.0f, (rect.W + 40.0f) * ease, rect.H + 28.0f });
			const bool quit = entry.Target == Page::None;
			if (ui.PlainEntry(quit ? Ui::MakeId("menu.quit") : Ui::MakeId("menu", i), rect, entry.Title, entry.Subtitle, !quit && m_Page == entry.Target))
			{
				if (quit)
					m_App.Quit();
				else
				{
					OpenPage(m_Page == entry.Target ? Page::None : entry.Target);
					m_Pulse = true;
				}
			}
			draw.PopClip();
		}

		if (!m_Message.empty())
		{
			const UiRect last = entryRect(std::size(entries) - 1);
			const TextStyle style = Theme::Body(15.5f, Hex(0xFFB8C2));
			const float width = 330.0f;
			const float lines = float(draw.WrapText(m_Message, style, width).size()) * draw.LineHeight(style);
			const UiRect box{ last.X + 20.0f, last.Bottom() + 18.0f, width + 34.0f, lines + 22.0f };
			draw.Rect(box, { .Fill = Rgba(0.3f, 0.04f, 0.1f, 0.45f), .FillBottom = Rgba(0.15f, 0.02f, 0.06f, 0.45f), .Radius = 2.0f, .Border = WithAlpha(Theme::Danger, 0.65f), .BorderWidth = 1.0f });
			draw.Rect(UiRect::Centered({ box.X, box.Center().y }, glm::vec2(10.0f)), { .Fill = Theme::Ink, .Radius = 5.0f, .Border = Theme::Danger, .BorderWidth = 1.0f });
			draw.TextWrapped({ box.X + 18.0f, box.Y + 11.0f, width, lines }, m_Message, style);
		}
		if (!m_App.GetSettings().SaveProfiles)
			draw.Text({ size.x * MenuX, size.y - 36.0f }, "Saving is off for this run", Theme::Body(13.5f, Theme::Faint));
		draw.TextAligned({ 0.0f, size.y - 34.0f, size.x - 24.0f, 20.0f }, VersionLabel(), Theme::Body(12.5f, Theme::Faint), { 1.0f, 0.5f });
	}

	void MainMenuState::DrawPage(Ui& ui)
	{
		const float ease = 1.0f - std::pow(1.0f - m_Reveal, 3.0f);
		const bool settings = m_Page == Page::Settings || m_Page == Page::Credits;
		const float top = settings ? std::clamp(ui.GetSize().y - 24.0f - SettingsPageHeight, 24.0f, PageTop) : PageTop;
		const UiRect panel{ PageX, top, PageWidth, std::min(settings ? SettingsPageHeight : PageHeight, ui.GetSize().y - top - 24.0f) };
		const float height = panel.H * ease;
		UiDrawList& draw = ui.Draw();
		draw.PushClip({ panel.X - 40.0f, panel.Center().y - height * 0.5f - 40.0f, panel.W + 80.0f, height + 80.0f });
		ui.Block(panel);
		m_PageRect = panel;
		draw.SetHalo(Rgba(0.0f, 0.0f, 0.02f, 0.4f));
		const UiRect content = panel.Shrink(34.0f, 30.0f);
		switch (m_Page)
		{
		case Page::Host:
			DrawHostPage(ui, content);
			break;
		case Page::Join:
			DrawJoinPage(ui, content);
			break;
		case Page::Settings:
			DrawSettings(ui, m_App, PageHeader(ui, content, "Options", "Changes apply at once and are remembered."));
			break;
		case Page::Credits:
			DrawCreditsPage(ui, PageHeader(ui, content, "Credits", "Apex of Magic stands on the work of many generous people."));
			break;
		default:
			break;
		}
		draw.SetHalo(UiColor(0.0f));
		draw.PopClip();
	}

	void MainMenuState::DrawHostPage(Ui& ui, UiRect area)
	{
		const bool steam = m_App.GetSteam().IsReady();
		area = PageHeader(ui, area, "Open a Rift", steam ? "Host a game. Steam friends can join you, or use your address." : "Host a game. Friends follow your rift with your address and port.");
		UiDrawList& draw = ui.Draw();
		const UiRect hub = area.CutTop(108.0f);
		ui.Card(hub, 0.0f, 0.0f);
		const glm::vec2 seal(hub.X + 50.0f, hub.Center().y);
		draw.Sigil(seal, 36.0f, { .Color = WithAlpha(Theme::Gold, 0.55f), .Accent = WithAlpha(Theme::AccentLight, 0.5f), .Speed = 0.8f, .LineWidth = 1.0f, .Glow = 0.45f, .Layers = SigilRings });
		draw.Icon(UiIcon::AnvilImpact, UiRect::Centered(seal, glm::vec2(32.0f)), { .Color = Theme::GoldLight, .ColorBottom = Theme::Gold, .ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.7f), .GlowColor = WithAlpha(Theme::Gold, 0.3f) });
		draw.Text({ hub.X + 102.0f, hub.Y + 14.0f }, GetMapDef(MapKind::Hub).Name, Theme::Caps(19.0f, Theme::GoldLight, 1.5f));
		draw.TextWrapped({ hub.X + 102.0f, hub.Y + 44.0f, hub.W - 116.0f, hub.H - 48.0f }, "Your party gathers on the floating island. Pick your spells at the spellbook, then start a Spellbrawl at the Caldera Gate or a Shardfall run at the Shard Rift.", Theme::Body(14.5f, Theme::Muted));
		area.CutTop(24.0f);
		DrawIdentity(ui, area);
		FieldLabel(ui, area, "PORT");
		UiRect portRow = area.CutTop(44.0f);
		ui.TextField(Ui::MakeId("port"), portRow.CutLeft(140.0f), m_Port, 5, "27020", DigitCharacter);
		portRow.CutLeft(18.0f);
		draw.TextWrapped({ portRow.X, portRow.Y + 3.0f, portRow.W, portRow.H }, "UDP. Others need to reach it to follow you in.", Theme::Body(14.0f, Theme::Muted));
		area.CutTop(20.0f);
		if (steam)
		{
			area.CutTop(10.0f);
			ui.Checkbox(Ui::MakeId("friends"), area.CutTop(30.0f), "Steam friends can join without an invite", m_FriendsCanJoin);
		}
		const UiRect go = area.CutBottom(54.0f);
		const std::string who = "You enter as " + (m_Name.empty() ? std::string("Player") : m_Name) + ", " + (m_HasSave && !m_Fresh ? std::string("with your saved spells and look") : std::string("a new wanderer"));
		draw.TextAligned(area.CutBottom(34.0f), who, Theme::Body(14.5f, Theme::Muted), { 0.5f, 0.5f });
		if (m_HasSave)
			ui.Checkbox(Ui::MakeId("fresh"), area.CutBottom(30.0f), "Start over as a new wanderer (replaces the save)", m_Fresh);
		if (ui.Button(Ui::MakeId("host"), go, "Open the Rift", ButtonKind::Primary, true, UiIcon::MagicPortal))
			StartSession(true);
	}

	void MainMenuState::DrawJoinPage(Ui& ui, UiRect area)
	{
		area = PageHeader(ui, area, "Follow a Rift", "Join a game that someone else is hosting.");
		UiDrawList& draw = ui.Draw();
		DrawIdentity(ui, area);
		FieldLabel(ui, area, "HOST ADDRESS");
		ui.TextField(Ui::MakeId("address"), area.CutTop(44.0f), m_Address, 63, "Address, like 192.168.1.20", AddressCharacter);
		area.CutTop(12.0f);
		draw.TextWrapped(area.CutTop(44.0f), "Add :port after the address when the host doesn't use the default port.", Theme::Body(14.0f, Theme::Muted));
		const UiRect go = area.CutBottom(54.0f);
		const std::string who = "You enter as " + (m_Name.empty() ? std::string("Player") : m_Name) + ", " + (m_HasSave && !m_Fresh ? std::string("with your saved spells and look") : std::string("a new wanderer"));
		draw.TextAligned(area.CutBottom(34.0f), who, Theme::Body(14.5f, Theme::Muted), { 0.5f, 0.5f });
		if (m_HasSave)
			ui.Checkbox(Ui::MakeId("fresh"), area.CutBottom(30.0f), "Start over as a new wanderer (replaces the save)", m_Fresh);
		if (ui.Button(Ui::MakeId("join"), go, "Step Through", ButtonKind::Primary, !m_Address.empty(), UiIcon::MagicPortal))
			StartSession(false);
		if (m_App.GetSteam().IsReady())
		{
			area.CutTop(10.0f);
			DrawFriendGames(ui, area);
		}
	}

	void MainMenuState::DrawFriendGames(Ui& ui, UiRect area)
	{
		constexpr float Row = 50.0f;
		UiDrawList& draw = ui.Draw();
		SteamPlatform& steam = m_App.GetSteam();
		FieldLabel(ui, area, "STEAM FRIENDS PLAYING");
		if (steam.IsJoining())
		{
			draw.TextWrapped(area.CutTop(30.0f), "Joining through Steam...", Theme::Body(15.0f, Theme::AccentLight));
			return;
		}
		uint32_t shown = 0;
		for (const SteamFriend& person : steam.GetFriends())
		{
			if (person.Activity != FriendActivity::Joinable && person.Activity != FriendActivity::Playing)
				break;
			if (area.H < Row)
				break;
			UiRect row = area.CutTop(Row).Shrink(0.0f, 4.0f);
			ui.Card(row, 0.0f, 0.0f);
			row = row.Shrink(14.0f, 0.0f);
			const UiRect button = row.CutRight(120.0f).Shrink(0.0f, 5.0f);
			if (person.Activity == FriendActivity::Joinable && ui.Button(Ui::MakeId("friend.join", person.Id), button, "Join", ButtonKind::Primary))
			{
				m_App.SaveCharacter(PrepareProfile());
				steam.JoinLobby(person.Lobby);
			}
			draw.TextFit({ row.X, row.Y + 4.0f, row.W - 12.0f, 20.0f }, person.Name, Theme::Bold(16.0f, Theme::Text));
			draw.TextFit({ row.X, row.Y + 23.0f, row.W - 12.0f, 16.0f }, person.Activity == FriendActivity::Joinable ? "In a game you can join" : "Playing, not in a party", Theme::Body(13.0f, Theme::Muted));
			shown++;
		}
		if (shown == 0)
			draw.TextWrapped(area.CutTop(44.0f), "No Steam friends are playing right now. When one is, join them here or from your Steam friends list.", Theme::Body(14.0f, Theme::Muted));
	}

	void MainMenuState::DrawCreditsPage(Ui& ui, UiRect area)
	{
		UiDrawList& draw = ui.Draw();
		const TextStyle styles[] = {
			Theme::Caps(15.0f, Theme::Accent, 2.0f),
			Theme::Bold(16.0f, Theme::Text),
			Theme::Body(14.5f, Theme::Muted),
			Theme::Body(13.0f, Theme::Muted),
		};
		const float advance[] = { 30.0f, 22.0f, 20.0f, 17.5f, 12.0f };
		const float width = area.W - 22.0f;
		if (m_CreditsWidth != width)
		{
			m_CreditsWidth = width;
			m_Credits.clear();
			const auto add = [&](uint8_t kind, std::string_view text)
			{
				if (kind >= std::size(styles) || text.empty())
				{
					m_Credits.emplace_back(uint8_t(4), std::string());
					return;
				}
				const size_t start = text.find_first_not_of(' ');
				const std::string_view body = start == std::string_view::npos ? std::string_view() : text.substr(start);
				const std::string indent(start == std::string_view::npos ? 0 : std::min<size_t>(start, 8), ' ');
				for (const TextLine& line : draw.WrapText(body, styles[kind], width - draw.MeasureWidth(indent, styles[kind])))
					m_Credits.emplace_back(kind, indent + std::string(line.Text));
			};
			const auto lines = [](const std::filesystem::path& path)
			{
				std::vector<std::string> result;
				std::ifstream file(path);
				for (std::string line; std::getline(file, line);)
				{
					if (!line.empty() && line.back() == '\r')
						line.pop_back();
					result.push_back(std::move(line));
				}
				return result;
			};
			for (const std::string& line : lines("res/Credits.txt"))
			{
				const std::string_view text = line;
				if (text.starts_with("## "))
					add(1, text.substr(3));
				else if (text.starts_with("# "))
				{
					if (!m_Credits.empty())
						add(4, {});
					add(0, text.substr(2));
				}
				else if (text.starts_with("@"))
					for (const std::string& raw : lines(std::filesystem::path("res") / std::filesystem::path(std::u8string(text.begin() + 1, text.end()))))
						add(raw.empty() ? 4 : 3, raw);
				else
					add(text.empty() ? 4 : 2, text);
			}
		}

		float height = 0.0f;
		for (const auto& [kind, text] : m_Credits)
			height += advance[kind];
		const float offset = ui.Scroll(Ui::MakeId("credits.scroll"), area, height);
		draw.PushClip(area);
		float y = area.Y - offset;
		for (const auto& [kind, text] : m_Credits)
		{
			const float step = advance[kind];
			if (kind < std::size(styles) && y + step > area.Y && y < area.Bottom())
				draw.Text({ area.X, y + (kind == 0 ? 8.0f : 0.0f) }, text, styles[kind]);
			y += step;
		}
		draw.PopClip();
	}

	void MainMenuState::DrawIdentity(Ui& ui, UiRect& area)
	{
		FieldLabel(ui, area, "NAME");
		ui.TextField(Ui::MakeId("name"), area.CutTop(44.0f), m_Name, 24, "Your name", NameCharacter);
		area.CutTop(18.0f);
	}

	CharacterProfile MainMenuState::PrepareProfile()
	{
		Settings& settings = m_App.GetSettings();
		settings.PlayerName = m_Name.empty() ? "Player" : m_Name;
		settings.JoinAddress = m_Address;
		const int port = m_Port.empty() ? int(DefaultPort) : std::atoi(m_Port.c_str());
		settings.Port = uint16_t(std::clamp(port, 1024, 65535));
		settings.FriendsCanJoin = m_FriendsCanJoin;
		m_App.RememberSettings(SettingsGroup::Identity);
		CharacterProfile profile = m_App.LoadCharacter(settings.PlayerName, m_HasSave && m_Fresh);
		if (profile.Style != m_Style)
		{
			profile.Style = m_Style;
			if (m_HasSave && !m_Fresh)
				m_App.SaveCharacter(profile);
		}
		return profile;
	}

	void MainMenuState::StartSession(bool host)
	{
		if (!m_App.IsWorldReady())
		{
			m_PendingStart = host ? 1 : 0;
			return;
		}
		SessionConfig config;
		config.Profile = PrepareProfile();
		const Settings& settings = m_App.GetSettings();
		config.Host = host;
		config.Port = settings.Port;
		config.Address = settings.JoinAddress;
		config.Map = settings.Map;
		config.StartMode = GameMode::Hub;
		m_App.GetGameAudio().PlayUi(Cue::MenuStart);
		m_App.ChangeState(std::make_unique<SessionState>(m_App, config));
	}
}
