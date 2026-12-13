#include "SessionState.h"
#include "App/GameApp.h"
#include "Audio/GameAudio.h"
#include "Rendering/Models.h"
#include "Rendering/SpellVisuals.h"
#include "UI/Ui.h"
#include <GameShared/Content/WakingShore.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <vector>

namespace Game
{
	namespace
	{
		constexpr float BridgeRiseSeconds = 1.8f;
		constexpr float SlabPitch = 0.74f;
		constexpr float SlabSink = 3.4f;
		constexpr float LightLead = 4.2f;
		constexpr float LightLift = 1.15f;
		constexpr float PanelWidth = 560.0f;
		constexpr float PanelFloor = 158.0f;
		constexpr glm::vec3 LightTone{ 1.0f, 0.78f, 0.42f };
		constexpr glm::vec3 EmberTone{ 1.0f, 0.42f, 0.12f };

		constexpr const char* Lessons[] = {
			"You are awake. Good. Walk to the light.",
			"The statue throws fire. Roll when the bolt is close.",
			"Now throw one back. Aim ahead of the one that walks.",
			"Three bolts are hard to outrun. Face them and raise the shield.",
			"My apprentice waits. Roll, strike, shield. Use all of it.",
			"",
		};
		static_assert(std::size(Lessons) == size_t(ShoreStep::Count));

		constexpr const char* Praise[] = { "Good.", "Well timed.", "Clean hits.", "It holds.", "Well fought.", "" };
		static_assert(std::size(Praise) == size_t(ShoreStep::Count));

		constexpr const char* Goals[] = { "", "bolts rolled", "dummies broken", "volleys blocked", "", "" };
		static_assert(std::size(Goals) == size_t(ShoreStep::Count));

		const char* HintText(const ShoreStatus& status)
		{
			switch (status.Hint)
			{
			case ShoreHint::TookHit:
				return status.Step == ShoreStep::Shield ? "Keep the shield up until all three have landed." : "Wait until the bolt is almost on you, then roll to the side.";
			case ShoreHint::Sidestepped:
				return "You walked out of its way. Roll past the next one.";
			case ShoreHint::Unshielded:
				return "Let the bolts land on the shield.";
			case ShoreHint::Defeated:
				return "Again. Roll past the fire, then answer between casts.";
			default:
				return "";
			}
		}

		std::string HabitText(const ShoreStatus& status)
		{
			const char* format = nullptr;
			switch (status.Habit)
			{
			case ShoreHabit::RollLeft:
				format = "You rolled left %u times. The masters will notice.";
				break;
			case ShoreHabit::RollRight:
				format = "You rolled right %u times. The masters will notice.";
				break;
			case ShoreHabit::RollBack:
				format = "You rolled away %u times. The masters will notice.";
				break;
			case ShoreHabit::RollForward:
				format = "You rolled straight in %u times. The masters will notice.";
				break;
			case ShoreHabit::Shield:
				format = "You hid behind the shield %u times. The masters will notice.";
				break;
			default:
				return "You hardly rolled at all. The masters will notice.";
			}
			char text[128];
			std::snprintf(text, sizeof(text), format, unsigned(status.HabitCount));
			return text;
		}

		float Ease(float t)
		{
			const float left = 1.0f - std::clamp(t, 0.0f, 1.0f);
			return 1.0f - left * left * left;
		}
	}

	void SessionState::ResetShore()
	{
		m_SeenShore = {};
		m_BridgeRise.fill(0.0f);
		m_ShoreGateRise = 0.0f;
		m_ShoreFlash = 0.0f;
		m_ShoreLightPlaced = false;
	}

	Vec2 SessionState::ShoreLightGoal() const
	{
		const ShoreStatus& shore = m_Client.GetStatus().Shore;
		if (shore.Step == ShoreStep::Leave)
			return ShoreGate + Vec2(0.0f, -0.6f);
		if (!shore.Crossing)
			return shore.Step == ShoreStep::Walk ? ShoreLight : PocketOf(shore.Step).Center;
		const EntityState* self = m_Client.FindEntity(m_Client.GetPlayerNetId());
		const size_t bridge = std::min<size_t>(size_t(shore.Step) - 1, std::size(ShoreBridges) - 1);
		const Vec2 stops[] = { ShoreBridges[bridge].From, ShoreBridges[bridge].To, PocketOf(shore.Step).Center };
		if (!self)
			return stops[0];
		for (const Vec2 stop : stops)
			if (stop.y > self->Position.y + 0.8f)
			{
				const Vec2 ahead = stop - self->Position;
				return Length(ahead) > LightLead ? self->Position + Normalize(ahead) * LightLead : stop;
			}
		return stops[2];
	}

	void SessionState::UpdateShore(float dt)
	{
		if (m_Client.GetSession().Mode != GameMode::Tutorial || m_Client.GetState() != ClientState::InGame)
			return;
		GameAudio& audio = m_App.GetGameAudio();
		const ShoreStatus& shore = m_Client.GetStatus().Shore;
		const uint8_t open = OpenBridges(shore);
		for (size_t i = 0; i < m_BridgeRise.size(); i++)
		{
			const bool up = ((open >> i) & 1u) != 0;
			if (up && m_BridgeRise[i] <= 0.0f)
				audio.PlayCrumble((ShoreBridges[i].From + ShoreBridges[i].To) * 0.5f);
			m_BridgeRise[i] = std::clamp(m_BridgeRise[i] + (up ? dt : -dt) / BridgeRiseSeconds, 0.0f, 1.0f);
		}
		if (shore.Step == m_SeenShore.Step && shore.Progress > m_SeenShore.Progress && !shore.Cleared)
		{
			audio.PlayUi(Cue::UiConfirm, 0.7f, 0.85f);
			m_ShoreFlash = 1.0f;
		}
		if (shore.Cleared && !m_SeenShore.Cleared)
		{
			audio.PlayUi(Cue::UiSuccess, 0.8f, 0.85f);
			m_ShoreFlash = 1.0f;
			if (shore.Step == ShoreStep::Walk)
				m_Effects->Burst(Fx::LootSparkle, m_ShoreLight, glm::vec3(0.0f, 1.0f, 0.0f), 1.4f, LightTone);
		}
		m_SeenShore = shore;
		m_ShoreFlash = std::max(m_ShoreFlash - dt / 0.8f, 0.0f);

		const Vec2 goal = ShoreLightGoal();
		const glm::vec3 target = Ground(goal, LightLift);
		if (!m_ShoreLightPlaced)
			m_ShoreLight = target;
		m_ShoreLightPlaced = true;
		m_ShoreLight += (target - m_ShoreLight) * (1.0f - std::exp(-2.6f * dt));

		if (shore.Step != ShoreStep::Leave)
		{
			m_ShoreGateRise = 0.0f;
			return;
		}
		const glm::vec3 base = Ground(ShoreGate);
		if (m_ShoreGateRise <= 0.0f)
		{
			audio.PlayGate(ShoreGate, false);
			m_Effects->Burst(Fx::ShadeMelt, base + glm::vec3(0.0f, 0.1f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 1.6f);
		}
		m_ShoreGateRise = std::min(m_ShoreGateRise + dt / GateRiseSeconds, 1.0f);
		const glm::vec3 side(GateHalfWidth + 0.25f, 0.0f, 0.0f);
		m_Effects->Along(Fx::ShadeFlame, 0x6A7E00000E0ull, base - side, base + side, dt * std::max(1.0f - m_ShoreGateRise, 0.1f), 0.9f);
	}

	bool SessionState::NearShoreGate() const
	{
		const EntityState* self = m_Client.FindEntity(m_Client.GetPlayerNetId());
		return m_Client.GetSession().Mode == GameMode::Tutorial && m_Client.GetStatus().Shore.Step == ShoreStep::Leave && m_ShoreGateRise >= 0.6f && self && !self->Has(EntityFlags::Dead) && LengthSquared(self->Position - ShoreGate) <= ShoreGateReach * ShoreGateReach;
	}

	bool SessionState::EnterShoreGate()
	{
		if (!NearShoreGate())
			return false;
		m_App.GetGameAudio().PlayGate(ShoreGate, true);
		m_Effects->Burst(Fx::ShadeMelt, Ground(ShoreGate, 0.2f), glm::vec3(0.0f, 1.0f, 0.0f), 1.2f);
		m_Client.ReturnToHub();
		return true;
	}

	void SessionState::DrawShore(WorldRenderer& renderer) const
	{
		if (m_Client.GetSession().Mode != GameMode::Tutorial)
			return;
		const ShoreStatus& shore = m_Client.GetStatus().Shore;
		static constexpr const char* SlabNames[] = { "Emberhold/StepBlock_A", "Emberhold/StepBlock_B", "Emberhold/StepBlock_C", "Emberhold/StepBlock_D", "Emberhold/StepBlock_E", "Emberhold/StepBlock_F" };
		std::array<std::optional<uint32_t>, std::size(SlabNames)> slabs;
		for (size_t i = 0; i < slabs.size(); i++)
			slabs[i] = renderer.GetModels().FindMesh(SlabNames[i]);
		for (size_t bridge = 0; bridge < m_BridgeRise.size(); bridge++)
		{
			if (m_BridgeRise[bridge] <= 0.0f)
				continue;
			const Vec2 from = ShoreBridges[bridge].From;
			const Vec2 span = ShoreBridges[bridge].To - from;
			const Vec2 along = Normalize(span);
			const int32_t count = int32_t(std::floor(Length(span) / SlabPitch));
			for (int32_t i = 0; i < count; i++)
			{
				const uint32_t seed = (uint32_t(bridge) * 31u + uint32_t(i)) * 2654435761u;
				const auto unit = [&](uint32_t shift) { return float((seed >> shift) & 0xFFu) / 255.0f; };
				const float late = 0.55f * float(i) / float(count);
				const float t = Ease((m_BridgeRise[bridge] - late) / 0.45f);
				const std::optional<uint32_t>& mesh = slabs[(seed >> 5) % slabs.size()];
				if (t <= 0.0f || !mesh)
					continue;
				const Vec2 spot = from + along * ((float(i) + 0.5f) * Length(span) / float(count)) + Perpendicular(along) * (0.24f * (unit(8) - 0.5f));
				const float yaw = AngleOf(along) + 0.1f * (unit(16) - 0.5f);
				const glm::vec3 forward = Heading(yaw);
				const glm::vec3 across(-forward.z, 0.0f, forward.x);
				const float flip = (seed & 1u) != 0 ? -1.0f : 1.0f;
				const float bob = 0.012f * std::sin(m_Time * 0.9f + float(i) * 1.3f);
				const float top = 0.03f + bob - SlabSink * (1.0f - t);
				glm::mat4 place(1.0f);
				place[0] = glm::vec4(forward * (flip * (SlabPitch - 0.05f) / 0.5f), 0.0f);
				place[1] = glm::vec4(0.0f, 0.34f / 0.5f, 0.0f, 0.0f);
				place[2] = glm::vec4(across * (flip * (2.45f + 0.5f * unit(24))), 0.0f);
				place[3] = glm::vec4(spot.x, top - 0.34f, spot.y, 1.0f);
				const float shade = 0.92f + 0.14f * unit(12);
				renderer.DrawModel(*mesh, place, NoPalette, glm::vec4(shade, shade, shade, 0.0f), 0.0f, top - 0.34f, glm::vec4(0.0f), 0, glm::vec4(0.0f), { .Amount = 1.0f - glm::smoothstep(0.0f, 0.5f, t), .Edge = LightTone * 2.0f, .Scale = 3.0f, .Seed = unit(4) * 9.0f });
			}
		}

		for (const ShoreStep step : { ShoreStep::Dodge, ShoreStep::Shield })
		{
			const Vec2 statue = PocketOf(step).Statue;
			const bool awake = shore.Step == step && !shore.Crossing && !shore.Cleared;
			if (!awake)
				continue;
			const EntityState* self = m_Client.FindEntity(m_Client.GetPlayerNetId());
			const Vec2 toward = self ? Normalize(self->Position - statue) : Vec2(0.0f, -1.0f);
			const float charge = float(shore.Charge) / 255.0f;
			const glm::vec3 ember = Ground(statue + toward * 0.75f, ShoreStatueHeight);
			const float flicker = 0.9f + 0.1f * std::sin(m_Time * 23.0f);
			DrawGlow(renderer, ember, 0.16f + 0.5f * charge, EmberTone * ((0.5f + 2.6f * charge) * flicker), 0.4f);
			if (charge > 0.05f)
				DrawStar(renderer, ember, 0.2f + 0.4f * charge, EmberTone * (2.2f * charge), m_Time * 1.2f);
			renderer.DrawLight({ .Position = ember, .Radius = 4.5f, .Color = EmberTone * (0.8f + 3.0f * charge) });
		}

		const bool guiding = shore.Crossing || shore.Step == ShoreStep::Walk;
		if (guiding && !(shore.Step == ShoreStep::Walk && shore.Cleared))
		{
			const glm::vec3 point = m_ShoreLight + glm::vec3(0.12f * std::sin(m_Time * 1.1f), 0.12f * std::sin(m_Time * 1.9f), 0.12f * std::cos(m_Time * 0.8f));
			const float pulse = 0.88f + 0.12f * std::sin(m_Time * 3.1f);
			DrawGlow(renderer, point, 0.85f, LightTone * (0.55f * pulse), 0.6f);
			DrawGlow(renderer, point, 0.26f, LightTone * (2.6f * pulse), 0.2f);
			DrawStar(renderer, point, 0.62f * pulse, LightTone * 1.7f, 0.35f * m_Time);
			renderer.DrawLight({ .Position = point, .Radius = 6.0f, .Color = LightTone * (2.4f * pulse) });
		}
		if (m_ShoreGateRise > 0.0f)
			m_Crawlers->DrawGate(renderer, Ground(ShoreGate), m_ShoreGateRise, NearShoreGate() ? 1.0f : 0.0f, 0.0f, m_Time, 11u);
	}

	void SessionState::DrawShoreLesson()
	{
		if (m_Client.GetSession().Mode != GameMode::Tutorial || m_Overview)
			return;
		Ui& ui = m_App.GetUi();
		UiDrawList& draw = ui.Draw();
		const Controls& controls = m_App.GetControls();
		const ShoreStatus& shore = m_Client.GetStatus().Shore;
		const size_t step = size_t(shore.Step);
		const uint32_t goal = PocketOf(shore.Step).Goal;
		const bool leave = shore.Step == ShoreStep::Leave;

		std::string text = leave ? HabitText(shore) : shore.Cleared ? Praise[step] : shore.Crossing ? "The way is open. Follow the light." : Lessons[step];
		std::string hint = leave ? "The Cradle is past the gate: master trials, Spellbrawl, your spellbook and the Path." : shore.Cleared || shore.Crossing ? "" : HintText(shore);

		struct Chip
		{
			std::string Key;
			const char* Label = "";
		};
		std::vector<Chip> chips;
		const bool gamepad = controls.UsingGamepad();
		const auto add = [&](Action action, const char* label) { chips.push_back({ controls.Label(action), label }); };
		if (!shore.Cleared && !shore.Crossing)
		{
			if (shore.Step == ShoreStep::Walk)
				chips.push_back({ gamepad ? std::string("Left stick") : controls.Label(Action::MoveUp) + " " + controls.Label(Action::MoveLeft) + " " + controls.Label(Action::MoveDown) + " " + controls.Label(Action::MoveRight), "walk" });
			if (shore.Step == ShoreStep::Dodge || shore.Step == ShoreStep::Duel)
				add(Action::Dodge, "roll");
			if (shore.Step == ShoreStep::Strike || shore.Step == ShoreStep::Duel)
				add(Action::Attack, GetAbility(m_Client.GetTraits().Skills[0].Ability).Name);
			if (shore.Step == ShoreStep::Shield || shore.Step == ShoreStep::Duel)
				add(Action::Spell1, "hold for Hex Shield");
			if (leave)
				add(Action::Interact, "step through the gate");
		}

		const TextStyle lineStyle = Theme::Bold(19.0f, Theme::Text);
		const TextStyle hintStyle = Theme::Body(15.0f, leave ? Theme::Muted : Theme::Warning);
		const bool counted = goal > 1 && !shore.Crossing && !shore.Cleared;
		const float height = 70.0f + (chips.empty() ? 0.0f : 38.0f) + (hint.empty() ? 0.0f : 24.0f);
		const UiRect panel{ (ui.GetSize().x - PanelWidth) * 0.5f, ui.GetSize().y - PanelFloor - height, PanelWidth, height };
		const float flash = m_ShoreFlash * m_ShoreFlash;
		draw.Rect(panel.Translate({ 0.0f, 4.0f }), { .Fill = Rgba(0.0f, 0.0f, 0.02f, 0.45f), .Softness = 12.0f, .Chamfer = 12.0f });
		draw.Rect(panel, { .Fill = Hex(0x120E24, 0.86f), .FillBottom = Hex(0x07060E, 0.88f), .Border = glm::mix(WithAlpha(Theme::Edge, 0.8f), Theme::GoldLight, flash), .BorderWidth = 1.2f, .Glow = WithAlpha(Theme::Gold, 0.35f * flash), .GlowSize = 14.0f, .Chamfer = 12.0f, .Aether = 0.3f, .Seed = 0.41f });

		UiRect body = panel.Shrink(24.0f, 12.0f);
		const UiRect head = body.CutTop(18.0f);
		draw.TextAligned(head, "THE WARDEN", Theme::Caps(13.0f, Theme::Accent, 2.5f), { 0.0f, 0.5f });
		if (counted)
		{
			float x = head.Right();
			for (uint32_t i = goal; i-- > 0;)
			{
				const bool done = i < shore.Progress;
				x -= 16.0f;
				draw.Diamond({ x + 6.0f, head.Center().y }, 11.0f, done ? Theme::Gold : WithAlpha(Theme::Ink, 0.9f), done ? Theme::GoldLight : WithAlpha(Theme::Edge, 0.9f), 1.2f);
			}
			draw.TextAligned({ head.X, head.Y, x - head.X - 8.0f, head.H }, Goals[step], Theme::Body(13.5f, Theme::Muted), { 1.0f, 0.5f });
		}
		else if (!leave)
		{
			char count[32];
			std::snprintf(count, sizeof(count), "Lesson %u of %u", unsigned(step + 1), unsigned(ShoreStep::Leave));
			draw.TextAligned(head, count, Theme::Body(13.5f, Theme::Muted), { 1.0f, 0.5f });
		}
		draw.TextAligned(body.CutTop(28.0f), text, lineStyle, { 0.0f, 0.5f });
		if (!hint.empty())
			draw.TextAligned(body.CutTop(24.0f), hint, hintStyle, { 0.0f, 0.5f });
		if (chips.empty())
			return;
		UiRect row = body.CutTop(38.0f);
		float x = row.X;
		const float middle = row.Y + 22.0f;
		for (const Chip& chip : chips)
		{
			const TextStyle keyStyle = Theme::Bold(15.0f, Theme::GoldLight);
			const TextStyle labelStyle = Theme::Body(15.0f, Theme::Text);
			const float keyWidth = std::max(draw.MeasureWidth(chip.Key, keyStyle) + 18.0f, 28.0f);
			const UiRect key{ x, middle - 13.0f, keyWidth, 26.0f };
			draw.Rect(key, { .Fill = Theme::SlotTop, .FillBottom = Theme::SlotBottom, .Radius = 5.0f, .Border = WithAlpha(Theme::Accent, 0.9f), .BorderWidth = 1.2f });
			draw.TextAligned(key, chip.Key, keyStyle, { 0.5f, 0.5f });
			x = key.Right() + 8.0f;
			const float labelWidth = draw.MeasureWidth(chip.Label, labelStyle);
			draw.TextAligned({ x, middle - 13.0f, labelWidth + 4.0f, 26.0f }, chip.Label, labelStyle, { 0.0f, 0.5f });
			x += labelWidth + 24.0f;
		}
	}
}
