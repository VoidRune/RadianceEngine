#pragma once
#include <RadianceEngine/Window/Input.h>
#include <glm/vec2.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace Game
{
	enum class Action : uint8_t
	{
		MoveUp,
		MoveDown,
		MoveLeft,
		MoveRight,
		Attack,
		Spell1,
		Spell2,
		Spell3,
		Spell4,
		Dodge,
		Interact,
		Emote,
		Scoreboard,
		Spellbook,
		ActMap,
		Grimoire,
		Upgrades,
		PickCard1,
		PickCard2,
		PickCard3,
		Ready,
		Count,
	};

	inline constexpr Rdn::KeyCode NoKey = Rdn::KeyCode::KeyCount;
	inline constexpr Rdn::GamepadButton NoButton = Rdn::GamepadButton::Count;
	inline constexpr uint8_t PadSlot = 2;

	struct Binding
	{
		std::array<Rdn::KeyCode, 2> Keys{ NoKey, NoKey };
		Rdn::GamepadButton Pad = NoButton;

		bool operator==(const Binding&) const = default;
	};

	using Bindings = std::array<Binding, size_t(Action::Count)>;

	struct ActionDef
	{
		const char* Key;
		const char* Name;
		const char* Group;
		Binding Default;
	};

	const ActionDef& GetActionDef(Action action);
	Bindings DefaultBindings();
	std::string_view KeyToken(Rdn::KeyCode key);
	std::optional<Rdn::KeyCode> KeyFromToken(std::string_view token);
	std::string_view ButtonToken(Rdn::GamepadButton button);
	std::optional<Rdn::GamepadButton> ButtonFromToken(std::string_view token);
	std::string KeyLabel(Rdn::KeyCode key);
	std::string ButtonLabel(Rdn::GamepadButton button);
	std::string FormatBinding(const Binding& binding);
	bool ParseBinding(std::string_view text, Binding& binding);

	struct InputGate
	{
		bool Mouse = true;
		bool Keyboard = true;
		bool Pad = true;
	};

	class Controls
	{
	public:
		explicit Controls(Bindings& bindings) : m_Bindings(bindings) {}

		void Update();
		bool Down(Action action, InputGate gate = {}) const;
		bool Pressed(Action action, InputGate gate = {}) const;
		glm::vec2 Move(InputGate gate = {}) const;
		glm::vec2 Stick(bool right) const;
		bool UsingGamepad() const { return m_Gamepad; }
		std::string Label(Action action) const;
		std::string KeyboardLabel(Action action) const;

		void Listen(Action action, uint8_t slot);
		void Cancel() { m_Listening.reset(); }
		void Clear(Action action, uint8_t slot);
		void Reset();
		bool IsListening(Action action, uint8_t slot) const { return m_Listening && m_Listening->first == action && m_Listening->second == slot; }
		bool IsListening() const { return m_Listening.has_value(); }
		bool Captures() const { return m_Listening.has_value() || m_Captured; }
		bool TakeChanged() { return std::exchange(m_Changed, false); }
		const std::string& GetNotice() const { return m_Notice; }

	private:
		void Assign(Action action, uint8_t slot, Rdn::KeyCode key, Rdn::GamepadButton button);

		Bindings& m_Bindings;
		std::optional<std::pair<Action, uint8_t>> m_Listening;
		bool m_Captured = false;
		bool m_Changed = false;
		bool m_Gamepad = false;
		std::string m_Notice;
	};
}
