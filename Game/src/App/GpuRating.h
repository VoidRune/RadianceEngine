#pragma once
#include <cstdint>
#include <string_view>

namespace Game
{
	struct GpuFacts
	{
		std::string_view Name;
		uint32_t VendorId = 0;
		bool Integrated = false;
		bool Discrete = false;
		uint32_t ShaderUnits = 0;
		uint64_t Memory = 0;
	};

	enum class GpuRatingSource : uint8_t
	{
		Model,
		ShaderUnits,
		Memory,
	};

	struct GpuRating
	{
		uint32_t Score = 0;
		GpuRatingSource Source = GpuRatingSource::Memory;
		bool Laptop = false;
	};

	inline constexpr const char* GpuRatingSourceNames[] = { "known model", "shader unit count", "memory size" };

	GpuRating RateGpu(const GpuFacts& gpu);
}
