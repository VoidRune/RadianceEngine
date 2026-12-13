#pragma once
#include "App/AppState.h"
#include "Rendering/MenuBackdrop.h"
#include "UI/UiTypes.h"
#include <GameShared/Content/Cosmetics.h>
#include <GameShared/Save/CharacterProfile.h>
#include <string>
#include <vector>

namespace Game
{
	class GameApp;
	class Ui;

	class MainMenuState final : public AppState
	{
	public:
		explicit MainMenuState(GameApp& app, std::string message = {}, uint8_t page = 0);

		void Update(float dt) override;
		void DrawUi() override;
		bool Render(Rdn::RenderGraph& graph, Rdn::RGImage target, Rdn::Extent2D extent, uint32_t frameIndex) override;

	private:
		enum class Page : uint8_t
		{
			None,
			Host,
			Join,
			Settings,
			Credits,
		};

		void StartSession(bool host);
		CharacterProfile PrepareProfile();
		void DrawFriendGames(Ui& ui, UiRect area);
		void RefreshCharacter();
		void OpenPage(Page page);
		void DrawTitle(Ui& ui);
		void DrawMenu(Ui& ui, UiRect area);
		void DrawPage(Ui& ui);
		void DrawHostPage(Ui& ui, UiRect area);
		void DrawJoinPage(Ui& ui, UiRect area);
		void DrawCreditsPage(Ui& ui, UiRect area);
		void DrawIdentity(Ui& ui, UiRect& area);

		GameApp& m_App;
		std::string m_Message;
		std::string m_Name;
		std::string m_Address;
		std::string m_Port;
		bool m_Fresh = false;
		bool m_HasSave = false;
		bool m_Tutorial = true;
		std::string m_CheckedName;
		Cosmetics m_Style;
		bool m_FriendsCanJoin = true;
		Page m_Page = Page::None;
		float m_Reveal = 0.0f;
		float m_Time = 0.0f;
		std::vector<UiPrimitive> m_TitleGlyphs;
		std::vector<float> m_TitleWarmth;
		UiRect m_PageRect;
		float m_PageShown = 0.0f;
		int m_Hovered = -1;
		bool m_Click = false;
		bool m_Attracting = false;
		bool m_Rendered = false;
		bool m_Pulse = false;
		int m_PendingStart = -1;
		std::vector<BackdropAvoid> m_Avoid;
		std::vector<std::pair<uint8_t, std::string>> m_Credits;
		float m_CreditsWidth = 0.0f;
	};
}
