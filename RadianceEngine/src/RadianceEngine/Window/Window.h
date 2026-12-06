#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct GLFWwindow;

namespace Rdn
{
	enum class DisplayMode : uint8_t
	{
		Windowed,
		Borderless,
		Fullscreen,
	};

	struct VideoMode
	{
		uint32_t Width = 0;
		uint32_t Height = 0;
		uint32_t RefreshRate = 0;

		bool operator==(const VideoMode&) const = default;
	};

	struct MonitorInfo
	{
		std::string Name;
		VideoMode Current;
		VideoMode WorkArea;
		std::vector<VideoMode> Modes;
	};

	struct DisplaySettings
	{
		DisplayMode Mode = DisplayMode::Windowed;
		uint32_t Monitor = 0;
		VideoMode Resolution;

		bool operator==(const DisplaySettings&) const = default;
	};

	struct WindowDescription
	{
		std::string Title = "Application";
		uint32_t Width = 1280;
		uint32_t Height = 720;
		bool Fullscreen = false;
		bool Titlebar = true;
		const DisplaySettings* Display = nullptr;
	};

	enum class CursorMode
	{
		Normal,
		Hidden,
		Captured,
		Disabled,
	};

	class Window
	{
	public:
		explicit Window(const WindowDescription& desc);
		~Window();
		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;

		void PollEvents();
		void WaitEvents();

		void SetClosed(bool close);
		bool IsClosed() const;
		void SetFullscreen(bool fullscreen);
		bool IsFullscreen() const { return m_IsFullscreen; }
		void SetDisplay(const DisplaySettings& display);
		DisplayMode GetDisplayMode() const { return m_DisplayMode; }
		std::vector<MonitorInfo> GetMonitors() const;
		uint32_t GetMonitorIndex() const;
		void SetCursorPosition(float x, float y);
		bool IsMinimized() const;
		bool IsFocused() const;
		uint32_t GetRefreshRate() const;
		void SetTitle(const std::string& title);
		std::string GetClipboardText() const;
		void SetClipboardText(const std::string& text);
		void SetCursorMode(CursorMode mode);
		CursorMode GetCursorMode() const { return m_CursorMode; }

		uint32_t Width() const;
		uint32_t Height() const;

		void* GetHandle() const { return m_Window; }
		std::vector<const char*> GetInstanceExtensions() const;

	private:
		void SetupCallbacks();

		GLFWwindow* m_Window = nullptr;
		bool m_Titlebar = true;
		bool m_IsFullscreen = false;
		DisplayMode m_DisplayMode = DisplayMode::Windowed;
		bool m_RestoreMaximized = false;
		CursorMode m_CursorMode = CursorMode::Normal;
		int m_WindowedPos[2] = { 0, 0 };
		int m_WindowedSize[2] = { 0, 0 };
	};
}
