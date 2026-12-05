#pragma once
#include "Rendering/ObservatoryArt.h"
#include "Rendering/EmberIslandArt.h"
#include "Rendering/LevelArt.h"
#include "Rendering/LakeArt.h"
#include "Rendering/ForgeArt.h"
#include "Rendering/PortalArt.h"
#include "Rendering/TreeArt.h"
#include <GameShared/Content/Brawl.h>
#include <GameShared/World/Level.h>
#include <glm/glm.hpp>
#include <cstdint>
#include <optional>
#include <vector>

namespace Game
{
	class WorldRenderer;

	inline constexpr float CameraFov = 40.0f;
	inline constexpr float CameraHeight = 12.78f;
	inline constexpr float CameraBack = 8.28f;
	inline constexpr float CameraFocusOffset = 0.99f;
	inline constexpr float LavaSurface = -0.3f;
	inline constexpr float LavaHazeLift = 0.12f;
	inline constexpr float LavaHazeStrength = 0.02f;
	inline constexpr float LavaWading = -0.42f;
	inline constexpr float CollapseFallSeconds = 1.1f;
	inline constexpr float RestoreSeconds = 1.3f;

	struct LevelView
	{
		Vec2 Min;
		Vec2 Max;
		Vec2 CameraMin{ -1e9f, -1e9f };
		Vec2 CameraMax{ 1e9f, 1e9f };
		Vec2 Focus;
		float Time = 0.0f;
		int32_t HoveredPortal = -1;
		int32_t ReachablePortal = -1;
		const BrawlStatus* Brawl = nullptr;
		const std::vector<uint8_t>* Risen = nullptr;
		float Restore = 1.0f;
		float Clock = 0.0f;
		bool ForceLeviathan = false;
		bool GateFocus = false;
	};

	class IslandArt
	{
	public:
		void Build(WorldRenderer& renderer, const Level& level);
		void Clear();
		bool IsBuilt() const { return !m_Chunks.empty(); }
		void Draw(WorldRenderer& renderer, const LevelView& view) const;
		std::optional<float> GroundHeight(const BrawlStatus* brawl, float clock, Vec2 position) const;

	private:
		struct Corner
		{
			Vec2 Position;
			float Height = 0.0f;
		};

		struct Cell
		{
			CellCoord Coord;
			Vec2 Seed;
			float Peak = 0.0f;
			Vec2 Slope;
			uint32_t Chunk = 0;
			uint32_t FirstCorner = 0;
			uint32_t CornerCount = 0;
			uint32_t TopMesh = 0;
			uint32_t SkirtMesh = 0;
		};

		struct Lip
		{
			uint32_t Neighbour = UINT32_MAX;
			uint32_t Mesh = 0;
		};

		struct Chunk
		{
			CellCoord Coord;
			glm::vec3 Pivot{ 0.0f };
			Vec2 Min{ 1e9f, 1e9f };
			Vec2 Max{ -1e9f, -1e9f };
			uint32_t Mesh = 0;
			uint32_t Tile = 0;
			bool Coast = false;
			std::vector<uint32_t> Cells;
			std::vector<uint32_t> Neighbours;
			std::vector<Lip> Lips;
		};

		const Cell* FindCell(CellCoord coord) const;
		float SurfaceHeight(const Cell& cell, Vec2 position) const;

		std::vector<Cell> m_Cells;
		std::vector<Corner> m_Corners;
		std::vector<Chunk> m_Chunks;
		std::vector<int32_t> m_Lookup;
		mutable std::vector<uint8_t> m_Solid;
		mutable std::vector<uint8_t> m_Open;
		int32_t m_Width = 0;
		bool m_Frozen = false;
		float m_Sink = 1.8f;
		int32_t m_Height = 0;
	};

	class LevelRenderer
	{
	public:
		void Draw(WorldRenderer& renderer, const Level& level, const LevelView& view);
		float GroundHeight(const Level& level, const BrawlStatus* brawl, Vec2 position, float clock) const;
		bool IsOverSky(const BrawlStatus* brawl, Vec2 position, float clock) const;
		const std::vector<LevelFire>& GetFires() const { return m_Scene.Fires; }
		const std::vector<LevelSpray>& GetSprays() const { return m_Scene.Sprays; }
		const PeakRelief* GetRelief() const { return m_Scene.Relief.IsEmpty() ? nullptr : &m_Scene.Relief; }
		const LakeArt& GetLake() const { return m_Lake; }
		const ForgeArt& GetForge() const { return m_Forge; }
		bool NeedsPrepare(const Level& level) const { return KeyOf(level) != m_Key; }
		void Prepare(WorldRenderer& renderer, const Level& level);

	private:
		struct SceneKey
		{
			const Level* Source = nullptr;
			MapKind Kind = MapKind::Count;
			uint32_t Seed = 0;
			size_t Props = 0;
			size_t Walls = 0;

			bool operator==(const SceneKey&) const = default;
		};

		static SceneKey KeyOf(const Level& level) { return { &level, level.Kind, level.Seed, level.Props.size(), level.Walls.size() }; }
		void DrawTerrain(WorldRenderer& renderer, const Level& level, const LevelView& view) const;
		void DrawLava(WorldRenderer& renderer, const LevelView& view) const;
		void DrawWalls(WorldRenderer& renderer, const Level& level, const LevelView& view) const;
		void DrawProps(WorldRenderer& renderer, const Level& level, const LevelView& view) const;
		void DrawScene(WorldRenderer& renderer, const LevelView& view) const;
		void DrawLoose(WorldRenderer& renderer, const LevelView& view) const;
		void DrawPortals(WorldRenderer& renderer, const Level& level, const LevelView& view) const;
		void DrawFish(WorldRenderer& renderer, const Level& level, const LevelView& view) const;

		SceneKey m_Key;
		LevelScene m_Scene;
		IslandArt m_Island;
		ObservatoryArt m_Hall;
		LakeArt m_Lake;
		ForgeArt m_Forge;
		PortalArt m_Portals;
		TreeArt m_Trees;
		EmberIslandArt m_Ember;
		std::vector<float> m_PropReach;
		std::vector<float> m_PropTop;
		std::vector<glm::vec4> m_LavaRuns;
		bool m_LavaHaze = false;
		float m_LiquidLevel = LavaSurface;
	};

	glm::vec3 ToColor(uint32_t rgb);
}
