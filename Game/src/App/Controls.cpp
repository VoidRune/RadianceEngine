#include "Controls.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>

namespace Game
{
	namespace
	{
		using Rdn::GamepadButton;
		using Rdn::KeyCode;

		constexpr float StickDeadZone = 0.2f;
		constexpr float DeviceSwitchStick = 0.5f;
		constexpr float DeviceSwitchMouse = 3.0f;

		constexpr Binding Bind(KeyCode first, KeyCode second = NoKey, GamepadButton pad = NoButton)
		{
			return Binding{ { first, second }, pad };
		}

		constexpr ActionDef ActionDefs[] = {
			{ "MoveUp", "Move up", "MOVEMENT", Bind(KeyCode::W, KeyCode::Up) },
			{ "MoveDown", "Move down", "MOVEMENT", Bind(KeyCode::S, KeyCode::Down) },
			{ "MoveLeft", "Move left", "MOVEMENT", Bind(KeyCode::A, KeyCode::Left) },
			{ "MoveRight", "Move right", "MOVEMENT", Bind(KeyCode::D, KeyCode::Right) },
			{ "Attack", "Basic attack", "COMBAT", Bind(KeyCode::MouseLeft, NoKey, GamepadButton::RightTrigger) },
			{ "Spell1", "First spell", "COMBAT", Bind(KeyCode::MouseRight, NoKey, GamepadButton::LeftTrigger) },
			{ "Spell2", "Second spell", "COMBAT", Bind(KeyCode::Q, NoKey, GamepadButton::LeftBumper) },
			{ "Spell3", "Third spell", "COMBAT", Bind(KeyCode::R, NoKey, GamepadButton::RightBumper) },
			{ "Spell4", "Fourth spell (Shardfall)", "COMBAT", Bind(KeyCode::F, NoKey, GamepadButton::Y) },
			{ "Dodge", "Dodge", "COMBAT", Bind(KeyCode::Space, NoKey, GamepadButton::A) },
			{ "Interact", "Interact", "WORLD", Bind(KeyCode::E, NoKey, GamepadButton::X) },
			{ "Emote", "Emote wheel (hold)", "WORLD", Bind(KeyCode::T, NoKey, GamepadButton::DpadUp) },
			{ "Scoreboard", "Scoreboard (hold)", "WORLD", Bind(KeyCode::Tab, NoKey, GamepadButton::Back) },
			{ "Spellbook", "Spellbook", "WORLD", Bind(KeyCode::B, KeyCode::I, GamepadButton::DpadLeft) },
			{ "ActMap", "Act map (Shardfall)", "WORLD", Bind(KeyCode::M, NoKey, GamepadButton::DpadRight) },
			{ "Grimoire", "Grimoire (Shardfall)", "WORLD", Bind(KeyCode::G, NoKey, GamepadButton::DpadDown) },
			{ "Upgrades", "Choose upgrades (Shardfall)", "WORLD", Bind(KeyCode::C, NoKey, GamepadButton::RightThumb) },
			{ "PickCard1", "Pick the first card", "CARDS", Bind(KeyCode::Key1) },
			{ "PickCard2", "Pick the second card", "CARDS", Bind(KeyCode::Key2) },
			{ "PickCard3", "Pick the third card", "CARDS", Bind(KeyCode::Key3) },
			{ "Ready", "Ready up", "CARDS", Bind(KeyCode::Enter, KeyCode::KpEnter) },
		};
		static_assert(std::size(ActionDefs) == size_t(Action::Count));

		struct KeyName
		{
			KeyCode Key;
			const char* Token;
			const char* Label;
		};

		constexpr KeyName KeyNames[] = {
			{ KeyCode::MouseLeft, "MouseLeft", "LMB" },
			{ KeyCode::MouseRight, "MouseRight", "RMB" },
			{ KeyCode::MouseMiddle, "MouseMiddle", "MMB" },
			{ KeyCode::Mouse4, "Mouse4", "Mouse 4" },
			{ KeyCode::Mouse5, "Mouse5", "Mouse 5" },
			{ KeyCode::Mouse6, "Mouse6", "Mouse 6" },
			{ KeyCode::Mouse7, "Mouse7", "Mouse 7" },
			{ KeyCode::Mouse8, "Mouse8", "Mouse 8" },
			{ KeyCode::Space, "Space", "Space" },
			{ KeyCode::Apostrophe, "Apostrophe", "'" },
			{ KeyCode::Comma, "Comma", "," },
			{ KeyCode::Minus, "Minus", "-" },
			{ KeyCode::Period, "Period", "." },
			{ KeyCode::Slash, "Slash", "/" },
			{ KeyCode::Key0, "0", "0" },
			{ KeyCode::Key1, "1", "1" },
			{ KeyCode::Key2, "2", "2" },
			{ KeyCode::Key3, "3", "3" },
			{ KeyCode::Key4, "4", "4" },
			{ KeyCode::Key5, "5", "5" },
			{ KeyCode::Key6, "6", "6" },
			{ KeyCode::Key7, "7", "7" },
			{ KeyCode::Key8, "8", "8" },
			{ KeyCode::Key9, "9", "9" },
			{ KeyCode::Semicolon, "Semicolon", ";" },
			{ KeyCode::Equal, "Equal", "=" },
			{ KeyCode::A, "A", "A" },
			{ KeyCode::B, "B", "B" },
			{ KeyCode::C, "C", "C" },
			{ KeyCode::D, "D", "D" },
			{ KeyCode::E, "E", "E" },
			{ KeyCode::F, "F", "F" },
			{ KeyCode::G, "G", "G" },
			{ KeyCode::H, "H", "H" },
			{ KeyCode::I, "I", "I" },
			{ KeyCode::J, "J", "J" },
			{ KeyCode::K, "K", "K" },
			{ KeyCode::L, "L", "L" },
			{ KeyCode::M, "M", "M" },
			{ KeyCode::N, "N", "N" },
			{ KeyCode::O, "O", "O" },
			{ KeyCode::P, "P", "P" },
			{ KeyCode::Q, "Q", "Q" },
			{ KeyCode::R, "R", "R" },
			{ KeyCode::S, "S", "S" },
			{ KeyCode::T, "T", "T" },
			{ KeyCode::U, "U", "U" },
			{ KeyCode::V, "V", "V" },
			{ KeyCode::W, "W", "W" },
			{ KeyCode::X, "X", "X" },
			{ KeyCode::Y, "Y", "Y" },
			{ KeyCode::Z, "Z", "Z" },
			{ KeyCode::LeftBracket, "LeftBracket", "[" },
			{ KeyCode::Backslash, "Backslash", "\\" },
			{ KeyCode::RightBracket, "RightBracket", "]" },
			{ KeyCode::GraveAccent, "GraveAccent", "`" },
			{ KeyCode::KeyWorld1, "World1", "World 1" },
			{ KeyCode::KeyWorld2, "World2", "World 2" },
			{ KeyCode::Escape, "Escape", "Esc" },
			{ KeyCode::Enter, "Enter", "Enter" },
			{ KeyCode::Tab, "Tab", "Tab" },
			{ KeyCode::Backspace, "Backspace", "Backspace" },
			{ KeyCode::Insert, "Insert", "Insert" },
			{ KeyCode::Delete, "Delete", "Delete" },
			{ KeyCode::Right, "Right", "Right" },
			{ KeyCode::Left, "Left", "Left" },
			{ KeyCode::Down, "Down", "Down" },
			{ KeyCode::Up, "Up", "Up" },
			{ KeyCode::PageUp, "PageUp", "Page Up" },
			{ KeyCode::PageDown, "PageDown", "Page Down" },
			{ KeyCode::Home, "Home", "Home" },
			{ KeyCode::End, "End", "End" },
			{ KeyCode::CapsLock, "CapsLock", "Caps Lock" },
			{ KeyCode::ScrollLock, "ScrollLock", "Scroll Lock" },
			{ KeyCode::NumLock, "NumLock", "Num Lock" },
			{ KeyCode::PrintScreen, "PrintScreen", "Print Screen" },
			{ KeyCode::Pause, "Pause", "Pause" },
			{ KeyCode::F1, "F1", "F1" },
			{ KeyCode::F2, "F2", "F2" },
			{ KeyCode::F3, "F3", "F3" },
			{ KeyCode::F4, "F4", "F4" },
			{ KeyCode::F5, "F5", "F5" },
			{ KeyCode::F6, "F6", "F6" },
			{ KeyCode::F7, "F7", "F7" },
			{ KeyCode::F8, "F8", "F8" },
			{ KeyCode::F9, "F9", "F9" },
			{ KeyCode::F10, "F10", "F10" },
			{ KeyCode::F11, "F11", "F11" },
			{ KeyCode::F12, "F12", "F12" },
			{ KeyCode::Kp0, "Kp0", "Num 0" },
			{ KeyCode::Kp1, "Kp1", "Num 1" },
			{ KeyCode::Kp2, "Kp2", "Num 2" },
			{ KeyCode::Kp3, "Kp3", "Num 3" },
			{ KeyCode::Kp4, "Kp4", "Num 4" },
			{ KeyCode::Kp5, "Kp5", "Num 5" },
			{ KeyCode::Kp6, "Kp6", "Num 6" },
			{ KeyCode::Kp7, "Kp7", "Num 7" },
			{ KeyCode::Kp8, "Kp8", "Num 8" },
			{ KeyCode::Kp9, "Kp9", "Num 9" },
			{ KeyCode::KpDecimal, "KpDecimal", "Num ." },
			{ KeyCode::KpDivide, "KpDivide", "Num /" },
			{ KeyCode::KpMultiply, "KpMultiply", "Num *" },
			{ KeyCode::KpSubtract, "KpSubtract", "Num -" },
			{ KeyCode::KpAdd, "KpAdd", "Num +" },
			{ KeyCode::KpEnter, "KpEnter", "Num Enter" },
			{ KeyCode::KpEqual, "KpEqual", "Num =" },
			{ KeyCode::LeftShift, "LeftShift", "Shift" },
			{ KeyCode::LeftControl, "LeftControl", "Ctrl" },
			{ KeyCode::LeftAlt, "LeftAlt", "Alt" },
			{ KeyCode::LeftSuper, "LeftSuper", "Win" },
			{ KeyCode::RightShift, "RightShift", "Right Shift" },
			{ KeyCode::RightControl, "RightControl", "Right Ctrl" },
			{ KeyCode::RightAlt, "RightAlt", "Right Alt" },
			{ KeyCode::RightSuper, "RightSuper", "Right Win" },
			{ KeyCode::Menu, "Menu", "Menu" },
		};

		constexpr const char* ButtonTokens[] = { "A", "B", "X", "Y", "LeftBumper", "RightBumper", "Back", "Start", "Guide", "LeftThumb", "RightThumb", "DpadUp", "DpadRight", "DpadDown", "DpadLeft", "LeftTrigger", "RightTrigger" };
		constexpr const char* XboxLabels[] = { "A", "B", "X", "Y", "LB", "RB", "View", "Menu", "Guide", "LS", "RS", "D-pad up", "D-pad right", "D-pad down", "D-pad left", "LT", "RT" };
		constexpr const char* PlayStationLabels[] = { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "Share", "Options", "PS", "L3", "R3", "D-pad up", "D-pad right", "D-pad down", "D-pad left", "L2", "R2" };
		static_assert(std::size(ButtonTokens) == size_t(GamepadButton::Count) && std::size(XboxLabels) == size_t(GamepadButton::Count) && std::size(PlayStationLabels) == size_t(GamepadButton::Count));

		const KeyName* FindKey(KeyCode key)
		{
			for (const KeyName& name : KeyNames)
				if (name.Key == key)
					return &name;
			return nullptr;
		}

		bool IsMouse(KeyCode key)
		{
			return int(key) >= int(KeyCode::Mouse1) && int(key) <= int(KeyCode::Mouse8);
		}

		bool IsPlayStation()
		{
			const std::string& name = Rdn::Input::GetGamepadName();
			for (const char* hint : { "PS3", "PS4", "PS5", "DualShock", "DualSense", "PlayStation", "Sony" })
				if (name.find(hint) != std::string::npos)
					return true;
			return false;
		}

		glm::vec2 DeadZone(glm::vec2 stick)
		{
			const float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
			if (length <= StickDeadZone)
				return glm::vec2(0.0f);
			const float scaled = std::min((length - StickDeadZone) / (1.0f - StickDeadZone), 1.0f);
			return stick * (scaled / length);
		}

		bool Reserved(KeyCode key)
		{
			return key == KeyCode::Escape;
		}

		bool ReservedButton(GamepadButton button)
		{
			return button == GamepadButton::Start || button == GamepadButton::Guide;
		}
	}

	const ActionDef& GetActionDef(Action action)
	{
		return ActionDefs[size_t(action) < std::size(ActionDefs) ? size_t(action) : 0];
	}

	Bindings DefaultBindings()
	{
		Bindings bindings;
		for (size_t i = 0; i < bindings.size(); i++)
			bindings[i] = ActionDefs[i].Default;
		return bindings;
	}

	std::string_view KeyToken(KeyCode key)
	{
		const KeyName* name = FindKey(key);
		return name ? std::string_view(name->Token) : std::string_view("None");
	}

	std::optional<KeyCode> KeyFromToken(std::string_view token)
	{
		if (token == "None" || token.empty())
			return NoKey;
		for (const KeyName& name : KeyNames)
			if (token == name.Token)
				return name.Key;
		return std::nullopt;
	}

	std::string_view ButtonToken(GamepadButton button)
	{
		return size_t(button) < std::size(ButtonTokens) ? std::string_view(ButtonTokens[size_t(button)]) : std::string_view("None");
	}

	std::optional<GamepadButton> ButtonFromToken(std::string_view token)
	{
		if (token == "None" || token.empty())
			return NoButton;
		for (size_t i = 0; i < std::size(ButtonTokens); i++)
			if (token == ButtonTokens[i])
				return GamepadButton(i);
		return std::nullopt;
	}

	std::string KeyLabel(KeyCode key)
	{
		if (key == NoKey)
			return {};
		if (int(key) >= int(KeyCode::Space) && int(key) <= int(KeyCode::KeyWorld2))
			if (std::string local = Rdn::Input::GetKeyName(key); !local.empty())
				return local;
		const KeyName* name = FindKey(key);
		return name ? name->Label : std::format("Key {}", int(key));
	}

	std::string ButtonLabel(GamepadButton button)
	{
		if (size_t(button) >= size_t(GamepadButton::Count))
			return {};
		return (IsPlayStation() ? PlayStationLabels : XboxLabels)[size_t(button)];
	}

	std::string FormatBinding(const Binding& binding)
	{
		return std::format("{},{},{}", KeyToken(binding.Keys[0]), KeyToken(binding.Keys[1]), ButtonToken(binding.Pad));
	}

	bool ParseBinding(std::string_view text, Binding& binding)
	{
		const size_t first = text.find(',');
		const size_t second = first == std::string_view::npos ? std::string_view::npos : text.find(',', first + 1);
		if (second == std::string_view::npos)
			return false;
		const std::optional<KeyCode> primary = KeyFromToken(text.substr(0, first));
		const std::optional<KeyCode> secondary = KeyFromToken(text.substr(first + 1, second - first - 1));
		const std::optional<GamepadButton> pad = ButtonFromToken(text.substr(second + 1));
		if (!primary || !secondary || !pad || Reserved(*primary) || Reserved(*secondary) || ReservedButton(*pad))
			return false;
		binding = Binding{ { *primary, *secondary }, *pad };
		return true;
	}

	void Controls::Update()
	{
		m_Captured = false;
		if (m_Listening)
		{
			const auto [action, slot] = *m_Listening;
			if (Rdn::Input::IsKeyPressed(KeyCode::Escape) || (slot == PadSlot && Rdn::Input::IsButtonPressed(GamepadButton::Start)))
			{
				m_Listening.reset();
				m_Captured = true;
				m_Notice.clear();
			}
			else if (slot == PadSlot)
			{
				if (const std::optional<GamepadButton> button = Rdn::Input::GetPressedButton(); button && !ReservedButton(*button))
					Assign(action, slot, NoKey, *button);
			}
			else if (const std::optional<KeyCode> key = Rdn::Input::GetPressedKey(); key && !Reserved(*key))
				Assign(action, slot, *key, NoButton);
		}

		const glm::vec2 left(Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::LeftX), Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::LeftY));
		const glm::vec2 right(Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::RightX), Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::RightY));
		const auto moved = [](glm::vec2 v) { return v.x * v.x + v.y * v.y > DeviceSwitchStick * DeviceSwitchStick; };
		if (Rdn::Input::GetPressedButton() || moved(left) || moved(right))
			m_Gamepad = true;
		const float dx = Rdn::Input::GetMouseDeltaX();
		const float dy = Rdn::Input::GetMouseDeltaY();
		if (Rdn::Input::GetPressedKey() || dx * dx + dy * dy > DeviceSwitchMouse * DeviceSwitchMouse || Rdn::Input::GetScrollVertical() != 0.0f)
			m_Gamepad = false;
		if (!Rdn::Input::IsGamepadConnected())
			m_Gamepad = false;
	}

	void Controls::Assign(Action action, uint8_t slot, KeyCode key, GamepadButton button)
	{
		m_Notice.clear();
		for (size_t i = 0; i < m_Bindings.size(); i++)
		{
			Binding& other = m_Bindings[i];
			for (size_t k = 0; k < other.Keys.size(); k++)
				if (key != NoKey && other.Keys[k] == key && !(Action(i) == action && k == slot))
				{
					other.Keys[k] = NoKey;
					if (Action(i) != action)
						m_Notice = std::format("{} was taken from {}", KeyLabel(key), ActionDefs[i].Name);
				}
			if (button != NoButton && other.Pad == button && Action(i) != action)
			{
				other.Pad = NoButton;
				m_Notice = std::format("{} was taken from {}", ButtonLabel(button), ActionDefs[i].Name);
			}
		}
		Binding& binding = m_Bindings[size_t(action)];
		if (slot == PadSlot)
			binding.Pad = button;
		else
			binding.Keys[slot] = key;
		m_Listening.reset();
		m_Captured = true;
		m_Changed = true;
	}

	void Controls::Listen(Action action, uint8_t slot)
	{
		m_Listening = std::make_pair(action, slot);
		m_Notice.clear();
	}

	void Controls::Clear(Action action, uint8_t slot)
	{
		Binding& binding = m_Bindings[size_t(action)];
		if (slot == PadSlot)
			binding.Pad = NoButton;
		else
			binding.Keys[slot] = NoKey;
		m_Listening.reset();
		m_Changed = true;
	}

	void Controls::Reset()
	{
		m_Bindings = DefaultBindings();
		m_Listening.reset();
		m_Notice.clear();
		m_Changed = true;
	}

	bool Controls::Down(Action action, InputGate gate) const
	{
		const Binding& binding = m_Bindings[size_t(action)];
		for (const KeyCode key : binding.Keys)
			if (key != NoKey && (IsMouse(key) ? gate.Mouse : gate.Keyboard) && Rdn::Input::IsKeyDown(key))
				return true;
		return gate.Pad && binding.Pad != NoButton && Rdn::Input::IsButtonDown(binding.Pad);
	}

	bool Controls::Pressed(Action action, InputGate gate) const
	{
		const Binding& binding = m_Bindings[size_t(action)];
		for (const KeyCode key : binding.Keys)
			if (key != NoKey && (IsMouse(key) ? gate.Mouse : gate.Keyboard) && Rdn::Input::IsKeyPressed(key))
				return true;
		return gate.Pad && binding.Pad != NoButton && Rdn::Input::IsButtonPressed(binding.Pad);
	}

	glm::vec2 Controls::Stick(bool right) const
	{
		const glm::vec2 raw = right ? glm::vec2(Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::RightX), Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::RightY))
			: glm::vec2(Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::LeftX), Rdn::Input::GetGamepadAxis(Rdn::GamepadAxis::LeftY));
		return DeadZone(raw);
	}

	glm::vec2 Controls::Move(InputGate gate) const
	{
		glm::vec2 move(0.0f);
		const InputGate keys{ gate.Mouse, gate.Keyboard, false };
		if (Down(Action::MoveUp, keys))
			move.y += 1.0f;
		if (Down(Action::MoveDown, keys))
			move.y -= 1.0f;
		if (Down(Action::MoveRight, keys))
			move.x += 1.0f;
		if (Down(Action::MoveLeft, keys))
			move.x -= 1.0f;
		if (move.x != 0.0f || move.y != 0.0f)
			return move / std::sqrt(move.x * move.x + move.y * move.y);
		if (!gate.Pad)
			return move;
		const InputGate pad{ false, false, true };
		if (Down(Action::MoveUp, pad))
			move.y += 1.0f;
		if (Down(Action::MoveDown, pad))
			move.y -= 1.0f;
		if (Down(Action::MoveRight, pad))
			move.x += 1.0f;
		if (Down(Action::MoveLeft, pad))
			move.x -= 1.0f;
		if (move.x != 0.0f || move.y != 0.0f)
			return move / std::sqrt(move.x * move.x + move.y * move.y);
		const glm::vec2 stick = Stick(false);
		return { stick.x, -stick.y };
	}

	std::string Controls::KeyboardLabel(Action action) const
	{
		const Binding& binding = m_Bindings[size_t(action)];
		for (const KeyCode key : binding.Keys)
			if (key != NoKey)
				return KeyLabel(key);
		return "Unbound";
	}

	std::string Controls::Label(Action action) const
	{
		const Binding& binding = m_Bindings[size_t(action)];
		if (m_Gamepad && binding.Pad != NoButton)
			return ButtonLabel(binding.Pad);
		return KeyboardLabel(action);
	}
}
