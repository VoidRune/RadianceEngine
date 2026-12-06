#pragma once

namespace Game
{
	inline constexpr const char* GameTitle = "Apex of Magic";
	inline constexpr const char* GameVersion = "0.1.0";
	inline constexpr const char* GameBuildDate = __DATE__;
#if defined(DEBUG)
	inline constexpr const char* GameBuildKind = "debug";
#elif defined(RELEASE)
	inline constexpr const char* GameBuildKind = "release";
#else
	inline constexpr const char* GameBuildKind = "";
#endif
}
