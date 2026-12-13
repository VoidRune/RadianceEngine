#pragma once
#include <cstdint>

namespace Game
{
	enum class GameMode : uint8_t
	{
		Hub,
		Brawl,
		Shardfall,
		Tutorial,
		Count,
	};

	inline bool IsPvpMode(GameMode mode)
	{
		return mode == GameMode::Brawl;
	}
}
