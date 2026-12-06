#pragma once
#include "KeyCodes.h"
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace Rdn
{
	enum class GamepadButton : uint8_t
	{
		A,
		B,
		X,
		Y,
		LeftBumper,
		RightBumper,
		Back,
		Start,
		Guide,
		LeftThumb,
		RightThumb,
		DpadUp,
		DpadRight,
		DpadDown,
		DpadLeft,
		LeftTrigger,
		RightTrigger,
		Count,
	};

	enum class GamepadAxis : uint8_t
	{
		LeftX,
		LeftY,
		RightX,
		RightY,
		LeftTrigger,
		RightTrigger,
		Count,
	};

	class Input
	{
	public:
		static bool IsKeyDown(KeyCode keyCode);
		static bool IsKeyUp(KeyCode keyCode);
		static bool IsKeyPressed(KeyCode keyCode);
		static bool IsKeyReleased(KeyCode keyCode);
		static std::optional<KeyCode> GetPressedKey();
		static std::string GetKeyName(KeyCode keyCode);
		static void InjectKey(KeyCode keyCode, bool isDown);

		static float GetMouseX();
		static float GetMouseY();
		static float GetMouseDeltaX();
		static float GetMouseDeltaY();
		static float GetScrollVertical();
		static float GetScrollHorizontal();
		static void WarpMouse(float x, float y);
		static void InjectScroll(float x, float y);
		static std::span<const uint32_t> GetTypedCharacters();

		static bool IsGamepadConnected();
		static const std::string& GetGamepadName();
		static bool IsButtonDown(GamepadButton button);
		static bool IsButtonPressed(GamepadButton button);
		static bool IsButtonReleased(GamepadButton button);
		static std::optional<GamepadButton> GetPressedButton();
		static float GetGamepadAxis(GamepadAxis axis);

	private:
		static void BeginFrame();
		static void UpdateGamepad();
		static void SetKey(int key, bool isDown);
		static void AddCharacter(uint32_t codepoint);
		static void SetMousePosition(double x, double y);
		static void MoveMouse(double x, double y);
		static void AddScroll(double x, double y);

		friend class Window;
	};
}
