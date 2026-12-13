#pragma once
#include <filesystem>

namespace Game
{
	struct UserPaths
	{
		std::filesystem::path Settings;
		std::filesystem::path Saves;
		std::filesystem::path Logs;
		std::filesystem::path Crashes;
		std::filesystem::path ShaderCache;
	};

	UserPaths ResolveUserPaths(const std::filesystem::path& overrideDirectory);
	void MigrateLegacyData(const UserPaths& paths);
	std::filesystem::path OpenLogFile(const UserPaths& paths);
	void InstallCrashHandler(const std::filesystem::path& directory);
	void LowerThreadPriority();
}
