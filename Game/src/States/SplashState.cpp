#include "SplashState.h"
#include "App/GameApp.h"
#include "Audio/GameAudio.h"
#include "Rendering/MenuBackdrop.h"
#include "Rendering/SplashRenderer.h"
#include "UI/Ui.h"
#include <RadianceEngine/Window/Input.h>
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float LeadSeconds = 0.3f;
		constexpr float GapSeconds = 0.3f;
		constexpr float SkipFade = 0.35f;
		constexpr float SkipGrace = 0.25f;

		constexpr float StudioIn = 0.6f;
		constexpr float MarkStart = 0.1f;
		constexpr float MarkSeconds = 1.2f;
		constexpr float FlarePeak = 1.15f;
		constexpr float WordStart = 0.8f;
		constexpr float WordSeconds = 1.0f;
		constexpr float SweepStart = 1.6f;
		constexpr float SweepSeconds = 1.0f;
		constexpr float StudioOut = 3.0f;
		constexpr float StudioEnd = 3.6f;
		constexpr float ContentCentre = 440.0f;

		constexpr float EngineIn = 0.5f;
		constexpr float InsertStart = 1.0f;
		constexpr float InsertSeconds = 0.45f;
		constexpr float CreditStart = 1.6f;
		constexpr float CreditSeconds = 0.6f;
		constexpr float EngineHold = 2.9f;
		constexpr float EngineOut = 0.5f;

		float Unit(float t)
		{
			return std::clamp(t, 0.0f, 1.0f);
		}

		float Ease(float t)
		{
			t = 1.0f - Unit(t);
			return 1.0f - t * t * t;
		}

		float Smooth(float t)
		{
			t = Unit(t);
			return t * t * (3.0f - 2.0f * t);
		}

		float Overshoot(float t)
		{
			t = Unit(t) - 1.0f;
			return 1.0f + t * t * (2.7f * t + 1.7f);
		}

		bool SkipPressed()
		{
			using Rdn::Input;
			using Rdn::KeyCode;
			return Input::IsKeyPressed(KeyCode::Escape) || Input::IsKeyPressed(KeyCode::Space) || Input::IsKeyPressed(KeyCode::Enter) || Input::IsKeyPressed(KeyCode::MouseLeft);
		}
	}

	SplashState::SplashState(GameApp& app)
		: m_App(app)
	{
		m_Renderer = std::make_unique<SplashRenderer>(app.GetDevice(), app.GetAllocator(), app.GetPresentQueue().GetSurfaceFormat());
	}

	SplashState::~SplashState() = default;

	void SplashState::Enter(Card card)
	{
		m_Card = card;
		m_Time = 0.0f;
		m_Leave = -1.0f;
	}

	float SplashState::Opacity() const
	{
		float opacity = 0.0f;
		if (m_Card == Card::Studio)
			opacity = Smooth(m_Time / StudioIn) * (1.0f - Smooth((m_Time - StudioOut) / (StudioEnd - StudioOut)));
		else if (m_Card == Card::Engine)
			opacity = Smooth(m_Time / EngineIn);
		if (m_Leave >= 0.0f)
			opacity *= 1.0f - Smooth((m_Time - m_Leave) / (m_Skip ? SkipFade : EngineOut));
		return opacity;
	}

	void SplashState::Update(float dt)
	{
		m_Time += dt;
		m_Clock += dt;
		const bool ready = m_App.IsWorldReady();
		if (!m_Skip && m_Clock > SkipGrace && SkipPressed())
		{
			m_Skip = true;
			if (m_Card == Card::Studio && m_Leave < 0.0f)
				m_Leave = m_Time;
		}
		const Card next = m_Skip && ready ? Card::Done : Card::Engine;
		switch (m_Card)
		{
		case Card::Lead:
			if (m_Skip)
				Enter(next);
			else if (m_Time >= LeadSeconds)
				Enter(Card::Studio);
			break;
		case Card::Studio:
			if (!m_Stung && !m_Skip && m_Time >= 0.05f)
			{
				m_App.GetGameAudio().PlayUi(Cue::SplashSting, 1.0f);
				m_Stung = true;
			}
			if (m_Leave >= 0.0f ? m_Time >= m_Leave + SkipFade : m_Time >= StudioEnd)
				Enter(m_Skip ? next : Card::Gap);
			break;
		case Card::Gap:
			if (m_Skip || m_Time >= GapSeconds)
				Enter(next);
			break;
		case Card::Engine:
			if (m_Leave < 0.0f && ready && (m_Skip || m_Time >= EngineHold))
				m_Leave = m_Time;
			if (m_Leave >= 0.0f && m_Time >= m_Leave + (m_Skip ? SkipFade : EngineOut))
				Enter(Card::Done);
			break;
		case Card::Done:
			break;
		}
		if (m_Card == Card::Done && ready && !m_Handed)
		{
			m_Handed = true;
			m_App.FadeFromBlack(1.2f);
			m_App.ChangeState(m_App.CreateStartState());
		}
	}

	void SplashState::DrawUi()
	{
		if (m_Card == Card::Engine)
			DrawEngine(m_App.GetUi());
	}

	void SplashState::DrawEngine(Ui& ui)
	{
		const float opacity = Opacity();
		if (opacity <= 0.0f)
			return;
		ui.SetLayer(UiLayer::Hud);
		UiDrawList& draw = ui.Draw();
		const glm::vec2 centre = ui.GetSize() * 0.5f;
		const TextStyle style = Theme::Body(56.0f, WithAlpha(Hex(0xECE7F5), opacity));
		const float with = draw.MeasureWidth("Made with", style);
		const float out = draw.MeasureWidth("out", style);
		const float unity = draw.MeasureWidth(" Unity", style);
		const float insert = (m_Time - InsertStart) / InsertSeconds;
		const float slide = Smooth(insert);
		const float before = centre.x - 0.5f * (with + unity);
		const float after = centre.x - 0.5f * (with + out + unity);
		const float left = before + (after - before) * slide;
		const float top = centre.y - 0.5f * draw.LineHeight(style) - 16.0f;
		draw.Text({ left, top }, "Made with", style);
		draw.Text({ left + with + out * slide, top }, " Unity", style);
		if (insert > 0.0f)
		{
			TextStyle accent = style;
			const float appear = Smooth((insert - 0.1f) / 0.6f);
			accent.Color = WithAlpha(Hex(0xC4AEFF), opacity * appear);
			accent.GlowColor = WithAlpha(Hex(0x8F6BFF), opacity * 0.55f * std::exp(-2.5f * std::max(insert - 0.5f, 0.0f)) * appear);
			accent.GlowBlur = 14.0f;
			const float drop = (1.0f - Overshoot(insert)) * 18.0f;
			draw.Text({ left + with, top - drop }, "out", accent);
		}
		const float credit = Smooth((m_Time - CreditStart) / CreditSeconds) * opacity;
		if (credit > 0.0f)
		{
			const TextStyle caps = Theme::Caps(17.0f, WithAlpha(Hex(0xBDB5CF), credit), 6.0f);
			draw.TextAligned({ centre.x - 300.0f, centre.y + 36.0f, 600.0f, 26.0f }, "RADIANCE ENGINE", caps);
		}
	}

	bool SplashState::Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t)
	{
		m_App.GetMenuBackdrop().Prebake(graph);
		if (!m_Renderer->IsReady() || extent.Width == 0 || extent.Height == 0)
			return false;
		const float width = float(extent.Width);
		const float height = float(extent.Height);
		const bool studio = m_Card == Card::Studio;
		const float fit = std::min(width / SplashRenderer::LogoSize.x, height / SplashRenderer::LogoSize.y) * 0.94f * (0.965f + 0.035f * Ease(m_Time / StudioEnd));
		const float flare = m_Time < FlarePeak ? Smooth((m_Time - FlarePeak + 0.3f) / 0.3f) : std::exp(-(m_Time - FlarePeak) / 0.55f);
		SplashView view{
			.Center = { 0.5f * width, 0.5f * height + (0.5f * SplashRenderer::LogoSize.y - ContentCentre) * fit },
			.Scale = fit,
			.Fade = studio ? Opacity() : 0.0f,
			.Time = m_Clock,
			.Sky = 1.0f,
			.Mark = studio ? Ease((m_Time - MarkStart) / MarkSeconds) : 0.0f,
			.Word = studio ? Ease((m_Time - WordStart) / WordSeconds) : 0.0f,
			.Flare = studio ? flare * 0.9f : 0.0f,
			.Sweep = studio && m_Time >= SweepStart ? 150.0f + 1350.0f * Smooth((m_Time - SweepStart) / SweepSeconds) : -1000.0f,
		};
		m_Renderer->Render(graph, target, view);
		return true;
	}
}
