#pragma once
#include "App/AppState.h"
#include <memory>

namespace Game
{
	class GameApp;
	class SplashRenderer;
	class Ui;

	class SplashState : public AppState
	{
	public:
		explicit SplashState(GameApp& app);
		~SplashState() override;

		void Update(float dt) override;
		void DrawUi() override;
		bool Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex) override;

	private:
		enum class Card : uint8_t
		{
			Lead,
			Studio,
			Gap,
			Engine,
			Done,
		};

		void Enter(Card card);
		float Opacity() const;
		void DrawEngine(Ui& ui);

		GameApp& m_App;
		std::unique_ptr<SplashRenderer> m_Renderer;
		Card m_Card = Card::Lead;
		float m_Time = 0.0f;
		float m_Clock = 0.0f;
		float m_Leave = -1.0f;
		bool m_Skip = false;
		bool m_Stung = false;
		bool m_Handed = false;
	};
}
