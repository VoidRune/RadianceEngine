#include "GameShared/Content/RunMap.h"
#include "GameShared/World/Level.h"
#include "GameShared/World/LevelBuilder.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace Game
{
	namespace
	{
		constexpr int32_t LakeWidth = 64;
		constexpr int32_t LakeHeight = 48;
		constexpr Vec2 Center = { 32.0f, 24.0f };
		constexpr Vec2 WaterAxes = { 27.0f, 16.5f };
		constexpr Vec2 IceAxes = { 21.5f, 12.3f };

		struct Outline
		{
			Vec2 Axes;
			float Phase[3] = {};
			float Wobble = 0.0f;

			float Measure(Vec2 point) const
			{
				const Vec2 offset = point - Center;
				const float angle = std::atan2(offset.y, offset.x);
				const float scale = 1.0f + Wobble * (0.6f * std::sin(3.0f * angle + Phase[0]) + 0.3f * std::sin(5.0f * angle + Phase[1]) + 0.2f * std::sin(8.0f * angle + Phase[2]));
				return Length(Vec2(offset.x / Axes.x, offset.y / Axes.y)) / scale;
			}
		};

		Outline MakeOutline(Random& random, Vec2 axes, float wobble)
		{
			Outline outline{ axes };
			for (float& phase : outline.Phase)
				phase = random.Float() * 2.0f * Pi;
			outline.Wobble = wobble;
			return outline;
		}

		Vec2 OnEllipse(Vec2 axes, float angle, float fraction)
		{
			return Center + Vec2(std::cos(angle) * axes.x, std::sin(angle) * axes.y) * fraction;
		}

		void PlaceGrave(LevelBuilder& builder)
		{
			Random& random = builder.GetRandom();
			const float side = random.Float() < 0.5f ? -1.0f : 1.0f;
			const Vec2 grave = Center + Vec2(side * LakeGraveX, LakeGraveZ);
			const Vec2 bankCentre = Center + Vec2(side * LakeBankX, LakeBankZ);
			for (int32_t row = -5; row <= 5; row++)
				for (int32_t column = -11; column <= 11; column++)
				{
					const Vec2 offset(1.65f * (float(column) + (row % 2 != 0 ? 0.5f : 0.0f)), 1.43f * float(row));
					if (offset.x * offset.x / (LakeBankHalfX * LakeBankHalfX) + offset.y * offset.y / (LakeBankHalfZ * LakeBankHalfZ) < 0.78f)
						builder.Prop(PropId::GraveBank, bankCentre + offset, 0.0f);
				}
			const Vec2 skull = grave + Vec2(-side * 9.0f, LakeSkullZ);
			const float skullYaw = side > 0.0f ? 2.55f : -2.55f;
			const Vec2 snout(std::sin(skullYaw), std::cos(skullYaw));
			builder.Prop(PropId::GraveSkull, skull - snout * (0.3f * LakeSkullScale), skullYaw);
			builder.Prop(PropId::GraveSnout, skull + snout * (1.7f * LakeSkullScale), skullYaw);
			for (int32_t i = 0; i < 12; i++)
			{
				const float angle = Pi * (1.05f + 0.9f * (float(i) + random.Float()) / 12.0f);
				const Vec2 rim(std::cos(angle) * LakeBankHalfX * 1.0f, std::sin(angle) * LakeBankHalfZ * 1.0f);
				builder.Prop(i % 3 == 2 ? PropId::GraveShard : PropId::GraveSlab, bankCentre + rim, random.Float() * 2.0f * Pi);
			}
		}

		void DressShore(LevelBuilder& builder, const LakeLayout& layout, const Outline& water, float pines)
		{
			Random& random = builder.GetRandom();
			for (int32_t i = 0; i < 14; i++)
			{
				const float angle = float(i) * 2.0f * Pi / 14.0f + (random.Float() - 0.5f) * 0.3f;
				const Vec2 shore = OnEllipse(WaterAxes, angle, 1.04f + 0.04f * random.Float());
				const float yaw = random.Float() * 2.0f * Pi;
				if (!layout.InChannel(shore - Center, 2.5f) && layout.TrenchDistance(shore - Center) > 6.0f && !builder.GetMap().IsWalkableAt(shore))
					builder.Prop(PropId::SnowRock, shore, yaw);
			}
			for (int32_t i = 0; i < 8; i++)
			{
				const float angle = float(i) * 2.0f * Pi / 8.0f + Pi / 8.0f;
				const Vec2 spot = OnEllipse(WaterAxes, angle, 1.09f);
				if (!layout.InChannel(spot - Center, 2.5f) && layout.TrenchDistance(spot - Center) > 6.0f && !builder.GetMap().IsWalkableAt(spot))
					builder.Prop(i % 2 == 0 ? PropId::Brazier : PropId::FireBowl, spot, angle);
			}
			for (int32_t y = 1; y < LakeHeight - 1; y += 2)
				for (int32_t x = 1; x < LakeWidth - 1; x += 2)
				{
					const Vec2 point(float(x) + random.Float(), float(y) + random.Float());
					const float distance = water.Measure(point);
					if (distance < 1.18f || random.Float() > pines || layout.InChannel(point - Center, 3.0f) || layout.TrenchDistance(point - Center) < 9.0f)
						continue;
					builder.Prop(PropId::PineTree, point, random.Float() * 2.0f * Pi);
				}
		}

		void PlaceHarbor(LevelBuilder& builder, const LakeLayout& layout)
		{
			const Vec2 pier = layout.PierRoot();
			for (int32_t k = 0; k < 3; k++)
				builder.Prop(PropId::HarborPier, Center + pier + Vec2(0.0f, -1.8f * float(k) - 0.9f), 0.0f);
			builder.Prop(PropId::HarborPost, Center + pier + Vec2(-0.95f, -5.4f), 0.0f);
			builder.Prop(PropId::HarborPost, Center + pier + Vec2(0.95f, -5.4f), 0.0f);
			builder.Prop(PropId::HarborPost, Center + pier + Vec2(-0.95f, -7.2f), 0.0f);
			builder.Prop(PropId::HarborBoat, Center + layout.Boat(), 0.0f);
		}
	}

	LakeLayout MakeLakeLayout(uint32_t seed)
	{
		Random random(uint64_t(seed) * 0x9E3779B97F4A7C15ull ^ 0x7A3E1ull);
		LakeLayout layout;
		layout.Side = random.Float() < 0.5f ? -1.0f : 1.0f;
		layout.Mouth = -7.0f + 6.5f * random.Float();
		const float s = layout.Side;
		const float middle = -6.0f + 9.5f * random.Float();
		const float c = -s;
		float z = -6.0f + 11.0f * random.Float();
		const float xs[] = { 42.0f, 35.0f, 27.5f, 18.5f, 9.5f };
		for (size_t i = 0; i < layout.Trench.size(); i++)
		{
			layout.Trench[i] = { c * xs[i], z };
			z = std::clamp(z + (random.Float() - 0.5f) * 5.0f, -7.0f, 6.0f);
		}
		for (size_t i = 0; i < layout.Trench.size(); i++)
			layout.Route[i] = layout.Trench[i];
		layout.Route[5] = { 0.0f, middle };
		layout.Route[6] = { s * 11.0f, 0.5f * (layout.Mouth + middle) + (random.Float() - 0.5f) * 3.0f };
		layout.Route[7] = { s * 22.0f, layout.Channel(s * 22.0f) };
		layout.Route[8] = { s * 34.0f, layout.Channel(s * 34.0f) };
		layout.Route[9] = { s * 52.0f, layout.Channel(s * 52.0f) };
		return layout;
	}

	Level BuildFrozenLakeLevel(uint32_t seed)
	{
		const LakeLayout layout = MakeLakeLayout(seed);
		LevelBuilder builder(MapKind::FrozenLake, seed, LakeWidth, LakeHeight, TerrainId::Rock);
		Random& random = builder.GetRandom();
		const Outline water = MakeOutline(random, WaterAxes, 0.07f);
		const Outline ice = MakeOutline(random, IceAxes, 0.04f);
		for (int32_t y = 0; y < LakeHeight; y++)
			for (int32_t x = 0; x < LakeWidth; x++)
			{
				const Vec2 point(float(x) + 0.5f, float(y) + 0.5f);
				if (ice.Measure(point) < 1.0f)
					builder.Fill({ x, y, 1, 1 }, TerrainId::Ice);
				else if (water.Measure(point) < 1.0f || layout.InChannel(point - Center))
					builder.Fill({ x, y, 1, 1 }, TerrainId::Icewater);
			}

		const float drift = random.Float() * 2.0f * Pi;
		for (int32_t i = 0; i < 5; i++)
		{
			const float angle = drift + float(i) * 2.0f * Pi / 5.0f + (random.Float() - 0.5f) * 0.6f;
			const Vec2 spot = OnEllipse(IceAxes, angle, 0.42f + 0.3f * random.Float());
			const float radius = 1.3f + 0.7f * random.Float();
			for (int32_t y = int32_t(spot.y - radius) - 1; y <= int32_t(spot.y + radius) + 1; y++)
				for (int32_t x = int32_t(spot.x - radius) - 1; x <= int32_t(spot.x + radius) + 1; x++)
					if (builder.GetMap().GetTerrain(x, y) == TerrainId::Ice && LengthSquared(Vec2(float(x) + 0.5f, float(y) + 0.5f) - spot) < radius * radius)
						builder.Fill({ x, y, 1, 1 }, TerrainId::Snow);
		}

		std::vector<Vec2> pillars;
		for (int32_t attempt = 0; attempt < 200 && pillars.size() < 7; attempt++)
		{
			const Vec2 spot = OnEllipse(IceAxes, random.Float() * 2.0f * Pi, 0.22f + 0.45f * std::sqrt(random.Float()));
			bool spaced = Length(spot - Center) > 3.0f;
			for (const Vec2& other : pillars)
				spaced = spaced && Length(spot - other) > 5.0f;
			if (!spaced)
				continue;
			pillars.push_back(spot);
			builder.Prop(PropId::IcePillar, spot, random.Float() * 2.0f * Pi);
		}

		PlaceGrave(builder);
		DressShore(builder, layout, water, 0.42f);
		PlaceHarbor(builder, layout);

		builder.SetPlayerSpawn(Center);
		builder.Region("The Frozen Lake", { 0, 0, LakeWidth, LakeHeight }, false);
		Level level = builder.Finish();
		level.Bouncy = true;
		return level;
	}

	namespace
	{
		constexpr float FrostSpawnX = 16.0f;
		constexpr Vec2 FrostDoors[DoorSlots] = { { -17.0f, -6.5f }, { -18.5f, 0.0f }, { -17.0f, 6.5f } };
		constexpr Vec2 FrostAltars[] = { { 1.0f, -5.0f }, { 1.0f, 5.0f } };
		constexpr Vec2 ArenaAxes = { 19.0f, 12.0f };
		constexpr float FrostSocketClearance = 10.0f;
		constexpr float FrostSocketSpacing = 6.0f;
		constexpr uint32_t FrostMaxSockets = 16;
		constexpr uint32_t FrostAttempts = 4;
		constexpr uint32_t FrostMinSockets = 3;

		bool IsIceFloor(const TileMap& map, int32_t x, int32_t y)
		{
			return map.IsInside(x, y) && IsBrawlFloor(map.GetTerrain(x, y));
		}

		bool OnIce(const TileMap& map, Vec2 point)
		{
			const TileCoord cell = map.CellAt(point);
			return IsIceFloor(map, cell.X, cell.Y);
		}

		void SealIce(LevelBuilder& builder, Vec2 spawn)
		{
			TileMap& map = builder.GetMap();
			const int32_t width = map.GetWidth();
			const int32_t height = map.GetHeight();
			for (int32_t pass = 0; pass < 3; pass++)
				for (int32_t y = 0; y < height; y++)
					for (int32_t x = 0; x < width; x++)
					{
						if (!IsIceFloor(map, x, y))
							continue;
						int32_t closed = 0;
						for (int32_t dy = -1; dy <= 1; dy++)
							for (int32_t dx = -1; dx <= 1; dx++)
								closed += (dx != 0 || dy != 0) && !IsIceFloor(map, x + dx, y + dy) ? 1 : 0;
						const bool pinched = (!IsIceFloor(map, x - 1, y) && !IsIceFloor(map, x + 1, y)) || (!IsIceFloor(map, x, y - 1) && !IsIceFloor(map, x, y + 1));
						if (closed >= 6 || pinched)
							map.At(x, y).Terrain = TerrainId::Icewater;
					}
			std::vector<uint8_t> reached(size_t(width) * size_t(height), 0);
			std::vector<TileCoord> queue;
			const TileCoord start = map.CellAt(spawn);
			if (IsIceFloor(map, start.X, start.Y))
			{
				queue.push_back(start);
				reached[size_t(start.Y * width + start.X)] = 1;
			}
			for (size_t head = 0; head < queue.size(); head++)
				for (const TileCoord step : { TileCoord{ 1, 0 }, TileCoord{ -1, 0 }, TileCoord{ 0, 1 }, TileCoord{ 0, -1 } })
				{
					const int32_t x = queue[head].X + step.X;
					const int32_t y = queue[head].Y + step.Y;
					if (!IsIceFloor(map, x, y) || reached[size_t(y * width + x)])
						continue;
					reached[size_t(y * width + x)] = 1;
					queue.push_back({ x, y });
				}
			for (int32_t y = 0; y < height; y++)
				for (int32_t x = 0; x < width; x++)
					if (IsIceFloor(map, x, y) && !reached[size_t(y * width + x)])
						map.At(x, y).Terrain = TerrainId::Icewater;
		}

		bool ClearIce(const TileMap& map, Vec2 point, float radius)
		{
			for (int32_t y = int32_t(std::floor(point.y - radius)); y <= int32_t(std::floor(point.y + radius)); y++)
				for (int32_t x = int32_t(std::floor(point.x - radius)); x <= int32_t(std::floor(point.x + radius)); x++)
					if (!IsIceFloor(map, x, y))
						return false;
			return true;
		}

		void PlaceIceSockets(LevelBuilder& builder, Vec2 spawn)
		{
			const Level& level = builder.GetLevel();
			const TileMap& map = level.Map;
			std::vector<Vec2> candidates;
			for (int32_t y = 0; y < map.GetHeight(); y++)
				for (int32_t x = 0; x < map.GetWidth(); x++)
				{
					const Vec2 point(float(x) + 0.5f, float(y) + 0.5f);
					if (!ClearIce(map, point, 1.5f) || LengthSquared(point - spawn) < FrostSocketClearance * FrostSocketClearance)
						continue;
					if (std::none_of(level.Props.begin(), level.Props.end(), [&](const PlacedProp& prop) { return LengthSquared(prop.Position - point) < 4.0f; }))
						candidates.push_back(point);
				}
			std::vector<Vec2> chosen;
			while (chosen.size() < FrostMaxSockets && !candidates.empty())
			{
				float best = -1.0f;
				size_t pick = 0;
				for (size_t i = 0; i < candidates.size(); i++)
				{
					float nearest = LengthSquared(candidates[i] - spawn) * 0.25f;
					for (const Vec2 socket : chosen)
						nearest = std::min(nearest, LengthSquared(candidates[i] - socket));
					if (nearest > best)
					{
						best = nearest;
						pick = i;
					}
				}
				if (!chosen.empty() && best < FrostSocketSpacing * FrostSocketSpacing)
					break;
				chosen.push_back(candidates[pick]);
			}
			for (const Vec2 socket : chosen)
				builder.Socket(socket);
		}

		void IcePatch(LevelBuilder& builder, Vec2 center, float radius, TerrainId from, TerrainId to)
		{
			TileMap& map = builder.GetMap();
			for (int32_t y = int32_t(center.y - radius) - 1; y <= int32_t(center.y + radius) + 1; y++)
				for (int32_t x = int32_t(center.x - radius) - 1; x <= int32_t(center.x + radius) + 1; x++)
					if (map.IsInside(x, y) && map.GetTerrain(x, y) == from && LengthSquared(Vec2(float(x) + 0.5f, float(y) + 0.5f) - center) < radius * radius)
						map.At(x, y).Terrain = to;
		}

		std::optional<Level> TryBuildFrostRoom(MapKind kind, uint32_t seed, uint32_t attempt)
		{
			const uint8_t doors = RoomSeedDoors(seed);
			const bool rest = RoomSeedRest(seed);
			const LakeLayout layout = MakeLakeLayout(seed);
			LevelBuilder builder(kind, seed, LakeWidth, LakeHeight, TerrainId::Rock);
			Random& random = builder.GetRandom();
			for (uint32_t i = 0; i < attempt * 17u; i++)
				random.Next();
			const float s = layout.Side;
			const auto at = [&](float x, float z) { return Center + Vec2(s * x, z); };
			const auto jitter = [&](float amount) { return (random.Float() * 2.0f - 1.0f) * amount; };
			const Outline water = MakeOutline(random, WaterAxes, 0.07f);
			const Vec2 spawn = at(FrostSpawnX, 0.0f);
			std::array<Vec2, DoorSlots> doorAt{};
			for (uint8_t slot = 0; slot < DoorSlots; slot++)
				doorAt[slot] = at(FrostDoors[slot].x, FrostDoors[slot].y);
			std::array<Vec2, std::size(FrostAltars)> altarAt{};
			for (size_t i = 0; i < altarAt.size(); i++)
				altarAt[i] = at(FrostAltars[i].x, FrostAltars[i].y);

			const Outline sheet = MakeOutline(random, ArenaAxes + Vec2(random.Float() * 1.5f, random.Float()), 0.1f);
			std::vector<Lobe> ice;
			const auto lobe = [&](Vec2 middle, float radius, float wobble) { ice.push_back(MakeLobe(random, middle, radius, wobble)); };
			lobe(spawn, 3.5f, 0.1f);
			for (uint8_t slot = 0; slot < DoorSlots; slot++)
				if (doors & (1u << slot))
					lobe(doorAt[slot], 3.0f, 0.06f);
			const float rim = random.Float() < 0.5f ? -1.0f : 1.0f;
			const float bulgeX = jitter(7.0f);
			const float biteX = jitter(6.0f);
			std::vector<std::pair<Vec2, float>> bites;
			lobe(at(bulgeX, rim * (ArenaAxes.y - 2.0f + random.Float())), 3.8f + random.Float(), 0.15f);
			lobe(at(biteX > 0.0f ? biteX - 10.0f : biteX + 10.0f, -rim * (ArenaAxes.y - 2.0f + random.Float())), 3.5f + random.Float(), 0.15f);
			bites.push_back({ at(biteX, -rim * (ArenaAxes.y + 0.8f)), 2.6f + random.Float() * 1.2f });
			if (random.Float() < 0.6f)
				bites.push_back({ at(bulgeX > 0.0f ? bulgeX - 9.0f : bulgeX + 9.0f, rim * (ArenaAxes.y + 0.8f)), 2.2f + random.Float() });

			std::vector<std::pair<Vec2, float>> islets;
			std::vector<std::pair<Vec2, float>> holes;
			std::vector<Vec2> ridge;
			const auto clearOf = [&](Vec2 spot, float radius)
			{
				if (sheet.Measure(spot) > 0.72f || Length(spot - spawn) < radius + 6.5f)
					return false;
				for (const Vec2 door : doorAt)
					if (Length(spot - door) < radius + 5.0f)
						return false;
				for (const Vec2 altar : altarAt)
					if (rest && Length(spot - altar) < radius + 4.0f)
						return false;
				for (const auto& [other, size] : islets)
					if (Length(spot - other) < radius + size + 4.5f)
						return false;
				for (const auto& [other, size] : holes)
					if (Length(spot - other) < radius + size + 4.5f)
						return false;
				return std::none_of(ridge.begin(), ridge.end(), [&](Vec2 rock) { return Length(spot - rock) < radius + 4.5f; });
			};
			const auto pick = [&](std::vector<std::pair<Vec2, float>>& into, size_t wanted, float low, float high)
			{
				for (int32_t t = 0; t < 60 && into.size() < wanted; t++)
				{
					const Vec2 spot = OnEllipse(ArenaAxes, random.Float() * 2.0f * Pi, 0.75f * std::sqrt(random.Float()));
					const float radius = low + (high - low) * random.Float();
					if (clearOf(spot, radius))
						into.push_back({ spot, radius });
				}
			};
			const uint32_t trim = attempt;
			switch (kind)
			{
			case MapKind::FrostShore:
				pick(islets, trim > 1 ? 1u : 2u, 1.8f, 2.6f);
				break;
			case MapKind::RimeGorge:
			{
				const float length = (trim > 1 ? 7.0f : 9.5f) + random.Float() * 2.0f;
				for (int32_t w = 0; w < 2; w++)
				{
					const float side = w == 0 ? rim : -rim;
					const float x = (w == 0 ? 5.0f : -5.5f) + jitter(1.5f);
					const float lean = jitter(0.25f);
					for (float d = 0.0f; d <= length; d += 1.7f)
						ridge.push_back(at(x + lean * d + jitter(0.3f), side * (ArenaAxes.y + 1.0f - d)));
				}
				pick(islets, trim > 0 ? 0u : 1u, 1.6f, 2.0f);
				break;
			}
			default:
				pick(holes, trim > 1 ? 2u : 2u + random.Below(2), 1.4f, 2.1f);
				break;
			}

			TileMap& map = builder.GetMap();
			for (int32_t y = 0; y < LakeHeight; y++)
				for (int32_t x = 0; x < LakeWidth; x++)
				{
					const Vec2 point(float(x) + 0.5f, float(y) + 0.5f);
					if (water.Measure(point) >= 1.0f && !layout.InChannel(point - Center))
						continue;
					const bool frozen = sheet.Measure(point) < 1.0f || std::any_of(ice.begin(), ice.end(), [&](const Lobe& part) { return part.Contains(point); });
					map.At(x, y).Terrain = frozen ? TerrainId::Ice : TerrainId::Icewater;
				}
			for (const auto& [spot, radius] : bites)
				IcePatch(builder, spot, radius, TerrainId::Ice, TerrainId::Icewater);
			for (const auto& [spot, radius] : islets)
				builder.Disc(spot, radius, TerrainId::Rock);
			for (const Vec2 rock : ridge)
				builder.Disc(rock, 1.4f, TerrainId::Rock);
			for (const auto& [spot, radius] : holes)
				IcePatch(builder, spot, radius, TerrainId::Ice, TerrainId::Icewater);

			const uint32_t drifts = kind == MapKind::FrostShore ? 5u : kind == MapKind::RimeGorge ? 2u : 1u;
			const float driftSize = kind == MapKind::FrostShore ? 1.9f : 1.3f;
			for (uint32_t i = 0, tries = 0; i < drifts && tries < drifts * 12u; tries++)
			{
				const Vec2 spot = OnEllipse(ArenaAxes, random.Float() * 2.0f * Pi, 0.85f * std::sqrt(random.Float()));
				if (!OnIce(map, spot))
					continue;
				IcePatch(builder, spot, driftSize + random.Float() * driftSize * 0.5f, TerrainId::Ice, TerrainId::Snow);
				i++;
			}
			for (uint8_t slot = 0; slot < DoorSlots; slot++)
				if (doors & (1u << slot))
				{
					IcePatch(builder, doorAt[slot], 1.7f, TerrainId::Ice, TerrainId::Snow);
					builder.Reserve(doorAt[slot], 2.8f);
				}
			if (rest)
				for (const Vec2 altar : altarAt)
				{
					IcePatch(builder, altar, 1.5f, TerrainId::Ice, TerrainId::Snow);
					builder.Reserve(altar, 2.6f);
				}
			builder.SetPlayerSpawn(spawn);
			builder.Reserve(spawn, 2.5f);
			SealIce(builder, spawn);

			std::vector<Vec2> placed;
			const auto spaced = [&](Vec2 spot, float gap)
			{
				if (!OnIce(map, spot) || LengthSquared(spot - spawn) < 6.0f * 6.0f)
					return false;
				for (uint8_t slot = 0; slot < DoorSlots; slot++)
					if (LengthSquared(spot - doorAt[slot]) < 5.0f * 5.0f)
						return false;
				for (const Vec2 altar : altarAt)
					if (rest && LengthSquared(spot - altar) < 4.0f * 4.0f)
						return false;
				return std::all_of(placed.begin(), placed.end(), [&](Vec2 other) { return LengthSquared(spot - other) >= gap * gap; });
			};
			const auto scatterOnIce = [&](PropId id, uint32_t count, float gap, Vec2 around, float reach)
			{
				for (uint32_t i = 0, tries = 0; i < count && tries < count * 25u; tries++)
				{
					const Vec2 spot = around + FromAngle(random.Float() * 2.0f * Pi) * (reach * std::sqrt(random.Float()));
					if (!spaced(spot, gap) || !builder.TryProp(id, spot, random.Float() * 2.0f * Pi, 0.4f))
						continue;
					placed.push_back(spot);
					i++;
				}
			};
			switch (kind)
			{
			case MapKind::FrostShore:
			{
				scatterOnIce(PropId::SnowRock, trim > 0 ? 1u : 2u, 1.8f, OnEllipse(ArenaAxes, random.Float() * 2.0f * Pi, 0.5f), 2.2f);
				scatterOnIce(PropId::IcePillar, trim > 1 ? 1u : 2u, 6.0f, Center, 9.0f);
				const Vec2 camp = at(FrostSpawnX - 4.5f, (random.Float() < 0.5f ? -1.0f : 1.0f) * 4.0f);
				if (spaced(camp, 3.0f) && builder.TryProp(random.Float() < 0.5f ? PropId::Brazier : PropId::FireBowl, camp, random.Float() * 2.0f * Pi, 0.4f))
					placed.push_back(camp);
				break;
			}
			case MapKind::RimeGorge:
				scatterOnIce(PropId::IcePillar, trim > 1 ? 1u : 2u, 5.0f, Center, 8.0f);
				break;
			default:
				scatterOnIce(PropId::IcePillar, trim > 1 ? 2u : 2u + random.Below(2), 6.0f, Center, 11.0f);
				break;
			}

			for (uint8_t slot = 0; slot < DoorSlots; slot++)
				if ((doors & (1u << slot)) && !OnIce(map, doorAt[slot]))
					return std::nullopt;
			if (rest && !std::all_of(altarAt.begin(), altarAt.end(), [&](Vec2 altar) { return OnIce(map, altar); }))
				return std::nullopt;
			PlaceIceSockets(builder, spawn);
			if (!rest && builder.GetLevel().Sockets.size() < FrostMinSockets && attempt + 1 < FrostAttempts)
				return std::nullopt;

			for (const auto& [spot, radius] : islets)
			{
				const int32_t trees = int32_t(radius * 1.2f);
				for (int32_t i = 0; i < trees; i++)
				{
					const Vec2 tree = spot + FromAngle(random.Float() * 2.0f * Pi) * (radius * 0.55f * std::sqrt(random.Float()));
					if (!map.IsWalkableAt(tree))
						builder.Prop(i == 0 ? PropId::SnowRock : PropId::PineTree, tree, random.Float() * 2.0f * Pi);
				}
			}
			for (size_t i = 0; i < ridge.size(); i++)
				if (!map.IsWalkableAt(ridge[i]))
					builder.Prop(i % 3 == 1 ? PropId::PineTree : PropId::SnowRock, ridge[i] + Vec2(jitter(0.3f), jitter(0.3f)), random.Float() * 2.0f * Pi);
			if (kind == MapKind::BlackIce)
				PlaceGrave(builder);
			DressShore(builder, layout, water, kind == MapKind::FrostShore ? 0.55f : 0.42f);
			if (kind == MapKind::FrostShore)
				PlaceHarbor(builder, layout);
			builder.Region(GetMapDef(kind).Name, { 0, 0, LakeWidth, LakeHeight }, true);
			Level level = builder.Finish();
			level.Bouncy = true;
			level.Doors.assign(doorAt.begin(), doorAt.end());
			level.DoorMask = doors;
			if (rest)
				level.Altars.assign(altarAt.begin(), altarAt.end());
			return level;
		}
	}

	Level BuildFrostRoomLevel(MapKind kind, uint32_t seed)
	{
		for (uint32_t attempt = 0; attempt + 1 < FrostAttempts; attempt++)
			if (std::optional<Level> level = TryBuildFrostRoom(kind, seed, attempt))
				return std::move(*level);
		std::optional<Level> level = TryBuildFrostRoom(kind, seed, FrostAttempts + 2);
		return level ? std::move(*level) : BuildFrozenLakeLevel(seed);
	}
}
