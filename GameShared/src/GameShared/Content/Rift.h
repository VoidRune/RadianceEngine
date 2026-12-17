#pragma once
#include "GameShared/Core/Math.h"
#include "GameShared/World/Shapes.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Game
{
	inline constexpr uint32_t RiftRows = 8;
	inline constexpr float RiftReach = 5.5f;
	inline constexpr float RiftStart = 0.8f;
	inline constexpr float RiftSpeed = 9.0f;
	inline constexpr float RiftNarrow = 0.35f;
	inline constexpr float RiftWide = 1.3f;
	inline constexpr float RiftStand = 1.7f;
	inline constexpr float RiftSettle = 0.2f;
	inline constexpr float RiftTip = 0.62f;
	inline constexpr float RiftTipScale = 1.25f;
	inline constexpr float RiftRime = 1.0f;
	inline constexpr float RiftSplash = 0.25f;
	inline constexpr float RiftFan = 0.42f;

	struct RiftShape
	{
		Vec2 Origin;
		Vec2 Axis{ 1.0f, 0.0f };
		float Area = 1.0f;
		float Width = 1.0f;
		float Length = 1.0f;

		float GetReach() const { return RiftReach * Area * Length; }
		float GetRow(uint32_t row) const { return std::lerp(RiftStart, GetReach(), float(row) / float(RiftRows - 1)); }
		float GetHalfWidth(float along) const { return std::lerp(RiftNarrow, RiftWide, std::clamp(along / GetReach(), 0.0f, 1.0f)) * Area * Width; }
		Vec2 GetPoint(uint32_t row) const { return Origin + Axis * GetRow(row); }

		uint32_t RowNear(float along) const
		{
			const float step = (GetReach() - RiftStart) / float(RiftRows - 1);
			return uint32_t(std::clamp(std::lround((along - RiftStart) / step), 0l, long(RiftRows - 1)));
		}
	};

	inline float RiftSeconds(float area)
	{
		return RiftReach * area / RiftSpeed + RiftStand;
	}

	inline uint8_t CrossedRows(const RiftShape& wave, float before, float front, const RiftShape& standing, float standingFront, uint8_t rows)
	{
		uint8_t crossed = 0;
		for (uint32_t row = 0; row < RiftRows; row++)
		{
			const float along = standing.GetRow(row);
			if ((rows & (1u << row)) == 0 || standingFront - along < RiftSettle * RiftSpeed)
				continue;
			const Vec2 offset = standing.GetPoint(row) - wave.Origin;
			const float reached = Dot(offset, wave.Axis);
			if (reached <= before || reached > front || reached > wave.GetReach())
				continue;
			if (std::abs(Dot(offset, Perpendicular(wave.Axis))) <= wave.GetHalfWidth(reached) + 0.5f * standing.GetHalfWidth(along))
				crossed |= uint8_t(1u << row);
		}
		return crossed;
	}
}
