#include "Window.h"
#include "Input.h"
#include "RadianceEngine/Core/Log.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdlib>

namespace Rdn
{
	namespace
	{
		uint32_t s_WindowCount = 0;

		int ToGlfwCursorMode(CursorMode mode)
		{
			switch (mode)
			{
			case CursorMode::Hidden:   return GLFW_CURSOR_HIDDEN;
			case CursorMode::Captured: return GLFW_CURSOR_CAPTURED;
			case CursorMode::Disabled: return GLFW_CURSOR_DISABLED;
			default:                   return GLFW_CURSOR_NORMAL;
			}
		}

		GLFWmonitor* FindMonitor(GLFWwindow* window)
		{
			int x, y, width, height;
			glfwGetWindowPos(window, &x, &y);
			glfwGetWindowSize(window, &width, &height);

			GLFWmonitor* best = glfwGetPrimaryMonitor();
			int64_t bestArea = 0;
			int count = 0;
			GLFWmonitor** monitors = glfwGetMonitors(&count);
			for (int i = 0; i < count; i++)
			{
				const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
				if (!mode)
					continue;
				int monitorX, monitorY;
				glfwGetMonitorPos(monitors[i], &monitorX, &monitorY);
				const int64_t overlapX = std::min(x + width, monitorX + mode->width) - std::max(x, monitorX);
				const int64_t overlapY = std::min(y + height, monitorY + mode->height) - std::max(y, monitorY);
				if (overlapX > 0 && overlapY > 0 && overlapX * overlapY > bestArea)
				{
					bestArea = overlapX * overlapY;
					best = monitors[i];
				}
			}
			return best;
		}

		GLFWmonitor* MonitorAt(uint32_t index)
		{
			int count = 0;
			GLFWmonitor** monitors = glfwGetMonitors(&count);
			return monitors && index < uint32_t(count) ? monitors[index] : nullptr;
		}
	}

	Window::Window(const WindowDescription& desc)
		: m_Titlebar(desc.Titlebar)
	{
		if (s_WindowCount == 0)
		{
			glfwSetErrorCallback([](int error, const char* description)
				{
					RDN_LOG_ERROR("GLFW error {:#x}: {}", error, description);
				});
			if (!glfwInit())
			{
				RDN_LOG_FATAL("Failed to initialize GLFW");
				std::abort();
			}
		}

		glfwDefaultWindowHints();
		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
		glfwWindowHint(GLFW_DECORATED, desc.Titlebar ? GLFW_TRUE : GLFW_FALSE);

		int width = static_cast<int>(desc.Width);
		int height = static_cast<int>(desc.Height);
		m_Window = glfwCreateWindow(width, height, desc.Title.c_str(), nullptr, nullptr);
		if (!m_Window)
		{
			RDN_LOG_FATAL("Failed to create a {}x{} window", desc.Width, desc.Height);
			std::abort();
		}
		s_WindowCount++;

		if (GLFWmonitor* monitor = glfwGetPrimaryMonitor())
		{
			int workX, workY, workWidth, workHeight;
			glfwGetMonitorWorkarea(monitor, &workX, &workY, &workWidth, &workHeight);
			int left, top, right, bottom;
			glfwGetWindowFrameSize(m_Window, &left, &top, &right, &bottom);

			const int availableWidth = workWidth - left - right;
			const int availableHeight = workHeight - top - bottom;
			const double scale = std::min({ 1.0, double(availableWidth) / width, double(availableHeight) / height });
			if (scale > 0.0 && scale < 1.0)
			{
				width = std::max(1, int(width * scale));
				height = std::max(1, int(height * scale));
				glfwSetWindowSize(m_Window, width, height);
			}
			glfwSetWindowPos(m_Window,
				workX + left + std::max(0, (availableWidth - width) / 2),
				workY + top + std::max(0, (availableHeight - height) / 2));
		}

		if (glfwRawMouseMotionSupported())
			glfwSetInputMode(m_Window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
		SetupCallbacks();

		if (desc.Display)
			SetDisplay(*desc.Display);
		else if (desc.Fullscreen)
			SetFullscreen(true);
		glfwShowWindow(m_Window);

		double mouseX, mouseY;
		glfwGetCursorPos(m_Window, &mouseX, &mouseY);
		Input::SetMousePosition(mouseX, mouseY);
	}

	Window::~Window()
	{
		glfwDestroyWindow(m_Window);
		if (--s_WindowCount == 0)
			glfwTerminate();
	}

	void Window::SetupCallbacks()
	{
		glfwSetKeyCallback(m_Window, [](GLFWwindow*, int key, int, int action, int)
			{
				if (action != GLFW_REPEAT)
					Input::SetKey(key, action == GLFW_PRESS);
			});

		glfwSetMouseButtonCallback(m_Window, [](GLFWwindow*, int button, int action, int)
			{
				Input::SetKey(button, action == GLFW_PRESS);
			});

		glfwSetCursorPosCallback(m_Window, [](GLFWwindow*, double x, double y)
			{
				Input::MoveMouse(x, y);
			});

		glfwSetScrollCallback(m_Window, [](GLFWwindow*, double x, double y)
			{
				Input::AddScroll(x, y);
			});

		glfwSetCharCallback(m_Window, [](GLFWwindow*, unsigned int codepoint)
			{
				Input::AddCharacter(codepoint);
			});
	}

	void Window::PollEvents()
	{
		Input::BeginFrame();
		glfwPollEvents();
		Input::UpdateGamepad();
	}

	void Window::WaitEvents()
	{
		glfwWaitEvents();
	}

	void Window::SetClosed(bool close)
	{
		glfwSetWindowShouldClose(m_Window, close ? GLFW_TRUE : GLFW_FALSE);
	}

	bool Window::IsClosed() const
	{
		return glfwWindowShouldClose(m_Window) == GLFW_TRUE;
	}

	void Window::SetFullscreen(bool fullscreen)
	{
		if (m_IsFullscreen == fullscreen)
			return;
		SetDisplay({ fullscreen ? DisplayMode::Borderless : DisplayMode::Windowed, GetMonitorIndex(), {} });
	}

	void Window::SetDisplay(const DisplaySettings& display)
	{
		GLFWmonitor* monitor = MonitorAt(display.Monitor);
		if (!monitor)
			monitor = FindMonitor(m_Window);
		const GLFWvidmode* current = monitor ? glfwGetVideoMode(monitor) : nullptr;
		if (!current)
			return;

		if (glfwGetWindowAttrib(m_Window, GLFW_ICONIFIED))
			glfwRestoreWindow(m_Window);
		if (m_DisplayMode == DisplayMode::Windowed)
		{
			m_RestoreMaximized = glfwGetWindowAttrib(m_Window, GLFW_MAXIMIZED) == GLFW_TRUE;
			if (m_RestoreMaximized)
				glfwRestoreWindow(m_Window);
			glfwGetWindowPos(m_Window, &m_WindowedPos[0], &m_WindowedPos[1]);
			glfwGetWindowSize(m_Window, &m_WindowedSize[0], &m_WindowedSize[1]);
		}

		const bool chosen = display.Resolution.Width > 0 && display.Resolution.Height > 0;
		int monitorX, monitorY;
		glfwGetMonitorPos(monitor, &monitorX, &monitorY);
		switch (display.Mode)
		{
		case DisplayMode::Fullscreen:
		{
			const int width = chosen ? int(display.Resolution.Width) : current->width;
			const int height = chosen ? int(display.Resolution.Height) : current->height;
			const int refresh = chosen ? (display.Resolution.RefreshRate > 0 ? int(display.Resolution.RefreshRate) : GLFW_DONT_CARE) : current->refreshRate;
			glfwSetWindowMonitor(m_Window, monitor, 0, 0, width, height, refresh);
			break;
		}
		case DisplayMode::Borderless:
			if (glfwGetWindowMonitor(m_Window))
				glfwSetWindowMonitor(m_Window, nullptr, monitorX, monitorY, current->width, current->height, GLFW_DONT_CARE);
			glfwSetWindowAttrib(m_Window, GLFW_DECORATED, GLFW_FALSE);
			glfwSetWindowMonitor(m_Window, nullptr, monitorX, monitorY, current->width, current->height, GLFW_DONT_CARE);
			break;
		case DisplayMode::Windowed:
		{
			int workX, workY, workWidth, workHeight;
			glfwGetMonitorWorkarea(monitor, &workX, &workY, &workWidth, &workHeight);
			glfwSetWindowAttrib(m_Window, GLFW_DECORATED, m_Titlebar ? GLFW_TRUE : GLFW_FALSE);
			int left = 0, top = 0, right = 0, bottom = 0;
			if (m_Titlebar)
				glfwGetWindowFrameSize(m_Window, &left, &top, &right, &bottom);
			const int availableWidth = std::max(workWidth - left - right, 1);
			const int availableHeight = std::max(workHeight - top - bottom, 1);
			int width = chosen ? int(display.Resolution.Width) : m_WindowedSize[0] > 0 ? m_WindowedSize[0] : 1600;
			int height = chosen ? int(display.Resolution.Height) : m_WindowedSize[1] > 0 ? m_WindowedSize[1] : 900;
			width = std::clamp(width, 1, availableWidth);
			height = std::clamp(height, 1, availableHeight);
			const bool inside = !chosen && m_WindowedSize[0] > 0 && m_WindowedPos[0] >= workX && m_WindowedPos[1] >= workY
				&& m_WindowedPos[0] + width <= workX + workWidth && m_WindowedPos[1] + height <= workY + workHeight;
			const int x = inside ? m_WindowedPos[0] : workX + left + std::max(0, (availableWidth - width) / 2);
			const int y = inside ? m_WindowedPos[1] : workY + top + std::max(0, (availableHeight - height) / 2);
			glfwSetWindowMonitor(m_Window, nullptr, x, y, width, height, GLFW_DONT_CARE);
			if (m_RestoreMaximized && !chosen)
				glfwMaximizeWindow(m_Window);
			break;
		}
		}
		m_DisplayMode = display.Mode;
		m_IsFullscreen = display.Mode != DisplayMode::Windowed;
	}

	std::vector<MonitorInfo> Window::GetMonitors() const
	{
		std::vector<MonitorInfo> result;
		int count = 0;
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		for (int i = 0; monitors && i < count; i++)
		{
			MonitorInfo& info = result.emplace_back();
			const char* name = glfwGetMonitorName(monitors[i]);
			info.Name = name && *name ? name : "Monitor";
			if (const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]))
				info.Current = { uint32_t(mode->width), uint32_t(mode->height), uint32_t(std::max(mode->refreshRate, 0)) };
			int workX, workY, workWidth, workHeight;
			glfwGetMonitorWorkarea(monitors[i], &workX, &workY, &workWidth, &workHeight);
			info.WorkArea = { uint32_t(std::max(workWidth, 0)), uint32_t(std::max(workHeight, 0)), 0 };
			int modeCount = 0;
			const GLFWvidmode* modes = glfwGetVideoModes(monitors[i], &modeCount);
			for (int m = 0; modes && m < modeCount; m++)
			{
				const VideoMode mode{ uint32_t(modes[m].width), uint32_t(modes[m].height), uint32_t(std::max(modes[m].refreshRate, 0)) };
				if (modes[m].redBits >= 8 && std::find(info.Modes.begin(), info.Modes.end(), mode) == info.Modes.end())
					info.Modes.push_back(mode);
			}
			std::sort(info.Modes.begin(), info.Modes.end(), [](const VideoMode& a, const VideoMode& b)
				{
					const uint64_t areaA = uint64_t(a.Width) * a.Height;
					const uint64_t areaB = uint64_t(b.Width) * b.Height;
					if (areaA != areaB)
						return areaA > areaB;
					if (a.Width != b.Width)
						return a.Width > b.Width;
					return a.RefreshRate > b.RefreshRate;
				});
		}
		return result;
	}

	uint32_t Window::GetMonitorIndex() const
	{
		GLFWmonitor* monitor = glfwGetWindowMonitor(m_Window);
		if (!monitor)
			monitor = FindMonitor(m_Window);
		int count = 0;
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		for (int i = 0; monitors && i < count; i++)
			if (monitors[i] == monitor)
				return uint32_t(i);
		return 0;
	}

	void Window::SetCursorPosition(float x, float y)
	{
		glfwSetCursorPos(m_Window, double(x), double(y));
		Input::SetMousePosition(double(x), double(y));
	}

	bool Window::IsMinimized() const
	{
		return glfwGetWindowAttrib(m_Window, GLFW_ICONIFIED) == GLFW_TRUE;
	}

	bool Window::IsFocused() const
	{
		return glfwGetWindowAttrib(m_Window, GLFW_FOCUSED) == GLFW_TRUE;
	}

	uint32_t Window::GetRefreshRate() const
	{
		GLFWmonitor* monitor = FindMonitor(m_Window);
		const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
		return mode && mode->refreshRate > 0 ? uint32_t(mode->refreshRate) : 0u;
	}

	void Window::SetTitle(const std::string& title)
	{
		glfwSetWindowTitle(m_Window, title.c_str());
	}

	std::string Window::GetClipboardText() const
	{
		const char* text = glfwGetClipboardString(m_Window);
		return text ? text : "";
	}

	void Window::SetClipboardText(const std::string& text)
	{
		glfwSetClipboardString(m_Window, text.c_str());
	}

	void Window::SetCursorMode(CursorMode mode)
	{
		if (m_CursorMode == mode)
			return;

		const bool moves = m_CursorMode == CursorMode::Disabled || mode == CursorMode::Disabled;
		glfwSetInputMode(m_Window, GLFW_CURSOR, ToGlfwCursorMode(mode));
		m_CursorMode = mode;
		if (!moves)
			return;

		double x, y;
		glfwGetCursorPos(m_Window, &x, &y);
		Input::SetMousePosition(x, y);
	}

	uint32_t Window::Width() const
	{
		int width, height;
		glfwGetFramebufferSize(m_Window, &width, &height);
		return static_cast<uint32_t>(width);
	}

	uint32_t Window::Height() const
	{
		int width, height;
		glfwGetFramebufferSize(m_Window, &width, &height);
		return static_cast<uint32_t>(height);
	}

	std::vector<const char*> Window::GetInstanceExtensions() const
	{
		uint32_t extensionCount = 0;
		const char** extensions = glfwGetRequiredInstanceExtensions(&extensionCount);
		if (!extensions)
			return {};
		return std::vector<const char*>(extensions, extensions + extensionCount);
	}
}
