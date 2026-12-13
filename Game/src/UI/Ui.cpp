#include "Ui.h"
#include <RadianceEngine/Window/Input.h>
#include <RadianceEngine/Window/Window.h>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float DragThreshold = 5.0f;
		constexpr float RepeatDelay = 0.42f;
		constexpr float RepeatInterval = 0.035f;

		size_t PreviousBoundary(const std::string& text, size_t index)
		{
			if (index == 0)
				return 0;
			index--;
			while (index > 0 && (uint8_t(text[index]) & 0xC0) == 0x80)
				index--;
			return index;
		}

		size_t NextBoundary(const std::string& text, size_t index)
		{
			if (index >= text.size())
				return text.size();
			index++;
			while (index < text.size() && (uint8_t(text[index]) & 0xC0) == 0x80)
				index++;
			return index;
		}

		std::string EncodeUtf8(uint32_t codepoint)
		{
			std::string result;
			if (codepoint < 0x80)
				result += char(codepoint);
			else if (codepoint < 0x800)
			{
				result += char(0xC0 | (codepoint >> 6));
				result += char(0x80 | (codepoint & 0x3F));
			}
			else if (codepoint < 0x10000)
			{
				result += char(0xE0 | (codepoint >> 12));
				result += char(0x80 | ((codepoint >> 6) & 0x3F));
				result += char(0x80 | (codepoint & 0x3F));
			}
			else
			{
				result += char(0xF0 | (codepoint >> 18));
				result += char(0x80 | ((codepoint >> 12) & 0x3F));
				result += char(0x80 | ((codepoint >> 6) & 0x3F));
				result += char(0x80 | (codepoint & 0x3F));
			}
			return result;
		}

		void FadedLine(UiDrawList& draw, float x, float y, float width, UiColor color, float thickness = 1.0f)
		{
			const float half = width * 0.5f;
			draw.Rect({ x, y, half, thickness }, { .Fill = WithAlpha(color, 0.0f), .FillBottom = color, .Horizontal = true });
			draw.Rect({ x + half, y, width - half, thickness }, { .Fill = color, .FillBottom = WithAlpha(color, 0.0f), .Horizontal = true });
		}

		void Orrery(UiDrawList& draw, glm::vec2 center, float radius, UiColor color, float fill = 0.0f)
		{
			draw.Rect(UiRect::Centered(center, glm::vec2(radius * 2.0f)), { .Fill = WithAlpha(color, fill), .Radius = radius, .Border = color, .BorderWidth = 1.0f });
			draw.Rect(UiRect::Centered(center, glm::vec2(2.2f)), { .Fill = color, .Radius = 1.1f });
		}

		void Engraving(UiDrawList& draw, const UiRect& rect, float strength)
		{
			const UiColor brass = WithAlpha(Theme::Accent, 0.75f * strength);
			const UiColor faint = WithAlpha(Theme::Edge, 0.7f * strength);
			const float inset = 6.0f;
			const glm::vec2 corners[] = { { rect.X + inset, rect.Y + inset }, { rect.Right() - inset, rect.Y + inset }, { rect.X + inset, rect.Bottom() - inset }, { rect.Right() - inset, rect.Bottom() - inset } };
			for (const glm::vec2 corner : corners)
			{
				const float sx = corner.x < rect.Center().x ? 1.0f : -1.0f;
				const float sy = corner.y < rect.Center().y ? 1.0f : -1.0f;
				draw.Rect({ std::min(corner.x, corner.x + sx * 18.0f), corner.y - 0.5f, 18.0f, 1.0f }, { .Fill = sx > 0.0f ? brass : WithAlpha(brass, 0.0f), .FillBottom = sx > 0.0f ? WithAlpha(brass, 0.0f) : brass, .Horizontal = true, .Lit = 1.0f });
				draw.Rect({ corner.x - 0.5f, std::min(corner.y, corner.y + sy * 18.0f), 1.0f, 18.0f }, { .Fill = sy > 0.0f ? brass : WithAlpha(brass, 0.0f), .FillBottom = sy > 0.0f ? WithAlpha(brass, 0.0f) : brass, .Lit = 1.0f });
				draw.Rect(UiRect::Centered(corner, glm::vec2(5.0f)), { .Fill = WithAlpha(Theme::Ink, 0.9f), .Radius = 2.5f, .Border = brass, .BorderWidth = 1.0f });
			}
			if (rect.W < 220.0f)
				return;
			const float span = std::min(rect.W * 0.32f, 150.0f);
			const float left = rect.Center().x - span * 0.5f;
			const int ticks = int(span / 6.0f);
			for (int i = 0; i <= ticks; i++)
			{
				const float x = std::round(left + span * float(i) / float(ticks));
				const float fade = 1.0f - std::abs(float(i) / float(ticks) * 2.0f - 1.0f);
				const float height = i % 5 == 0 ? 6.0f : 3.0f;
				draw.Rect({ x, rect.Y + 1.0f, 1.0f, height }, { .Fill = WithAlpha(faint, 0.4f + 0.6f * fade) });
			}
			draw.Rect(UiRect::Centered({ rect.Center().x, rect.Bottom() }, glm::vec2(9.0f)), { .Fill = Theme::Ink, .Radius = 4.5f });
			Orrery(draw, { rect.Center().x, rect.Bottom() }, 3.5f, brass);
		}
	}

	namespace Theme
	{
		TextStyle Body(float size, UiColor color)
		{
			return { .Font = UiFont::Body, .Size = size, .Color = color };
		}

		TextStyle Bold(float size, UiColor color)
		{
			return { .Font = UiFont::Bold, .Size = size, .Color = color };
		}

		TextStyle Title(float size)
		{
			return { .Font = UiFont::Title, .Size = size, .Color = Hex(0xFFF8EA), .ColorBottom = Hex(0xE2CFA6), .Weight = 0.1f, .ShadowOffset = { 0.0f, 1.5f }, .ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.85f), .ShadowBlur = 2.5f, .GlowColor = WithAlpha(Accent, 0.14f), .GlowBlur = 7.0f };
		}

		TextStyle Label(float size, UiColor color)
		{
			return { .Font = UiFont::Body, .Size = size, .Color = color };
		}

		TextStyle Floating(float size, UiColor color, UiFont font)
		{
			return { .Font = font, .Size = size, .Color = color, .Outline = 1.6f, .OutlineColor = Rgba(0.0f, 0.0f, 0.02f, 0.92f), .ShadowOffset = { 0.0f, 2.0f }, .ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.55f), .ShadowBlur = 3.0f };
		}

		TextStyle Caps(float size, UiColor color, float tracking)
		{
			return { .Font = UiFont::Title, .Size = size, .Color = color, .Weight = 0.08f, .Tracking = tracking };
		}
	}

	UiTooltip& UiTooltip::Header(std::string text, UiColor color, std::optional<UiImage> image, std::optional<UiIcon> icon)
	{
		Line& line = Lines.emplace_back();
		line.Left = std::move(text);
		line.Style = Theme::Bold(18.0f, color);
		line.Image = image;
		line.Icon = icon;
		line.IconColor = color;
		return *this;
	}

	UiTooltip& UiTooltip::Header(std::string text, UiColor color, CardId card)
	{
		Header(std::move(text), color, std::nullopt, IconFor(card));
		Lines.back().Card = card;
		return *this;
	}

	UiTooltip& UiTooltip::Header(std::string text, UiColor color, AbilityId spell)
	{
		Header(std::move(text), color, std::nullopt, IconFor(spell));
		Lines.back().Spell = spell;
		return *this;
	}

	UiTooltip& UiTooltip::Text(std::string text, UiColor color, float size)
	{
		Line& line = Lines.emplace_back();
		line.Left = std::move(text);
		line.Style = Theme::Body(size, color);
		return *this;
	}

	UiTooltip& UiTooltip::Pair(std::string left, std::string right, UiColor leftColor, UiColor rightColor)
	{
		Line& line = Lines.emplace_back();
		line.Type = Kind::Pair;
		line.Left = std::move(left);
		line.Right = std::move(right);
		line.Style = Theme::Body(15.0f, leftColor);
		line.RightColor = rightColor;
		return *this;
	}

	UiTooltip& UiTooltip::Separator()
	{
		Lines.emplace_back().Type = Kind::Separator;
		return *this;
	}

	UiTooltip& UiTooltip::Space(float height)
	{
		Line& line = Lines.emplace_back();
		line.Type = Kind::Space;
		line.Height = height;
		return *this;
	}

	Ui::Ui(const UiAssets& assets, Rdn::Window& window)
		: m_Assets(assets), m_Window(window)
	{
		for (UiDrawList& list : m_Lists)
			list = UiDrawList(assets);
	}

	UiId Ui::MakeId(std::string_view name, uint64_t index)
	{
		uint64_t hash = 0xCBF29CE484222325ull;
		for (const char c : name)
			hash = (hash ^ uint8_t(c)) * 0x100000001B3ull;
		hash = (hash ^ index) * 0x100000001B3ull;
		return hash == 0 ? 1 : hash;
	}

	void Ui::BeginFrame(float dt, glm::vec2 framebufferSize, bool inputAllowed)
	{
		m_DeltaTime = dt;
		m_Motion = 0.0f;
		m_Opacity = 1.0f;
		m_Time += dt;
		if (framebufferSize.x > 0.0f && framebufferSize.y > 0.0f)
			m_Scale = std::clamp(std::min(framebufferSize.x / 1600.0f, framebufferSize.y / 900.0f), 0.75f, 3.0f) * m_UserScale;
		m_Size = glm::max(framebufferSize, glm::vec2(1.0f)) / m_Scale;
		for (UiDrawList& list : m_Lists)
			list.Reset(m_Scale);
		m_Layer = UiLayer::Hud;
		m_PreviousMouse = m_Mouse;
		m_Mouse = glm::vec2(Rdn::Input::GetMouseX(), Rdn::Input::GetMouseY()) / m_Scale;
		m_InputAllowed = inputAllowed;
		m_LeftPressed = inputAllowed && Rdn::Input::IsKeyPressed(Rdn::KeyCode::MouseLeft);
		m_LeftReleased = Rdn::Input::IsKeyReleased(Rdn::KeyCode::MouseLeft);
		m_LeftDown = Rdn::Input::IsKeyDown(Rdn::KeyCode::MouseLeft);
		m_RightPressed = inputAllowed && Rdn::Input::IsKeyPressed(Rdn::KeyCode::MouseRight);
		m_Regions.clear();
		m_TooltipActive = false;
		m_DropAccepted = false;
		m_FocusClaimed = false;
		m_Edit.Blink += dt;
		m_EntryHoveredBefore = std::exchange(m_EntryHovered, 0);
		m_EntryCount = 0;
	}

	void Ui::EndFrame()
	{
		if (m_TooltipActive && !m_Drag)
			DrawTooltip();
		const Region* top = nullptr;
		for (const Region& region : m_Regions)
			if (region.Rect.Contains(m_Mouse) && (!top || region.Layer > top->Layer || (region.Layer == top->Layer && region.Order > top->Order)))
				top = &region;
		m_HoverId = top ? top->Id : 0;
		m_MouseOverUi = top != nullptr;
		if (m_LeftPressed && m_FocusId != 0 && !m_FocusClaimed)
			m_FocusId = 0;
		if (m_LeftReleased || !m_LeftDown)
		{
			m_ActiveId = 0;
			m_Drag.reset();
		}
	}

	void Ui::Collect(std::vector<UiPrimitive>& primitives) const
	{
		primitives.clear();
		for (const UiDrawList& list : m_Lists)
			primitives.insert(primitives.end(), list.GetPrimitives().begin(), list.GetPrimitives().end());
	}

	void Ui::Register(UiId id, const UiRect& rect)
	{
		m_Regions.push_back({ id, rect.Intersect(Draw().GetClip()), m_Layer, uint32_t(m_Regions.size()) });
	}

	UiInteraction Ui::Interact(UiId id, const UiRect& rect)
	{
		Register(id, rect);
		UiInteraction result;
		result.Hovered = m_InputAllowed && m_HoverId == id;
		if (result.Hovered && m_LeftPressed)
		{
			m_ActiveId = id;
			m_PressPosition = m_Mouse;
			result.Pressed = true;
		}
		if (m_ActiveId == id)
		{
			result.Held = m_LeftDown || result.Pressed;
			if (m_LeftReleased)
				result.Clicked = result.Hovered && !(m_Drag && m_Drag->Source == id);
		}
		result.RightClicked = result.Hovered && m_RightPressed;
		return result;
	}

	void Ui::Block(const UiRect& rect)
	{
		Register(0, rect);
	}

	bool Ui::WantsMouse() const
	{
		return m_InputAllowed && (m_MouseOverUi || m_ActiveId != 0 || m_Drag.has_value());
	}

	float Ui::Animate(UiId id, bool target, float speed)
	{
		float& value = m_Animations[id];
		const float goal = target ? 1.0f : 0.0f;
		const float step = std::min(m_DeltaTime * speed, 1.0f);
		value += (goal - value) * step;
		if (std::abs(goal - value) < 0.002f)
			value = goal;
		return value;
	}

	float Ui::Since(UiId id, bool active)
	{
		if (!active)
		{
			m_Timers.erase(id);
			return 0.0f;
		}
		return m_Timers[id] += m_DeltaTime;
	}

	void Ui::OfferDrag(UiId id, int type, int value)
	{
		if (m_ActiveId == id && m_LeftDown && !m_Drag && glm::length(m_Mouse - m_PressPosition) > DragThreshold)
			m_Drag = UiPayload{ type, value, id };
	}

	std::optional<int> Ui::AcceptDrop(const UiRect& rect, int type)
	{
		if (!m_Drag || m_Drag->Type != type || !m_LeftReleased || m_DropAccepted || !rect.Intersect(Draw().GetClip()).Contains(m_Mouse))
			return std::nullopt;
		m_DropAccepted = true;
		return m_Drag->Value;
	}

	void Ui::Panel(const UiRect& rect, float chamfer, bool blocks)
	{
		UiDrawList& draw = Draw();
		draw.Rect(rect.Translate({ 0.0f, 12.0f }).Expand(6.0f), { .Fill = Rgba(0.0f, 0.0f, 0.02f, 0.55f), .Softness = 28.0f });
		draw.Rect(rect, { .Fill = Theme::PanelTop, .FillBottom = Theme::PanelBottom, .Radius = 2.0f, .Border = WithAlpha(Theme::Edge, 0.9f), .BorderWidth = 1.0f, .Lit = 1.0f });
		draw.Rect(rect.Shrink(6.0f), { .Radius = 1.0f, .Border = WithAlpha(Theme::Edge, 0.28f), .BorderWidth = 1.0f, .Lit = 0.6f });
		FadedLine(draw, rect.X + 24.0f, rect.Y, rect.W - 48.0f, WithAlpha(Theme::AccentLight, 0.45f));
		Engraving(draw, rect, chamfer >= 6.0f ? 1.0f : 0.6f);
		if (blocks)
			Block(rect);
	}

	void Ui::Card(const UiRect& rect, float hover, float selected, UiColor accent)
	{
		UiDrawList& draw = Draw();
		if (selected > 0.01f)
			draw.Rect(rect.Expand(3.0f), { .Fill = WithAlpha(accent, 0.12f * selected), .Softness = 12.0f, .Additive = 1.0f });
		draw.Rect(rect, { .Fill = glm::mix(Theme::CardTop, Hex(0x1C1912, 0.9f), selected), .FillBottom = glm::mix(Theme::CardBottom, Hex(0x0E0C09, 0.92f), selected), .Radius = 2.0f, .Border = glm::mix(WithAlpha(Theme::Edge, 0.45f + 0.4f * hover), accent, selected),
			.BorderWidth = 1.0f, .Glow = WithAlpha(glm::mix(Theme::Astral, accent, selected), 0.04f * hover + 0.08f * selected), .GlowSize = 16.0f, .Lit = 0.8f });
		if (selected > 0.01f)
		{
			const UiColor mark = WithAlpha(accent, selected);
			for (const glm::vec2 corner : { rect.Min(), glm::vec2(rect.Right(), rect.Y), glm::vec2(rect.X, rect.Bottom()), rect.Max() })
			{
				const float sx = corner.x < rect.Center().x ? 1.0f : -1.0f;
				const float sy = corner.y < rect.Center().y ? 1.0f : -1.0f;
				draw.Rect({ std::min(corner.x, corner.x + sx * 10.0f), corner.y - (sy > 0.0f ? 0.0f : 2.0f), 10.0f, 2.0f }, { .Fill = mark });
				draw.Rect({ corner.x - (sx > 0.0f ? 0.0f : 2.0f), std::min(corner.y, corner.y + sy * 10.0f), 2.0f, 10.0f }, { .Fill = mark });
			}
		}
	}

	UiRect Ui::Window(UiId id, std::string_view title, UiRect rect, bool* open)
	{
		WindowState& state = m_Windows[id];
		const glm::vec2 home = rect.Min();
		rect = rect.Translate(state.Offset);
		rect.X = std::clamp(rect.X, 0.0f, std::max(m_Size.x - rect.W, 0.0f));
		rect.Y = std::clamp(rect.Y, 0.0f, std::max(m_Size.y - rect.H, 0.0f));
		state.Offset = rect.Min() - home;
		Panel(rect, 16.0f, true);

		UiDrawList& draw = Draw();
		const UiRect header{ rect.X, rect.Y, rect.W, 46.0f };
		const UiId dragId = id ^ 0x5DEECE66Dull;
		if (Interact(dragId, header).Held && m_ActiveId == dragId)
			state.Offset += m_Mouse - m_PreviousMouse;
		draw.Rect(header.Shrink(3.0f, 3.0f), { .Fill = WithAlpha(Theme::Accent, 0.1f), .FillBottom = WithAlpha(Theme::Accent, 0.0f) });
		Orrery(draw, { rect.X + 34.0f, header.Center().y }, 5.0f, Theme::AccentLight);
		TextStyle titleStyle = Theme::Title(21.0f);
		titleStyle.Tracking = 1.5f;
		draw.TextAligned({ rect.X + 58.0f, header.Y, header.W - 110.0f, header.H }, title, titleStyle, { 0.0f, 0.5f });
		FadedLine(draw, rect.X + 16.0f, header.Bottom() - 1.0f, rect.W - 32.0f, WithAlpha(Theme::Edge, 0.95f));
		draw.Rect(UiRect::Centered({ rect.Center().x, header.Bottom() - 0.5f }, glm::vec2(9.0f)), { .Fill = Theme::Ink, .Radius = 4.5f });
		Orrery(draw, { rect.Center().x, header.Bottom() - 0.5f }, 3.5f, Theme::Accent);
		if (open)
		{
			const UiRect close{ rect.Right() - 44.0f, rect.Y + 9.0f, 28.0f, 28.0f };
			const UiId closeId = id ^ 0xB5AD4ECEDA1CE2A9ull;
			const UiInteraction interaction = Interact(closeId, close);
			const float hover = Animate(closeId, interaction.Hovered);
			const glm::vec2 center = close.Center();
			draw.Rect(UiRect::Centered(center, glm::vec2(24.0f)), { .Fill = Rgba(0.94f, 0.39f, 0.43f, 0.14f * hover), .Radius = 12.0f, .Border = WithAlpha(glm::mix(Theme::Edge, Theme::Danger, hover), 0.6f + 0.4f * hover), .BorderWidth = 1.0f });
			const UiColor cross = glm::mix(Theme::Muted, Hex(0xFFB8C0), hover);
			draw.Line(center - glm::vec2(4.5f), center + glm::vec2(4.5f), 1.6f, cross);
			draw.Line(center + glm::vec2(-4.5f, 4.5f), center + glm::vec2(4.5f, -4.5f), 1.6f, cross);
			if (interaction.Clicked)
				*open = false;
		}
		return { rect.X + 18.0f, header.Bottom() + 10.0f, rect.W - 36.0f, rect.H - header.H - 26.0f };
	}

	void Ui::Separator(const UiRect& rect, std::string_view label)
	{
		UiDrawList& draw = Draw();
		const float y = std::round(rect.Center().y);
		if (label.empty())
		{
			FadedLine(draw, rect.X, y, rect.W, WithAlpha(Theme::Edge, 0.95f));
			draw.Rect(UiRect::Centered({ rect.Center().x, y + 0.5f }, glm::vec2(9.0f)), { .Fill = Theme::Ink, .Radius = 4.5f });
			Orrery(draw, { rect.Center().x, y + 0.5f }, 3.5f, Theme::Accent);
			return;
		}
		const TextStyle style = Theme::Caps(13.5f, Theme::AccentLight, 1.6f);
		Orrery(draw, { rect.X + 4.0f, y + 0.5f }, 3.5f, Theme::Accent);
		const float width = draw.MeasureWidth(label, style);
		draw.TextAligned({ rect.X + 14.0f, rect.Y, width, rect.H }, label, style, { 0.0f, 0.5f });
		const float start = rect.X + width + 24.0f;
		if (rect.Right() > start)
			draw.Rect({ start, y, rect.Right() - start, 1.0f }, { .Fill = WithAlpha(Theme::Edge, 0.95f), .FillBottom = WithAlpha(Theme::Edge, 0.0f), .Horizontal = true });
	}

	bool Ui::Button(UiId id, const UiRect& rect, std::string_view label, ButtonKind kind, bool enabled, std::optional<UiIcon> icon)
	{
		UiInteraction interaction;
		if (enabled)
			interaction = Interact(id, rect);
		else
			Block(rect);
		const float hover = Animate(id, interaction.Hovered);
		const bool pressed = interaction.Held && interaction.Hovered;
		UiColor top = Hex(0x16171F, 0.9f);
		UiColor bottom = Hex(0x0A0A10, 0.92f);
		UiColor border = Theme::Edge;
		UiColor light = Theme::Astral;
		UiColor text = Theme::Text;
		if (kind == ButtonKind::Primary)
		{
			top = Hex(0x3A2E18);
			bottom = Hex(0x17120A);
			border = Theme::Gold;
			light = Theme::Gold;
			text = Theme::GoldLight;
		}
		else if (kind == ButtonKind::Danger)
		{
			top = Hex(0x4C1831);
			bottom = Hex(0x250A17);
			border = Hex(0xD9607E);
			light = Hex(0xFF8FA6);
			text = Hex(0xFFE1E7);
		}
		top = Lighten(top, 0.1f * hover);
		bottom = Lighten(bottom, 0.05f * hover);
		border = glm::mix(border, Lighten(light, 0.3f), 0.55f * hover);
		if (pressed)
		{
			top = Darken(top, 0.2f);
			bottom = Darken(bottom, 0.1f);
		}
		if (!enabled)
		{
			top = WithAlpha(Darken(top, 0.35f), 0.8f);
			bottom = WithAlpha(Darken(bottom, 0.35f), 0.8f);
			border = WithAlpha(border, 0.3f);
			text = Theme::Faint;
		}
		UiDrawList& draw = Draw();
		const UiRect body = rect.Translate({ 0.0f, pressed ? 1.0f : 0.0f });
		draw.Rect(rect.Translate({ 0.0f, 4.0f }), { .Fill = Rgba(0.0f, 0.0f, 0.02f, 0.5f), .Softness = 8.0f });
		if (enabled && hover > 0.01f)
			draw.Rect(body.Expand(4.0f), { .Fill = WithAlpha(light, 0.1f * hover), .Softness = 12.0f, .Additive = 1.0f });
		draw.Rect(body, { .Fill = top, .FillBottom = bottom, .Radius = 2.0f, .Border = border, .BorderWidth = 1.0f, .Glow = WithAlpha(light, enabled ? 0.05f + 0.12f * hover : 0.0f), .GlowSize = 12.0f, .Lit = 0.7f });
		if (kind == ButtonKind::Primary)
			draw.Rect(body.Shrink(3.0f), { .Radius = 1.0f, .Border = WithAlpha(border, 0.35f + 0.3f * hover), .BorderWidth = 1.0f });
		if (enabled)
		{
			const float reach = (body.W * 0.5f - 10.0f) * (0.25f + 0.75f * hover);
			FadedLine(draw, body.Center().x - reach, body.Bottom() - 1.0f, reach * 2.0f, WithAlpha(light, 0.15f + 0.6f * hover));
		}
		FadedLine(draw, body.X + 10.0f, body.Y + 1.0f, body.W - 20.0f, Rgba(1.0f, 0.95f, 0.85f, 0.06f + 0.08f * hover));
		const float iconSize = icon ? 19.0f : 0.0f;
		const float gap = icon && !label.empty() ? 8.0f : 0.0f;
		TextStyle style = Theme::Caps(15.5f, text, 0.9f);
		float textWidth = draw.MeasureWidth(label, style);
		const float available = body.W - 20.0f - iconSize - gap;
		if (textWidth > available && textWidth > 0.0f)
		{
			style.Size *= std::max(available / textWidth, 0.7f);
			textWidth = draw.MeasureWidth(label, style);
		}
		style.ShadowOffset = { 0.0f, 1.0f };
		style.ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.7f);
		style.ShadowBlur = 1.5f;
		style.GlowColor = WithAlpha(light, enabled ? 0.12f + 0.25f * hover : 0.0f);
		style.GlowBlur = 5.0f;
		const float start = body.Center().x - (iconSize + gap + textWidth) * 0.5f;
		if (icon)
			draw.Icon(*icon, UiRect::Centered({ start + iconSize * 0.5f, body.Center().y }, glm::vec2(iconSize)), { .Color = text, .ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.6f), .GlowColor = WithAlpha(light, enabled ? 0.2f * hover : 0.0f) });
		draw.TextAligned({ start + iconSize + gap, body.Y, textWidth + 2.0f, body.H }, label, style, { 0.0f, 0.5f });
		const bool clicked = enabled && interaction.Clicked;
		m_Clicks += clicked ? 1u : 0u;
		return clicked;
	}

	bool Ui::MenuEntry(UiId id, const UiRect& rect, std::string_view title, std::string_view subtitle, bool selected, bool centered)
	{
		const UiInteraction interaction = Interact(id, rect);
		if (interaction.Hovered)
		{
			if (m_EntryHoveredBefore != id)
				m_HoverEntry = m_EntryCount;
			m_EntryHovered = id;
		}
		m_EntryCount++;
		const float hover = Animate(id, interaction.Hovered, 9.0f);
		const float chosen = Animate(id ^ 0xA5A5A5A55A5A5A5Aull, selected, 8.0f);
		const float lit = std::max(hover, chosen);
		const UiColor tone = selected ? Theme::Gold : Theme::Astral;
		UiDrawList& draw = Draw();
		TextStyle titleStyle = Theme::Caps(26.0f, glm::mix(Theme::Text, selected ? Theme::GoldLight : Hex(0xFFFFFF), lit), 1.6f + 1.4f * hover);
		titleStyle.ColorBottom = glm::mix(Hex(0xC9C0B0), selected ? Theme::Gold : Theme::AccentLight, lit);
		titleStyle.ShadowOffset = { 0.0f, 2.0f };
		titleStyle.ShadowColor = Rgba(0.0f, 0.0f, 0.02f, 0.8f);
		titleStyle.ShadowBlur = 3.0f;
		titleStyle.GlowColor = WithAlpha(tone, 0.35f * lit);
		titleStyle.GlowBlur = 10.0f;
		const TextStyle subtitleStyle = Theme::Body(14.5f, glm::mix(Theme::Faint, Theme::Muted, lit));
		const float titleWidth = draw.MeasureWidth(title, titleStyle);
		const float top = subtitle.empty() ? rect.Center().y - 16.0f : rect.Y + 2.0f;
		const float middle = top + 17.0f;
		const float x = centered ? rect.Center().x - titleWidth * 0.5f : rect.X + 34.0f + 6.0f * lit;
		draw.TextAligned({ x, top, titleWidth + 4.0f, 32.0f }, title, titleStyle, { 0.0f, 0.5f });
		if (!subtitle.empty())
		{
			const float subtitleWidth = draw.MeasureWidth(subtitle, subtitleStyle);
			draw.Text({ centered ? rect.Center().x - subtitleWidth * 0.5f : x + 2.0f, top + 34.0f }, subtitle, subtitleStyle);
		}
		const auto marker = [&](glm::vec2 at, float spin)
		{
			if (lit > 0.01f)
				draw.Rect(UiRect::Centered(at, glm::vec2(26.0f)), { .Fill = WithAlpha(tone, 0.22f * lit), .Radius = 13.0f, .Softness = 9.0f, .Additive = 1.0f });
			const UiColor ring = glm::mix(WithAlpha(Theme::Edge, 0.9f), tone, lit);
			draw.Rect(UiRect::Centered(at, glm::vec2(9.0f)), { .Fill = glm::mix(WithAlpha(Theme::Ink, 0.7f), WithAlpha(tone, 0.9f), chosen), .Radius = 4.5f, .Border = ring, .BorderWidth = 1.0f });
			if (lit > 0.01f)
			{
				const float orbit = 9.0f + 2.0f * lit;
				draw.Rect(UiRect::Centered(at, glm::vec2(orbit * 2.0f)), { .Radius = orbit, .Border = WithAlpha(ring, 0.45f * lit), .BorderWidth = 1.0f });
				const float angle = m_Time * 1.7f * spin + float(id % 628u) * 0.01f;
				draw.Rect(UiRect::Centered(at + orbit * glm::vec2(std::cos(angle), std::sin(angle)), glm::vec2(3.2f)), { .Fill = WithAlpha(Lighten(tone, 0.4f), lit), .Radius = 1.6f });
			}
		};
		if (!centered)
		{
			marker({ rect.X + 14.0f, middle }, 1.0f);
		}
		else
		{
			marker({ x - 26.0f, middle }, 1.0f);
			marker({ x + titleWidth + 26.0f, middle }, -1.0f);
		}
		if (lit > 0.01f)
		{
			const float width = (titleWidth + 30.0f) * lit;
			if (!centered)
				draw.Rect({ x - 6.0f, top + 31.0f, width, 1.0f }, { .Fill = WithAlpha(Theme::AccentLight, 0.6f * lit), .FillBottom = WithAlpha(Theme::AccentLight, 0.0f), .Horizontal = true });
			else
				FadedLine(draw, rect.Center().x - width * 0.5f, top + 31.0f, width, WithAlpha(Theme::AccentLight, 0.6f * lit));
		}
		const bool clicked = interaction.Clicked;
		m_Clicks += clicked ? 1u : 0u;
		return clicked;
	}

	bool Ui::PlainEntry(UiId id, const UiRect& rect, std::string_view title, std::string_view subtitle, bool selected)
	{
		const UiInteraction interaction = Interact(id, rect);
		if (interaction.Hovered)
		{
			if (m_EntryHoveredBefore != id)
				m_HoverEntry = m_EntryCount;
			m_EntryHovered = id;
		}
		m_EntryCount++;
		const float hover = Animate(id, interaction.Hovered, 7.0f);
		const float chosen = Animate(id ^ 0xA5A5A5A55A5A5A5Aull, selected, 8.0f);
		const float lit = std::max(hover, chosen);
		UiDrawList& draw = Draw();
		TextStyle titleStyle = Theme::Caps(30.0f, glm::mix(Hex(0xEADCBC), Hex(0xF4CF86), lit), 2.5f);
		titleStyle.ShadowOffset = { 0.0f, 2.0f };
		titleStyle.ShadowColor = Rgba(0.0f, 0.0f, 0.0f, 0.9f * lit);
		titleStyle.ShadowBlur = 8.0f;
		titleStyle.GlowColor = Rgba(0.945f, 0.745f, 0.47f, 0.45f * lit);
		titleStyle.GlowBlur = 18.0f;
		TextStyle subtitleStyle = Theme::Body(14.5f, Rgba(0.882f, 0.843f, 0.765f, 0.55f + 0.15f * lit));
		subtitleStyle.Tracking = 0.4f;
		subtitleStyle.ShadowOffset = { 0.0f, 1.0f };
		subtitleStyle.ShadowColor = Rgba(0.0f, 0.0f, 0.0f, 0.9f);
		subtitleStyle.ShadowBlur = 6.0f;
		const float x = rect.X + 34.0f + 10.0f * hover;
		const float titleWidth = draw.MeasureWidth(title, titleStyle);
		draw.TextAligned({ x, rect.Y + 9.0f, titleWidth + 4.0f, 36.0f }, title, titleStyle, { 0.0f, 0.5f });
		if (!subtitle.empty())
			draw.Text({ x, rect.Y + 46.0f }, subtitle, subtitleStyle);
		const bool clicked = interaction.Clicked;
		m_Clicks += clicked ? 1u : 0u;
		return clicked;
	}

	bool Ui::Checkbox(UiId id, const UiRect& rect, std::string_view label, bool& value)
	{
		const UiInteraction interaction = Interact(id, rect);
		const float hover = Animate(id, interaction.Hovered);
		const float on = Animate(id ^ 0xC0FFEE1234567ull, value, 14.0f);
		UiDrawList& draw = Draw();
		const glm::vec2 center(rect.X + 10.0f, rect.Center().y);
		if (on > 0.01f)
			draw.Rect(UiRect::Centered(center, glm::vec2(22.0f)), { .Fill = WithAlpha(Theme::Accent, 0.35f * on), .Radius = 11.0f, .Softness = 8.0f, .Additive = 1.0f });
		draw.Rect(UiRect::Centered(center, glm::vec2(16.0f)), { .Fill = Theme::SlotBottom, .Radius = 8.0f, .Border = glm::mix(Theme::Edge, Theme::Astral, hover), .BorderWidth = 1.0f });
		if (on > 0.01f)
			draw.Rect(UiRect::Centered(center, glm::vec2(8.0f * on)), { .Fill = glm::mix(Theme::Accent, Theme::AccentLight, 0.45f), .Radius = 4.0f * on });
		draw.TextAligned({ rect.X + 28.0f, rect.Y, rect.W - 28.0f, rect.H }, label, Theme::Body(16.0f, glm::mix(Theme::Text, Theme::AccentLight, hover * 0.7f)), { 0.0f, 0.5f });
		if (interaction.Clicked)
		{
			value = !value;
			m_Clicks++;
			return true;
		}
		return false;
	}

	bool Ui::Slider(UiId id, const UiRect& rect, float& value, float min, float max, std::string_view text)
	{
		const UiInteraction interaction = Interact(id, rect);
		const float hover = Animate(id, interaction.Hovered || interaction.Held);
		UiRect area = rect;
		const UiRect label = area.CutRight(64.0f);
		const UiRect track{ area.X + 8.0f, area.Center().y - 1.0f, area.W - 16.0f, 2.0f };
		bool changed = false;
		if (interaction.Held && max > min)
		{
			const float next = min + std::clamp((m_Mouse.x - track.X) / std::max(track.W, 1.0f), 0.0f, 1.0f) * (max - min);
			changed = next != value;
			value = next;
		}
		const float fraction = max > min ? std::clamp((value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
		UiDrawList& draw = Draw();
		draw.Rect(track, { .Fill = WithAlpha(Theme::Edge, 0.45f) });
		for (int i = 0; i <= 10; i++)
		{
			const float x = track.X + track.W * float(i) / 10.0f;
			const float height = i % 5 == 0 ? 9.0f : 5.0f;
			const bool lit = float(i) / 10.0f <= fraction + 1e-4f;
			draw.Rect({ x - 0.5f, track.Center().y - height * 0.5f, 1.0f, height }, { .Fill = lit ? WithAlpha(Theme::Accent, 0.85f) : WithAlpha(Theme::Edge, 0.55f) });
		}
		draw.Rect({ track.X, track.Y - 0.5f, track.W * fraction, track.H + 1.0f }, { .Fill = Theme::AccentDark, .FillBottom = Theme::AccentLight, .Horizontal = true });
		draw.Rect({ track.X, track.Center().y - 4.0f, track.W * fraction, 8.0f }, { .Fill = WithAlpha(Theme::Accent, 0.0f), .FillBottom = WithAlpha(Theme::Accent, 0.35f), .Softness = 3.0f, .Horizontal = true, .Additive = 1.0f });
		const glm::vec2 knob(track.X + track.W * fraction, track.Center().y);
		draw.Rect(UiRect::Centered(knob, glm::vec2(22.0f)), { .Fill = WithAlpha(Theme::Astral, 0.22f + 0.3f * hover), .Radius = 11.0f, .Softness = 7.0f, .Additive = 1.0f });
		draw.Rect(UiRect::Centered(knob, glm::vec2(18.0f + 2.0f * hover)), { .Radius = 9.0f + hover, .Border = WithAlpha(glm::mix(Theme::Accent, Theme::Astral, hover), 0.7f), .BorderWidth = 1.0f });
		draw.Rect(UiRect::Centered(knob, glm::vec2(8.0f)), { .Fill = glm::mix(Theme::AccentLight, Theme::Astral, hover * 0.5f), .Radius = 4.0f, .Border = Theme::Ink, .BorderWidth = 1.0f });
		draw.TextAligned(label, text, Theme::Body(15.0f, Theme::Muted), { 1.0f, 0.5f });
		return changed;
	}

	bool Ui::Choice(UiId id, const UiRect& rect, int& index, std::span<const char* const> options)
	{
		const int count = int(options.size());
		if (count == 0)
			return false;
		index = std::clamp(index, 0, count - 1);
		UiDrawList& draw = Draw();
		UiRect area = rect;
		const UiRect left = area.CutLeft(26.0f);
		const UiRect right = area.CutRight(26.0f);
		const UiInteraction previous = Interact(id ^ 0x1F1F1F1F1F1Full, left);
		const UiInteraction next = Interact(id ^ 0x2E2E2E2E2E2Eull, right);
		const UiInteraction middle = Interact(id, area);
		const float hover = Animate(id, middle.Hovered);
		draw.Rect(area.Shrink(2.0f, 2.0f), { .Fill = Hex(0x08080F, 0.8f), .FillBottom = Hex(0x111220, 0.8f), .Radius = 2.0f, .Border = WithAlpha(glm::mix(Theme::Edge, Theme::Astral, hover), 0.75f), .BorderWidth = 1.0f });
		const float leftHover = Animate(id ^ 0x1F1F1F1F1F1Full, previous.Hovered);
		const float rightHover = Animate(id ^ 0x2E2E2E2E2E2Eull, next.Hovered);
		draw.Triangle(left.Center(), { 10.0f, 9.0f }, -Pi * 0.5f, glm::mix(Theme::Muted, Theme::Astral, leftHover));
		draw.Triangle(right.Center(), { 10.0f, 9.0f }, Pi * 0.5f, glm::mix(Theme::Muted, Theme::Astral, rightHover));
		draw.TextAligned({ area.X, area.Y - 3.0f, area.W, area.H }, options[size_t(index)], Theme::Bold(15.5f, glm::mix(Theme::Text, Theme::AccentLight, hover)), { 0.5f, 0.5f });
		const float pipY = area.Bottom() - 7.0f;
		for (int i = 0; i < count && count <= 8; i++)
		{
			const glm::vec2 pip(area.Center().x + (float(i) - float(count - 1) * 0.5f) * 10.0f, pipY);
			draw.Rect(UiRect::Centered(pip, glm::vec2(4.0f)), { .Fill = i == index ? Theme::Accent : WithAlpha(Theme::Edge, 0.6f), .Radius = 2.0f });
		}
		int step = 0;
		if (previous.Clicked)
			step = -1;
		if (next.Clicked || middle.Clicked)
			step = 1;
		if (step == 0)
			return false;
		index = (index + step + count) % count;
		m_Clicks++;
		return true;
	}

	bool Ui::Tabs(UiId id, const UiRect& rect, int& index, std::span<const char* const> labels)
	{
		const int count = int(labels.size());
		if (count == 0)
			return false;
		index = std::clamp(index, 0, count - 1);
		UiDrawList& draw = Draw();
		const float line = std::round(rect.Bottom()) - 1.0f;
		FadedLine(draw, rect.X, line, rect.W, WithAlpha(Theme::Edge, 0.95f));
		const float width = rect.W / float(count);
		bool changed = false;
		for (int i = 0; i < count; i++)
		{
			const UiRect tab{ rect.X + float(i) * width, rect.Y, width, rect.H };
			const UiId tabId = id + uint64_t(i) + 1;
			const UiInteraction interaction = Interact(tabId, tab);
			const float hover = Animate(tabId, interaction.Hovered);
			const float on = Animate(tabId ^ 0x5A17ED7AB5ull, i == index, 14.0f);
			if (on > 0.01f)
			{
				draw.Rect({ tab.X + 8.0f, tab.Y + 4.0f, tab.W - 16.0f, line - tab.Y - 4.0f }, { .Fill = WithAlpha(Theme::Accent, 0.0f), .FillBottom = WithAlpha(Theme::Accent, 0.12f * on) });
				const float underline = (tab.W - 28.0f) * (0.4f + 0.6f * on);
				draw.Rect({ tab.Center().x - underline * 0.5f, line - 1.0f, underline, 3.0f }, { .Fill = WithAlpha(Theme::GoldLight, on), .FillBottom = WithAlpha(Theme::Gold, on), .Glow = WithAlpha(Theme::Gold, 0.35f * on), .GlowSize = 8.0f });
				draw.Rect(UiRect::Centered({ tab.Center().x, line + 0.5f }, glm::vec2(6.0f * on)), { .Fill = WithAlpha(Theme::GoldLight, on), .Radius = 3.0f * on, .Border = WithAlpha(Theme::Ink, 0.9f * on), .BorderWidth = 1.0f });
			}
			else if (hover > 0.01f)
				draw.Rect({ tab.X + 8.0f, tab.Y + 4.0f, tab.W - 16.0f, line - tab.Y - 4.0f }, { .Fill = WithAlpha(Theme::Astral, 0.0f), .FillBottom = WithAlpha(Theme::Astral, 0.07f * hover) });
			const UiColor color = glm::mix(glm::mix(Theme::Muted, Theme::AccentLight, hover), Theme::GoldLight, on);
			draw.TextAligned({ tab.X, tab.Y, tab.W, line - tab.Y }, labels[size_t(i)], Theme::Caps(14.5f, color, 2.0f), { 0.5f, 0.5f });
			if (interaction.Clicked && i != index)
			{
				index = i;
				m_Clicks++;
				changed = true;
			}
		}
		return changed;
	}

	bool Ui::Repeat(Rdn::KeyCode key)
	{
		if (Rdn::Input::IsKeyPressed(key))
		{
			m_RepeatTimers[int(key)] = RepeatDelay;
			return true;
		}
		if (!Rdn::Input::IsKeyDown(key))
		{
			m_RepeatTimers.erase(int(key));
			return false;
		}
		float& timer = m_RepeatTimers[int(key)];
		timer -= m_DeltaTime;
		if (timer > 0.0f)
			return false;
		timer += RepeatInterval;
		return true;
	}

	void Ui::EditText(std::string& text, size_t maxLength, bool (*accept)(uint32_t), bool& changed)
	{
		using Rdn::Input;
		using Rdn::KeyCode;
		const bool control = Input::IsKeyDown(KeyCode::LeftControl) || Input::IsKeyDown(KeyCode::RightControl);
		const bool shift = Input::IsKeyDown(KeyCode::LeftShift) || Input::IsKeyDown(KeyCode::RightShift);
		size_t& caret = m_Edit.Caret;
		size_t& anchor = m_Edit.Anchor;
		caret = std::min(caret, text.size());
		anchor = std::min(anchor, text.size());
		bool touched = false;
		const auto eraseSelection = [&]
		{
			if (caret == anchor)
				return false;
			const size_t from = std::min(caret, anchor);
			text.erase(from, std::max(caret, anchor) - from);
			caret = anchor = from;
			changed = true;
			return true;
		};
		const auto insert = [&](std::string_view input)
		{
			for (size_t index = 0; index < input.size();)
			{
				const uint32_t codepoint = DecodeUtf8(input, index);
				if (codepoint == '\n' || codepoint == '\r')
					break;
				if (codepoint < 32 || codepoint == 127 || (accept && !accept(codepoint)))
					continue;
				eraseSelection();
				const std::string bytes = EncodeUtf8(codepoint);
				if (text.size() + bytes.size() > maxLength)
					break;
				text.insert(caret, bytes);
				caret += bytes.size();
				anchor = caret;
				changed = true;
			}
		};

		for (const uint32_t codepoint : Input::GetTypedCharacters())
		{
			insert(EncodeUtf8(codepoint));
			touched = true;
		}
		if (Repeat(KeyCode::Backspace))
		{
			if (!eraseSelection() && caret > 0)
			{
				const size_t from = PreviousBoundary(text, caret);
				text.erase(from, caret - from);
				caret = anchor = from;
				changed = true;
			}
			touched = true;
		}
		if (Repeat(KeyCode::Delete))
		{
			if (!eraseSelection() && caret < text.size())
			{
				text.erase(caret, NextBoundary(text, caret) - caret);
				anchor = caret;
				changed = true;
			}
			touched = true;
		}
		const auto move = [&](size_t target)
		{
			caret = target;
			if (!shift)
				anchor = caret;
			touched = true;
		};
		if (Repeat(KeyCode::Left))
			move(!shift && caret != anchor ? std::min(caret, anchor) : PreviousBoundary(text, caret));
		if (Repeat(KeyCode::Right))
			move(!shift && caret != anchor ? std::max(caret, anchor) : NextBoundary(text, caret));
		if (Input::IsKeyPressed(KeyCode::Home))
			move(0);
		if (Input::IsKeyPressed(KeyCode::End))
			move(text.size());
		if (control && Input::IsKeyPressed(KeyCode::A))
		{
			anchor = 0;
			caret = text.size();
			touched = true;
		}
		if (control && (Input::IsKeyPressed(KeyCode::C) || Input::IsKeyPressed(KeyCode::X)) && caret != anchor)
		{
			const size_t from = std::min(caret, anchor);
			m_Window.SetClipboardText(text.substr(from, std::max(caret, anchor) - from));
			if (Input::IsKeyPressed(KeyCode::X))
				eraseSelection();
			touched = true;
		}
		if (control && Input::IsKeyPressed(KeyCode::V))
		{
			insert(m_Window.GetClipboardText());
			touched = true;
		}
		if (Input::IsKeyPressed(KeyCode::Enter) || Input::IsKeyPressed(KeyCode::KpEnter) || Input::IsKeyPressed(KeyCode::Escape) || Input::IsKeyPressed(KeyCode::Tab))
			m_FocusId = 0;
		if (touched)
			m_Edit.Blink = 0.0f;
	}

	bool Ui::TextField(UiId id, const UiRect& rect, std::string& text, size_t maxLength, std::string_view placeholder, bool (*accept)(uint32_t))
	{
		const UiInteraction interaction = Interact(id, rect);
		const TextStyle style = Theme::Body(17.0f);
		const UiRect area = rect.Shrink(11.0f, 0.0f);
		UiDrawList& draw = Draw();
		const auto caretFromMouse = [&]
		{
			const float target = m_Mouse.x - area.X + m_Edit.Scroll;
			size_t best = 0;
			float bestDistance = std::abs(target);
			for (size_t index = 0; index < text.size();)
			{
				index = NextBoundary(text, index);
				const float distance = std::abs(draw.MeasureWidth(std::string_view(text).substr(0, index), style) - target);
				if (distance < bestDistance)
				{
					bestDistance = distance;
					best = index;
				}
			}
			return best;
		};
		if (interaction.Pressed)
		{
			if (m_FocusId != id)
			{
				m_FocusId = id;
				m_Edit = {};
			}
			m_Edit.Caret = m_Edit.Anchor = caretFromMouse();
			m_Edit.Blink = 0.0f;
		}
		if (interaction.Hovered && m_LeftPressed)
			m_FocusClaimed = true;
		bool focused = m_FocusId == id;
		if (focused && interaction.Held && !interaction.Pressed)
			m_Edit.Caret = caretFromMouse();
		bool changed = false;
		if (focused)
		{
			EditText(text, maxLength, accept, changed);
			focused = m_FocusId == id;
		}

		const float hover = Animate(id, interaction.Hovered || focused);
		draw.Rect(rect, { .Fill = Hex(0x06060B, 0.88f), .FillBottom = Hex(0x10111C, 0.88f), .Border = focused ? Theme::Astral : glm::mix(WithAlpha(Theme::Edge, 0.75f), Lighten(Theme::Edge, 0.2f), hover), .BorderWidth = 1.2f,
			.Glow = focused ? WithAlpha(Theme::Astral, 0.1f) : UiColor(0.0f), .GlowSize = 10.0f });
		draw.PushClip(area);
		if (focused)
		{
			const float caretX = draw.MeasureWidth(std::string_view(text).substr(0, std::min(m_Edit.Caret, text.size())), style);
			if (caretX - m_Edit.Scroll > area.W - 2.0f)
				m_Edit.Scroll = caretX - area.W + 2.0f;
			if (caretX - m_Edit.Scroll < 0.0f)
				m_Edit.Scroll = caretX;
			if (m_Edit.Anchor != m_Edit.Caret)
			{
				const float anchorX = draw.MeasureWidth(std::string_view(text).substr(0, std::min(m_Edit.Anchor, text.size())), style);
				const float from = std::min(caretX, anchorX) - m_Edit.Scroll;
				const float to = std::max(caretX, anchorX) - m_Edit.Scroll;
				draw.Rect({ area.X + from, rect.Center().y - 11.0f, to - from, 22.0f }, { .Fill = WithAlpha(Theme::Accent, 0.35f), .Radius = 2.0f });
			}
			if (std::fmod(m_Edit.Blink, 1.06f) < 0.6f)
				draw.Rect({ area.X + caretX - m_Edit.Scroll, rect.Center().y - 10.0f, 1.6f, 20.0f }, { .Fill = Theme::Astral });
		}
		const float scroll = focused ? m_Edit.Scroll : 0.0f;
		if (text.empty() && !focused)
			draw.TextAligned(area, placeholder, Theme::Body(17.0f, Theme::Faint), { 0.0f, 0.5f });
		else
			draw.TextAligned({ area.X - scroll, area.Y, area.W + scroll + 4096.0f, area.H }, text, style, { 0.0f, 0.5f });
		draw.PopClip();
		return changed;
	}

	float Ui::Scroll(UiId id, const UiRect& view, float contentHeight, float step)
	{
		ScrollState& state = m_Scrolls[id];
		const float range = std::max(contentHeight - view.H, 0.0f);
		if (range <= 0.0f)
		{
			state = {};
			return 0.0f;
		}
		if (const float wheel = Rdn::Input::GetScrollVertical(); m_InputAllowed && wheel != 0.0f && !m_Drag && view.Intersect(Draw().GetClip()).Contains(m_Mouse))
			state.Target -= wheel * step;
		const float thumbHeight = std::max(view.H * view.H / contentHeight, 28.0f);
		const float travel = std::max(view.H - thumbHeight, 1.0f);
		const UiId thumbId = id ^ 0x2545F4914F6CDD1Dull;
		const UiRect grip{ view.Right() - 10.0f, view.Y + travel * std::clamp(state.Value / range, 0.0f, 1.0f), 10.0f, thumbHeight };
		const UiInteraction interaction = Interact(thumbId, grip);
		const bool dragging = interaction.Held && m_ActiveId == thumbId;
		if (dragging)
			state.Target += (m_Mouse.y - m_PreviousMouse.y) * range / travel;
		state.Target = std::clamp(state.Target, 0.0f, range);
		state.Value = dragging ? state.Target : state.Value + (state.Target - state.Value) * std::min(m_DeltaTime * 16.0f, 1.0f);
		if (std::abs(state.Target - state.Value) < 0.25f)
			state.Value = state.Target;
		state.Value = std::clamp(state.Value, 0.0f, range);

		UiDrawList& draw = Draw();
		const float hover = Animate(thumbId, interaction.Hovered || dragging);
		const UiRect track{ view.Right() - 6.0f, view.Y, 4.0f, view.H };
		draw.Rect(track, { .Fill = WithAlpha(Theme::Edge, 0.16f), .Radius = 2.0f });
		const UiRect thumb{ track.X - hover, view.Y + travel * (state.Value / range), track.W + 2.0f * hover, thumbHeight };
		draw.Rect(thumb, { .Fill = glm::mix(WithAlpha(Theme::Edge, 0.75f), Theme::AccentLight, hover), .Radius = 2.0f + hover, .Glow = WithAlpha(Theme::Accent, 0.15f * hover), .GlowSize = 8.0f });
		return state.Value;
	}

	void Ui::ScrollTo(UiId id, float top, float bottom, float viewHeight)
	{
		ScrollState& state = m_Scrolls[id];
		if (top < state.Target)
			state.Target = top;
		else if (bottom > state.Target + viewHeight)
			state.Target = bottom - viewHeight;
	}

	UiTooltip& Ui::Tooltip()
	{
		m_TooltipActive = true;
		m_Tooltip = {};
		return m_Tooltip;
	}

	void Ui::DrawTooltip()
	{
		UiDrawList& draw = Draw(UiLayer::Tooltip);
		constexpr float Padding = 14.0f;
		const float maxContent = m_Tooltip.Width - 2.0f * Padding;
		float contentWidth = 0.0f;
		float height = 0.0f;
		for (UiTooltip::Line& line : m_Tooltip.Lines)
		{
			const float lineHeight = draw.LineHeight(line.Style);
			switch (line.Type)
			{
			case UiTooltip::Kind::Text:
			{
				const float marker = line.Image || line.Icon ? lineHeight * 1.3f + 8.0f : 0.0f;
				float widest = 0.0f;
				const std::vector<TextLine> wrapped = draw.WrapText(line.Left, line.Style, maxContent - marker);
				for (const TextLine& text : wrapped)
					widest = std::max(widest, text.Width);
				contentWidth = std::max(contentWidth, widest + marker);
				line.Height = std::max(float(wrapped.size()) * lineHeight, marker > 0.0f ? lineHeight * 1.3f : 0.0f) + 2.0f;
				break;
			}
			case UiTooltip::Kind::Pair:
				contentWidth = std::max(contentWidth, draw.MeasureWidth(line.Left, line.Style) + draw.MeasureWidth(line.Right, Theme::Body(15.0f)) + 24.0f);
				line.Height = lineHeight + 1.0f;
				break;
			case UiTooltip::Kind::Separator:
				line.Height = 11.0f;
				break;
			case UiTooltip::Kind::Space:
				break;
			}
			height += line.Height;
		}
		const float width = std::min(contentWidth, maxContent) + 2.0f * Padding;
		height += 2.0f * Padding - 2.0f;
		glm::vec2 position = m_Mouse + glm::vec2(20.0f, 22.0f);
		if (position.x + width > m_Size.x - 8.0f)
			position.x = m_Mouse.x - width - 14.0f;
		if (position.y + height > m_Size.y - 8.0f)
			position.y = m_Size.y - height - 8.0f;
		position = glm::max(position, glm::vec2(8.0f));
		const UiRect box{ position.x, position.y, width, height };

		draw.Rect(box.Translate({ 0.0f, 6.0f }).Expand(2.0f), { .Fill = Rgba(0.0f, 0.0f, 0.02f, 0.65f), .Softness = 16.0f });
		draw.Rect(box, { .Fill = Hex(0x10111B, 0.97f), .FillBottom = Hex(0x07070D, 0.97f), .Radius = 2.0f, .Border = m_Tooltip.Accent, .BorderWidth = 1.0f, .Glow = WithAlpha(m_Tooltip.Accent, 0.06f), .GlowSize = 20.0f });
		const bool header = !m_Tooltip.Lines.empty() && (m_Tooltip.Lines.front().Image || m_Tooltip.Lines.front().Icon || m_Tooltip.Lines.front().Style.Font == UiFont::Bold);
		if (header)
			draw.Rect({ box.X + 2.0f, box.Y + 2.0f, box.W - 4.0f, m_Tooltip.Lines.front().Height + Padding + 4.0f }, { .Fill = WithAlpha(m_Tooltip.Accent, 0.28f), .FillBottom = WithAlpha(m_Tooltip.Accent, 0.0f) });

		float y = box.Y + Padding;
		const float x = box.X + Padding;
		const float contentRight = box.Right() - Padding;
		for (const UiTooltip::Line& line : m_Tooltip.Lines)
		{
			const float lineHeight = draw.LineHeight(line.Style);
			switch (line.Type)
			{
			case UiTooltip::Kind::Text:
			{
				float textX = x;
				if (line.Image || line.Icon)
				{
					const float size = lineHeight * 1.3f;
					const UiRect marker{ x, y + (line.Height - 2.0f - size) * 0.5f, size, size };
					const bool art = (line.Card && draw.Art(*line.Card, marker, { .Tier = ArtTierFor(GetCard(*line.Card).Rarity), .Chamfer = 5.0f, .Seed = float(*line.Card) * 0.6180339f })) || (line.Spell && draw.Art(*line.Spell, marker, { .Chamfer = 5.0f }));
					if (!art && line.Image)
					{
						draw.Shadow(marker.Shrink(4.0f), size * 0.4f, 8.0f, WithAlpha(line.IconColor, 0.45f), { 0.0f, 0.0f });
						draw.Image(*line.Image, marker);
					}
					else if (!art)
						draw.Icon(*line.Icon, marker, { .Color = Lighten(line.IconColor, 0.25f), .ColorBottom = line.IconColor, .ShadowColor = Rgba(0.0f, 0.0f, 0.0f, 0.6f) });
					textX += size + 8.0f;
				}
				const float wrap = maxContent - (textX - x);
				const float textHeight = float(draw.WrapText(line.Left, line.Style, wrap).size()) * lineHeight;
				draw.TextWrapped({ textX, y + std::max(line.Height - 2.0f - textHeight, 0.0f) * 0.5f, wrap, line.Height }, line.Left, line.Style);
				break;
			}
			case UiTooltip::Kind::Pair:
				draw.Text({ x, y }, line.Left, line.Style);
				draw.TextAligned({ x, y, contentRight - x, lineHeight }, line.Right, Theme::Body(15.0f, line.RightColor), { 1.0f, 0.0f });
				break;
			case UiTooltip::Kind::Separator:
				FadedLine(draw, x - 4.0f, y + 5.0f, contentRight - x + 8.0f, WithAlpha(m_Tooltip.Accent, 0.8f));
				break;
			case UiTooltip::Kind::Space:
				break;
			}
			y += line.Height;
		}
	}
}
