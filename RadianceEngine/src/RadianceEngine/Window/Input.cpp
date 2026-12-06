#include "Input.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <bitset>
#include <cctype>
#include <vector>

namespace Rdn
{
	namespace
	{
		constexpr size_t KeyCount = static_cast<size_t>(KeyCode::KeyCount);
		constexpr size_t ButtonCount = static_cast<size_t>(GamepadButton::Count);
		constexpr size_t AxisCount = static_cast<size_t>(GamepadAxis::Count);
		constexpr float TriggerPress = 0.55f;
		constexpr float TriggerRelease = 0.35f;

		std::bitset<KeyCount> s_Down;
		std::bitset<KeyCount> s_Pressed;
		std::bitset<KeyCount> s_Released;

		double s_MouseX = 0.0;
		double s_MouseY = 0.0;
		double s_MouseDeltaX = 0.0;
		double s_MouseDeltaY = 0.0;
		double s_ScrollX = 0.0;
		double s_ScrollY = 0.0;
		std::vector<uint32_t> s_Characters;

		bool s_PadConnected = false;
		int s_PadId = -1;
		std::string s_PadName;
		std::bitset<ButtonCount> s_PadDown;
		std::bitset<ButtonCount> s_PadPressed;
		std::bitset<ButtonCount> s_PadReleased;
		float s_PadAxes[AxisCount] = {};

		bool Test(const std::bitset<KeyCount>& keys, KeyCode keyCode)
		{
			const size_t index = static_cast<size_t>(keyCode);
			return index < KeyCount && keys[index];
		}

		bool TestButton(const std::bitset<ButtonCount>& buttons, GamepadButton button)
		{
			const size_t index = static_cast<size_t>(button);
			return index < ButtonCount && buttons[index];
		}
	}

	void Input::BeginFrame()
	{
		s_Pressed.reset();
		s_Released.reset();
		s_MouseDeltaX = 0.0;
		s_MouseDeltaY = 0.0;
		s_ScrollX = 0.0;
		s_ScrollY = 0.0;
		s_Characters.clear();
	}

	void Input::UpdateGamepad()
	{
		const std::bitset<ButtonCount> previous = s_PadDown;
		GLFWgamepadstate state{};
		int found = -1;
		if (s_PadId >= 0 && glfwJoystickIsGamepad(s_PadId) && glfwGetGamepadState(s_PadId, &state))
			found = s_PadId;
		for (int id = GLFW_JOYSTICK_1; found < 0 && id <= GLFW_JOYSTICK_LAST; id++)
			if (glfwJoystickIsGamepad(id) && glfwGetGamepadState(id, &state))
				found = id;

		if (found != s_PadId)
		{
			s_PadId = found;
			const char* name = found >= 0 ? glfwGetGamepadName(found) : nullptr;
			s_PadName = name ? name : "";
		}
		s_PadConnected = found >= 0;
		s_PadDown.reset();
		if (s_PadConnected)
		{
			for (size_t i = 0; i <= GLFW_GAMEPAD_BUTTON_LAST && i < ButtonCount; i++)
				s_PadDown[i] = state.buttons[i] == GLFW_PRESS;
			for (size_t i = 0; i < AxisCount; i++)
				s_PadAxes[i] = state.axes[i];
			for (const GamepadAxis axis : { GamepadAxis::LeftTrigger, GamepadAxis::RightTrigger })
				s_PadAxes[size_t(axis)] = std::clamp((s_PadAxes[size_t(axis)] + 1.0f) * 0.5f, 0.0f, 1.0f);
			const auto trigger = [&](GamepadAxis axis, GamepadButton button)
			{
				const float value = s_PadAxes[size_t(axis)];
				s_PadDown[size_t(button)] = previous[size_t(button)] ? value > TriggerRelease : value > TriggerPress;
			};
			trigger(GamepadAxis::LeftTrigger, GamepadButton::LeftTrigger);
			trigger(GamepadAxis::RightTrigger, GamepadButton::RightTrigger);
		}
		else
			std::fill(std::begin(s_PadAxes), std::end(s_PadAxes), 0.0f);
		s_PadPressed = s_PadDown & ~previous;
		s_PadReleased = previous & ~s_PadDown;
	}

	void Input::AddCharacter(uint32_t codepoint)
	{
		s_Characters.push_back(codepoint);
	}

	void Input::SetKey(int key, bool isDown)
	{
		if (key < 0 || key >= static_cast<int>(KeyCount))
			return;

		s_Down[key] = isDown;
		if (isDown)
			s_Pressed[key] = true;
		else
			s_Released[key] = true;
	}

	void Input::InjectKey(KeyCode keyCode, bool isDown)
	{
		SetKey(static_cast<int>(keyCode), isDown);
	}

	void Input::SetMousePosition(double x, double y)
	{
		s_MouseX = x;
		s_MouseY = y;
	}

	void Input::WarpMouse(float x, float y)
	{
		SetMousePosition(double(x), double(y));
	}

	void Input::MoveMouse(double x, double y)
	{
		s_MouseDeltaX += x - s_MouseX;
		s_MouseDeltaY += y - s_MouseY;
		s_MouseX = x;
		s_MouseY = y;
	}

	void Input::AddScroll(double x, double y)
	{
		s_ScrollX += x;
		s_ScrollY += y;
	}

	void Input::InjectScroll(float x, float y)
	{
		AddScroll(double(x), double(y));
	}

	std::optional<KeyCode> Input::GetPressedKey()
	{
		for (size_t i = 0; i < KeyCount; i++)
			if (s_Pressed[i])
				return static_cast<KeyCode>(i);
		return std::nullopt;
	}

	std::string Input::GetKeyName(KeyCode keyCode)
	{
		const char* name = glfwGetKeyName(static_cast<int>(keyCode), 0);
		std::string result = name ? name : "";
		if (result.size() == 1)
			result[0] = char(std::toupper(uint8_t(result[0])));
		return result;
	}

	bool Input::IsKeyDown(KeyCode keyCode) { return Test(s_Down, keyCode); }
	bool Input::IsKeyUp(KeyCode keyCode) { return !Test(s_Down, keyCode); }
	bool Input::IsKeyPressed(KeyCode keyCode) { return Test(s_Pressed, keyCode); }
	bool Input::IsKeyReleased(KeyCode keyCode) { return Test(s_Released, keyCode); }

	float Input::GetMouseX() { return static_cast<float>(s_MouseX); }
	float Input::GetMouseY() { return static_cast<float>(s_MouseY); }
	float Input::GetMouseDeltaX() { return static_cast<float>(s_MouseDeltaX); }
	float Input::GetMouseDeltaY() { return static_cast<float>(s_MouseDeltaY); }
	float Input::GetScrollVertical() { return static_cast<float>(s_ScrollY); }
	float Input::GetScrollHorizontal() { return static_cast<float>(s_ScrollX); }
	std::span<const uint32_t> Input::GetTypedCharacters() { return s_Characters; }

	bool Input::IsGamepadConnected() { return s_PadConnected; }
	const std::string& Input::GetGamepadName() { return s_PadName; }
	bool Input::IsButtonDown(GamepadButton button) { return TestButton(s_PadDown, button); }
	bool Input::IsButtonPressed(GamepadButton button) { return TestButton(s_PadPressed, button); }
	bool Input::IsButtonReleased(GamepadButton button) { return TestButton(s_PadReleased, button); }

	std::optional<GamepadButton> Input::GetPressedButton()
	{
		for (size_t i = 0; i < ButtonCount; i++)
			if (s_PadPressed[i])
				return static_cast<GamepadButton>(i);
		return std::nullopt;
	}

	float Input::GetGamepadAxis(GamepadAxis axis)
	{
		const size_t index = static_cast<size_t>(axis);
		return index < AxisCount ? s_PadAxes[index] : 0.0f;
	}
}
