#include "GameShared/Content/WakingShore.h"
#include "GameShared/World/Level.h"
#include "GameShared/World/LevelBuilder.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <vector>

namespace Game
{
	namespace
	{
		constexpr int32_t ShoreWidth = 44;
		constexpr int32_t ShoreHeight = 100;
		constexpr float TrailWidth = 1.9f;

		struct ShoreLobe
		{
			Vec2 Middle;
			float Radius;
			float Wobble;
		};

		constexpr ShoreLobe ShoreLobes[] = {
			{ { 20.0f, 11.5f }, 6.4f, 0.13f },
			{ { 24.5f, 13.5f }, 4.6f, 0.12f },
			{ { 23.0f, 29.0f }, 7.0f, 0.12f },
			{ { 19.0f, 31.0f }, 4.8f, 0.14f },
			{ { 19.5f, 46.5f }, 7.2f, 0.13f },
			{ { 25.0f, 48.0f }, 4.8f, 0.14f },
			{ { 23.5f, 64.0f }, 7.0f, 0.12f },
			{ { 27.5f, 66.5f }, 4.6f, 0.14f },
			{ { 20.5f, 82.5f }, 8.2f, 0.09f },
			{ { 16.5f, 85.5f }, 5.2f, 0.12f },
			{ { 25.0f, 85.0f }, 5.0f, 0.12f },
		};

		struct ShoreProp
		{
			PropId Id;
			Vec2 Position;
			float Yaw;
		};

		constexpr ShoreProp ShoreProps[] = {
			{ PropId::ObservatoryStatue, ShorePockets[size_t(ShoreStep::Dodge)].Statue, 1.5f * Pi },
			{ PropId::ObservatoryStatue, ShorePockets[size_t(ShoreStep::Shield)].Statue, 1.42f * Pi },
			{ PropId::OakTree, { 15.6f, 14.6f }, 0.7f },
			{ PropId::PineTree, { 27.4f, 12.4f }, 2.4f },
			{ PropId::MossBoulder, { 24.8f, 9.8f }, 1.1f },
			{ PropId::OakTree, { 28.2f, 31.6f }, 3.6f },
			{ PropId::PineTree, { 16.4f, 30.2f }, 5.2f },
			{ PropId::MossBoulder, { 27.6f, 25.2f }, 2.8f },
			{ PropId::OakTree, { 13.8f, 48.6f }, 1.9f },
			{ PropId::PineTree, { 27.9f, 47.2f }, 4.1f },
			{ PropId::MossBoulder, { 15.0f, 42.8f }, 5.0f },
			{ PropId::OakTree, { 18.4f, 66.8f }, 0.2f },
			{ PropId::PineTree, { 30.2f, 64.4f }, 3.0f },
			{ PropId::OakTree, { 13.2f, 82.4f }, 4.4f },
			{ PropId::PineTree, { 28.4f, 81.8f }, 1.2f },
			{ PropId::MossBoulder, { 15.2f, 77.6f }, 0.6f },
			{ PropId::LampPost, { 20.6f, 17.0f }, 0.0f },
			{ PropId::LampPost, { 26.6f, 33.6f }, 0.0f },
			{ PropId::LampPost, { 17.0f, 51.6f }, 0.0f },
			{ PropId::LampPost, { 20.4f, 69.2f }, 0.0f },
		};

		Vec2 CellCenter(int32_t x, int32_t y)
		{
			return { float(x) + 0.5f, float(y) + 0.5f };
		}

		void Paint(TileMap& map, Vec2 from, Vec2 to, float width, TerrainId terrain)
		{
			for (int32_t y = 0; y < map.GetHeight(); y++)
				for (int32_t x = 0; x < map.GetWidth(); x++)
					if (map.GetTerrain(x, y) == TerrainId::Grass && PointSegmentDistance(CellCenter(x, y), from, to) <= width * 0.5f)
						map.At(x, y).Terrain = terrain;
		}
	}

	Level BuildWakingShoreLevel(uint32_t seed)
	{
		LevelBuilder builder(MapKind::WakingShore, seed, ShoreWidth, ShoreHeight, TerrainId::Void);
		TileMap& map = builder.GetMap();
		Random shape(0x3A7E9ull);
		std::vector<Lobe> lobes;
		for (const ShoreLobe& lobe : ShoreLobes)
			lobes.push_back(MakeLobe(shape, lobe.Middle, lobe.Radius, lobe.Wobble));
		for (int32_t y = 0; y < ShoreHeight; y++)
			for (int32_t x = 0; x < ShoreWidth; x++)
				if (std::any_of(lobes.begin(), lobes.end(), [&](const Lobe& lobe) { return lobe.Contains(CellCenter(x, y)); }))
					map.At(x, y).Terrain = TerrainId::Grass;

		const Vec2 spawn = PocketOf(ShoreStep::Walk).Respawn;
		Paint(map, spawn, ShoreBridges[0].From, TrailWidth, TerrainId::Dirt);
		for (size_t i = 0; i + 1 < std::size(ShoreBridges); i++)
			Paint(map, ShoreBridges[i].To, ShoreBridges[i + 1].From, TrailWidth, TerrainId::Dirt);
		Paint(map, ShoreBridges[std::size(ShoreBridges) - 1].To, ShoreGate, TrailWidth, TerrainId::Dirt);
		Paint(map, PocketOf(ShoreStep::Duel).Center, PocketOf(ShoreStep::Duel).Center, 7.6f, TerrainId::Dirt);
		Paint(map, spawn + Vec2(-1.0f, -1.5f), spawn + Vec2(1.5f, -0.5f), 4.2f, TerrainId::Sand);

		std::vector<std::vector<TileCoord>> spans;
		for (const ShoreBridge& bridge : ShoreBridges)
		{
			std::vector<TileCoord>& cells = spans.emplace_back();
			for (int32_t y = 0; y < ShoreHeight; y++)
				for (int32_t x = 0; x < ShoreWidth; x++)
					if (map.GetTerrain(x, y) == TerrainId::Void && PointSegmentDistance(CellCenter(x, y), bridge.From, bridge.To) <= ShoreBridgeWidth * 0.5f)
					{
						map.At(x, y).Terrain = TerrainId::Starpath;
						cells.push_back({ x, y });
					}
			builder.Reserve(bridge.From, 2.2f);
			builder.Reserve(bridge.To, 2.2f);
		}

		builder.SetPlayerSpawn(spawn);
		builder.Reserve(spawn, 2.2f);
		builder.Reserve(ShoreLight, 1.6f);
		builder.Reserve(ShoreGate, 2.6f);
		builder.Reserve(PocketOf(ShoreStep::Duel).Center, 4.6f);
		for (const ShoreProp& prop : ShoreProps)
			builder.Prop(prop.Id, prop.Position, prop.Yaw);
		builder.Dummy({ 16.6f, 47.0f }, { 16.6f, 47.0f });
		builder.Dummy({ 19.2f, 48.6f }, { 19.2f, 48.6f });
		builder.Dummy({ 21.6f, 47.0f }, { 25.4f, 47.0f });
		for (const Vec2 spot : { Vec2(16.6f, 47.0f), Vec2(19.2f, 48.6f), Vec2(21.6f, 47.0f), Vec2(23.5f, 47.0f), Vec2(25.4f, 47.0f) })
			builder.Reserve(spot, 1.2f);

		Random& random = builder.GetRandom();
		constexpr PropId Undergrowth[] = { PropId::Flowers, PropId::Bush, PropId::Mushrooms, PropId::Flowers, PropId::GrassTuft };
		for (int32_t placed = 0, attempt = 0; placed < 34 && attempt < 500; attempt++)
		{
			const Lobe& lobe = lobes[size_t(attempt) % lobes.size()];
			const Vec2 spot = lobe.Middle + FromAngle(random.Float() * 2.0f * Pi) * (lobe.Radius * (0.55f + 0.4f * random.Float()));
			const TileCoord cell = map.CellAt(spot);
			if (map.IsInside(cell.X, cell.Y) && map.GetTerrain(cell.X, cell.Y) == TerrainId::Grass)
				placed += builder.TryProp(Undergrowth[size_t(attempt) % std::size(Undergrowth)], spot, random.Float() * 2.0f * Pi, 0.5f) ? 1 : 0;
		}
		builder.Region(GetMapDef(MapKind::WakingShore).Name, { 1, 1, ShoreWidth - 2, ShoreHeight - 2 });
		builder.SetFloating(std::move(spans));
		builder.SetRounded();
		return builder.Finish();
	}
}
