#pragma once
#include "GameShared/Content/Rift.h"
#include "Rendering/Trails.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <functional>
#include <vector>

namespace Game
{
	class WorldRenderer;
	struct SpellMeshes;

	inline constexpr float DarkOrbRadius = 0.4f;
	inline constexpr float DarkOrbLift = 0.62f;
	inline constexpr float DarkRingLift = 0.2f;
	inline constexpr float DarkFadeSeconds = 0.36f;
	inline constexpr float DarkPinch = 0.58f;
	inline constexpr float RiftMeltSeconds = 0.5f;
	inline constexpr glm::vec3 BasicIce{ 0.32f, 0.72f, 1.3f };

	struct IceSliverLook
	{
		glm::vec3 Center{ 0.0f };
		glm::vec3 Forward{ 1.0f, 0.0f, 0.0f };
		float Size = 1.0f;
		float Glow = 0.0f;
		float Dissolve = 0.0f;
		float Ground = 0.0f;
		uint32_t Variant = 0;
	};

	struct RiftSpike
	{
		Vec2 Point;
		float Along = 0.0f;
		float Height = 1.0f;
		float Lean = 0.0f;
		float Yaw = 0.0f;
		uint32_t Row = 0;
		uint32_t Variant = 0;
		bool Sprout = false;
	};

	struct RiftLook
	{
		RiftShape Shape;
		float Stand = RiftStand;
		uint8_t Rows = 0;
		uint8_t Risen = 0;
		float Age = 0.0f;
		uint32_t Seed = 0;
	};

	struct DarkOrbLook
	{
		glm::vec3 Ground{ 0.0f };
		glm::vec3 Normal{ 0.0f, 1.0f, 0.0f };
		glm::vec3 Forward{ 1.0f, 0.0f, 0.0f };
		float Scale = 1.0f;
		float Field = 1.0f;
		float Age = 0.0f;
		float Time = 0.0f;
		float Fade = 0.0f;
		uint32_t Seed = 0;
	};

	void RiftSpikes(const RiftShape& shape, uint32_t row, uint32_t seed, std::vector<RiftSpike>& spikes);
	void DrawIceSliver(WorldRenderer& renderer, const SpellMeshes& meshes, const IceSliverLook& look, uint32_t seed);
	void DrawRift(WorldRenderer& renderer, const SpellMeshes& meshes, const RiftLook& look, const std::function<float(Vec2)>& ground, float lightGain);
	void DrawDarkOrb(WorldRenderer& renderer, const DarkOrbLook& look, float lightGain);
}
