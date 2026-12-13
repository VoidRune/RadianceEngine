#include "UserData.h"
#include "App/Version.h"
#include <GameShared/Save/CharacterProfile.h>
#include <RadianceEngine/Core/Log.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <csignal>
#include <exception>
#include <format>
#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace Game
{
	namespace
	{
		constexpr const wchar_t* FolderName = L"Apex of Magic";
		constexpr DWORD CrashExceptionCode = 0xE0000CDE;

		wchar_t s_CrashDirectory[MAX_PATH] = {};
		volatile LONG s_Crashing = 0;

		std::filesystem::path KnownFolder(const KNOWNFOLDERID& id)
		{
			PWSTR folder = nullptr;
			std::filesystem::path result;
			if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &folder)) && folder)
				result = std::filesystem::path(folder) / FolderName;
			CoTaskMemFree(folder);
			return result;
		}

		std::string Utf8(const std::filesystem::path& path)
		{
			const std::u8string text = path.u8string();
			return std::string(text.begin(), text.end());
		}

		void WriteCrash(EXCEPTION_POINTERS* exception, const char* reason, bool tellPlayer)
		{
			if (InterlockedExchange(&s_Crashing, 1) != 0)
				return;
			CreateDirectoryW(s_CrashDirectory, nullptr);
			SYSTEMTIME time;
			GetLocalTime(&time);
			wchar_t stem[MAX_PATH + 64];
			swprintf_s(stem, L"%s\\Crash-%04u%02u%02u-%02u%02u%02u", s_CrashDirectory, time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
			wchar_t dumpPath[MAX_PATH + 80];
			swprintf_s(dumpPath, L"%s.dmp", stem);
			const HANDLE dump = CreateFileW(dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (dump != INVALID_HANDLE_VALUE)
			{
				MINIDUMP_EXCEPTION_INFORMATION info{ GetCurrentThreadId(), exception, FALSE };
				const MINIDUMP_TYPE type = MINIDUMP_TYPE(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
				MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, type, exception ? &info : nullptr, nullptr, nullptr);
				CloseHandle(dump);
			}

			const EXCEPTION_RECORD* record = exception ? exception->ExceptionRecord : nullptr;
			const uintptr_t address = record ? uintptr_t(record->ExceptionAddress) : 0;
			HMODULE module = nullptr;
			char moduleName[MAX_PATH] = "unknown";
			if (address && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(address), &module) && module)
			{
				char full[MAX_PATH];
				if (const DWORD length = GetModuleFileNameA(module, full, MAX_PATH); length > 0)
				{
					const char* slash = std::strrchr(full, '\\');
					strcpy_s(moduleName, slash ? slash + 1 : full);
				}
			}
			char summary[1024];
			const int length = std::snprintf(summary, sizeof(summary), "%s %s %s (built %s)\r\n%s\r\nException 0x%08lX at %s+0x%llX\r\n", GameTitle, GameVersion, GameBuildKind, GameBuildDate, reason,
				record ? record->ExceptionCode : 0ul, moduleName, (unsigned long long)(address - uintptr_t(module)));
			wchar_t textPath[MAX_PATH + 80];
			swprintf_s(textPath, L"%s.txt", stem);
			const HANDLE text = CreateFileW(textPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (text != INVALID_HANDLE_VALUE)
			{
				DWORD written = 0;
				WriteFile(text, summary, DWORD(length > 0 ? length : 0), &written, nullptr);
				CloseHandle(text);
			}
#if defined(DIST)
			if (tellPlayer)
			{
				wchar_t message[MAX_PATH + 400];
				swprintf_s(message, L"Apex of Magic ran into a problem and has to close.\n\nA crash report was saved to:\n%s\n\nSending it to us along with Game.log from the Logs folder next to it helps us fix this.", dumpPath);
				MessageBoxW(nullptr, message, L"Apex of Magic crashed", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
			}
#else
			(void)tellPlayer;
#endif
		}

		struct CrashReason
		{
			const char* Text;
			bool TellPlayer;
		};

		LONG CrashFilter(EXCEPTION_POINTERS* exception, const CrashReason& reason)
		{
			WriteCrash(exception, reason.Text, reason.TellPlayer);
			return EXCEPTION_EXECUTE_HANDLER;
		}

		void CrashHere(const CrashReason& reason)
		{
			__try
			{
				RaiseException(CrashExceptionCode, EXCEPTION_NONCONTINUABLE, 0, nullptr);
			}
			__except (CrashFilter(GetExceptionInformation(), reason))
			{
			}
		}

		LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* exception)
		{
			WriteCrash(exception, "Unhandled exception", true);
			return EXCEPTION_EXECUTE_HANDLER;
		}

		void OnAbort(int)
		{
			CrashHere({ "abort() was called", false });
			TerminateProcess(GetCurrentProcess(), 3);
		}

		void OnTerminate()
		{
			CrashHere({ "std::terminate was called", true });
			TerminateProcess(GetCurrentProcess(), 3);
		}

		void OnPureCall()
		{
			CrashHere({ "Pure virtual function call", true });
			TerminateProcess(GetCurrentProcess(), 3);
		}

		void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
		{
			CrashHere({ "Invalid parameter passed to a C runtime function", true });
			TerminateProcess(GetCurrentProcess(), 3);
		}
	}

	UserPaths ResolveUserPaths(const std::filesystem::path& overrideDirectory)
	{
		std::filesystem::path roaming = overrideDirectory;
		std::filesystem::path local = overrideDirectory;
		if (overrideDirectory.empty())
		{
			roaming = KnownFolder(FOLDERID_RoamingAppData);
			local = KnownFolder(FOLDERID_LocalAppData);
			if (roaming.empty() || local.empty())
				roaming = local = std::filesystem::path(".");
		}
		UserPaths paths;
		paths.Settings = roaming / "Settings.ini";
		paths.Saves = roaming / "Saves";
		paths.Logs = local / "Logs";
		paths.Crashes = local / "Crashes";
		paths.ShaderCache = local / "ShaderCache";
		std::error_code error;
		std::filesystem::create_directories(roaming, error);
		return paths;
	}

	void MigrateLegacyData(const UserPaths& paths)
	{
		std::error_code error;
		const std::filesystem::path legacySettings = "Settings.ini";
		if (!std::filesystem::exists(paths.Settings, error) && std::filesystem::is_regular_file(legacySettings, error))
		{
			if (std::filesystem::copy_file(legacySettings, paths.Settings, error))
				RDN_LOG("Moved the settings to {}", Utf8(paths.Settings));
			else
				RDN_LOG_ERROR("Can't copy the settings to {}: {}", Utf8(paths.Settings), error.message());
		}
		const std::filesystem::path legacySaves = std::filesystem::path(ProfileDirectory);
		if (std::filesystem::exists(paths.Saves, error) || !std::filesystem::is_directory(legacySaves, error))
			return;
		std::filesystem::create_directories(paths.Saves, error);
		uint32_t copied = 0;
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(legacySaves, error))
			if (entry.is_regular_file(error) && entry.path().extension() == ".json" && std::filesystem::copy_file(entry.path(), paths.Saves / entry.path().filename(), error))
				copied++;
		RDN_LOG("Copied {} saved characters to {}", copied, Utf8(paths.Saves));
	}

	std::filesystem::path OpenLogFile(const UserPaths& paths)
	{
		std::error_code error;
		std::filesystem::create_directories(paths.Logs, error);
		const std::filesystem::path current = paths.Logs / "Game.log";
		const std::filesystem::path previous = paths.Logs / "Game-previous.log";
		std::filesystem::path chosen = current;
		if (std::filesystem::exists(current, error))
		{
			std::filesystem::remove(previous, error);
			std::filesystem::rename(current, previous, error);
			if (error)
				chosen = paths.Logs / std::format("Game-{}.log", GetCurrentProcessId());
		}
		const auto stale = std::filesystem::file_time_type::clock::now() - std::chrono::days(7);
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(paths.Logs, error))
		{
			const std::wstring name = entry.path().filename().wstring();
			if (name.starts_with(L"Game-") && name != L"Game-previous.log" && entry.last_write_time(error) < stale)
				std::filesystem::remove(entry.path(), error);
		}
		Rdn::SetLogFile(chosen);
		Rdn::Log(Rdn::LogLevel::Info, std::source_location::current(), "{} {} {} (built {})", GameTitle, GameVersion, GameBuildKind, GameBuildDate);
		return chosen;
	}

	void InstallCrashHandler(const std::filesystem::path& directory)
	{
		if (IsDebuggerPresent())
			return;
		wcsncpy_s(s_CrashDirectory, directory.wstring().c_str(), _TRUNCATE);
		ULONG reserve = 64 * 1024;
		SetThreadStackGuarantee(&reserve);
		SetUnhandledExceptionFilter(OnUnhandledException);
		std::signal(SIGABRT, OnAbort);
		std::set_terminate(OnTerminate);
		_set_purecall_handler(OnPureCall);
		_set_invalid_parameter_handler(OnInvalidParameter);
	}

	void LowerThreadPriority()
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
	}
}
