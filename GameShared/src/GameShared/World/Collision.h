#pragma once
#include "GameShared/Content/Cards.h"
#include "GameShared/World/Level.h"
#include <span>
#include <vector>

namespace Game
{
	struct BodyCircle
	{
		Vec2 Position;
		float Radius = 0.0f;
		Vec2 End;
		bool Capsule = false;
	};

	inline Vec2 NearestOnBody(const BodyCircle& body, Vec2 point)
	{
		return body.Capsule ? Lerp(body.Position, body.End, ClosestPointParameter(body.Position, body.End, point)) : body.Position;
	}

	inline BodyCircle SpikeWall(Vec2 origin, float facing, float scale, float reach)
	{
		const Vec2 axis = FromAngle(facing);
		return { origin + axis * (0.1f * scale), BulwarkRadius * scale, origin + axis * std::max((reach - 0.25f) * scale, 0.2f), true };
	}

	inline void RiftWall(const RiftShape& shape, uint8_t rows, float front, std::vector<BodyCircle>& walls)
	{
		for (uint32_t row = 0; row + 1 < RiftRows; row++)
			if ((rows & (3u << row)) == (3u << row) && front >= shape.GetRow(row + 1))
				walls.push_back({ shape.GetPoint(row), GlacialWallRadius, shape.GetPoint(row + 1), true });
	}

	inline void PrisonRing(Vec2 center, float radius, std::vector<BodyCircle>& walls)
	{
		for (uint32_t i = 0; i < PrisonPosts; i++)
			walls.push_back({ center + FromAngle(2.0f * Pi * float(i) / float(PrisonPosts)) * radius, PrisonPostRadius, center + FromAngle(2.0f * Pi * float(i + 1) / float(PrisonPosts)) * radius, true });
	}

	float CastBodies(Vec2 from, Vec2 to, float radius, std::span<const BodyCircle> bodies);

	inline constexpr float VoidLedge = 0.15f;
	inline constexpr float FallWallGap = 0.3f;

	Vec2 MoveCircle(const Level& level, Vec2 position, float radius, Vec2 delta, std::span<const BodyCircle> bodies = {}, bool overVoid = false);
	Vec2 ResolveCircle(const Level& level, Vec2 position, float radius, bool overVoid = false);
	bool IsOverVoid(const Level& level, Vec2 position);
	const Plateau* RimPlateau(const Level& level);
	Vec2 FallDrift(const Level& level, Vec2 position, Vec2& velocity, float dt);
	bool CrossesVoid(const Level& level, Vec2 from, Vec2 to);
	float GetVoidClearance(const Level& level, Vec2 point, float limit);
	float FloorAt(const TileMap& map, Vec2 position, float fallback = NoFloor);
	float LaunchFloor(const Level& level, Vec2 position, float fallback = NoFloor);
	float CastSegment(const Level& level, Vec2 from, Vec2 to, Block mask, float* floor = nullptr);
	bool HasLineOfFire(const Level& level, Vec2 from, Vec2 to);
	bool IsPathClear(const Level& level, Vec2 from, Vec2 to, float radius);
	float GetClearance(const Level& level, Vec2 point, float limit);
	bool IsFree(const Level& level, Vec2 position, float radius);
}
