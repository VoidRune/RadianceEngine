#include "SessionState.h"
#include "App/GameApp.h"
#include "Rendering/Models.h"
#include "Rendering/SpellVisuals.h"
#include "UI/Palette.h"
#include "UI/Ui.h"
#include <GameShared/Content/HubLayout.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace Game
{
	namespace
	{
		template<typename... Arguments>
		std::string Format(const char* format, Arguments... arguments)
		{
			char text[192];
			std::snprintf(text, sizeof(text), format, arguments...);
			return text;
		}

		constexpr float LabelReach = 9.0f;
		constexpr float MainLabelReach = 13.0f;
		constexpr float LabelMargin = 14.0f;
	}

	void SessionState::DrawStationWindow()
	{
		if (!m_Station)
			return;
		switch (*m_Station)
		{
		case StationKind::Spellbook:
			DrawSpellbook();
			break;
		case StationKind::CalderaGate:
			DrawCalderaGate();
			break;
		case StationKind::Path:
			DrawPathWindow();
			break;
		case StationKind::Chess:
			DrawChess();
			break;
		default:
			break;
		}
	}

	void SessionState::DrawStarPool(WorldRenderer& renderer) const
	{
		const Level* level = m_Client.GetLevel();
		const Station* pool = level && m_Client.GetSession().Mode == GameMode::Hub ? level->FindStation(StationKind::Path) : nullptr;
		if (!pool)
			return;
		const CharacterProfile& profile = m_Client.GetProfile();
		const PathMask taken = profile.Paths[profile.PathPreset];
		const glm::vec3 base = Ground(pool->Position);
		const float near = m_Station == StationKind::Path ? 1.0f : 0.0f;
		for (uint32_t i = 0; i < uint32_t(PathNode::Count); i++)
		{
			const PathNode node = PathNode(i);
			const bool lit = HasPath(taken, node);
			const float depth = float(PathDepthOf(node));
			const float angle = 2.0f * Pi * (float(PathBranchOf(node)) + 0.11f * depth) / float(PathBranches) + 0.06f * m_Time;
			const float reach = 0.3f + 0.25f * depth;
			const float twinkle = 0.75f + 0.25f * std::sin(m_Time * 1.6f + float(i) * 2.4f);
			const glm::vec3 point = base + glm::vec3(std::cos(angle) * reach, 2.05f - 0.14f * depth + 0.05f * std::sin(m_Time * 0.9f + float(i) * 1.3f), std::sin(angle) * reach);
			const glm::vec3 tone = lit ? glm::vec3(1.0f, 0.74f, 0.34f) : glm::vec3(0.42f, 0.58f, 1.0f);
			DrawStar(renderer, point, (lit ? 0.3f : 0.15f) * (0.9f + 0.2f * twinkle), tone * ((lit ? 1.5f : 0.6f + 0.3f * near) * twinkle), float(i) * 0.7f);
		}
		DrawGlow(renderer, base + glm::vec3(0.0f, 1.1f, 0.0f), 1.6f, glm::vec3(0.2f, 0.3f, 0.75f) * (0.22f + 0.15f * near), 0.6f);
		renderer.DrawLight({ .Position = base + glm::vec3(0.0f, 1.8f, 0.0f), .Radius = 4.5f, .Color = glm::vec3(0.4f, 0.55f, 1.2f) * (1.0f + 0.5f * near) });
	}

	void SessionState::DrawTitleOrnament(float center, float y, float titleWidth)
	{
		UiDrawList& draw = m_App.GetUi().Draw();
		for (const float side : { -1.0f, 1.0f })
		{
			const float start = center + side * (titleWidth * 0.5f + 20.0f);
			constexpr float Length = 96.0f;
			draw.Rect({ side < 0.0f ? start - Length : start, y, Length, 1.0f }, { .Fill = WithAlpha(Theme::AccentLight, side < 0.0f ? 0.0f : 0.75f), .FillBottom = WithAlpha(Theme::AccentLight, side < 0.0f ? 0.75f : 0.0f), .Horizontal = true });
			draw.Rect(UiRect::Centered({ start, y + 0.5f }, glm::vec2(14.0f)), { .Fill = WithAlpha(Theme::Accent, 0.45f), .Radius = 7.0f, .Softness = 5.0f, .Additive = 1.0f });
			draw.Diamond({ start, y + 0.5f }, 9.0f, Theme::AccentLight, WithAlpha(Theme::Ink, 0.9f), 1.0f);
			draw.Diamond({ start + side * 14.0f, y + 0.5f }, 4.5f, WithAlpha(Theme::Accent, 0.85f));
		}
	}

	void SessionState::DrawBanner()
	{
		if (m_BannerTime <= 0.0f || m_BannerTitle.empty())
			return;
		Ui& ui = m_App.GetUi();
		UiDrawList& draw = ui.Draw();
		const float alpha = std::clamp(m_BannerTime / 0.8f, 0.0f, 1.0f) * std::clamp((4.0f - m_BannerTime) / 0.4f, 0.0f, 1.0f);
		const float y = ui.GetSize().y * 0.26f;
		TextStyle title = Theme::Title(54.0f);
		title.Tracking = 5.0f;
		title.Color = WithAlpha(Lighten(m_BannerColor, 0.35f), alpha);
		title.ColorBottom = WithAlpha(m_BannerColor, alpha);
		title.ShadowColor = Rgba(0.0f, 0.0f, 0.0f, 0.7f * alpha);
		title.ShadowBlur = 10.0f;
		draw.Shadow(UiRect::Centered({ ui.GetSize().x * 0.5f, y + 30.0f }, { draw.MeasureWidth(m_BannerTitle, title) + 200.0f, 90.0f }), 45.0f, 60.0f, Rgba(0.0f, 0.0f, 0.0f, 0.5f * alpha), { 0.0f, 0.0f });
		draw.TextAligned({ 0.0f, y, ui.GetSize().x, 60.0f }, m_BannerTitle, title, { 0.5f, 0.5f });
		draw.TextAligned({ 0.0f, y + 62.0f, ui.GetSize().x, 26.0f }, m_BannerText, Theme::Floating(19.0f, WithAlpha(Theme::Text, alpha), UiFont::Body), { 0.5f, 0.5f });
	}

	void SessionState::DrawInteractionLabels()
	{
		Ui& ui = m_App.GetUi();
		UiDrawList& draw = ui.Draw();
		const Level* level = m_Client.GetLevel();
		const EntityState* self = m_Client.FindEntity(m_Client.GetPlayerNetId());
		if (!level || !self || m_Overview)
			return;
		const auto label = [&](UiId id, Vec2 position, float lift, UiIcon icon, const std::string& title, const char* action, bool near, bool pinned = false) -> bool
		{
			const std::optional<glm::vec2> pixels = ProjectToScreen(Ground(position, lift));
			if (!pixels)
				return false;
			const glm::vec2 point = ui.ToLogical(*pixels);
			const TextStyle titleStyle = Theme::Bold(15.0f, Theme::AccentLight);
			const TextStyle actionStyle = Theme::Body(13.0f, Theme::Text);
			const float width = std::max(draw.MeasureWidth(title, titleStyle), action ? draw.MeasureWidth(action, actionStyle) : 0.0f) + 54.0f;
			const float height = action ? 46.0f : 30.0f;
			UiRect box{ point.x - width * 0.5f, point.y - height, width, height };
			if (pinned)
			{
				box.X = std::clamp(box.X, LabelMargin, std::max(ui.GetSize().x - width - LabelMargin, LabelMargin));
				box.Y = std::max(box.Y, LabelMargin);
			}
			const UiInteraction interaction = ui.Interact(id, box);
			const bool lit = near || interaction.Hovered;
			draw.Rect(box.Translate({ 0.0f, 3.0f }), { .Fill = Rgba(0.0f, 0.0f, 0.02f, 0.5f), .Softness = 8.0f, .Chamfer = 8.0f });
			draw.Rect(box, { .Fill = Rgba(0.06f, 0.05f, 0.11f, 0.92f), .FillBottom = Rgba(0.03f, 0.025f, 0.06f, 0.92f), .Border = WithAlpha(Theme::Accent, lit ? 1.0f : 0.6f), .BorderWidth = lit ? 1.8f : 1.2f, .Glow = WithAlpha(Theme::Accent, lit ? 0.12f : 0.0f), .GlowSize = 10.0f, .Chamfer = 8.0f});
			draw.Icon(icon, { box.X + 9.0f, box.Y + 6.0f, 18.0f, 18.0f }, { .Color = Theme::AccentLight, .ColorBottom = Theme::Accent });
			draw.Text({ box.X + 34.0f, box.Y + 5.0f }, title, titleStyle);
			if (action)
				draw.Text({ box.X + 34.0f, box.Y + 25.0f }, action, actionStyle);
			return interaction.Clicked;
		};
		for (size_t i = 0; i < level->Stations.size(); i++)
		{
			const Station& station = level->Stations[i];
			const StationDef& def = GetStation(station.Kind);
			const float reach = def.Main ? MainLabelReach : LabelReach;
			if (LengthSquared(station.Position - self->Position) > reach * reach || (def.Main && m_Station))
				continue;
			const bool near = int32_t(i) == m_NearStation;
			const std::string action = near ? "Press " + m_App.GetControls().Label(Action::Interact) + " to " + def.Action : std::string(def.Purpose);
			if (label(Ui::MakeId("stationlabel", i), station.Position, 2.6f, IconFor(station.Kind), def.Name, action.c_str(), near, station.Kind == StationKind::CalderaGate) && (near || def.Main))
				OpenStation(station.Kind);
		}
		if (const Landmark* observatory = level->FindLandmark(LandmarkKind::Observatory); observatory && m_AimPoint && m_Client.GetSession().Mode == GameMode::Hub && LengthSquared(self->Position - observatory->Position) <= observatory->Radius * observatory->Radius)
			for (const Constellation& star : level->Constellations)
			{
				if (LengthSquared(Vec2(m_AimPoint->x, m_AimPoint->z) - star.Position) > star.Radius * star.Radius)
					continue;
				const bool lit = ((m_Client.GetProfile().Starlit >> size_t(star.Spell)) & 1u) != 0;
				const std::string name = std::string(GetAbility(star.Spell).Name) + " constellation";
				const std::string hint = lit ? std::string("It burns for you") : std::string("Cast ") + GetAbility(star.Spell).Name + " at it";
				label(Ui::MakeId("starlabel", size_t(star.Spell)), star.Position, star.Height + 1.6f - GroundHeight(star.Position), IconFor(star.Spell), name, hint.c_str(), lit);
			}
		if (const Landmark* board = level->FindLandmark(LandmarkKind::FallBoard); board && m_Client.GetSession().Mode == GameMode::Hub && LengthSquared(board->Position - self->Position) <= board->Radius * board->Radius)
		{
			const std::string tally = Format("Falls today: %u", unsigned(m_Client.GetStatus().HubFalls));
			label(Ui::MakeId("fallboard"), board->Position, 2.2f, UiIcon::SkullCrossedBones, "Days since someone fell off: 0", tally.c_str(), false);
		}
		if (m_Client.GetSession().Mode == GameMode::Tutorial && m_ShoreGateRise >= 0.6f)
		{
			const bool near = NearShoreGate();
			const std::string action = near ? "Press " + m_App.GetControls().Label(Action::Interact) + " to step through" : std::string("The way to the Sun's Cradle");
			if (label(Ui::MakeId("shoregate"), ShoreGate, 3.4f, UiIcon::MagicPortal, "The Gate", action.c_str(), near, true) && near)
				EnterShoreGate();
		}
		if (level->Kind == MapKind::Hub && m_Client.GetSession().Mode == GameMode::Hub)
			for (size_t i = 0; i < std::size(HubSigns); i++)
			{
				const Vec2 spot = EmberCenter + HubSigns[i].Position;
				if (LengthSquared(spot - self->Position) <= HubSignReach * HubSignReach)
					label(Ui::MakeId("hubsign", i), spot, 2.0f, UiIcon::AnvilImpact, HubSigns[i].Title, HubSigns[i].Text, false);
			}
	}
}
