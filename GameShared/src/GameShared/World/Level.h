#pragma once
#include "GameShared/Content/Chess.h"
#include "GameShared/Content/Definitions.h"
#include "GameShared/Content/Props.h"
#include "GameShared/Content/Terrain.h"
#include "GameShared/World/Shapes.h"
#include "GameShared/World/TileMap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace Game
{
	enum class MapKind : uint8_t
	{
		Hub,
		Caldera,
		FrozenLake,
		SkyRuins,
		StormPeak,
		ProvingHollow,
		CrystalQuarry,
		GlassTerrace,
		HollowRoom,
		QuarryRoom,
		TerraceRoom,
		FrostShore,
		RimeGorge,
		BlackIce,
		WakingShore,
		Count,
	};

	struct MapDef
	{
		MapKind Id = MapKind::Hub;
		const char* Name = "";
		const char* Description = "";
		uint8_t Salt = 0;
	};

	inline constexpr MapDef Maps[] = {
		{ MapKind::Hub, "Sun's Cradle", "The floating island between battles, with the gate to the master trials and Spellbrawl, the spellbook, the Path, practice dummies and chess.", 2 },
		{ MapKind::Caldera, "Molten Heart", "The Forge of the Titans: an iron mold plate chained above a molten pit. The titan's crucible pours molten metal down a sword-shaped trench, and late in the round the forge floods the plate from the edge inward.", 5 },
		{ MapKind::FrozenLake, "Frozen Lake", "A long frozen lake in a snowy valley. Shoves slide far on the ice, ice pillars bounce you back, and the thin ice gives way into freezing water around the shores and the air holes.", 6 },
		{ MapKind::SkyRuins, "Sky Observatory", "The domed observatory of a vanished sky civilization, high above the clouds. There is no lava, only a long fall: a hole gapes in the middle of its star-chart floor, and the old core's burning field closes in around it.", 7 },
		{ MapKind::StormPeak, "Storm Peak", "A wide summit plateau high above the clouds, crowned by the old Stormcallers' ritual circle and its monoliths. Lightning falls at random, the storm closes in on the circle, and a shove off the edge is a long way down.", 8 },
		{ MapKind::ProvingHollow, "Proving Hollow", "A winding grassy hollow among great oaks, mossy knolls and a still pond, with the guardian stone in a cobbled ring at its far end.", 9 },
		{ MapKind::CrystalQuarry, "Crystal Quarry", "An abandoned quarry that snakes between rock knolls and crystal spires. The lanes are tight and the stone gives cover from beams and arrows.", 10 },
		{ MapKind::GlassTerrace, "Glass Terrace", "A broken terrace of old paving and reflecting pools, open to the sky, with long sightlines and only a few crystal spires to hide behind.", 11 },
		{ MapKind::HollowRoom, "Oakwood Glade", "A small glade of grass, oaks and still water deep in the hollow.", 12 },
		{ MapKind::QuarryRoom, "Quarry Cut", "A tight cut in the old quarry, between rock knolls and crystal spires.", 13 },
		{ MapKind::TerraceRoom, "Terrace Court", "A broken court of the glass terrace, with reflecting pools and fallen columns.", 14 },
		{ MapKind::FrostShore, "Frozen Shore", "The edge of Veyra's lake: snowfields on thick ice, an old pier and the braziers of a fishing camp.", 15 },
		{ MapKind::RimeGorge, "Rime Gorge", "Deeper in: rock ridges split the ice floe into narrow passes.", 16 },
		{ MapKind::BlackIce, "Black Ice", "The heart of the lake: clear black ice over the abyss, open air holes and the old leviathan's grave.", 17 },
		{ MapKind::WakingShore, "The Waking Shore", "Five small islands in the first light, where the Warden teaches every new mage to stand, roll, strike and shield.", 18 },
	};
	static_assert(std::size(Maps) == size_t(MapKind::Count));

	inline constexpr MapKind BrawlMaps[] = { MapKind::Caldera, MapKind::FrozenLake, MapKind::SkyRuins, MapKind::StormPeak };
	inline constexpr MapKind RandomBrawlMap = MapKind::Count;

	inline const MapDef& GetMapDef(MapKind kind)
	{
		return Maps[size_t(kind) < std::size(Maps) ? size_t(kind) : 0];
	}

	inline bool IsBrawlMap(MapKind kind)
	{
		return kind == MapKind::Caldera || kind == MapKind::FrozenLake || kind == MapKind::SkyRuins || kind == MapKind::StormPeak;
	}

	inline bool IsRoomMap(MapKind kind)
	{
		return kind == MapKind::HollowRoom || kind == MapKind::QuarryRoom || kind == MapKind::TerraceRoom;
	}

	inline bool IsFrostRoom(MapKind kind)
	{
		return kind == MapKind::FrostShore || kind == MapKind::RimeGorge || kind == MapKind::BlackIce;
	}

	inline bool IsFrostMap(MapKind kind)
	{
		return kind == MapKind::FrozenLake || IsFrostRoom(kind);
	}

	inline bool IsShardfallMap(MapKind kind)
	{
		return kind == MapKind::ProvingHollow || kind == MapKind::CrystalQuarry || kind == MapKind::GlassTerrace || IsRoomMap(kind) || IsFrostRoom(kind);
	}

	enum class StationKind : uint8_t
	{
		Spellbook,
		CalderaGate,
		WishingVoid,
		Chess,
		Path,
		Count,
	};

	struct StationDef
	{
		StationKind Id = StationKind::Spellbook;
		const char* Name = "";
		const char* Action = "";
		const char* Purpose = "";
		bool Main = false;
	};

	inline constexpr StationDef Stations[] = {
		{ StationKind::Spellbook, "Spellbook", "choose your spells", "Choose your spells", true },
		{ StationKind::CalderaGate, "The Gate", "pick a master trial or a Spellbrawl", "Play: master trials and Spellbrawl", true },
		{ StationKind::WishingVoid, "Wishing Void", "toss a wish into the void", "Toss a wish into the void" },
		{ StationKind::Chess, "Chess Table", "play chess", "Play chess" },
		{ StationKind::Path, "The Path", "shape your talents for trials", "Talent tree for master trials", true },
	};
	static_assert(std::size(Stations) == size_t(StationKind::Count));

	inline const StationDef& GetStation(StationKind kind)
	{
		return Stations[size_t(kind) < std::size(Stations) ? size_t(kind) : 0];
	}

	struct Station
	{
		StationKind Kind = StationKind::Spellbook;
		Vec2 Position;
		float Radius = 2.4f;
	};

	inline constexpr float LakeGraveX = 5.5f;
	inline constexpr float LakeGraveZ = 18.9f;
	inline constexpr float LakeGraveScale = 1.12f;
	inline constexpr float LakeSkullScale = 1.15f;
	inline constexpr float LakeBankX = 5.2f;
	inline constexpr float LakeBankZ = 18.4f;
	inline constexpr float LakeBankHalfX = 15.0f;
	inline constexpr float LakeBankHalfZ = 4.1f;
	inline constexpr float LakeSkullZ = -1.1f;
	inline constexpr float LakeChannelHalf = 5.4f;
	inline constexpr float LakeTrenchHalf = 5.6f;

	struct LakeLayout
	{
		float Side = 1.0f;
		float Mouth = 0.0f;
		std::array<Vec2, 5> Trench{};
		std::array<Vec2, 10> Route{};

		float Channel(float x) const { return Mouth + 1.6f * std::sin((Side * x - 20.0f) * 0.09f); }
		float ChannelHalf(float x) const
		{
			const float t = std::clamp((Side * x - 18.0f) / 8.0f, 0.0f, 1.0f);
			return LakeChannelHalf + 3.2f * (1.0f - t * t * (3.0f - 2.0f * t));
		}
		bool InChannel(Vec2 local, float margin = 0.0f) const
		{
			return Side * local.x > 14.0f && std::abs(local.y - Channel(local.x)) < ChannelHalf(local.x) + margin;
		}
		float TrenchDistance(Vec2 local) const
		{
			float best = 1e9f;
			for (size_t i = 0; i + 1 < Trench.size(); i++)
			{
				const Vec2 a = Trench[i];
				const Vec2 ab = Trench[i + 1] - a;
				const float t = std::clamp(Dot(local - a, ab) / std::max(Dot(ab, ab), 1e-6f), 0.0f, 1.0f);
				best = std::min(best, Length(local - (a + ab * t)));
			}
			return best;
		}
		float PierX() const { return Side * 24.5f; }
		Vec2 PierRoot() const { return { PierX(), Channel(PierX()) + ChannelHalf(PierX()) + 0.4f }; }
		Vec2 Boat() const { return PierRoot() + Vec2(-Side * 2.7f, -2.6f); }
	};

	LakeLayout MakeLakeLayout(uint32_t seed);

	struct PlacedProp
	{
		PropId Id = PropId::Barrel;
		Vec2 Position;
		float Yaw = 0.0f;
		float Base = 0.0f;
	};

	struct WallSegment
	{
		WallId Style = WallId::Stone;
		Vec2 From;
		Vec2 To;
		float Bottom = 0.0f;
		float Base = 0.0f;
	};

	struct Portal
	{
		Vec2 Position;
		Vec2 Destination;
		float DestinationFacing = 0.0f;
		float Radius = 1.6f;
		std::string Label;
		bool Hidden = false;
	};

	struct Region
	{
		std::string Name;
		Vec2 Min;
		Vec2 Max;
		bool EnemySpawns = true;

		bool Contains(Vec2 position) const { return position.x >= Min.x && position.y >= Min.y && position.x < Max.x && position.y < Max.y; }
		float GetArea() const { return (Max.x - Min.x) * (Max.y - Min.y); }
		Vec2 GetCenter() const { return (Min + Max) * 0.5f; }
	};

	struct Roof
	{
		Vec2 Min;
		Vec2 Max;
		float Height = 3.0f;
	};

	struct DummySpot
	{
		Vec2 Position;
		Vec2 Patrol;
		bool Duck = false;
	};

	enum class LandmarkKind : uint8_t
	{
		FallBoard,
		Observatory,
		CatIslet,
	};

	struct Landmark
	{
		LandmarkKind Kind = LandmarkKind::FallBoard;
		Vec2 Position;
		float Radius = 2.0f;
	};

	struct Constellation
	{
		AbilityId Spell = AbilityId::EmberBolt;
		Vec2 Position;
		float Height = 0.0f;
		float Radius = 1.3f;
	};

	struct DriftLane
	{
		Vec2 From;
		Vec2 To;
	};

	struct Tether
	{
		Vec2 From;
		Vec2 To;
		float Sag = 0.5f;
		float Lift = 0.3f;
		float Scale = 1.0f;
	};

	struct ChessSpot
	{
		Vec2 Center;
		float Yaw = 0.0f;
	};

	struct Plateau
	{
		struct Spot
		{
			size_t Index = 0;
			float U = 0.0f;
			float V = 0.0f;
		};

		struct Chasm
		{
			std::vector<Vec2> Spine;
			std::vector<float> Half;
		};

		Vec2 Origin;
		float Spacing = 0.25f;
		int32_t Columns = 0;
		int32_t Rows = 0;
		std::vector<float> Rim;
		Vec2 Center;
		float Ritual = 0.0f;
		std::vector<Vec2> Corners;
		std::vector<Chasm> Chasms;

		bool IsEmpty() const { return Rim.empty(); }

		float ChasmDistance(Vec2 position) const
		{
			float nearest = 1e9f;
			for (const Chasm& chasm : Chasms)
				for (size_t k = 0; k + 1 < chasm.Spine.size(); k++)
				{
					const Vec2 a = chasm.Spine[k];
					const Vec2 along = chasm.Spine[k + 1] - a;
					const float t = std::clamp(Dot(position - a, along) / std::max(LengthSquared(along), 1e-8f), 0.0f, 1.0f);
					nearest = std::min(nearest, Length(position - a - along * t) - std::lerp(chasm.Half[k], chasm.Half[k + 1], t));
				}
			return nearest;
		}

		Spot Locate(Vec2 position) const
		{
			const float gx = std::clamp((position.x - Origin.x) / Spacing, 0.0f, float(Columns - 1) - 1e-3f);
			const float gy = std::clamp((position.y - Origin.y) / Spacing, 0.0f, float(Rows - 1) - 1e-3f);
			const int32_t i = int32_t(gx);
			const int32_t j = int32_t(gy);
			return { size_t(j) * size_t(Columns) + size_t(i), gx - float(i), gy - float(j) };
		}

		float Read(const std::vector<float>& grid, const Spot& spot) const
		{
			const float* row = grid.data() + spot.Index;
			const float* next = row + Columns;
			return std::lerp(std::lerp(row[0], row[1], spot.U), std::lerp(next[0], next[1], spot.U), spot.V);
		}

		float RimDistance(Vec2 position) const { return Read(Rim, Locate(position)); }

		Vec2 Gradient(const std::vector<float>& grid, Vec2 position) const
		{
			const float h = Spacing * 0.5f;
			const float dx = Read(grid, Locate(position + Vec2(h, 0.0f))) - Read(grid, Locate(position - Vec2(h, 0.0f)));
			const float dy = Read(grid, Locate(position + Vec2(0.0f, h))) - Read(grid, Locate(position - Vec2(0.0f, h)));
			return Vec2(dx, dy) / (2.0f * h);
		}
	};

	inline constexpr float RotundaRadius = 13.5f;
	inline constexpr float RotundaHole = 4.0f;
	inline constexpr float RotundaWallDepth = 1.0f;
	inline constexpr float RotundaDoorHalf = 1.2f;
	inline constexpr float RotundaBayDegrees = 17.2f;
	inline constexpr float RotundaDoorAngle = 12.6f;
	inline constexpr float RotundaSouthBalcony = -42.0f;
	inline constexpr int32_t RotundaBaysPerSide = 7;
	inline constexpr int32_t RotundaNicheBayA = 1;
	inline constexpr int32_t RotundaNicheBayB = 3;
	inline constexpr int32_t RotundaDoorBay = 4;
	inline constexpr int32_t RotundaStepBay = 6;

	inline float RotundaBayAngle(int32_t bay, float side)
	{
		return (90.0f - side * (float(bay) + 0.5f) * RotundaBayDegrees) * 3.14159265f / 180.0f;
	}

	struct Rotunda
	{
		struct Balcony
		{
			Vec2 Center;
			float Radius = 2.4f;
			float Angle = 0.0f;
		};

		Plateau Outline;
		std::vector<Balcony> Balconies;
		Vec2 Center;
		float Radius = RotundaRadius;
		float HoleRadius = RotundaHole;

		bool IsEmpty() const { return Outline.IsEmpty(); }
	};

	inline Vec2 ChessSquareCenter(const ChessSpot& spot, int32_t file, int32_t rank)
	{
		const Vec2 ranks = FromAngle(spot.Yaw);
		return spot.Center + ranks * ((float(rank) - 3.5f) * Chess::SquareSize) + Vec2(ranks.y, -ranks.x) * ((float(file) - 3.5f) * Chess::SquareSize);
	}

	enum class BoundaryKind : uint8_t
	{
		Ledge,
		Void,
		Blocked,
	};

	struct Boundary
	{
		Vec2 From;
		Vec2 To;
		Vec2 Inside;
		BoundaryKind Kind = BoundaryKind::Ledge;
	};

	struct TileRect
	{
		int32_t X = 0;
		int32_t Y = 0;
		int32_t Width = 0;
		int32_t Height = 0;

		int32_t Right() const { return X + Width; }
		int32_t Top() const { return Y + Height; }
		Vec2 GetCenter() const { return { float(X) + float(Width) * 0.5f, float(Y) + float(Height) * 0.5f }; }
		bool Contains(int32_t x, int32_t y) const { return x >= X && y >= Y && x < Right() && y < Top(); }
		TileRect Shrink(int32_t amount) const { return { X + amount, Y + amount, Width - 2 * amount, Height - 2 * amount }; }
	};

	struct Level
	{
		MapKind Kind = MapKind::Hub;
		uint32_t Seed = 0;
		TileMap Map;
		std::vector<PlacedProp> Props;
		std::vector<WallSegment> Walls;
		std::vector<Portal> Portals;
		std::vector<Region> Regions;
		std::vector<Station> Stations;
		std::vector<Vec2> SpawnPoints;
		std::vector<Vec2> Sockets;
		std::vector<Roof> Roofs;
		std::vector<DummySpot> Dummies;
		std::vector<Landmark> Landmarks;
		std::vector<Constellation> Constellations;
		std::vector<DriftLane> DriftLanes;
		std::vector<Tether> Tethers;
		std::vector<TileRect> Railings;
		std::optional<ChessSpot> ChessTable;
		std::vector<Boundary> Boundaries;
		Plateau Peak;
		Rotunda Hall;
		bool Rounded = false;
		bool Floating = false;
		bool Bouncy = false;
		bool Skyborne = false;
		Vec2 PlayerSpawn;
		Vec2 BossArena;
		float BossArenaRadius = 0.0f;
		std::vector<Vec2> Doors;
		uint8_t DoorMask = 0;
		std::vector<Vec2> Altars;
		std::vector<Shape> Shapes;
		std::vector<uint32_t> BucketStart;
		std::vector<uint32_t> BucketShapes;
		std::vector<uint32_t> ShapeProps;
		std::vector<uint8_t> Sunk;
		std::vector<std::vector<TileCoord>> Spans;
		std::vector<uint32_t> SpanShapes;
		uint8_t OpenSpans = 0;

		void Finalize();
		void SetOpenSpans(uint8_t mask);
		const Portal* FindPortal(uint32_t index) const { return index < Portals.size() ? &Portals[index] : nullptr; }
		const Station* FindStation(StationKind kind) const
		{
			for (const Station& station : Stations)
				if (station.Kind == kind)
					return &station;
			return nullptr;
		}
		const Landmark* FindLandmark(LandmarkKind kind) const
		{
			for (const Landmark& landmark : Landmarks)
				if (landmark.Kind == kind)
					return &landmark;
			return nullptr;
		}
		const Region* FindRegion(Vec2 position) const
		{
			for (const Region& region : Regions)
				if (region.Contains(position))
					return &region;
			return nullptr;
		}

		template<typename Function>
		void ForEachShape(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY, Function&& function) const
		{
			minX = std::max(minX, 0);
			minY = std::max(minY, 0);
			maxX = std::min(maxX, Map.GetWidth() - 1);
			maxY = std::min(maxY, Map.GetHeight() - 1);
			for (int32_t y = minY; y <= maxY; y++)
				for (int32_t x = minX; x <= maxX; x++)
				{
					const size_t tile = size_t(y) * size_t(Map.GetWidth()) + size_t(x);
					for (uint32_t i = BucketStart[tile]; i < BucketStart[tile + 1]; i++)
						if (Sunk.empty() || !Sunk[BucketShapes[i]])
							function(Shapes[BucketShapes[i]]);
				}
		}
	};

	void AppendPropShapes(const PlacedProp& prop, std::vector<Shape>& shapes);
	Shape MakeWallShape(const WallSegment& wall);
	Level BuildLevel(MapKind kind, uint32_t seed);
	Level BuildHubLevel(uint32_t seed);
	Level BuildCalderaLevel(uint32_t seed);
	Level BuildFrozenLakeLevel(uint32_t seed);
	Level BuildSkyRuinsLevel(uint32_t seed);
	Level BuildStormPeakLevel(uint32_t seed);
	Level BuildProvingHollowLevel(uint32_t seed);
	Level BuildCrystalQuarryLevel(uint32_t seed);
	Level BuildGlassTerraceLevel(uint32_t seed);
	Level BuildShardRoomLevel(MapKind kind, uint32_t seed);
	Level BuildFrostRoomLevel(MapKind kind, uint32_t seed);
	Level BuildWakingShoreLevel(uint32_t seed);
}
