#pragma once
#include "GameShared/Content/Achievements.h"
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/Cosmetics.h"
#include "GameShared/Content/Path.h"
#include <array>
#include <filesystem>
#include <optional>
#include <string>

namespace Game
{
	struct CharacterProfile
	{
		std::string Name;
		AbilityId Basic = DefaultBasic;
		BrawlSpells Spells = DefaultBrawlSpells;
		uint32_t Falls = 0;
		uint64_t Starlit = 0;
		uint8_t Honors = 0;
		Cosmetics Style;
		AchievementMask Achievements = 0;
		uint32_t Scholar = 0;
		uint32_t MasterWins = 0;
		std::array<PathMask, PathPresets> Paths{};
		uint8_t PathPreset = 0;
		bool Tutorial = false;
	};

	inline constexpr const char* ProfileDirectory = "Saves";

	void SetProfileDirectory(const std::filesystem::path& directory);
	const std::filesystem::path& GetProfileDirectory();

	CharacterProfile MakeNewProfile(std::string name);
	std::filesystem::path GetProfilePath(const std::string& name);
	std::optional<CharacterProfile> LoadProfile(const std::filesystem::path& path, std::string& error);
	bool SaveProfile(const std::filesystem::path& path, const CharacterProfile& profile, std::string& error);
	std::string DescribeProfile(const CharacterProfile& profile);
}
