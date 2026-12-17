#include "Effects.h"
#include "Rendering/Models.h"
#include "Rendering/SpellVisuals.h"
#include "Rendering/WorldRenderer.h"
#include <GameShared/Content/Brawl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

namespace Game
{
	namespace
	{
		constexpr float FullSphere = 3.14159265f;
		constexpr float IceCrumbleSeconds = 0.55f;
		constexpr glm::vec3 Up{ 0.0f, 1.0f, 0.0f };

		struct FxLayer
		{
			ParticleKind Kind = ParticleKind::Glow;
			float Count = 0.0f;
			float Density = 0.0f;
			SpawnShape Shape = SpawnShape::Sphere;
			bool Outward = false;
			bool Aimed = false;
			float Radius = 0.0f;
			glm::vec3 Direction{ 0.0f, 1.0f, 0.0f };
			float Cone = FullSphere;
			glm::vec2 Speed{ 0.0f };
			glm::vec2 Life{ 0.5f, 1.0f };
			glm::vec2 Size{ 0.1f, 0.2f };
			glm::vec3 Tint{ 1.0f };
			float Inherit = 0.0f;
			float Lift = 0.0f;
		};

		using FxLayers = std::vector<FxLayer>;

		void SetColors(ParticleMaterial& material, const glm::vec4& a, const glm::vec4& b, const glm::vec4& c, const glm::vec4& d, const glm::vec4& times)
		{
			material.Colors[0] = a;
			material.Colors[1] = b;
			material.Colors[2] = c;
			material.Colors[3] = d;
			material.ColorTimes = times;
		}

		const std::array<FxLayers, size_t(Fx::Count)>& FxTable()
		{
			static const std::array<FxLayers, size_t(Fx::Count)> table = []
			{
				using K = ParticleKind;
				std::array<FxLayers, size_t(Fx::Count)> fx;
				const auto set = [&](Fx id, FxLayers layers) { fx[size_t(id)] = std::move(layers); };

				set(Fx::Campfire, {
					{ .Kind = K::Fire, .Count = 60.0f, .Radius = 0.26f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.35f, 0.9f }, .Life = { 0.4f, 0.75f }, .Size = { 0.2f, 0.36f } },
					{ .Kind = K::Ember, .Count = 9.0f, .Radius = 0.22f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.8f, 2.2f }, .Life = { 0.8f, 1.6f }, .Size = { 0.02f, 0.035f } },
					{ .Kind = K::Smoke, .Count = 5.0f, .Radius = 0.22f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.4f, 0.8f }, .Life = { 1.6f, 2.6f }, .Size = { 0.35f, 0.7f }, .Tint = { 0.6f, 0.6f, 0.6f } },
				});
				set(Fx::LanternFlame, {
					{ .Kind = K::Fire, .Count = 6.0f, .Radius = 0.025f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.25f, .Speed = { 0.05f, 0.15f }, .Life = { 0.25f, 0.4f }, .Size = { 0.07f, 0.1f }, .Tint = { 0.9f, 0.85f, 0.75f } },
				});
				set(Fx::TorchFlame, {
					{ .Kind = K::Fire, .Count = 26.0f, .Radius = 0.05f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.2f, 0.5f }, .Life = { 0.3f, 0.5f }, .Size = { 0.1f, 0.16f } },
					{ .Kind = K::Ember, .Count = 4.0f, .Radius = 0.05f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.6f, 1.6f }, .Life = { 0.6f, 1.2f }, .Size = { 0.015f, 0.025f } },
				});
				set(Fx::CandleFlame, {
					{ .Kind = K::Fire, .Count = 4.0f, .Radius = 0.008f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.2f, .Speed = { 0.03f, 0.08f }, .Life = { 0.18f, 0.28f }, .Size = { 0.035f, 0.05f }, .Tint = { 0.9f, 0.85f, 0.75f } },
				});
				set(Fx::EmberTrail, {
					{ .Kind = K::EmberFlame, .Count = 40.0f, .Density = 7.0f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.1f, .Cone = 0.4f, .Speed = { 1.5f, 3.5f }, .Life = { 0.14f, 0.28f }, .Size = { 0.19f, 0.3f } },
					{ .Kind = K::Ember, .Count = 22.0f, .Density = 2.5f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.08f, .Cone = 0.9f, .Speed = { 1.5f, 4.0f }, .Life = { 0.25f, 0.55f }, .Size = { 0.018f, 0.032f } },
				});
				set(Fx::FireballWake, {
					{ .Kind = K::HueFlame, .Count = 40.0f, .Density = 7.0f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.1f, .Cone = 0.4f, .Speed = { 1.5f, 3.5f }, .Life = { 0.16f, 0.32f }, .Size = { 0.19f, 0.3f } },
					{ .Kind = K::HueSpark, .Count = 22.0f, .Density = 2.5f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.1f, .Cone = 0.9f, .Speed = { 1.5f, 4.0f }, .Life = { 0.25f, 0.55f }, .Size = { 0.018f, 0.032f } },
				});
				set(Fx::FireTrail, {
					{ .Kind = K::Fire, .Count = 45.0f, .Density = 6.0f, .Shape = SpawnShape::Segment, .Radius = 0.06f, .Speed = { 0.2f, 0.8f }, .Life = { 0.2f, 0.38f }, .Size = { 0.14f, 0.24f }, .Inherit = -0.06f },
					{ .Kind = K::Ember, .Count = 18.0f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Speed = { 0.5f, 1.5f }, .Life = { 0.4f, 0.9f }, .Size = { 0.025f, 0.04f }, .Inherit = 0.15f },
					{ .Kind = K::Smoke, .Count = 14.0f, .Density = 1.5f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Speed = { 0.1f, 0.4f }, .Life = { 0.5f, 0.9f }, .Size = { 0.15f, 0.25f } },
				});
				set(Fx::FrostTrail, {
					{ .Kind = K::Frost, .Count = 16.0f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Radius = 0.12f, .Speed = { 0.1f, 0.5f }, .Life = { 0.3f, 0.6f }, .Size = { 0.15f, 0.25f }, .Tint = { 0.6f, 0.6f, 0.6f } },
					{ .Kind = K::IceShard, .Count = 10.0f, .Density = 1.0f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.5f, 1.5f }, .Life = { 0.4f, 0.8f }, .Size = { 0.04f, 0.07f } },
				});
				set(Fx::BoltTrail, {
					{ .Kind = K::Lightning, .Count = 60.0f, .Density = 8.0f, .Shape = SpawnShape::Segment, .Radius = 0.05f, .Speed = { 1.0f, 3.0f }, .Life = { 0.12f, 0.25f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::IceTrail, {
					{ .Kind = K::Frost, .Count = 30.0f, .Density = 6.0f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Speed = { 0.1f, 0.4f }, .Life = { 0.25f, 0.5f }, .Size = { 0.1f, 0.18f } },
					{ .Kind = K::IceShard, .Count = 12.0f, .Density = 1.5f, .Shape = SpawnShape::Segment, .Radius = 0.06f, .Speed = { 0.3f, 1.2f }, .Life = { 0.3f, 0.6f }, .Size = { 0.035f, 0.06f } },
				});
				set(Fx::ArrowTrail, {
					{ .Kind = K::Glow, .Density = 6.0f, .Shape = SpawnShape::Segment, .Life = { 0.12f, 0.2f }, .Size = { 0.035f, 0.05f }, .Tint = { 0.6f, 0.57f, 0.48f } },
				});
				set(Fx::PoisonTrail, {
					{ .Kind = K::Poison, .Count = 20.0f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Speed = { 0.2f, 0.8f }, .Life = { 0.4f, 0.8f }, .Size = { 0.05f, 0.09f } },
				});
				set(Fx::ArcaneTrail, {
					{ .Kind = K::Arcane, .Count = 30.0f, .Density = 4.0f, .Shape = SpawnShape::Segment, .Radius = 0.12f, .Speed = { 0.2f, 0.7f }, .Life = { 0.3f, 0.6f }, .Size = { 0.07f, 0.12f } },
				});
				set(Fx::ShardTrail, {
					{ .Kind = K::IceShard, .Count = 10.0f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Speed = { 0.3f, 1.0f }, .Life = { 0.3f, 0.5f }, .Size = { 0.04f, 0.06f } },
					{ .Kind = K::Frost, .Count = 15.0f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.1f, 0.3f }, .Life = { 0.25f, 0.45f }, .Size = { 0.1f, 0.16f } },
				});

				set(Fx::Explosion, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 1.1f, 1.1f } },
					{ .Kind = K::Fire, .Count = 8.0f, .Radius = 0.2f, .Speed = { 0.0f, 0.5f }, .Life = { 0.25f, 0.4f }, .Size = { 0.45f, 0.6f }, .Tint = { 0.55f, 0.55f, 0.55f } },
					{ .Kind = K::Fire, .Count = 36.0f, .Outward = true, .Radius = 0.45f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.5f, .Speed = { 1.2f, 3.2f }, .Life = { 0.3f, 0.55f }, .Size = { 0.28f, 0.45f }, .Tint = { 0.6f, 0.6f, 0.6f } },
					{ .Kind = K::Ember, .Count = 30.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 4.0f, 9.0f }, .Life = { 0.5f, 1.2f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Spark, .Count = 18.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 0.6f, .Speed = { 6.0f, 12.0f }, .Life = { 0.4f, 0.9f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Smoke, .Count = 18.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.5f, .Speed = { 0.5f, 1.5f }, .Life = { 1.0f, 1.8f }, .Size = { 0.45f, 0.8f } },
				});
				set(Fx::MeteorImpact, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.14f, 0.14f }, .Size = { 1.3f, 1.3f }, .Tint = { 0.55f, 0.45f, 0.35f } },
					{ .Kind = K::Spark, .Count = 34.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.75f, .Speed = { 6.0f, 13.0f }, .Life = { 0.5f, 1.1f }, .Size = { 0.03f, 0.055f } },
					{ .Kind = K::Ember, .Count = 30.0f, .Outward = true, .Radius = 0.7f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 2.0f, 5.5f }, .Life = { 0.9f, 1.8f }, .Size = { 0.03f, 0.05f } },
				});
				set(Fx::CometDebris, {
					{ .Kind = K::Ember, .Count = 14.0f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Radius = 0.04f, .Speed = { 0.2f, 0.8f }, .Life = { 0.25f, 0.55f }, .Size = { 0.02f, 0.035f }, .Inherit = 0.1f },
					{ .Kind = K::Smoke, .Count = 6.0f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.05f, .Speed = { 0.1f, 0.4f }, .Life = { 0.5f, 0.9f }, .Size = { 0.12f, 0.22f }, .Tint = { 0.8f, 0.8f, 0.8f } },
				});
				set(Fx::FrostNova, {
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.4f, 0.4f }, .Size = { 4.4f, 4.4f }, .Tint = { 0.5f, 0.9f, 1.6f }, .Lift = -0.45f },
					{ .Kind = K::Frost, .Count = 46.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 0.15f, 0.0f }, .Cone = 0.2f, .Speed = { 4.0f, 7.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.3f, 0.5f }, .Tint = { 0.6f, 0.6f, 0.6f } },
					{ .Kind = K::IceShard, .Count = 40.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.3f, .Speed = { 5.0f, 9.0f }, .Life = { 0.5f, 1.0f }, .Size = { 0.05f, 0.09f } },
				});
				set(Fx::FrostBurst, {
					{ .Kind = K::IceShard, .Count = 14.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 0.8f, .Speed = { 2.0f, 5.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.04f, 0.07f } },
					{ .Kind = K::Frost, .Count = 10.0f, .Radius = 0.2f, .Speed = { 0.5f, 1.5f }, .Life = { 0.3f, 0.6f }, .Size = { 0.2f, 0.35f } },
				});
				set(Fx::LightningBurst, {
					{ .Kind = K::Lightning, .Count = 28.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 4.0f, 9.0f }, .Life = { 0.15f, 0.35f }, .Size = { 0.025f, 0.04f } },
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.45f, 0.45f }, .Tint = { 0.35f, 0.5f, 1.0f } },
				});
				set(Fx::ArrowImpact, {
					{ .Kind = K::Dust, .Count = 4.0f, .Radius = 0.1f, .Speed = { 0.3f, 0.8f }, .Life = { 0.3f, 0.5f }, .Size = { 0.12f, 0.2f } },
					{ .Kind = K::Spark, .Count = 6.0f, .Outward = true, .Radius = 0.05f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 1.0f, .Speed = { 2.0f, 4.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.02f, 0.03f }, .Tint = { 0.8f, 0.8f, 0.8f } },
				});
				set(Fx::PoisonSplash, {
					{ .Kind = K::Poison, .Count = 18.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 0.8f, .Speed = { 1.0f, 3.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.05f, 0.09f } },
				});
				set(Fx::ArcaneBurst, {
					{ .Kind = K::Arcane, .Count = 24.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 1.5f, 4.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.07f, 0.12f } },
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.14f, 0.14f }, .Size = { 0.6f, 0.6f }, .Tint = { 0.5f, 0.3f, 1.0f } },
				});
				set(Fx::BombBurst, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.55f, 0.55f }, .Tint = { 0.6f, 0.4f, 0.25f } },
					{ .Kind = K::Fire, .Count = 24.0f, .Outward = true, .Radius = 0.35f, .Direction = { 0.0f, 0.7f, 0.0f }, .Cone = 0.5f, .Speed = { 1.2f, 3.0f }, .Life = { 0.25f, 0.45f }, .Size = { 0.2f, 0.34f }, .Tint = { 0.6f, 0.6f, 0.6f } },
					{ .Kind = K::Ember, .Count = 20.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 3.5f, 7.0f }, .Life = { 0.4f, 0.9f }, .Size = { 0.03f, 0.045f } },
					{ .Kind = K::Smoke, .Count = 10.0f, .Outward = true, .Radius = 0.35f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.5f, .Speed = { 0.4f, 1.2f }, .Life = { 0.8f, 1.4f }, .Size = { 0.4f, 0.65f } },
				});
				set(Fx::SulfurFlame, {
					{ .Kind = K::SulfurFire, .Count = 70.0f, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.28f, .Speed = { 0.7f, 1.5f }, .Life = { 0.45f, 0.85f }, .Size = { 0.3f, 0.55f } },
					{ .Kind = K::Dust, .Count = 3.0f, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.2f, 0.5f }, .Life = { 2.0f, 3.5f }, .Size = { 0.4f, 0.9f }, .Tint = { 1.5f, 1.45f, 1.05f } },
				});
				set(Fx::VentSteam, {
					{ .Kind = K::Dust, .Count = 22.0f, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.6f, 1.4f }, .Life = { 0.8f, 1.4f }, .Size = { 0.3f, 0.6f }, .Tint = { 2.2f, 2.2f, 2.3f } },
				});
				set(Fx::GeyserBlast, {
					{ .Kind = K::Dust, .Count = 46.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.22f, .Speed = { 4.0f, 9.0f }, .Life = { 0.9f, 1.6f }, .Size = { 0.5f, 1.2f }, .Tint = { 2.4f, 2.4f, 2.5f } },
					{ .Kind = K::Dust, .Count = 18.0f, .Outward = true, .Radius = 0.8f, .Direction = { 0.0f, 0.25f, 0.0f }, .Cone = 0.6f, .Speed = { 1.5f, 3.5f }, .Life = { 0.6f, 1.2f }, .Size = { 0.4f, 0.8f }, .Tint = { 2.0f, 2.0f, 2.1f } },
				});
				set(Fx::LavaFountain, {
					{ .Kind = K::Fire, .Count = 70.0f, .Radius = 0.5f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.22f, .Speed = { 4.0f, 8.0f }, .Life = { 0.6f, 1.0f }, .Size = { 0.35f, 0.6f } },
					{ .Kind = K::Ember, .Count = 40.0f, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 6.0f, 12.0f }, .Life = { 1.0f, 2.0f }, .Size = { 0.04f, 0.07f } },
					{ .Kind = K::Smoke, .Count = 6.0f, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.2f, .Speed = { 1.5f, 3.0f }, .Life = { 2.5f, 4.0f }, .Size = { 1.2f, 2.2f }, .Tint = { 0.5f, 0.45f, 0.45f } },
				});
				set(Fx::AshFall, {
					{ .Kind = K::Snow, .Count = 110.0f, .Shape = SpawnShape::Disc, .Radius = 16.0f, .Direction = { 0.15f, -1.0f, 0.05f }, .Cone = 0.25f, .Speed = { 0.3f, 0.6f }, .Life = { 6.0f, 8.0f }, .Size = { 0.025f, 0.045f }, .Tint = { 0.34f, 0.32f, 0.32f } },
				});
				set(Fx::EmberDrift, {
					{ .Kind = K::Ember, .Count = 40.0f, .Shape = SpawnShape::Disc, .Radius = 14.0f, .Direction = { 0.05f, 1.0f, -0.08f }, .Cone = 0.35f, .Speed = { 0.5f, 1.4f }, .Life = { 2.0f, 4.0f }, .Size = { 0.015f, 0.03f } },
				});
				set(Fx::LavaSplash, {
					{ .Kind = K::Fire, .Count = 10.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.8f, 2.0f }, .Life = { 0.25f, 0.45f }, .Size = { 0.14f, 0.24f } },
					{ .Kind = K::Ember, .Count = 14.0f, .Outward = true, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.55f, .Speed = { 2.0f, 4.5f }, .Life = { 0.5f, 1.0f }, .Size = { 0.025f, 0.045f } },
				});
				set(Fx::ForgeSmoke, {
					{ .Kind = K::Smoke, .Count = 2.2f, .Shape = SpawnShape::Disc, .Radius = 1.4f, .Direction = { 0.08f, 1.0f, 0.04f }, .Cone = 0.3f, .Speed = { 0.5f, 1.1f }, .Life = { 4.0f, 6.5f }, .Size = { 1.6f, 3.2f }, .Tint = { 0.32f, 0.27f, 0.27f } },
					{ .Kind = K::Ember, .Count = 3.0f, .Shape = SpawnShape::Disc, .Radius = 1.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 1.0f, 2.6f }, .Life = { 1.2f, 2.4f }, .Size = { 0.03f, 0.05f } },
				});
				set(Fx::FallSpray, {
					{ .Kind = K::Ember, .Count = 22.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 1.5f, 4.0f }, .Life = { 0.5f, 1.1f }, .Size = { 0.025f, 0.05f } },
					{ .Kind = K::Fire, .Count = 8.0f, .Shape = SpawnShape::Disc, .Radius = 0.5f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.4f, 1.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.25f, 0.45f } },
					{ .Kind = K::Smoke, .Count = 1.6f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.6f, 1.2f }, .Life = { 3.0f, 5.0f }, .Size = { 1.2f, 2.4f }, .Tint = { 0.35f, 0.29f, 0.28f } },
				});
				set(Fx::AuraEmberHands, {
					{ .Kind = K::Fire, .Count = 35.0f, .Density = 5.0f, .Shape = SpawnShape::Segment, .Radius = 0.03f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.45f, .Speed = { 0.15f, 0.45f }, .Life = { 0.16f, 0.3f }, .Size = { 0.08f, 0.13f }, .Tint = { 0.6f, 0.6f, 0.6f } },
					{ .Kind = K::Ember, .Count = 6.2f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Radius = 0.04f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 0.4f, 1.1f }, .Life = { 0.45f, 0.9f }, .Size = { 0.012f, 0.022f } },
				});
				set(Fx::AuraEmberMantle, {
					{ .Kind = K::Fire, .Count = 16.2f, .Density = 1.5f, .Shape = SpawnShape::Segment, .Radius = 0.05f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.3f, 0.7f }, .Life = { 0.18f, 0.34f }, .Size = { 0.07f, 0.12f }, .Tint = { 0.5f, 0.5f, 0.5f } },
				});
				set(Fx::AuraEmberRise, {
					{ .Kind = K::Ember, .Count = 11.2f, .Shape = SpawnShape::Disc, .Radius = 0.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.45f, .Speed = { 0.5f, 1.2f }, .Life = { 0.8f, 1.5f }, .Size = { 0.012f, 0.024f } },
				});
				set(Fx::AuraAstralDust, {
					{ .Kind = K::Mote, .Count = 7.5f, .Density = 7.0f, .Shape = SpawnShape::Segment, .Radius = 0.02f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.03f, 0.12f }, .Life = { 0.45f, 0.85f }, .Size = { 0.022f, 0.04f }, .Tint = { 0.85f, 0.75f, 1.1f } },
					{ .Kind = K::Arcane, .Count = 3.8f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.03f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.05f, 0.2f }, .Life = { 0.4f, 0.7f }, .Size = { 0.04f, 0.07f }, .Tint = { 0.45f, 0.45f, 0.45f } },
				});
				set(Fx::AuraCrownMist, {
					{ .Kind = K::Arcane, .Count = 4.0f, .Shape = SpawnShape::Disc, .Radius = 0.11f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.05f, 0.14f }, .Life = { 0.7f, 1.2f }, .Size = { 0.035f, 0.06f }, .Tint = { 0.4f, 0.4f, 0.45f } },
				});
				set(Fx::AuraFrostHands, {
					{ .Kind = K::Frost, .Count = 11.2f, .Density = 2.0f, .Shape = SpawnShape::Segment, .Radius = 0.04f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.05f, 0.2f }, .Life = { 0.4f, 0.7f }, .Size = { 0.08f, 0.14f }, .Tint = { 0.45f, 0.45f, 0.45f } },
					{ .Kind = K::IceShard, .Count = 3.8f, .Density = 1.0f, .Shape = SpawnShape::Segment, .Radius = 0.05f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.2f, 0.6f }, .Life = { 0.4f, 0.8f }, .Size = { 0.015f, 0.028f } },
				});
				set(Fx::AuraFrostMist, {
					{ .Kind = K::Frost, .Count = 12.5f, .Shape = SpawnShape::Disc, .Radius = 0.35f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.03f, 0.12f }, .Life = { 1.0f, 1.8f }, .Size = { 0.3f, 0.55f }, .Tint = { 0.5f, 0.5f, 0.5f } },
				});
				set(Fx::AuraFrostFlurry, {
					{ .Kind = K::Snow, .Count = 12.5f, .Shape = SpawnShape::Disc, .Radius = 0.5f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.15f, 0.4f }, .Life = { 1.0f, 1.8f }, .Size = { 0.015f, 0.03f } },
				});
				set(Fx::FallingLeaves, {
					{ .Kind = K::Leaf, .Count = 0.9f, .Shape = SpawnShape::Disc, .Radius = 1.2f, .Direction = { 0.3f, -1.0f, 0.2f }, .Cone = 0.6f, .Speed = { 0.2f, 0.5f }, .Life = { 9.0f, 13.0f }, .Size = { 0.09f, 0.14f }, .Tint = { 1.0f, 0.42f, 0.16f } },
					{ .Kind = K::Leaf, .Count = 0.7f, .Shape = SpawnShape::Disc, .Radius = 1.2f, .Direction = { 0.3f, -1.0f, 0.2f }, .Cone = 0.6f, .Speed = { 0.2f, 0.5f }, .Life = { 9.0f, 13.0f }, .Size = { 0.08f, 0.13f }, .Tint = { 0.85f, 0.16f, 0.08f } },
				});
				set(Fx::WaterSpray, {
					{ .Kind = K::Spray, .Count = 26.0f, .Shape = SpawnShape::Disc, .Radius = 0.7f, .Direction = { 0.0f, -0.3f, 0.0f }, .Cone = 1.3f, .Speed = { 0.6f, 1.8f }, .Life = { 0.5f, 1.0f }, .Size = { 0.018f, 0.035f } },
					{ .Kind = K::Mist, .Count = 2.2f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.2f, 0.6f }, .Life = { 2.0f, 3.5f }, .Size = { 0.7f, 1.3f } },
				});
				set(Fx::WaterMist, {
					{ .Kind = K::Mist, .Count = 1.6f, .Shape = SpawnShape::Disc, .Radius = 1.0f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.3f, 0.9f }, .Life = { 2.5f, 4.5f }, .Size = { 1.0f, 2.2f } },
					{ .Kind = K::Spray, .Count = 6.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 1.5f, 3.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.015f, 0.03f } },
				});
				set(Fx::WaterSplash, {
					{ .Kind = K::Spray, .Count = 30.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.35f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.75f, .Speed = { 0.8f, 2.0f }, .Life = { 0.35f, 0.7f }, .Size = { 0.014f, 0.028f } },
					{ .Kind = K::Mist, .Count = 1.4f, .Shape = SpawnShape::Disc, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.1f, 0.3f }, .Life = { 1.8f, 3.0f }, .Size = { 0.5f, 0.9f } },
				});
				set(Fx::AuraFrostCrownMist, {
					{ .Kind = K::Frost, .Count = 4.0f, .Shape = SpawnShape::Disc, .Radius = 0.11f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.05f, 0.14f }, .Life = { 0.7f, 1.2f }, .Size = { 0.05f, 0.08f }, .Tint = { 0.35f, 0.35f, 0.35f } },
					{ .Kind = K::Snow, .Count = 3.0f, .Shape = SpawnShape::Disc, .Radius = 0.12f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.1f, 0.25f }, .Life = { 0.8f, 1.3f }, .Size = { 0.012f, 0.022f } },
				});
				set(Fx::Snowfall, {
					{ .Kind = K::Snow, .Count = 150.0f, .Shape = SpawnShape::Disc, .Radius = 16.0f, .Direction = { 0.3f, -1.0f, 0.12f }, .Cone = 0.2f, .Speed = { 0.4f, 0.8f }, .Life = { 6.0f, 8.0f }, .Size = { 0.025f, 0.05f } },
				});
				set(Fx::IceBreak, {
					{ .Kind = K::IceShard, .Count = 7.0f, .Outward = true, .Radius = 0.35f, .Direction = { 0.0f, 0.7f, 0.0f }, .Cone = 0.75f, .Speed = { 0.9f, 2.6f }, .Life = { 0.45f, 0.95f }, .Size = { 0.04f, 0.11f } },
					{ .Kind = K::Dust, .Count = 5.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.45f, .Direction = { 0.0f, 0.35f, 0.0f }, .Cone = 0.55f, .Speed = { 0.25f, 0.8f }, .Life = { 0.9f, 1.8f }, .Size = { 0.3f, 0.65f }, .Tint = { 0.85f, 1.12f, 1.35f } },
				});
				set(Fx::SeaSmoke, {
					{ .Kind = K::Dust, .Count = 3.0f, .Shape = SpawnShape::Disc, .Radius = 0.9f, .Direction = { 0.12f, 1.0f, 0.05f }, .Cone = 0.35f, .Speed = { 0.12f, 0.34f }, .Life = { 3.2f, 5.5f }, .Size = { 0.6f, 1.35f }, .Tint = { 0.55f, 1.02f, 1.42f } },
				});
				set(Fx::Crumble, {
					{ .Kind = K::Dust, .Count = 18.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.7f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 0.5f, .Speed = { 0.8f, 2.5f }, .Life = { 0.8f, 1.5f }, .Size = { 0.35f, 0.65f }, .Tint = { 1.5f, 1.45f, 1.38f } },
					{ .Kind = K::Bone, .Count = 16.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 2.0f, 5.0f }, .Life = { 1.0f, 1.8f }, .Size = { 0.05f, 0.1f }, .Tint = { 1.25f, 1.18f, 1.05f } },
				});
				set(Fx::WindStreak, {
					{ .Kind = K::Wind, .Count = 1.0f, .Shape = SpawnShape::Disc, .Aimed = true, .Radius = 13.0f, .Cone = 0.06f, .Speed = { 6.0f, 9.5f }, .Life = { 0.7f, 1.2f }, .Size = { 0.025f, 0.045f } },
				});
				set(Fx::SunDust, {
					{ .Kind = K::Mote, .Count = 1.0f, .Shape = SpawnShape::Disc, .Aimed = true, .Radius = 7.0f, .Cone = 1.1f, .Speed = { 0.05f, 0.22f }, .Life = { 2.5f, 5.0f }, .Size = { 0.012f, 0.028f }, .Tint = { 0.95f, 0.8f, 0.5f } },
				});
				set(Fx::LingerFire, {
					{ .Kind = K::Fire, .Count = 13.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.15f, 0.45f }, .Life = { 0.3f, 0.55f }, .Size = { 0.1f, 0.18f }, .Tint = { 0.5f, 0.5f, 0.5f } },
					{ .Kind = K::Ember, .Count = 4.0f, .Shape = SpawnShape::Disc, .Radius = 0.85f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.4f, 1.1f }, .Life = { 0.6f, 1.2f }, .Size = { 0.015f, 0.025f } },
				});
				set(Fx::LingerFrost, {
					{ .Kind = K::Frost, .Count = 5.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.02f, 0.1f }, .Life = { 0.8f, 1.4f }, .Size = { 0.22f, 0.4f }, .Tint = { 0.35f, 0.35f, 0.35f } },
					{ .Kind = K::IceShard, .Count = 3.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.3f, 0.8f }, .Life = { 0.4f, 0.7f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::LingerStorm, {
					{ .Kind = K::Lightning, .Count = 9.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.2f, .Speed = { 0.5f, 1.5f }, .Life = { 0.06f, 0.14f }, .Size = { 0.015f, 0.025f } },
				});
				set(Fx::LingerDust, {
					{ .Kind = K::Dust, .Count = 1.6f, .Shape = SpawnShape::Disc, .Radius = 0.75f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.05f, 0.2f }, .Life = { 1.0f, 1.7f }, .Size = { 0.25f, 0.5f }, .Tint = { 0.75f, 0.7f, 0.65f } },
				});
				set(Fx::LingerPoison, {
					{ .Kind = K::Poison, .Count = 6.0f, .Shape = SpawnShape::Disc, .Radius = 0.8f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.1f, 0.35f }, .Life = { 0.5f, 0.9f }, .Size = { 0.04f, 0.07f } },
				});
				set(Fx::StormCrackle, {
					{ .Kind = K::Lightning, .Count = 55.0f, .Radius = 0.42f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = FullSphere, .Speed = { 1.5f, 4.0f }, .Life = { 0.08f, 0.2f }, .Size = { 0.02f, 0.035f } },
					{ .Kind = K::Spark, .Count = 10.0f, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 1.0f, 3.0f }, .Life = { 0.2f, 0.45f }, .Size = { 0.015f, 0.025f }, .Tint = { 0.55f, 0.7f, 1.0f } },
				});
				set(Fx::Spindrift, {
					{ .Kind = K::Snow, .Count = 1.0f, .Shape = SpawnShape::Disc, .Aimed = true, .Radius = 12.0f, .Cone = 0.25f, .Speed = { 2.5f, 5.5f }, .Life = { 1.4f, 2.4f }, .Size = { 0.018f, 0.04f } },
				});
				set(Fx::Rain, {
					{ .Kind = K::Rain, .Count = 1.0f, .Shape = SpawnShape::Disc, .Aimed = true, .Radius = 14.0f, .Cone = 0.04f, .Speed = { 13.0f, 17.0f }, .Life = { 0.5f, 0.7f }, .Size = { 0.012f, 0.02f } },
				});
				set(Fx::SpearAura, {
					{ .Kind = K::Frost, .Count = 16.0f, .Radius = 0.22f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.05f, 0.3f }, .Life = { 0.5f, 0.9f }, .Size = { 0.16f, 0.28f }, .Tint = { 0.2f, 0.24f, 0.3f } },
					{ .Kind = K::Mote, .Count = 14.0f, .Radius = 0.35f, .Cone = FullSphere, .Speed = { 0.05f, 0.25f }, .Life = { 0.4f, 0.8f }, .Size = { 0.025f, 0.045f } },
				});
				set(Fx::SpearReady, {
					{ .Kind = K::Mote, .Count = 28.0f, .Outward = true, .Radius = 0.15f, .Cone = FullSphere, .Speed = { 2.0f, 4.5f }, .Life = { 0.25f, 0.5f }, .Size = { 0.03f, 0.06f } },
					{ .Kind = K::IceShard, .Count = 10.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.2f, .Speed = { 1.5f, 3.5f }, .Life = { 0.4f, 0.7f }, .Size = { 0.03f, 0.05f }, .Tint = { 0.16f, 0.3f, 0.46f } },
				});
				set(Fx::SpearRelease, {
					{ .Kind = K::Frost, .Count = 6.0f, .Aimed = true, .Radius = 0.25f, .Cone = 1.2f, .Speed = { 0.8f, 2.4f }, .Life = { 0.25f, 0.45f }, .Size = { 0.14f, 0.26f }, .Tint = { 0.07f, 0.09f, 0.12f } },
					{ .Kind = K::Mote, .Count = 12.0f, .Aimed = true, .Radius = 0.1f, .Cone = 0.45f, .Speed = { 3.0f, 7.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.025f, 0.05f } },
					{ .Kind = K::IceShard, .Count = 8.0f, .Aimed = true, .Radius = 0.1f, .Cone = 0.6f, .Speed = { 2.5f, 5.0f }, .Life = { 0.35f, 0.6f }, .Size = { 0.03f, 0.05f }, .Tint = { 0.16f, 0.3f, 0.46f } },
				});
				set(Fx::SpearCrack, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.14f, 0.14f }, .Size = { 0.45f, 0.45f }, .Tint = { 0.25f, 0.45f, 0.85f } },
					{ .Kind = K::IceShard, .Count = 34.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 2.5f, 6.5f }, .Life = { 0.5f, 0.9f }, .Size = { 0.04f, 0.08f } },
					{ .Kind = K::Frost, .Count = 10.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 0.6f, 1.8f }, .Life = { 0.4f, 0.8f }, .Size = { 0.25f, 0.45f }, .Tint = { 0.1f, 0.14f, 0.2f } },
					{ .Kind = K::Mote, .Count = 22.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 1.5f, 4.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.025f, 0.05f } },
				});
				set(Fx::SpearShatter, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.3f, 0.3f }, .Tint = { 0.07f, 0.16f, 0.34f } },
					{ .Kind = K::IceShard, .Count = 14.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 0.9f, 0.0f }, .Cone = 1.0f, .Speed = { 2.5f, 6.0f }, .Life = { 0.45f, 0.9f }, .Size = { 0.04f, 0.08f }, .Tint = { 0.16f, 0.3f, 0.46f } },
					{ .Kind = K::Frost, .Count = 8.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 0.6f, 1.6f }, .Life = { 0.2f, 0.42f }, .Size = { 0.18f, 0.34f }, .Tint = { 0.1f, 0.14f, 0.2f } },
					{ .Kind = K::Mote, .Count = 12.0f, .Outward = true, .Radius = 0.15f, .Cone = FullSphere, .Speed = { 1.5f, 3.5f }, .Life = { 0.25f, 0.5f }, .Size = { 0.025f, 0.045f } },
				});
				const glm::vec3 coldMist{ 3.2f, 3.7f, 4.4f };
				set(Fx::SpearDraw, {
					{ .Kind = K::Frost, .Count = 12.0f, .Shape = SpawnShape::Disc, .Radius = 1.15f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.25f, .Speed = { 0.6f, 1.5f }, .Life = { 0.5f, 0.9f }, .Size = { 0.12f, 0.24f }, .Tint = { 0.14f, 0.18f, 0.24f } },
					{ .Kind = K::Snow, .Count = 16.0f, .Shape = SpawnShape::Disc, .Radius = 1.0f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.15f, .Speed = { 1.2f, 2.6f }, .Life = { 0.4f, 0.7f }, .Size = { 0.03f, 0.06f } },
				});
				set(Fx::SpearPierce, {
					{ .Kind = K::IceShard, .Count = 14.0f, .Aimed = true, .Radius = 0.15f, .Cone = 0.5f, .Speed = { 5.0f, 12.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.04f, 0.085f }, .Tint = { 0.16f, 0.3f, 0.46f } },
					{ .Kind = K::Frost, .Count = 7.0f, .Aimed = true, .Radius = 0.15f, .Cone = 0.45f, .Speed = { 2.5f, 6.0f }, .Life = { 0.25f, 0.5f }, .Size = { 0.2f, 0.36f }, .Tint = { 0.2f, 0.25f, 0.32f } },
					{ .Kind = K::Snow, .Count = 10.0f, .Aimed = true, .Radius = 0.2f, .Cone = 0.8f, .Speed = { 1.5f, 5.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.04f, 0.07f } },
				});
				set(Fx::SpearBlast, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.5f, 0.5f }, .Tint = { 0.03f, 0.08f, 0.17f } },
					{ .Kind = K::IceShard, .Count = 28.0f, .Aimed = true, .Radius = 0.35f, .Cone = 1.0f, .Speed = { 4.0f, 11.0f }, .Life = { 0.4f, 0.9f }, .Size = { 0.04f, 0.1f }, .Tint = { 0.16f, 0.3f, 0.46f } },
					{ .Kind = K::Frost, .Count = 14.0f, .Aimed = true, .Radius = 0.4f, .Cone = 1.1f, .Speed = { 1.5f, 5.0f }, .Life = { 0.35f, 0.75f }, .Size = { 0.3f, 0.55f }, .Tint = { 0.09f, 0.13f, 0.18f } },
					{ .Kind = K::Snow, .Count = 26.0f, .Aimed = true, .Radius = 0.4f, .Cone = 1.3f, .Speed = { 2.0f, 6.0f }, .Life = { 0.6f, 1.2f }, .Size = { 0.04f, 0.09f } },
					{ .Kind = K::Smoke, .Count = 3.0f, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.4f, 1.2f }, .Life = { 0.7f, 1.2f }, .Size = { 0.45f, 0.75f }, .Tint = coldMist },
				});
				set(Fx::SpearBow, {
					{ .Kind = K::Frost, .Count = 60.0f, .Density = 9.0f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.03f, .Cone = 0.5f, .Speed = { 2.5f, 5.0f }, .Life = { 0.12f, 0.24f }, .Size = { 0.07f, 0.15f }, .Tint = { 0.16f, 0.24f, 0.36f } },
				});
				set(Fx::SpearSlam, {
					{ .Kind = K::IceShard, .Count = 12.0f, .Outward = true, .Radius = 0.12f, .Direction = { 0.0f, 0.9f, 0.0f }, .Cone = 1.0f, .Speed = { 2.0f, 5.0f }, .Life = { 0.3f, 0.55f }, .Size = { 0.03f, 0.06f }, .Tint = { 0.16f, 0.3f, 0.46f } },
					{ .Kind = K::Frost, .Count = 5.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 1.4f, .Speed = { 0.8f, 2.2f }, .Life = { 0.25f, 0.45f }, .Size = { 0.16f, 0.3f }, .Tint = { 0.2f, 0.25f, 0.32f } },
				});
				set(Fx::ShardChip, {
					{ .Kind = K::IceShard, .Count = 5.0f, .Outward = true, .Radius = 0.06f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.9f, .Speed = { 1.2f, 3.0f }, .Life = { 0.25f, 0.5f }, .Size = { 0.025f, 0.045f } },
					{ .Kind = K::Mote, .Count = 5.0f, .Outward = true, .Radius = 0.08f, .Cone = FullSphere, .Speed = { 0.6f, 1.8f }, .Life = { 0.2f, 0.4f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::RiftBreak, {
					{ .Kind = K::IceShard, .Count = 12.0f, .Outward = true, .Radius = 0.22f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = FullSphere, .Speed = { 2.2f, 5.5f }, .Life = { 0.35f, 0.7f }, .Size = { 0.025f, 0.06f } },
					{ .Kind = K::Frost, .Count = 2.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 0.4f, 1.2f }, .Life = { 0.35f, 0.7f }, .Size = { 0.22f, 0.4f }, .Tint = { 0.12f, 0.14f, 0.17f } },
					{ .Kind = K::Mote, .Count = 3.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 1.0f, 2.6f }, .Life = { 0.4f, 0.9f }, .Size = { 0.016f, 0.032f } },
				});
				set(Fx::RiftRise, {
					{ .Kind = K::Frost, .Count = 4.0f, .Shape = SpawnShape::Disc, .Radius = 0.45f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.1f, .Speed = { 0.4f, 1.3f }, .Life = { 0.45f, 0.95f }, .Size = { 0.22f, 0.42f }, .Tint = { 0.2f, 0.23f, 0.27f }, .Lift = -0.05f },
					{ .Kind = K::IceShard, .Count = 8.0f, .Shape = SpawnShape::Disc, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 1.8f, 4.6f }, .Life = { 0.35f, 0.75f }, .Size = { 0.025f, 0.06f } },
					{ .Kind = K::Mote, .Count = 5.0f, .Shape = SpawnShape::Disc, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.4f, 1.6f }, .Life = { 0.7f, 1.5f }, .Size = { 0.018f, 0.036f } },
					{ .Kind = K::Bone, .Count = 4.0f, .Shape = SpawnShape::Disc, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 1.4f, 3.2f }, .Life = { 0.4f, 0.7f }, .Size = { 0.025f, 0.05f }, .Tint = { 0.36f, 0.38f, 0.42f } },
				});
				set(Fx::DarkWake, {
					{ .Kind = K::Smoke, .Count = 12.0f, .Density = 1.4f, .Shape = SpawnShape::Segment, .Radius = 0.25f, .Speed = { 0.1f, 0.4f }, .Life = { 0.25f, 0.5f }, .Size = { 0.22f, 0.38f }, .Tint = { 0.06f, 0.035f, 0.11f } },
					{ .Kind = K::VioletEmber, .Count = 18.0f, .Density = 2.4f, .Shape = SpawnShape::Segment, .Radius = 0.35f, .Speed = { 0.3f, 1.2f }, .Life = { 0.3f, 0.6f }, .Size = { 0.018f, 0.034f } },
				});
				set(Fx::DarkStrike, {
					{ .Kind = K::VioletEmber, .Count = 18.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 2.5f, 6.5f }, .Life = { 0.25f, 0.5f }, .Size = { 0.02f, 0.038f } },
					{ .Kind = K::Obsidian, .Count = 8.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 2.0f, 5.0f }, .Life = { 0.35f, 0.6f }, .Size = { 0.02f, 0.04f } },
					{ .Kind = K::Smoke, .Count = 4.0f, .Outward = true, .Radius = 0.15f, .Cone = FullSphere, .Speed = { 0.5f, 1.4f }, .Life = { 0.35f, 0.6f }, .Size = { 0.24f, 0.38f }, .Tint = { 0.08f, 0.045f, 0.14f } },
				});
				set(Fx::DarkSnuff, {
					{ .Kind = K::VioletEmber, .Count = 14.0f, .Outward = true, .Radius = 0.05f, .Cone = FullSphere, .Speed = { 1.2f, 3.6f }, .Life = { 0.25f, 0.5f }, .Size = { 0.016f, 0.03f } },
					{ .Kind = K::Smoke, .Count = 4.0f, .Outward = true, .Radius = 0.08f, .Cone = FullSphere, .Speed = { 0.3f, 0.9f }, .Life = { 0.35f, 0.6f }, .Size = { 0.2f, 0.34f }, .Tint = { 0.07f, 0.04f, 0.13f } },
				});
				set(Fx::SpearTrail, {
					{ .Kind = K::Frost, .Count = 16.0f, .Density = 6.0f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.1f, 0.4f }, .Life = { 0.3f, 0.6f }, .Size = { 0.18f, 0.36f }, .Tint = { 0.1f, 0.14f, 0.2f } },
					{ .Kind = K::Mote, .Count = 10.0f, .Density = 3.5f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.1f, 0.5f }, .Life = { 0.35f, 0.75f }, .Size = { 0.018f, 0.034f }, .Inherit = 0.08f },
					{ .Kind = K::IceShard, .Count = 7.0f, .Density = 1.2f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.5f, 1.8f }, .Life = { 0.3f, 0.6f }, .Size = { 0.022f, 0.05f }, .Tint = { 0.16f, 0.3f, 0.46f }, .Inherit = 0.12f },
				});
				set(Fx::SpikeTremor, {
					{ .Kind = K::Bone, .Count = 16.0f, .Shape = SpawnShape::Disc, .Radius = 0.42f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 1.0f, 2.4f }, .Life = { 0.35f, 0.6f }, .Size = { 0.03f, 0.06f }, .Tint = { 0.34f, 0.31f, 0.28f } },
					{ .Kind = K::Dust, .Count = 7.0f, .Shape = SpawnShape::Disc, .Radius = 0.45f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.15f, 0.5f }, .Life = { 0.5f, 0.9f }, .Size = { 0.16f, 0.28f }, .Tint = { 1.1f, 1.02f, 0.92f } },
				});
				set(Fx::SpikeEruption, {
					{ .Kind = K::Dust, .Count = 18.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.55f, .Direction = { 0.0f, 0.25f, 0.0f }, .Cone = 0.3f, .Speed = { 2.5f, 5.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.26f, 0.45f }, .Tint = { 0.95f, 0.88f, 0.8f } },
					{ .Kind = K::Dust, .Count = 5.0f, .Shape = SpawnShape::Ring, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 1.2f, 2.6f }, .Life = { 0.6f, 1.0f }, .Size = { 0.3f, 0.5f }, .Tint = { 0.9f, 0.84f, 0.76f } },
					{ .Kind = K::Bone, .Count = 26.0f, .Outward = true, .Radius = 0.45f, .Direction = { 0.0f, 1.4f, 0.0f }, .Cone = 0.7f, .Speed = { 4.0f, 8.5f }, .Life = { 0.8f, 1.3f }, .Size = { 0.04f, 0.08f }, .Tint = { 0.26f, 0.24f, 0.21f } },
					{ .Kind = K::Bone, .Count = 6.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 3.0f, 5.5f }, .Life = { 0.9f, 1.4f }, .Size = { 0.08f, 0.12f }, .Tint = { 0.2f, 0.18f, 0.16f } },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.3f, 0.3f }, .Size = { 2.0f, 2.0f }, .Tint = { 0.32f, 0.25f, 0.18f }, .Lift = -0.45f },
					{ .Kind = K::Bone, .Count = 14.0f, .Aimed = true, .Radius = 0.3f, .Cone = 0.45f, .Speed = { 5.0f, 9.0f }, .Life = { 0.6f, 1.0f }, .Size = { 0.04f, 0.09f }, .Tint = { 0.26f, 0.24f, 0.21f } },
					{ .Kind = K::Dust, .Count = 6.0f, .Aimed = true, .Radius = 0.3f, .Cone = 0.35f, .Speed = { 2.5f, 4.5f }, .Life = { 0.4f, 0.7f }, .Size = { 0.22f, 0.38f }, .Tint = { 0.9f, 0.84f, 0.76f } },
				});
				set(Fx::SpikeCrumble, {
					{ .Kind = K::Dust, .Count = 12.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.6f, .Speed = { 1.0f, 2.6f }, .Life = { 0.5f, 0.9f }, .Size = { 0.24f, 0.42f }, .Tint = { 0.92f, 0.85f, 0.77f } },
					{ .Kind = K::Bone, .Count = 22.0f, .Outward = true, .Radius = 0.45f, .Direction = { 0.0f, 1.2f, 0.0f }, .Cone = 0.8f, .Speed = { 2.5f, 6.0f }, .Life = { 0.7f, 1.3f }, .Size = { 0.045f, 0.1f }, .Tint = { 0.24f, 0.22f, 0.19f } },
				});
				set(Fx::NovaSpread, {
					{ .Kind = K::Smoke, .Count = 12.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.08f, 0.0f }, .Cone = 0.2f, .Speed = { 3.0f, 5.5f }, .Life = { 0.7f, 1.2f }, .Size = { 0.4f, 0.7f }, .Tint = coldMist },
					{ .Kind = K::Frost, .Count = 34.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.45f, .Direction = { 0.0f, 0.1f, 0.0f }, .Cone = 0.2f, .Speed = { 5.0f, 8.5f }, .Life = { 0.3f, 0.55f }, .Size = { 0.25f, 0.42f }, .Tint = { 0.4f, 0.4f, 0.4f } },
					{ .Kind = K::Mote, .Count = 26.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.25f, 0.0f }, .Cone = 0.35f, .Speed = { 3.5f, 7.5f }, .Life = { 0.3f, 0.65f }, .Size = { 0.025f, 0.045f }, .Tint = { 0.75f, 0.75f, 0.75f } },
					{ .Kind = K::Snow, .Count = 30.0f, .Shape = SpawnShape::Disc, .Radius = 1.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 0.4f, 1.4f }, .Life = { 0.8f, 1.4f }, .Size = { 0.025f, 0.05f } },
				});
				set(Fx::NovaMist, {
					{ .Kind = K::Smoke, .Count = 2.0f, .Shape = SpawnShape::Disc, .Radius = 0.35f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.05f, 0.25f }, .Life = { 1.0f, 1.6f }, .Size = { 0.5f, 0.85f }, .Tint = coldMist },
					{ .Kind = K::Mote, .Count = 2.0f, .Shape = SpawnShape::Disc, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.1f, 0.4f }, .Life = { 0.4f, 0.8f }, .Size = { 0.02f, 0.035f }, .Tint = { 0.6f, 0.6f, 0.6f } },
				});
				set(Fx::NovaBurst, {
					{ .Kind = K::Smoke, .Count = 12.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 1.2f, .Direction = { 0.0f, 0.15f, 0.0f }, .Cone = 0.3f, .Speed = { 3.5f, 6.5f }, .Life = { 0.6f, 1.1f }, .Size = { 0.5f, 0.85f }, .Tint = coldMist },
					{ .Kind = K::Snow, .Count = 40.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 1.5f, .Direction = { 0.0f, 0.9f, 0.0f }, .Cone = 0.5f, .Speed = { 2.0f, 5.0f }, .Life = { 0.7f, 1.3f }, .Size = { 0.03f, 0.06f } },
				});
				set(Fx::NovaErupt, {
					{ .Kind = K::IceShard, .Count = 6.0f, .Aimed = true, .Radius = 0.15f, .Cone = 0.55f, .Speed = { 3.5f, 7.5f }, .Life = { 0.5f, 0.9f }, .Size = { 0.04f, 0.08f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Snow, .Count = 6.0f, .Aimed = true, .Radius = 0.2f, .Cone = 0.8f, .Speed = { 1.0f, 3.0f }, .Life = { 0.6f, 1.0f }, .Size = { 0.05f, 0.09f } },
					{ .Kind = K::Smoke, .Count = 1.0f, .Radius = 0.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.3f, 0.9f }, .Life = { 0.6f, 1.0f }, .Size = { 0.3f, 0.5f }, .Tint = coldMist },
				});
				set(Fx::NovaShatter, {
					{ .Kind = K::IceShard, .Count = 12.0f, .Aimed = true, .Radius = 0.3f, .Cone = 1.1f, .Speed = { 2.0f, 6.0f }, .Life = { 0.5f, 1.0f }, .Size = { 0.04f, 0.09f }, .Tint = { 0.65f, 0.65f, 0.65f } },
					{ .Kind = K::Mote, .Count = 7.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 1.0f, 3.0f }, .Life = { 0.25f, 0.5f }, .Size = { 0.025f, 0.045f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Snow, .Count = 8.0f, .Aimed = true, .Radius = 0.3f, .Cone = 1.2f, .Speed = { 1.0f, 3.0f }, .Life = { 0.6f, 1.1f }, .Size = { 0.04f, 0.08f } },
					{ .Kind = K::Frost, .Count = 2.0f, .Radius = 0.25f, .Cone = FullSphere, .Speed = { 0.3f, 0.9f }, .Life = { 0.35f, 0.6f }, .Size = { 0.25f, 0.4f }, .Tint = { 0.3f, 0.3f, 0.3f } },
				});
				set(Fx::IceCrumble, {
					{ .Kind = K::IceShard, .Count = 7.0f, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 1.1f, .Speed = { 0.8f, 2.4f }, .Life = { 0.35f, 0.65f }, .Size = { 0.03f, 0.055f } },
					{ .Kind = K::Frost, .Count = 2.0f, .Radius = 0.2f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.2f, 0.6f }, .Life = { 0.4f, 0.7f }, .Size = { 0.16f, 0.28f }, .Tint = { 0.3f, 0.3f, 0.3f } },
				});
				const glm::vec3 plum{ 0.8f, 0.6f, 1.0f };
				const glm::vec3 violetFlash{ 0.3f, 0.14f, 0.6f };
				const glm::vec3 violetRing{ 0.34f, 0.13f, 0.8f };
				set(Fx::FireballKindle, {
					{ .Kind = K::HueFlameRise, .Count = 34.0f, .Radius = 0.14f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.25f, 0.7f }, .Life = { 0.2f, 0.4f }, .Size = { 0.12f, 0.2f } },
					{ .Kind = K::HueSpark, .Count = 8.0f, .Radius = 0.16f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.6f, 1.6f }, .Life = { 0.35f, 0.7f }, .Size = { 0.02f, 0.03f } },
				});
				set(Fx::FireballAura, {
					{ .Kind = K::VioletFire, .Count = 40.0f, .Radius = 0.14f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.55f, .Speed = { 0.3f, 0.85f }, .Life = { 0.22f, 0.42f }, .Size = { 0.12f, 0.2f }, .Tint = { 0.4f, 0.4f, 0.4f } },
					{ .Kind = K::VioletEmber, .Count = 12.0f, .Radius = 0.16f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.7f, 2.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::FireballReady, {
					{ .Kind = K::Streak, .Count = 18.0f, .Outward = true, .Radius = 0.35f, .Cone = FullSphere, .Speed = { 3.0f, 6.0f }, .Life = { 0.25f, 0.5f }, .Size = { 0.03f, 0.05f }, .Tint = { 0.4f, 0.18f, 0.62f } },
					{ .Kind = K::VioletEmber, .Count = 10.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 1.2f, .Speed = { 1.5f, 4.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.025f, 0.045f } },
				});
				set(Fx::FireballRing, {
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.4f, 0.4f }, .Size = { 2.2f, 2.2f }, .Tint = violetRing, .Lift = 0.05f },
				});
				set(Fx::FireballRelease, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.8f, 0.8f }, .Tint = violetFlash },
					{ .Kind = K::VioletFire, .Count = 18.0f, .Aimed = true, .Radius = 0.15f, .Cone = 0.5f, .Speed = { 3.0f, 7.0f }, .Life = { 0.15f, 0.3f }, .Size = { 0.15f, 0.28f }, .Tint = { 0.35f, 0.35f, 0.35f } },
					{ .Kind = K::VioletEmber, .Count = 18.0f, .Aimed = true, .Radius = 0.1f, .Cone = 0.6f, .Speed = { 5.0f, 10.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.02f, 0.04f } },
					{ .Kind = K::VioletFire, .Count = 12.0f, .Outward = true, .Radius = 0.25f, .Cone = FullSphere, .Speed = { 1.0f, 2.5f }, .Life = { 0.2f, 0.35f }, .Size = { 0.15f, 0.25f }, .Tint = { 0.3f, 0.3f, 0.3f } },
					{ .Kind = K::Smoke, .Count = 6.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 0.4f, 1.0f }, .Life = { 0.6f, 1.0f }, .Size = { 0.25f, 0.45f }, .Tint = plum },
				});
				set(Fx::FireballSputter, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.55f, 0.55f }, .Tint = violetFlash },
					{ .Kind = K::VioletFire, .Count = 26.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 1.5f, 4.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.15f, 0.28f }, .Tint = { 0.55f, 0.55f, 0.55f } },
					{ .Kind = K::VioletEmber, .Count = 30.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 3.0f, 7.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.025f, 0.045f } },
					{ .Kind = K::Smoke, .Count = 8.0f, .Outward = true, .Radius = 0.25f, .Cone = FullSphere, .Speed = { 0.5f, 1.2f }, .Life = { 0.7f, 1.2f }, .Size = { 0.3f, 0.5f }, .Tint = plum },
				});
				set(Fx::FireballTrail, {
					{ .Kind = K::VioletFire, .Count = 50.0f, .Density = 8.0f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.2f, 0.7f }, .Life = { 0.18f, 0.34f }, .Size = { 0.16f, 0.28f }, .Tint = { 0.55f, 0.55f, 0.55f } },
					{ .Kind = K::VioletEmber, .Count = 18.0f, .Density = 2.5f, .Shape = SpawnShape::Segment, .Radius = 0.12f, .Speed = { 0.5f, 1.6f }, .Life = { 0.4f, 0.9f }, .Size = { 0.025f, 0.04f }, .Inherit = 0.12f },
					{ .Kind = K::Smoke, .Count = 10.0f, .Density = 1.2f, .Shape = SpawnShape::Segment, .Radius = 0.1f, .Speed = { 0.1f, 0.4f }, .Life = { 0.5f, 0.9f }, .Size = { 0.18f, 0.3f }, .Tint = plum },
				});
				set(Fx::FireballBlast, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.6f, 0.6f }, .Tint = violetFlash },
					{ .Kind = K::VioletFire, .Count = 5.0f, .Radius = 0.25f, .Speed = { 0.0f, 0.6f }, .Life = { 0.25f, 0.45f }, .Size = { 0.5f, 0.7f }, .Tint = { 0.18f, 0.18f, 0.18f } },
					{ .Kind = K::VioletFire, .Count = 16.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.7f, .Speed = { 2.0f, 5.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.35f, 0.55f }, .Tint = { 0.26f, 0.26f, 0.26f } },
					{ .Kind = K::VioletEmber, .Count = 34.0f, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 5.0f, 11.0f }, .Life = { 0.6f, 1.4f }, .Size = { 0.03f, 0.055f } },
					{ .Kind = K::Streak, .Count = 22.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.1f, .Speed = { 8.0f, 14.0f }, .Life = { 0.25f, 0.5f }, .Size = { 0.03f, 0.05f }, .Tint = { 0.7f, 0.35f, 0.95f } },
					{ .Kind = K::Smoke, .Count = 14.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.5f, .Speed = { 0.6f, 1.6f }, .Life = { 0.9f, 1.6f }, .Size = { 0.45f, 0.8f }, .Tint = plum },
					{ .Kind = K::Bone, .Count = 12.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 1.4f, 0.0f }, .Cone = 0.6f, .Speed = { 3.0f, 7.0f }, .Life = { 0.8f, 1.4f }, .Size = { 0.04f, 0.08f }, .Tint = { 0.25f, 0.22f, 0.22f } },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.35f, 0.35f }, .Size = { 1.25f, 1.25f }, .Tint = violetRing, .Lift = -0.5f },
				});
				const glm::vec3 aether{ 0.35f, 0.75f, 1.0f };
				const glm::vec3 aetherFlash{ 0.1f, 0.26f, 0.45f };
				set(Fx::ShieldRaise, {
					{ .Kind = K::Mote, .Count = 16.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 0.4f, 1.4f }, .Life = { 0.25f, 0.5f }, .Size = { 0.02f, 0.04f } },
					{ .Kind = K::HexShard, .Count = 5.0f, .Aimed = true, .Radius = 0.25f, .Cone = 0.9f, .Speed = { 0.3f, 1.0f }, .Life = { 0.25f, 0.45f }, .Size = { 0.025f, 0.04f } },
				});
				set(Fx::ShieldImpact, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.32f, 0.32f }, .Tint = aetherFlash },
					{ .Kind = K::Streak, .Count = 12.0f, .Aimed = true, .Radius = 0.05f, .Cone = 0.8f, .Speed = { 2.5f, 6.0f }, .Life = { 0.15f, 0.3f }, .Size = { 0.02f, 0.035f }, .Tint = aether * 0.5f },
					{ .Kind = K::HexShard, .Count = 5.0f, .Aimed = true, .Radius = 0.08f, .Cone = 0.9f, .Speed = { 1.0f, 3.0f }, .Life = { 0.35f, 0.6f }, .Size = { 0.025f, 0.045f } },
					{ .Kind = K::Mote, .Count = 10.0f, .Outward = true, .Radius = 0.12f, .Cone = FullSphere, .Speed = { 0.5f, 1.8f }, .Life = { 0.2f, 0.45f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::ShieldCrack, {
					{ .Kind = K::HexShard, .Count = 9.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 1.2f, .Speed = { 0.8f, 2.4f }, .Life = { 0.4f, 0.7f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Mote, .Count = 12.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 0.4f, 1.5f }, .Life = { 0.25f, 0.5f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::ShieldShatter, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.55f, 0.55f }, .Tint = aetherFlash },
					{ .Kind = K::HexShard, .Count = 12.0f, .Aimed = true, .Radius = 0.55f, .Cone = 1.1f, .Speed = { 2.5f, 6.5f }, .Life = { 0.6f, 1.2f }, .Size = { 0.035f, 0.075f } },
					{ .Kind = K::HexShard, .Count = 6.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.0f, .Speed = { 1.5f, 4.0f }, .Life = { 0.7f, 1.3f }, .Size = { 0.03f, 0.06f } },
					{ .Kind = K::Mote, .Count = 24.0f, .Outward = true, .Radius = 0.5f, .Cone = FullSphere, .Speed = { 1.0f, 3.5f }, .Life = { 0.35f, 0.8f }, .Size = { 0.025f, 0.045f } },
					{ .Kind = K::Streak, .Count = 16.0f, .Aimed = true, .Radius = 0.35f, .Cone = 1.3f, .Speed = { 6.0f, 11.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.025f, 0.04f }, .Tint = aether * 0.45f },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.35f, 0.35f }, .Size = { 1.6f, 1.6f }, .Tint = { 0.12f, 0.3f, 0.55f }, .Lift = -0.9f },
				});
				const glm::vec3 brilliant{ 0.9f, 0.68f, 0.42f };
				const glm::vec3 brilliantFlash{ 0.32f, 0.24f, 0.16f };
				set(Fx::WardForm, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.14f, 0.14f }, .Size = { 0.7f, 0.7f }, .Tint = brilliantFlash },
					{ .Kind = K::Mote, .Count = 26.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.85f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.8f, .Speed = { 0.6f, 2.0f }, .Life = { 0.3f, 0.65f }, .Size = { 0.025f, 0.05f }, .Tint = brilliant },
					{ .Kind = K::Streak, .Count = 14.0f, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 4.0f, 8.0f }, .Life = { 0.15f, 0.3f }, .Size = { 0.02f, 0.035f }, .Tint = brilliant * 0.5f },
					{ .Kind = K::DiamondShard, .Count = 8.0f, .Outward = true, .Radius = 0.7f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 1.0f, .Speed = { 0.8f, 2.0f }, .Life = { 0.3f, 0.55f }, .Size = { 0.025f, 0.045f } },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.32f, 0.32f }, .Size = { 1.7f, 1.7f }, .Tint = { 0.3f, 0.24f, 0.18f }, .Lift = -0.9f },
				});
				set(Fx::WardDeflect, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.08f, 0.08f }, .Size = { 0.28f, 0.28f }, .Tint = brilliantFlash * 0.6f },
					{ .Kind = K::Streak, .Count = 14.0f, .Aimed = true, .Radius = 0.04f, .Cone = 0.55f, .Speed = { 4.0f, 9.0f }, .Life = { 0.12f, 0.26f }, .Size = { 0.02f, 0.035f }, .Tint = brilliant * 0.55f },
					{ .Kind = K::DiamondShard, .Count = 5.0f, .Aimed = true, .Radius = 0.06f, .Cone = 0.8f, .Speed = { 1.5f, 3.5f }, .Life = { 0.3f, 0.55f }, .Size = { 0.02f, 0.04f } },
					{ .Kind = K::Mote, .Count = 8.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 0.6f, 2.0f }, .Life = { 0.18f, 0.4f }, .Size = { 0.02f, 0.035f }, .Tint = brilliant },
				});
				set(Fx::WardCrack, {
					{ .Kind = K::DiamondShard, .Count = 10.0f, .Outward = true, .Radius = 0.7f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 1.2f, .Speed = { 0.8f, 2.4f }, .Life = { 0.4f, 0.75f }, .Size = { 0.025f, 0.05f } },
					{ .Kind = K::Mote, .Count = 10.0f, .Outward = true, .Radius = 0.7f, .Cone = FullSphere, .Speed = { 0.4f, 1.4f }, .Life = { 0.25f, 0.5f }, .Size = { 0.02f, 0.035f }, .Tint = brilliant },
				});
				set(Fx::WardShatter, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.6f, 0.6f }, .Tint = brilliantFlash },
					{ .Kind = K::DiamondShard, .Count = 46.0f, .Outward = true, .Radius = 0.75f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 1.3f, .Speed = { 2.5f, 7.0f }, .Life = { 0.6f, 1.2f }, .Size = { 0.03f, 0.07f } },
					{ .Kind = K::Mote, .Count = 30.0f, .Outward = true, .Radius = 0.7f, .Cone = FullSphere, .Speed = { 1.0f, 3.8f }, .Life = { 0.35f, 0.85f }, .Size = { 0.025f, 0.05f }, .Tint = brilliant },
					{ .Kind = K::Streak, .Count = 20.0f, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 1.4f, .Speed = { 7.0f, 13.0f }, .Life = { 0.18f, 0.38f }, .Size = { 0.025f, 0.04f }, .Tint = brilliant * 0.45f },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.38f, 0.38f }, .Size = { 2.2f, 2.2f }, .Tint = { 0.32f, 0.25f, 0.2f }, .Lift = -0.9f },
				});
				const glm::vec3 glassFlash{ 0.16f, 0.06f, 0.3f };
				const glm::vec3 glassSpark{ 0.55f, 0.3f, 0.85f };
				const glm::vec3 soot{ 0.45f, 0.38f, 0.55f };
				set(Fx::ObsidianSummon, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.42f, 0.42f }, .Tint = glassFlash },
					{ .Kind = K::Streak, .Count = 8.0f, .Outward = true, .Radius = 0.08f, .Cone = FullSphere, .Speed = { 3.0f, 6.0f }, .Life = { 0.06f, 0.12f }, .Size = { 0.012f, 0.02f }, .Tint = glassSpark * 0.5f },
					{ .Kind = K::Obsidian, .Count = 5.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 0.8f, 2.2f }, .Life = { 0.2f, 0.35f }, .Size = { 0.016f, 0.028f } },
				});
				set(Fx::ObsidianForm, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.05f, 0.05f }, .Size = { 0.16f, 0.16f }, .Tint = glassFlash * 1.4f },
					{ .Kind = K::VioletEmber, .Count = 3.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 0.8f, 2.0f }, .Life = { 0.08f, 0.16f }, .Size = { 0.01f, 0.018f } },
					{ .Kind = K::Obsidian, .Count = 2.0f, .Outward = true, .Radius = 0.08f, .Cone = FullSphere, .Speed = { 0.4f, 1.2f }, .Life = { 0.2f, 0.35f }, .Size = { 0.014f, 0.024f } },
				});
				set(Fx::ObsidianRelease, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.08f, 0.08f }, .Size = { 0.5f, 0.5f }, .Tint = glassFlash },
					{ .Kind = K::Streak, .Count = 9.0f, .Aimed = true, .Radius = 0.2f, .Cone = 0.35f, .Speed = { 12.0f, 18.0f }, .Life = { 0.06f, 0.12f }, .Size = { 0.016f, 0.026f }, .Tint = glassSpark * 0.55f },
					{ .Kind = K::Obsidian, .Count = 6.0f, .Aimed = true, .Radius = 0.2f, .Cone = 0.5f, .Speed = { 3.0f, 6.5f }, .Life = { 0.25f, 0.45f }, .Size = { 0.016f, 0.03f } },
					{ .Kind = K::Smoke, .Count = 3.0f, .Aimed = true, .Radius = 0.15f, .Cone = 0.6f, .Speed = { 0.8f, 2.0f }, .Life = { 0.25f, 0.45f }, .Size = { 0.14f, 0.24f }, .Tint = soot },
				});
				set(Fx::ObsidianTrail, {
					{ .Kind = K::Obsidian, .Count = 4.0f, .Density = 1.1f, .Shape = SpawnShape::Segment, .Radius = 0.05f, .Speed = { 0.2f, 0.7f }, .Life = { 0.18f, 0.32f }, .Size = { 0.012f, 0.022f }, .Inherit = 0.05f },
					{ .Kind = K::VioletEmber, .Count = 3.0f, .Density = 0.9f, .Shape = SpawnShape::Segment, .Radius = 0.04f, .Speed = { 0.1f, 0.4f }, .Life = { 0.08f, 0.16f }, .Size = { 0.009f, 0.015f }, .Inherit = 0.04f },
				});
				set(Fx::ObsidianImpact, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.05f, 0.05f }, .Size = { 0.18f, 0.18f }, .Tint = glassFlash },
					{ .Kind = K::Obsidian, .Count = 9.0f, .Aimed = true, .Radius = 0.06f, .Cone = 0.9f, .Speed = { 2.5f, 6.0f }, .Life = { 0.35f, 0.65f }, .Size = { 0.02f, 0.045f } },
					{ .Kind = K::Obsidian, .Count = 3.0f, .Outward = true, .Radius = 0.06f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.0f, .Speed = { 1.5f, 3.2f }, .Life = { 0.4f, 0.7f }, .Size = { 0.018f, 0.035f } },
					{ .Kind = K::Streak, .Count = 5.0f, .Aimed = true, .Radius = 0.04f, .Cone = 1.1f, .Speed = { 5.0f, 9.0f }, .Life = { 0.05f, 0.1f }, .Size = { 0.012f, 0.02f }, .Tint = glassSpark * 0.5f },
					{ .Kind = K::VioletEmber, .Count = 4.0f, .Outward = true, .Radius = 0.05f, .Cone = FullSphere, .Speed = { 2.5f, 6.0f }, .Life = { 0.08f, 0.18f }, .Size = { 0.01f, 0.018f } },
				});
				set(Fx::ObsidianCrumble, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.05f, 0.05f }, .Size = { 0.14f, 0.14f }, .Tint = glassFlash * 0.8f },
					{ .Kind = K::Obsidian, .Count = 7.0f, .Aimed = true, .Radius = 0.12f, .Cone = 1.2f, .Speed = { 0.6f, 2.4f }, .Life = { 0.3f, 0.55f }, .Size = { 0.016f, 0.032f } },
					{ .Kind = K::VioletEmber, .Count = 3.0f, .Outward = true, .Radius = 0.06f, .Cone = FullSphere, .Speed = { 1.0f, 2.5f }, .Life = { 0.06f, 0.14f }, .Size = { 0.009f, 0.015f } },
				});
				set(Fx::ObsidianKill, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.7f, 0.7f }, .Tint = glassFlash * 1.5f },
					{ .Kind = K::Obsidian, .Count = 22.0f, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 1.4f, .Speed = { 2.5f, 7.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.025f, 0.055f } },
					{ .Kind = K::Streak, .Count = 12.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 8.0f, 14.0f }, .Life = { 0.08f, 0.18f }, .Size = { 0.016f, 0.028f }, .Tint = glassSpark * 0.6f },
					{ .Kind = K::VioletEmber, .Count = 14.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 3.0f, 8.0f }, .Life = { 0.2f, 0.45f }, .Size = { 0.014f, 0.026f } },
					{ .Kind = K::Smoke, .Count = 4.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 0.6f, 1.6f }, .Life = { 0.4f, 0.7f }, .Size = { 0.25f, 0.4f }, .Tint = soot * 0.6f },
				});
				const glm::vec3 swordFlash{ 0.02f, 0.13f, 0.2f };
				const glm::vec3 swordSpark{ 0.45f, 1.1f, 0.77f };
				const glm::vec3 swordMote{ 0.53f, 0.83f, 0.48f };
				const glm::vec3 swordShard{ 0.39f, 1.0f, 0.68f };
				set(Fx::SwordConjure, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.08f, 0.08f }, .Size = { 0.3f, 0.3f }, .Tint = swordFlash },
					{ .Kind = K::Mote, .Count = 10.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 0.8f, 2.2f }, .Life = { 0.15f, 0.32f }, .Size = { 0.015f, 0.03f }, .Tint = swordMote },
					{ .Kind = K::Streak, .Count = 5.0f, .Outward = true, .Radius = 0.06f, .Cone = FullSphere, .Speed = { 2.5f, 5.0f }, .Life = { 0.05f, 0.1f }, .Size = { 0.01f, 0.016f }, .Tint = swordSpark * 0.5f },
				});
				set(Fx::SwordSpark, {
					{ .Kind = K::Streak, .Count = 6.0f, .Aimed = true, .Radius = 0.12f, .Cone = 0.35f, .Speed = { 6.0f, 11.0f }, .Life = { 0.06f, 0.12f }, .Size = { 0.012f, 0.02f }, .Tint = swordSpark * 0.55f },
					{ .Kind = K::Mote, .Count = 9.0f, .Aimed = true, .Radius = 0.25f, .Cone = 1.1f, .Speed = { 0.6f, 2.4f }, .Life = { 0.2f, 0.45f }, .Size = { 0.014f, 0.028f }, .Tint = swordMote },
				});
				set(Fx::SwordHit, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.06f, 0.06f }, .Size = { 0.4f, 0.4f }, .Tint = swordFlash * 1.2f },
					{ .Kind = K::DiamondShard, .Count = 6.0f, .Aimed = true, .Radius = 0.08f, .Cone = 0.8f, .Speed = { 3.0f, 7.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.02f, 0.045f }, .Tint = swordShard },
					{ .Kind = K::Streak, .Count = 7.0f, .Aimed = true, .Radius = 0.05f, .Cone = 1.0f, .Speed = { 6.0f, 12.0f }, .Life = { 0.05f, 0.1f }, .Size = { 0.014f, 0.022f }, .Tint = swordSpark * 0.6f },
					{ .Kind = K::Mote, .Count = 10.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 1.5f, 4.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.015f, 0.03f }, .Tint = swordMote },
				});
				set(Fx::SwordCleave, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.75f, 0.75f }, .Tint = swordFlash * 1.4f },
					{ .Kind = K::DiamondShard, .Count = 9.0f, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 2.5f, 6.5f }, .Life = { 0.4f, 0.8f }, .Size = { 0.02f, 0.04f }, .Tint = swordShard },
					{ .Kind = K::Mote, .Count = 16.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 1.0f, 3.5f }, .Life = { 0.3f, 0.6f }, .Size = { 0.015f, 0.03f }, .Tint = swordMote },
					{ .Kind = K::Streak, .Count = 10.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 1.3f, .Speed = { 7.0f, 12.0f }, .Life = { 0.08f, 0.16f }, .Size = { 0.016f, 0.026f }, .Tint = swordSpark * 0.55f },
				});
				set(Fx::SwordShatter, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 1.0f, 1.0f }, .Tint = swordFlash * 1.5f },
					{ .Kind = K::DiamondShard, .Count = 18.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.3f, .Speed = { 3.0f, 8.0f }, .Life = { 0.5f, 1.0f }, .Size = { 0.03f, 0.065f }, .Tint = swordShard },
					{ .Kind = K::Mote, .Count = 26.0f, .Outward = true, .Radius = 0.5f, .Cone = FullSphere, .Speed = { 1.0f, 4.0f }, .Life = { 0.35f, 0.75f }, .Size = { 0.02f, 0.04f }, .Tint = swordMote },
					{ .Kind = K::Streak, .Count = 16.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 1.4f, .Speed = { 8.0f, 14.0f }, .Life = { 0.12f, 0.24f }, .Size = { 0.02f, 0.03f }, .Tint = swordSpark * 0.5f },
				});
				set(Fx::SwordFade, {
					{ .Kind = K::Mote, .Count = 6.0f, .Outward = true, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.2f, .Speed = { 0.3f, 1.2f }, .Life = { 0.25f, 0.5f }, .Size = { 0.012f, 0.024f }, .Tint = swordMote },
				});
				set(Fx::SwordAura, {
					{ .Kind = K::Mote, .Count = 7.0f, .Density = 5.0f, .Shape = SpawnShape::Segment, .Radius = 0.07f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.2f, .Speed = { 0.1f, 0.5f }, .Life = { 0.3f, 0.65f }, .Size = { 0.012f, 0.024f }, .Tint = swordMote, .Inherit = 0.05f },
					{ .Kind = K::DiamondShard, .Count = 1.5f, .Density = 1.2f, .Shape = SpawnShape::Segment, .Radius = 0.06f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.8f, .Speed = { 0.2f, 0.7f }, .Life = { 0.3f, 0.55f }, .Size = { 0.01f, 0.02f }, .Tint = swordShard },
				});
				const glm::vec3 chronoGold{ 1.45f, 0.78f, 0.26f };
				const glm::vec3 chronoCyan{ 0.5f, 0.85f, 1.0f };
				set(Fx::ChronoStep, {
					{ .Kind = K::Mote, .Count = 7.0f, .Outward = true, .Radius = 0.22f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.1f, .Speed = { 0.3f, 0.9f }, .Life = { 1.2f, 2.0f }, .Size = { 0.012f, 0.024f }, .Tint = chronoGold },
					{ .Kind = K::Mote, .Count = 2.0f, .Outward = true, .Radius = 0.18f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.1f, .Speed = { 0.3f, 0.8f }, .Life = { 1.0f, 1.6f }, .Size = { 0.01f, 0.02f }, .Tint = chronoCyan },
				});
				set(Fx::ChronoAir, {
					{ .Kind = K::Mote, .Count = 220.0f, .Radius = 9.0f, .Cone = FullSphere, .Speed = { 0.02f, 0.1f }, .Life = { 1.4f, 2.4f }, .Size = { 0.008f, 0.017f }, .Tint = { 0.46f, 0.42f, 0.36f } },
					{ .Kind = K::Mote, .Count = 90.0f, .Radius = 4.0f, .Cone = FullSphere, .Speed = { 0.02f, 0.08f }, .Life = { 1.2f, 2.0f }, .Size = { 0.01f, 0.02f }, .Tint = { 0.5f, 0.46f, 0.4f } },
				});
				set(Fx::ChronoFlake, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.16f, 0.16f }, .Size = { 1.2f, 1.2f }, .Tint = { 0.45f, 0.55f, 0.7f } },
					{ .Kind = K::DiamondShard, .Count = 42.0f, .Outward = true, .Radius = 0.55f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.8f, .Speed = { 1.8f, 4.5f }, .Life = { 0.6f, 1.1f }, .Size = { 0.035f, 0.075f }, .Tint = { 0.9f, 1.0f, 1.15f } },
					{ .Kind = K::Streak, .Count = 12.0f, .Outward = true, .Radius = 0.45f, .Cone = FullSphere, .Speed = { 5.0f, 9.0f }, .Life = { 0.12f, 0.24f }, .Size = { 0.014f, 0.022f }, .Tint = { 0.6f, 0.68f, 0.8f } },
					{ .Kind = K::Mote, .Count = 14.0f, .Outward = true, .Radius = 0.5f, .Cone = FullSphere, .Speed = { 0.8f, 2.4f }, .Life = { 0.35f, 0.7f }, .Size = { 0.014f, 0.028f }, .Tint = { 0.75f, 0.8f, 0.9f } },
				});
				set(Fx::ShadeMelt, {
					{ .Kind = K::Streak, .Count = 16.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 0.2f, 0.0f }, .Cone = 0.35f, .Speed = { 4.0f, 8.0f }, .Life = { 0.12f, 0.24f }, .Size = { 0.012f, 0.02f }, .Tint = { 0.12f, 0.1f, 0.48f } },
				});
				set(Fx::ShadeSparks, {
					{ .Kind = K::VioletEmber, .Count = 0.0f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.9f, .Speed = { 0.2f, 0.6f }, .Life = { 0.4f, 0.8f }, .Size = { 0.012f, 0.022f }, .Tint = { 0.42f, 0.42f, 0.9f }, .Inherit = -0.1f },
				});
				set(Fx::ShadeFlame, {
					{ .Kind = K::ShadeFlame, .Count = 120.0f, .Shape = SpawnShape::Segment, .Radius = 0.17f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.4f, 1.1f }, .Life = { 0.24f, 0.42f }, .Size = { 0.3f, 0.5f }, .Inherit = 0.95f },
					{ .Kind = K::ShadeFlame, .Count = 30.0f, .Shape = SpawnShape::Segment, .Radius = 0.24f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.9f, 1.8f }, .Life = { 0.32f, 0.55f }, .Size = { 0.42f, 0.62f }, .Tint = { 0.7f, 0.7f, 0.8f }, .Inherit = 0.9f },
				});
				set(Fx::ShadeReform, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.8f, 0.8f }, .Tint = { 0.16f, 0.14f, 0.6f } },
					{ .Kind = K::Streak, .Count = 12.0f, .Aimed = true, .Radius = 0.25f, .Cone = 0.6f, .Speed = { 4.0f, 7.0f }, .Life = { 0.12f, 0.22f }, .Size = { 0.012f, 0.02f }, .Tint = { 0.12f, 0.1f, 0.48f } },
					{ .Kind = K::VioletEmber, .Count = 14.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.2f, .Speed = { 1.2f, 2.8f }, .Life = { 0.25f, 0.5f }, .Size = { 0.012f, 0.022f }, .Tint = { 0.42f, 0.42f, 0.9f } },
				});
				set(Fx::ChronoRelease, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.22f, 0.22f }, .Size = { 0.9f, 0.9f }, .Tint = { 0.5f, 0.34f, 0.12f } },
					{ .Kind = K::Mote, .Count = 46.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 1.5f, 5.5f }, .Life = { 0.5f, 1.1f }, .Size = { 0.016f, 0.034f }, .Tint = chronoGold },
					{ .Kind = K::Mote, .Count = 12.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 1.5f, 5.0f }, .Life = { 0.4f, 0.9f }, .Size = { 0.014f, 0.028f }, .Tint = chronoCyan },
					{ .Kind = K::Streak, .Count = 14.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 6.0f, 11.0f }, .Life = { 0.12f, 0.24f }, .Size = { 0.014f, 0.024f }, .Tint = chronoGold * 0.5f },
				});
				set(Fx::SwordDust, {
					{ .Kind = K::Mote, .Count = 5.0f, .Outward = true, .Radius = 0.25f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.0f, .Speed = { 0.2f, 0.7f }, .Life = { 0.5f, 0.95f }, .Size = { 0.014f, 0.028f }, .Tint = swordMote },
					{ .Kind = K::DiamondShard, .Count = 2.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 0.3f, 1.0f }, .Life = { 0.4f, 0.7f }, .Size = { 0.012f, 0.022f }, .Tint = swordShard },
				});
				const glm::vec3 sunMote{ 1.0f, 0.6f, 0.17f };
				const glm::vec3 moonMote{ 0.5f, 0.4f, 1.0f };
				set(Fx::EclipseSlam, {
					{ .Kind = K::Mote, .Count = 46.0f, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 1.5f, .Speed = { 2.5f, 8.5f }, .Life = { 0.5f, 1.3f }, .Size = { 0.016f, 0.036f }, .Tint = sunMote },
					{ .Kind = K::Mote, .Count = 34.0f, .Outward = true, .Radius = 1.2f, .Direction = { 0.0f, 0.7f, 0.0f }, .Cone = 1.4f, .Speed = { 1.0f, 4.0f }, .Life = { 0.5f, 1.1f }, .Size = { 0.014f, 0.03f }, .Tint = moonMote },
					{ .Kind = K::Smoke, .Count = 10.0f, .Outward = true, .Radius = 1.0f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 1.3f, .Speed = { 0.5f, 1.5f }, .Life = { 0.6f, 1.1f }, .Size = { 0.3f, 0.5f }, .Tint = { 0.3f, 0.2f, 0.48f } },
					{ .Kind = K::Streak, .Count = 30.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.2f, 0.0f }, .Cone = 1.4f, .Speed = { 7.0f, 11.0f }, .Life = { 0.12f, 0.26f }, .Size = { 0.014f, 0.024f }, .Tint = sunMote * 0.5f },
				});
				set(Fx::EclipseCore, {
					{ .Kind = K::Streak, .Count = 22.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 1.5f, .Speed = { 5.0f, 11.0f }, .Life = { 0.12f, 0.28f }, .Size = { 0.018f, 0.03f } },
					{ .Kind = K::Mote, .Count = 18.0f, .Outward = true, .Radius = 0.35f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 1.2f, .Speed = { 1.0f, 3.4f }, .Life = { 0.4f, 0.85f }, .Size = { 0.016f, 0.032f } },
				});
				set(Fx::EclipseBreak, {
					{ .Kind = K::Streak, .Count = 16.0f, .Outward = true, .Radius = 0.12f, .Cone = 1.3f, .Speed = { 4.0f, 9.0f }, .Life = { 0.1f, 0.24f }, .Size = { 0.014f, 0.024f } },
					{ .Kind = K::Mote, .Count = 12.0f, .Outward = true, .Radius = 0.35f, .Cone = FullSphere, .Speed = { 0.8f, 2.8f }, .Life = { 0.3f, 0.65f }, .Size = { 0.014f, 0.028f } },
				});
				set(Fx::VoidBurst, {
					{ .Kind = K::Obsidian, .Count = 26.0f, .Outward = true, .Radius = 0.15f, .Cone = FullSphere, .Speed = { 3.0f, 8.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.025f, 0.055f } },
					{ .Kind = K::VioletEmber, .Count = 40.0f, .Outward = true, .Radius = 0.2f, .Cone = FullSphere, .Speed = { 4.0f, 10.0f }, .Life = { 0.3f, 0.7f }, .Size = { 0.022f, 0.04f } },
					{ .Kind = K::Streak, .Count = 18.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 0.2f, 0.0f }, .Cone = 1.3f, .Speed = { 9.0f, 15.0f }, .Life = { 0.12f, 0.26f }, .Size = { 0.02f, 0.032f }, .Tint = glassSpark * 0.55f },
					{ .Kind = K::Smoke, .Count = 8.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 1.2f, .Speed = { 0.8f, 2.2f }, .Life = { 0.5f, 0.9f }, .Size = { 0.3f, 0.5f }, .Tint = soot * 0.6f },
				});
				set(Fx::Tremor, {
					{ .Kind = K::Dust, .Count = 7.0f, .Radius = 0.35f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 1.3f, .Speed = { 0.15f, 0.5f }, .Life = { 0.4f, 0.7f }, .Size = { 0.1f, 0.18f }, .Tint = { 0.78f, 0.7f, 0.62f } },
					{ .Kind = K::Bone, .Count = 9.0f, .Radius = 0.4f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 1.0f, 2.2f }, .Life = { 0.3f, 0.5f }, .Size = { 0.018f, 0.035f }, .Tint = { 0.4f, 0.36f, 0.32f } },
				});
				set(Fx::AshlingTrail, {
					{ .Kind = K::Fire, .Count = 16.0f, .Density = 3.5f, .Shape = SpawnShape::Segment, .Radius = 0.08f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.4f, 0.9f }, .Life = { 0.16f, 0.3f }, .Size = { 0.08f, 0.14f }, .Tint = { 0.75f, 0.75f, 0.75f }, .Inherit = -0.08f },
					{ .Kind = K::Ember, .Count = 7.0f, .Density = 1.6f, .Shape = SpawnShape::Segment, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.6f, 1.6f }, .Life = { 0.5f, 1.1f }, .Size = { 0.014f, 0.026f } },
				});
				set(Fx::AshlingKindle, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.55f, 0.55f }, .Tint = { 0.45f, 0.3f, 0.16f } },
					{ .Kind = K::Fire, .Count = 9.0f, .Outward = true, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 0.6f, 1.6f }, .Life = { 0.18f, 0.36f }, .Size = { 0.12f, 0.22f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Ember, .Count = 14.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 1.5f, 3.5f }, .Life = { 0.5f, 1.0f }, .Size = { 0.018f, 0.032f } },
				});
				set(Fx::AshlingSnuff, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.7f, 0.7f }, .Tint = { 0.5f, 0.32f, 0.16f } },
					{ .Kind = K::Fire, .Count = 12.0f, .Outward = true, .Radius = 0.12f, .Cone = FullSphere, .Speed = { 1.2f, 2.8f }, .Life = { 0.14f, 0.28f }, .Size = { 0.12f, 0.2f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Ember, .Count = 20.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = FullSphere, .Speed = { 2.0f, 5.0f }, .Life = { 0.4f, 0.9f }, .Size = { 0.018f, 0.032f } },
					{ .Kind = K::Smoke, .Count = 4.0f, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.3f, 0.7f }, .Life = { 0.6f, 1.0f }, .Size = { 0.2f, 0.34f }, .Tint = { 0.5f, 0.5f, 0.5f } },
				});
				set(Fx::AshlingFade, {
					{ .Kind = K::Smoke, .Count = 5.0f, .Radius = 0.12f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.35f, .Speed = { 0.3f, 0.6f }, .Life = { 0.8f, 1.3f }, .Size = { 0.2f, 0.32f }, .Tint = { 0.45f, 0.45f, 0.45f } },
					{ .Kind = K::Ember, .Count = 10.0f, .Radius = 0.15f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.5f, 1.4f }, .Life = { 0.6f, 1.2f }, .Size = { 0.014f, 0.026f } },
				});
				set(Fx::AshlingCall, {
					{ .Kind = K::Fire, .Count = 16.0f, .Shape = SpawnShape::Ring, .Radius = 0.55f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.25f, .Speed = { 0.6f, 1.6f }, .Life = { 0.2f, 0.4f }, .Size = { 0.12f, 0.2f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Ember, .Count = 28.0f, .Shape = SpawnShape::Ring, .Radius = 0.6f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 1.2f, 3.0f }, .Life = { 0.5f, 1.1f }, .Size = { 0.018f, 0.032f } },
				});
				set(Fx::AshlingStrike, {
					{ .Kind = K::Fire, .Count = 14.0f, .Outward = true, .Radius = 0.2f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 0.6f, .Speed = { 1.0f, 2.6f }, .Life = { 0.2f, 0.4f }, .Size = { 0.16f, 0.28f }, .Tint = { 0.75f, 0.75f, 0.75f } },
					{ .Kind = K::Ember, .Count = 18.0f, .Outward = true, .Radius = 0.15f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.7f, .Speed = { 2.5f, 5.5f }, .Life = { 0.4f, 0.8f }, .Size = { 0.022f, 0.04f } },
					{ .Kind = K::Smoke, .Count = 3.0f, .Radius = 0.2f, .Speed = { 0.3f, 0.7f }, .Life = { 0.6f, 1.0f }, .Size = { 0.25f, 0.4f }, .Tint = { 0.6f, 0.6f, 0.6f } },
				});
				set(Fx::AshlingLand, {
					{ .Kind = K::Fire, .Count = 5.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.14f, .Direction = { 0.0f, 0.25f, 0.0f }, .Cone = 0.3f, .Speed = { 0.5f, 1.1f }, .Life = { 0.12f, 0.22f }, .Size = { 0.08f, 0.13f }, .Tint = { 0.7f, 0.7f, 0.7f } },
					{ .Kind = K::Ember, .Count = 6.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.12f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.5f, .Speed = { 0.8f, 2.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.012f, 0.022f } },
				});
				set(Fx::FireBurst, {
					{ .Kind = K::Fire, .Count = 22.0f, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.8f, 0.0f }, .Cone = 0.5f, .Speed = { 1.0f, 3.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.2f, 0.35f } },
					{ .Kind = K::Ember, .Count = 16.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 3.0f, 6.0f }, .Life = { 0.5f, 1.0f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Smoke, .Count = 6.0f, .Radius = 0.4f, .Speed = { 0.3f, 0.8f }, .Life = { 0.8f, 1.3f }, .Size = { 0.35f, 0.55f } },
				});
				set(Fx::HitPhysical, {
					{ .Kind = K::Spark, .Count = 8.0f, .Aimed = true, .Radius = 0.05f, .Cone = 0.9f, .Speed = { 2.0f, 5.0f }, .Life = { 0.15f, 0.35f }, .Size = { 0.02f, 0.03f }, .Tint = { 0.9f, 0.9f, 0.9f } },
				});
				set(Fx::HitFire, {
					{ .Kind = K::Ember, .Count = 12.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.9f, .Speed = { 1.5f, 4.0f }, .Life = { 0.3f, 0.7f }, .Size = { 0.025f, 0.04f } },
					{ .Kind = K::Fire, .Count = 4.0f, .Radius = 0.15f, .Speed = { 0.3f, 0.8f }, .Life = { 0.2f, 0.35f }, .Size = { 0.15f, 0.22f } },
				});
				set(Fx::HitCold, {
					{ .Kind = K::IceShard, .Count = 8.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.9f, .Speed = { 1.5f, 3.5f }, .Life = { 0.3f, 0.6f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Frost, .Count = 5.0f, .Radius = 0.15f, .Speed = { 0.2f, 0.6f }, .Life = { 0.25f, 0.45f }, .Size = { 0.15f, 0.25f } },
				});
				set(Fx::HitLightning, {
					{ .Kind = K::Lightning, .Count = 12.0f, .Outward = true, .Radius = 0.1f, .Cone = FullSphere, .Speed = { 3.0f, 6.0f }, .Life = { 0.1f, 0.25f }, .Size = { 0.02f, 0.035f } },
				});
				set(Fx::HitPoison, {
					{ .Kind = K::Poison, .Count = 10.0f, .Outward = true, .Radius = 0.1f, .Direction = { 0.0f, 0.6f, 0.0f }, .Cone = 0.9f, .Speed = { 1.0f, 2.5f }, .Life = { 0.3f, 0.6f }, .Size = { 0.04f, 0.07f } },
				});
				set(Fx::Critical, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.12f, 0.12f }, .Size = { 0.5f, 0.5f }, .Tint = { 0.8f, 0.65f, 0.3f } },
					{ .Kind = K::Spark, .Count = 10.0f, .Outward = true, .Radius = 0.05f, .Cone = FullSphere, .Speed = { 3.0f, 6.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.025f, 0.04f } },
				});
				set(Fx::Death, {
					{ .Kind = K::Bone, .Count = 14.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 1.5f, 0.0f }, .Cone = 0.8f, .Speed = { 1.5f, 3.5f }, .Life = { 0.8f, 1.4f }, .Size = { 0.03f, 0.05f } },
					{ .Kind = K::Dust, .Count = 6.0f, .Radius = 0.3f, .Speed = { 0.2f, 0.6f }, .Life = { 0.6f, 1.0f }, .Size = { 0.3f, 0.45f } },
				});
				set(Fx::Dodge, {
					{ .Kind = K::Dust, .Count = 8.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 0.3f, .Speed = { 0.5f, 1.5f }, .Life = { 0.4f, 0.7f }, .Size = { 0.15f, 0.25f } },
				});
				set(Fx::Blink, {
					{ .Kind = K::Arcane, .Count = 30.0f, .Outward = true, .Radius = 0.4f, .Cone = FullSphere, .Speed = { 1.0f, 3.0f }, .Life = { 0.4f, 0.8f }, .Size = { 0.07f, 0.12f } },
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.15f, 0.15f }, .Size = { 0.7f, 0.7f }, .Tint = { 0.45f, 0.3f, 0.95f } },
				});
				set(Fx::Heal, {
					{ .Kind = K::Heal, .Count = 36.0f, .Shape = SpawnShape::Disc, .Radius = 0.6f, .Speed = { 0.3f, 1.0f }, .Life = { 0.8f, 1.4f }, .Size = { 0.06f, 0.1f } },
					{ .Kind = K::Glow, .Count = 1.0f, .Life = { 0.5f, 0.5f }, .Size = { 1.0f, 1.0f }, .Tint = { 0.3f, 1.0f, 0.45f }, .Lift = 0.6f },
				});
				set(Fx::Slam, {
					{ .Kind = K::Dust, .Count = 16.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 0.3f, .Speed = { 2.0f, 4.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.25f, 0.4f } },
				});
				set(Fx::GroundSlam, {
					{ .Kind = K::Dust, .Count = 26.0f, .Aimed = true, .Radius = 0.5f, .Cone = 0.6f, .Speed = { 3.0f, 7.0f }, .Life = { 0.5f, 0.9f }, .Size = { 0.25f, 0.45f } },
					{ .Kind = K::Bone, .Count = 14.0f, .Aimed = true, .Radius = 0.4f, .Cone = 0.6f, .Speed = { 4.0f, 8.0f }, .Life = { 0.8f, 1.4f }, .Size = { 0.05f, 0.08f }, .Tint = { 0.4f, 0.35f, 0.3f } },
				});
				set(Fx::Cyclone, {
					{ .Kind = K::Dust, .Count = 10.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.8f, .Direction = { 0.0f, 0.2f, 0.0f }, .Cone = 0.3f, .Speed = { 1.5f, 3.0f }, .Life = { 0.4f, 0.7f }, .Size = { 0.2f, 0.3f } },
					{ .Kind = K::Spark, .Count = 10.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 1.0f, .Direction = { 0.0f, 0.3f, 0.0f }, .Cone = 0.4f, .Speed = { 3.0f, 6.0f }, .Life = { 0.2f, 0.4f }, .Size = { 0.025f, 0.04f }, .Tint = { 0.9f, 0.9f, 0.9f } },
				});
				set(Fx::Debris, {
					{ .Kind = K::Dust, .Count = 24.0f, .Shape = SpawnShape::Disc, .Outward = true, .Radius = 0.8f, .Direction = { 0.0f, 0.5f, 0.0f }, .Cone = 0.4f, .Speed = { 1.5f, 4.0f }, .Life = { 0.7f, 1.3f }, .Size = { 0.35f, 0.6f } },
					{ .Kind = K::Bone, .Count = 20.0f, .Outward = true, .Radius = 0.5f, .Direction = { 0.0f, 1.5f, 0.0f }, .Cone = 0.6f, .Speed = { 3.0f, 7.0f }, .Life = { 0.9f, 1.6f }, .Size = { 0.05f, 0.09f }, .Tint = { 0.4f, 0.35f, 0.3f } },
					{ .Kind = K::Shockwave, .Count = 1.0f, .Life = { 0.4f, 0.4f }, .Size = { 3.0f, 3.0f }, .Tint = { 0.7f, 0.55f, 0.4f }, .Lift = -0.45f },
				});
				set(Fx::CrystalBurst, {
					{ .Kind = K::IceShard, .Count = 20.0f, .Outward = true, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.6f, .Speed = { 2.0f, 6.0f }, .Life = { 0.5f, 1.0f }, .Size = { 0.05f, 0.09f } },
					{ .Kind = K::Frost, .Count = 10.0f, .Radius = 0.4f, .Speed = { 0.3f, 1.0f }, .Life = { 0.4f, 0.7f }, .Size = { 0.3f, 0.45f } },
				});
				set(Fx::LootSparkle, {
					{ .Kind = K::Gold, .Count = 8.0f, .Radius = 0.3f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.5f, .Speed = { 0.3f, 0.8f }, .Life = { 0.8f, 1.4f }, .Size = { 0.05f, 0.08f } },
				});
				set(Fx::Gust, {
					{ .Kind = K::Dust, .Count = 18.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.4f, .Direction = { 0.0f, 0.4f, 0.0f }, .Cone = 0.3f, .Speed = { 2.0f, 4.5f }, .Life = { 0.5f, 0.9f }, .Size = { 0.25f, 0.45f }, .Tint = { 0.75f, 0.8f, 0.95f } },
					{ .Kind = K::Spark, .Count = 14.0f, .Shape = SpawnShape::Ring, .Outward = true, .Radius = 0.6f, .Direction = { 0.0f, 1.2f, 0.0f }, .Cone = 0.5f, .Speed = { 2.0f, 5.0f }, .Life = { 0.3f, 0.6f }, .Size = { 0.02f, 0.035f }, .Tint = { 0.6f, 0.75f, 1.0f } },
				});
				set(Fx::Starstep, {
					{ .Kind = K::Glow, .Count = 14.0f, .Shape = SpawnShape::Disc, .Radius = 0.35f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.3f, .Speed = { 0.1f, 0.4f }, .Life = { 0.6f, 1.1f }, .Size = { 0.03f, 0.06f }, .Tint = { 0.55f, 0.7f, 1.3f } },
				});
				set(Fx::BalloonPop, {
					{ .Kind = K::Flash, .Count = 1.0f, .Life = { 0.1f, 0.1f }, .Size = { 0.9f, 0.9f }, .Tint = { 1.0f, 0.5f, 0.45f } },
					{ .Kind = K::Bone, .Count = 16.0f, .Outward = true, .Radius = 0.3f, .Cone = FullSphere, .Speed = { 2.0f, 5.0f }, .Life = { 0.6f, 1.1f }, .Size = { 0.04f, 0.07f }, .Tint = { 0.85f, 0.12f, 0.1f } },
				});
				set(Fx::CoinToss, {
					{ .Kind = K::Gold, .Count = 12.0f, .Radius = 0.1f, .Direction = { 0.0f, -1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 1.0f, 2.5f }, .Life = { 0.8f, 1.4f }, .Size = { 0.05f, 0.08f } },
				});
				set(Fx::GatewaySwirl, {
					{ .Kind = K::Arcane, .Count = 30.0f, .Shape = SpawnShape::Ring, .Radius = 0.9f, .Direction = { 0.0f, 1.0f, 0.0f }, .Cone = 0.4f, .Speed = { 0.2f, 0.6f }, .Life = { 0.8f, 1.5f }, .Size = { 0.06f, 0.1f } },
				});
				const auto cast = [&](Fx id, ParticleKind kind, glm::vec3 tint)
				{
					set(id, { { .Kind = kind, .Count = 30.0f, .Radius = 0.1f, .Speed = { 0.2f, 0.6f }, .Life = { 0.2f, 0.45f }, .Size = { 0.04f, 0.07f }, .Tint = tint } });
				};
				cast(Fx::CastFire, ParticleKind::Ember, glm::vec3(1.0f));
				cast(Fx::CastFrost, ParticleKind::Frost, glm::vec3(1.0f));
				cast(Fx::CastLightning, ParticleKind::Lightning, glm::vec3(1.0f));
				cast(Fx::CastArcane, ParticleKind::Arcane, glm::vec3(1.0f));
				cast(Fx::CastNature, ParticleKind::Heal, glm::vec3(1.0f));
				set(Fx::MeteorTrail, {
					{ .Kind = K::EmberFlame, .Count = 30.0f, .Density = 4.0f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.25f, .Cone = 0.35f, .Speed = { 2.0f, 5.0f }, .Life = { 0.16f, 0.32f }, .Size = { 0.4f, 0.65f } },
					{ .Kind = K::Ember, .Count = 30.0f, .Density = 3.0f, .Shape = SpawnShape::Segment, .Aimed = true, .Radius = 0.3f, .Cone = 0.8f, .Speed = { 2.0f, 5.0f }, .Life = { 0.35f, 0.8f }, .Size = { 0.035f, 0.06f }, .Inherit = 0.1f },
					{ .Kind = K::Smoke, .Count = 14.0f, .Density = 1.5f, .Shape = SpawnShape::Segment, .Radius = 0.35f, .Speed = { 0.2f, 0.6f }, .Life = { 0.6f, 1.1f }, .Size = { 0.45f, 0.8f } },
				});
				return fx;
			}();
			return table;
		}

		ParticleSpawn MakeSpawn(const FxLayer& layer, const glm::vec3& position, const glm::vec3& direction, float scale, const glm::vec3& tint)
		{
			const float grow = std::sqrt(std::max(scale, 0.01f));
			ParticleSpawn spawn;
			spawn.Material = uint32_t(layer.Kind);
			spawn.Shape = layer.Shape;
			spawn.Outward = layer.Outward;
			spawn.Origin = position + Up * layer.Lift;
			spawn.Radius = layer.Radius * scale;
			spawn.Direction = layer.Aimed ? direction : layer.Direction;
			spawn.Cone = layer.Cone;
			spawn.Speed = layer.Speed * grow;
			spawn.Life = layer.Life;
			spawn.Size = layer.Size * (layer.Kind == ParticleKind::Shockwave || layer.Kind == ParticleKind::Flash ? scale : grow);
			spawn.Tint = layer.Tint * tint;
			return spawn;
		}
	}

	std::vector<ParticleMaterial> MakeParticleMaterials()
	{
		std::vector<ParticleMaterial> materials(static_cast<size_t>(ParticleKind::Count));
		const auto define = [&](ParticleKind kind, ParticleShape shape, ParticleAlign align, float additive, float emission) -> ParticleMaterial&
		{
			ParticleMaterial& material = materials[size_t(kind)];
			material.Look = glm::vec4(float(shape), additive, emission, 0.0f);
			material.Motion = glm::vec4(0.0f, 0.25f, float(align), 0.0f);
			return material;
		};

		ParticleMaterial& glow = define(ParticleKind::Glow, ParticleShape::Glow, ParticleAlign::Billboard, 1.0f, 1.0f);
		SetColors(glow, { 1.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 0.6f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.0f, 0.15f, 0.6f, 1.0f });
		glow.Sizes = { 0.8f, 1.0f, 1.0f, 0.9f };
		glow.Physics = { 0.0f, 1.0f, 0.0f, 0.0f };

		ParticleMaterial& fire = define(ParticleKind::Fire, ParticleShape::Fire, ParticleAlign::Velocity, 0.4f, 0.6f);
		SetColors(fire, { 1.35f, 0.6f, 0.16f, 0.0f }, { 1.3f, 0.57f, 0.15f, 1.0f }, { 1.1f, 0.46f, 0.11f, 1.0f }, { 0.75f, 0.28f, 0.06f, 0.0f }, { 0.0f, 0.08f, 0.6f, 1.0f });
		fire.Sizes = { 0.5f, 1.0f, 0.85f, 0.4f };
		fire.SizeTimes = { 0.0f, 0.25f, 0.6f, 1.0f };
		fire.Physics = { 3.0f, 2.5f, 4.0f, 1.4f };
		fire.Motion.y = 0.3f;
		fire.Look.w = 0.08f;
		fire.Motion.w = 1.2f;

		ParticleMaterial& emberFlame = define(ParticleKind::EmberFlame, ParticleShape::Fire, ParticleAlign::Velocity, 0.4f, 0.7f);
		SetColors(emberFlame, { 1.5f, 0.7f, 0.2f, 0.0f }, { 1.4f, 0.62f, 0.16f, 1.0f }, { 1.15f, 0.45f, 0.1f, 0.9f }, { 0.7f, 0.22f, 0.04f, 0.0f }, { 0.0f, 0.06f, 0.55f, 1.0f });
		emberFlame.Sizes = { 0.7f, 1.0f, 0.9f, 0.5f };
		emberFlame.SizeTimes = { 0.0f, 0.2f, 0.6f, 1.0f };
		emberFlame.Physics = { 0.3f, 3.0f, 1.0f, 1.4f };
		emberFlame.Motion.y = 0.3f;
		emberFlame.Look.w = 0.35f;

		const auto hued = [&](ParticleKind kind, ParticleShape shape, float additive, float emission) -> ParticleMaterial&
		{
			ParticleMaterial& material = define(kind, shape, ParticleAlign::Velocity, additive, emission);
			SetColors(material, { 1.5f, 1.5f, 1.5f, 0.0f }, { 1.45f, 1.45f, 1.45f, 1.0f }, { 1.15f, 1.15f, 1.15f, 0.9f }, { 0.7f, 0.7f, 0.7f, 0.0f }, { 0.0f, 0.06f, 0.55f, 1.0f });
			material.Sizes = { 0.7f, 1.0f, 0.9f, 0.5f };
			material.SizeTimes = { 0.0f, 0.2f, 0.6f, 1.0f };
			material.Motion.y = 0.3f;
			return material;
		};
		ParticleMaterial& hueFlame = hued(ParticleKind::HueFlame, ParticleShape::Fire, 0.4f, 0.7f);
		hueFlame.Physics = { 0.3f, 3.0f, 1.0f, 1.4f };
		hueFlame.Look.w = 0.35f;
		ParticleMaterial& shadeFlame = define(ParticleKind::ShadeFlame, ParticleShape::Fire, ParticleAlign::Billboard, 0.0f, 0.4f);
		SetColors(shadeFlame, { 0.035f, 0.075f, 0.25f, 0.0f }, { 0.02f, 0.044f, 0.165f, 0.94f }, { 0.008f, 0.016f, 0.065f, 0.88f }, { 0.004f, 0.008f, 0.03f, 0.0f }, { 0.0f, 0.12f, 0.6f, 1.0f });
		shadeFlame.Sizes = { 0.6f, 1.0f, 0.85f, 0.4f };
		shadeFlame.SizeTimes = { 0.0f, 0.25f, 0.6f, 1.0f };
		shadeFlame.Physics = { 3.5f, 3.0f, 3.0f, 1.6f };
		shadeFlame.Motion.y = 0.3f;
		shadeFlame.Look.w = 0.08f;
		ParticleMaterial& hueRise = hued(ParticleKind::HueFlameRise, ParticleShape::Fire, 0.4f, 0.6f);
		hueRise.Physics = { 3.0f, 2.5f, 4.0f, 1.4f };
		hueRise.Look.w = 0.08f;
		hueRise.Motion.w = 1.2f;
		ParticleMaterial& hueBlast = hued(ParticleKind::HueBlast, ParticleShape::Fire, 0.4f, 0.4f);
		hueBlast.Physics = { 0.3f, 5.0f, 0.6f, 1.2f };
		hueBlast.Sizes = { 0.6f, 1.0f, 1.1f, 0.8f };
		hueBlast.Look.w = 0.12f;
		hueBlast.Motion.w = 0.25f;
		ParticleMaterial& hueSpark = define(ParticleKind::HueSpark, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 1.4f);
		SetColors(hueSpark, { 3.0f, 3.0f, 3.0f, 1.0f }, { 2.2f, 2.2f, 2.2f, 1.0f }, { 1.0f, 1.0f, 1.0f, 0.8f }, { 0.25f, 0.25f, 0.25f, 0.0f }, { 0.0f, 0.4f, 0.8f, 1.0f });
		hueSpark.Sizes = { 1.0f, 1.0f, 0.8f, 0.3f };
		hueSpark.Physics = { 0.8f, 2.0f, 3.0f, 1.8f };
		hueSpark.Look.w = 0.05f;

		ParticleMaterial& ember = define(ParticleKind::Ember, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 1.6f);
		SetColors(ember, { 5.0f, 2.5f, 0.6f, 1.0f }, { 3.5f, 1.3f, 0.25f, 1.0f }, { 1.5f, 0.35f, 0.05f, 0.8f }, { 0.4f, 0.05f, 0.0f, 0.0f }, { 0.0f, 0.4f, 0.8f, 1.0f });
		ember.Sizes = { 1.0f, 1.0f, 0.8f, 0.3f };
		ember.Physics = { 1.2f, 1.2f, 5.0f, 1.8f };
		ember.Look.w = 0.05f;

		ParticleMaterial& smoke = define(ParticleKind::Smoke, ParticleShape::Smoke, ParticleAlign::Billboard, 0.0f, 0.0f);
		SetColors(smoke, { 0.16f, 0.15f, 0.15f, 0.0f }, { 0.13f, 0.12f, 0.12f, 0.7f }, { 0.11f, 0.11f, 0.11f, 0.45f }, { 0.1f, 0.1f, 0.1f, 0.0f }, { 0.0f, 0.15f, 0.6f, 1.0f });
		smoke.Sizes = { 0.4f, 0.8f, 1.2f, 1.6f };
		smoke.SizeTimes = { 0.0f, 0.2f, 0.6f, 1.0f };
		smoke.Physics = { 0.8f, 1.8f, 1.2f, 0.7f };
		smoke.Motion.x = 0.5f;
		smoke.Motion.y = 0.6f;

		ParticleMaterial& spark = define(ParticleKind::Spark, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 1.8f);
		SetColors(spark, { 6.0f, 4.5f, 2.5f, 1.0f }, { 4.0f, 2.2f, 0.7f, 1.0f }, { 1.5f, 0.4f, 0.08f, 0.8f }, { 0.3f, 0.05f, 0.0f, 0.0f }, { 0.0f, 0.3f, 0.75f, 1.0f });
		spark.Sizes = { 1.0f, 1.0f, 0.8f, 0.5f };
		spark.Physics = { -11.0f, 0.5f, 0.0f, 0.0f };
		spark.Collision = { 0.45f, 0.3f, 1.0f, 0.12f };
		spark.Look.w = 0.035f;

		ParticleMaterial& frost = define(ParticleKind::Frost, ParticleShape::Glow, ParticleAlign::Billboard, 0.6f, 0.5f);
		SetColors(frost, { 0.7f, 1.1f, 1.6f, 0.0f }, { 0.6f, 1.0f, 1.5f, 0.55f }, { 0.4f, 0.75f, 1.2f, 0.3f }, { 0.2f, 0.4f, 0.8f, 0.0f }, { 0.0f, 0.2f, 0.6f, 1.0f });
		frost.Sizes = { 0.5f, 1.0f, 1.3f, 1.5f };
		frost.Physics = { -0.4f, 2.5f, 1.5f, 0.9f };
		frost.Motion.y = 0.4f;

		ParticleMaterial& shard = define(ParticleKind::IceShard, ParticleShape::Shard, ParticleAlign::Billboard, 0.35f, 0.5f);
		SetColors(shard, { 1.4f, 1.9f, 2.4f, 1.0f }, { 1.0f, 1.5f, 2.2f, 1.0f }, { 0.6f, 1.0f, 1.8f, 0.8f }, { 0.3f, 0.6f, 1.2f, 0.0f }, { 0.0f, 0.5f, 0.85f, 1.0f });
		shard.Sizes = { 1.0f, 1.0f, 1.0f, 0.6f };
		shard.Physics = { -12.0f, 0.3f, 0.0f, 0.0f };
		shard.Collision = { 0.3f, 0.5f, 1.0f, 0.08f };
		shard.Motion.x = 7.0f;

		ParticleMaterial& lightning = define(ParticleKind::Lightning, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 2.2f);
		SetColors(lightning, { 4.0f, 4.5f, 6.0f, 1.0f }, { 2.0f, 2.8f, 5.5f, 1.0f }, { 0.8f, 1.2f, 3.5f, 0.6f }, { 0.2f, 0.3f, 1.2f, 0.0f }, { 0.0f, 0.3f, 0.7f, 1.0f });
		lightning.Sizes = { 1.0f, 0.9f, 0.7f, 0.4f };
		lightning.Physics = { 0.0f, 3.0f, 12.0f, 3.0f };
		lightning.Look.w = 0.03f;

		ParticleMaterial& arcane = define(ParticleKind::Arcane, ParticleShape::Star, ParticleAlign::Billboard, 1.0f, 1.4f);
		SetColors(arcane, { 2.2f, 1.2f, 4.0f, 0.0f }, { 1.8f, 0.9f, 3.6f, 1.0f }, { 0.9f, 0.35f, 2.2f, 0.6f }, { 0.3f, 0.1f, 0.8f, 0.0f }, { 0.0f, 0.15f, 0.6f, 1.0f });
		arcane.Sizes = { 0.6f, 1.0f, 0.9f, 0.4f };
		arcane.Physics = { 0.6f, 1.8f, 3.0f, 1.5f };
		arcane.Motion.x = 2.5f;

		ParticleMaterial& poison = define(ParticleKind::Poison, ParticleShape::Glow, ParticleAlign::Billboard, 0.5f, 0.7f);
		SetColors(poison, { 0.9f, 2.6f, 0.4f, 0.9f }, { 0.6f, 1.9f, 0.25f, 0.8f }, { 0.3f, 0.9f, 0.1f, 0.5f }, { 0.1f, 0.3f, 0.05f, 0.0f }, { 0.0f, 0.4f, 0.8f, 1.0f });
		poison.Sizes = { 0.8f, 1.0f, 1.0f, 0.6f };
		poison.Physics = { -6.0f, 0.8f, 0.0f, 0.0f };
		poison.Collision = { 0.05f, 0.9f, 1.0f, 0.25f };

		ParticleMaterial& heal = define(ParticleKind::Heal, ParticleShape::Star, ParticleAlign::Billboard, 1.0f, 1.1f);
		SetColors(heal, { 0.6f, 2.4f, 1.0f, 0.0f }, { 0.5f, 2.2f, 0.9f, 1.0f }, { 0.3f, 1.4f, 0.6f, 0.6f }, { 0.1f, 0.5f, 0.2f, 0.0f }, { 0.0f, 0.2f, 0.65f, 1.0f });
		heal.Sizes = { 0.5f, 1.0f, 0.9f, 0.4f };
		heal.Physics = { 2.2f, 1.2f, 1.2f, 1.0f };
		heal.Motion.x = 1.5f;

		ParticleMaterial& dust = define(ParticleKind::Dust, ParticleShape::Smoke, ParticleAlign::Billboard, 0.0f, 0.0f);
		SetColors(dust, { 0.5f, 0.45f, 0.38f, 0.0f }, { 0.47f, 0.42f, 0.36f, 0.6f }, { 0.42f, 0.38f, 0.33f, 0.35f }, { 0.4f, 0.36f, 0.31f, 0.0f }, { 0.0f, 0.15f, 0.6f, 1.0f });
		dust.Sizes = { 0.35f, 0.8f, 1.2f, 1.5f };
		dust.Physics = { 0.25f, 3.0f, 0.8f, 0.8f };
		dust.Motion.x = 0.6f;
		dust.Motion.y = 0.5f;

		ParticleMaterial& bone = define(ParticleKind::Bone, ParticleShape::Debris, ParticleAlign::Billboard, 0.0f, 0.0f);
		SetColors(bone, { 0.62f, 0.58f, 0.5f, 1.0f }, { 0.6f, 0.56f, 0.48f, 1.0f }, { 0.55f, 0.5f, 0.43f, 0.9f }, { 0.5f, 0.46f, 0.4f, 0.0f }, { 0.0f, 0.7f, 0.9f, 1.0f });
		bone.Physics = { -13.0f, 0.3f, 0.0f, 0.0f };
		bone.Collision = { 0.25f, 0.75f, 1.0f, 0.05f };
		bone.Motion.x = 9.0f;
		bone.Motion.y = 0.05f;

		ParticleMaterial& shockwave = define(ParticleKind::Shockwave, ParticleShape::Ring, ParticleAlign::Ground, 1.0f, 1.2f);
		SetColors(shockwave, { 2.5f, 2.0f, 1.6f, 1.0f }, { 1.6f, 1.0f, 0.6f, 0.7f }, { 0.6f, 0.3f, 0.15f, 0.3f }, { 0.2f, 0.1f, 0.05f, 0.0f }, { 0.0f, 0.35f, 0.7f, 1.0f });
		shockwave.Sizes = { 0.15f, 0.7f, 0.95f, 1.0f };
		shockwave.SizeTimes = { 0.0f, 0.3f, 0.7f, 1.0f };
		shockwave.Motion.y = 0.1f;

		ParticleMaterial& flash = define(ParticleKind::Flash, ParticleShape::Glow, ParticleAlign::Billboard, 1.0f, 2.5f);
		SetColors(flash, { 2.2f, 1.7f, 1.2f, 1.0f }, { 1.4f, 0.9f, 0.5f, 0.6f }, { 0.5f, 0.25f, 0.1f, 0.2f }, { 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.3f, 0.6f, 1.0f });
		flash.Sizes = { 0.6f, 1.0f, 1.0f, 0.9f };
		flash.Motion.y = 0.5f;

		ParticleMaterial& snow = define(ParticleKind::Snow, ParticleShape::Glow, ParticleAlign::Billboard, 0.0f, 0.0f);
		SetColors(snow, { 0.9f, 0.94f, 1.0f, 0.0f }, { 0.9f, 0.94f, 1.0f, 0.85f }, { 0.88f, 0.92f, 0.98f, 0.8f }, { 0.85f, 0.9f, 0.96f, 0.0f }, { 0.0f, 0.1f, 0.85f, 1.0f });
		snow.Physics = { -0.5f, 0.8f, 0.8f, 0.35f };

		ParticleMaterial& wind = define(ParticleKind::Wind, ParticleShape::Spark, ParticleAlign::Velocity, 0.0f, 1.0f);
		SetColors(wind, { 1.1f, 1.15f, 1.2f, 0.0f }, { 1.1f, 1.15f, 1.2f, 0.42f }, { 1.05f, 1.1f, 1.18f, 0.3f }, { 1.0f, 1.05f, 1.15f, 0.0f }, { 0.0f, 0.2f, 0.65f, 1.0f });
		wind.Physics = { 0.0f, 0.1f, 1.2f, 0.35f };
		wind.Look.w = 1.6f;

		ParticleMaterial& rain = define(ParticleKind::Rain, ParticleShape::Spark, ParticleAlign::Velocity, 0.0f, 1.0f);
		SetColors(rain, { 0.55f, 0.6f, 0.72f, 0.0f }, { 0.55f, 0.6f, 0.72f, 0.38f }, { 0.5f, 0.56f, 0.68f, 0.32f }, { 0.5f, 0.55f, 0.66f, 0.0f }, { 0.0f, 0.12f, 0.8f, 1.0f });
		rain.Physics = { -6.0f, 0.0f, 0.0f, 0.0f };
		rain.Look.w = 1.5f;

		ParticleMaterial& mote = define(ParticleKind::Mote, ParticleShape::Star, ParticleAlign::Billboard, 1.0f, 1.6f);
		SetColors(mote, { 1.2f, 1.5f, 1.9f, 0.0f }, { 0.75f, 1.2f, 1.8f, 1.0f }, { 0.35f, 0.7f, 1.4f, 0.8f }, { 0.15f, 0.35f, 0.8f, 0.0f }, { 0.0f, 0.15f, 0.7f, 1.0f });
		mote.Sizes = { 0.5f, 1.0f, 0.9f, 0.3f };
		mote.Physics = { 0.0f, 0.0f, 0.0f, 0.0f };
		mote.Motion.x = 3.0f;

		ParticleMaterial& gold = define(ParticleKind::Gold, ParticleShape::Star, ParticleAlign::Billboard, 1.0f, 1.3f);
		SetColors(gold, { 3.5f, 2.6f, 0.9f, 0.0f }, { 3.2f, 2.3f, 0.7f, 1.0f }, { 1.8f, 1.1f, 0.25f, 0.6f }, { 0.6f, 0.3f, 0.05f, 0.0f }, { 0.0f, 0.2f, 0.6f, 1.0f });
		gold.Sizes = { 0.5f, 1.0f, 0.8f, 0.3f };
		gold.Physics = { 0.9f, 1.5f, 1.0f, 1.0f };
		gold.Motion.x = 1.0f;

		ParticleMaterial& violetFire = define(ParticleKind::VioletFire, ParticleShape::Flame, ParticleAlign::Billboard, 0.4f, 0.6f);
		SetColors(violetFire, { 1.6f, 0.65f, 2.2f, 0.0f }, { 1.3f, 0.35f, 2.0f, 0.9f }, { 0.6f, 0.1f, 1.25f, 0.6f }, { 0.12f, 0.02f, 0.28f, 0.0f }, { 0.0f, 0.12f, 0.5f, 1.0f });
		violetFire.Sizes = { 0.5f, 1.0f, 0.85f, 0.4f };
		violetFire.SizeTimes = { 0.0f, 0.25f, 0.6f, 1.0f };
		violetFire.Physics = { 3.0f, 2.5f, 4.0f, 1.4f };
		violetFire.Motion.y = 0.3f;

		ParticleMaterial& sulfurFire = define(ParticleKind::SulfurFire, ParticleShape::Flame, ParticleAlign::Billboard, 0.5f, 0.8f);
		SetColors(sulfurFire, { 0.25f, 0.9f, 3.0f, 0.0f }, { 0.15f, 0.65f, 2.7f, 0.9f }, { 0.08f, 0.3f, 1.6f, 0.6f }, { 0.03f, 0.06f, 0.4f, 0.0f }, { 0.0f, 0.12f, 0.5f, 1.0f });
		sulfurFire.Sizes = { 0.5f, 1.0f, 0.85f, 0.4f };
		sulfurFire.SizeTimes = { 0.0f, 0.25f, 0.6f, 1.0f };
		sulfurFire.Physics = { 3.0f, 2.5f, 4.0f, 1.4f };
		sulfurFire.Motion.y = 0.3f;

		ParticleMaterial& leaf = define(ParticleKind::Leaf, ParticleShape::Leaf, ParticleAlign::Tumble, 0.0f, 0.0f);
		SetColors(leaf, { 0.62f, 0.55f, 0.5f, 0.0f }, { 0.62f, 0.55f, 0.5f, 1.0f }, { 0.5f, 0.45f, 0.42f, 1.0f }, { 0.4f, 0.36f, 0.34f, 0.0f }, { 0.0f, 0.04f, 0.88f, 1.0f });
		leaf.Physics = { -0.75f, 1.1f, 1.6f, 0.45f };
		leaf.Collision = { 0.0f, 1.0f, 1.0f, 0.0f };
		leaf.Motion.x = 1.3f;
		leaf.Motion.y = 0.1f;

		ParticleMaterial& spray = define(ParticleKind::Spray, ParticleShape::Spark, ParticleAlign::Velocity, 0.0f, 0.0f);
		SetColors(spray, { 0.85f, 0.92f, 0.95f, 0.0f }, { 0.85f, 0.92f, 0.95f, 0.75f }, { 0.8f, 0.88f, 0.92f, 0.6f }, { 0.78f, 0.86f, 0.9f, 0.0f }, { 0.0f, 0.1f, 0.75f, 1.0f });
		spray.Sizes = { 0.8f, 1.0f, 0.9f, 0.6f };
		spray.Physics = { -9.0f, 0.6f, 0.0f, 0.0f };
		spray.Look.w = 0.6f;

		ParticleMaterial& mist = define(ParticleKind::Mist, ParticleShape::Smoke, ParticleAlign::Billboard, 0.0f, 0.0f);
		SetColors(mist, { 0.82f, 0.9f, 0.95f, 0.0f }, { 0.82f, 0.9f, 0.95f, 0.22f }, { 0.8f, 0.88f, 0.93f, 0.14f }, { 0.78f, 0.86f, 0.92f, 0.0f }, { 0.0f, 0.2f, 0.6f, 1.0f });
		mist.Sizes = { 0.4f, 0.8f, 1.15f, 1.4f };
		mist.Physics = { 0.15f, 1.6f, 0.5f, 0.6f };
		mist.Motion.x = 0.4f;
		mist.Motion.y = 0.4f;

		ParticleMaterial& violetEmber = define(ParticleKind::VioletEmber, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 1.6f);
		SetColors(violetEmber, { 3.0f, 1.2f, 4.0f, 1.0f }, { 2.4f, 0.6f, 3.6f, 1.0f }, { 1.0f, 0.15f, 2.0f, 0.8f }, { 0.25f, 0.02f, 0.6f, 0.0f }, { 0.0f, 0.4f, 0.8f, 1.0f });
		violetEmber.Sizes = { 1.0f, 1.0f, 0.8f, 0.3f };
		violetEmber.Physics = { 1.2f, 1.2f, 5.0f, 1.8f };
		violetEmber.Look.w = 0.05f;

		ParticleMaterial& streak = define(ParticleKind::Streak, ParticleShape::Spark, ParticleAlign::Velocity, 1.0f, 1.5f);
		SetColors(streak, { 2.6f, 2.3f, 2.6f, 0.0f }, { 2.2f, 1.8f, 2.2f, 1.0f }, { 1.2f, 0.8f, 1.3f, 0.8f }, { 0.3f, 0.15f, 0.35f, 0.0f }, { 0.0f, 0.15f, 0.7f, 1.0f });
		streak.Sizes = { 0.6f, 1.0f, 0.9f, 0.4f };
		streak.Look.w = 0.04f;

		ParticleMaterial& hexShard = define(ParticleKind::HexShard, ParticleShape::Hex, ParticleAlign::Billboard, 0.6f, 0.6f);
		SetColors(hexShard, { 0.5f, 1.0f, 1.5f, 1.0f }, { 0.32f, 0.75f, 1.3f, 1.0f }, { 0.16f, 0.45f, 0.9f, 0.8f }, { 0.06f, 0.2f, 0.5f, 0.0f }, { 0.0f, 0.3f, 0.7f, 1.0f });
		hexShard.Sizes = { 1.0f, 1.0f, 0.9f, 0.5f };
		hexShard.Physics = { -9.0f, 0.6f, 0.0f, 0.0f };
		hexShard.Collision = { 0.3f, 0.5f, 1.0f, 0.08f };
		hexShard.Motion.x = 6.0f;

		ParticleMaterial& diamondShard = define(ParticleKind::DiamondShard, ParticleShape::Shard, ParticleAlign::Billboard, 0.55f, 0.55f);
		SetColors(diamondShard, { 1.5f, 1.35f, 1.1f, 1.0f }, { 1.15f, 1.0f, 1.25f, 1.0f }, { 0.65f, 0.5f, 0.95f, 0.8f }, { 0.25f, 0.18f, 0.45f, 0.0f }, { 0.0f, 0.3f, 0.7f, 1.0f });
		diamondShard.Sizes = { 1.0f, 1.0f, 0.9f, 0.5f };
		diamondShard.Physics = { -11.0f, 0.5f, 0.0f, 0.0f };
		diamondShard.Collision = { 0.3f, 0.5f, 1.0f, 0.08f };
		diamondShard.Motion.x = 8.0f;

		ParticleMaterial& obsidian = define(ParticleKind::Obsidian, ParticleShape::Shard, ParticleAlign::Billboard, 0.0f, 0.12f);
		SetColors(obsidian, { 0.2f, 0.12f, 0.32f, 1.0f }, { 0.07f, 0.055f, 0.1f, 1.0f }, { 0.05f, 0.045f, 0.07f, 0.9f }, { 0.04f, 0.035f, 0.05f, 0.0f }, { 0.0f, 0.15f, 0.8f, 1.0f });
		obsidian.Sizes = { 1.0f, 1.0f, 1.0f, 0.7f };
		obsidian.Physics = { -13.0f, 0.3f, 0.0f, 0.0f };
		obsidian.Collision = { 0.3f, 0.6f, 1.0f, 0.06f };
		obsidian.Motion.x = 9.0f;
		return materials;
	}

	std::optional<Fx> TrailFor(AbilityId ability)
	{
		switch (ability)
		{
		case AbilityId::EmberBolt:
		case AbilityId::EmberFlare:
			return Fx::EmberTrail;
		case AbilityId::DarkBolt:
			return Fx::DarkWake;
		case AbilityId::FrostSpear:
			return Fx::SpearTrail;
		case AbilityId::PurpleFireball:
			return Fx::FireballWake;
		case AbilityId::Spit:
			return Fx::PoisonTrail;
		case AbilityId::TomeVolley:
		case AbilityId::InkSpiral:
			return Fx::ArcaneTrail;
		case AbilityId::ObsidianBlades:
			return Fx::ObsidianTrail;
		case AbilityId::ShardBurst:
			return Fx::ShardTrail;
		default:
			return std::nullopt;
		}
	}

	std::optional<Fx> ProjectileImpactFor(AbilityId ability)
	{
		switch (ability)
		{
		case AbilityId::ArcLightning:
			return Fx::LightningBurst;
		case AbilityId::ShardBurst:
			return Fx::FrostBurst;
		case AbilityId::FrostSpear:
			return Fx::SpearShatter;
		case AbilityId::ObsidianBlades:
			return Fx::ObsidianCrumble;
		case AbilityId::EmberBolt:
		case AbilityId::EmberFlare:
			return Fx::FireBurst;
		case AbilityId::Spit:
			return Fx::PoisonSplash;
		case AbilityId::TomeVolley:
		case AbilityId::InkSpiral:
			return Fx::ArcaneBurst;
		default:
			return std::nullopt;
		}
	}

	std::optional<Fx> EffectBurstFor(AbilityId ability)
	{
		switch (ability)
		{
		case AbilityId::Eclipse:
			return Fx::EclipseSlam;
		case AbilityId::PurpleFireball:
			return Fx::FireballBlast;
		case AbilityId::Comet:
			return Fx::MeteorImpact;
		case AbilityId::Gust:
			return Fx::Cyclone;
		case AbilityId::StormJump:
			return Fx::HitLightning;
		case AbilityId::StormStrike:
			return Fx::LightningBurst;
		case AbilityId::GravityWell:
		case AbilityId::DiamondWard:
			return std::nullopt;
		case AbilityId::Warp:
		case AbilityId::WarpWake:
			return Fx::Blink;
		case AbilityId::WardBurst:
			return Fx::CrystalBurst;
		case AbilityId::DarkBolt:
			return Fx::DarkStrike;
		case AbilityId::HexBash:
			return Fx::ArcaneBurst;
		case AbilityId::RuneBlast:
		case AbilityId::Firestrike:
			return Fx::FireBurst;
		case AbilityId::Slam:
			return Fx::Slam;
		case AbilityId::TailSweep:
			return Fx::Debris;
		case AbilityId::PageStorm:
		case AbilityId::ArcaneBurst:
		case AbilityId::ArcaneRing:
			return Fx::ArcaneBurst;
		case AbilityId::SwordShatter:
			return Fx::SwordShatter;
		case AbilityId::Ashlings:
			return Fx::AshlingCall;
		case AbilityId::AshlingDive:
			return Fx::AshlingStrike;
		case AbilityId::ShelfCrush:
		case AbilityId::Eruption:
			return Fx::Debris;
		case AbilityId::CrystalSpike:
		case AbilityId::CrystalRain:
			return Fx::CrystalBurst;
		default:
			return std::nullopt;
		}
	}

	std::optional<Fx> CastFor(AbilityId ability)
	{
		const AbilityDef& def = GetAbility(ability);
		const bool finisher = ability == AbilityId::EmberFlare;
		if ((!def.Spell && !finisher) || ability == AbilityId::EarthSpike || ability == AbilityId::PurpleFireball || ability == AbilityId::ObsidianBlades || ability == AbilityId::HexShield)
			return std::nullopt;
		switch (def.Damages)
		{
		case Element::Fire:
			return Fx::CastFire;
		case Element::Cold:
			return Fx::CastFrost;
		case Element::Lightning:
			return Fx::CastLightning;
		default:
			return def.Kind == AbilityKind::Heal ? Fx::CastNature : Fx::CastArcane;
		}
	}

	Fx HitFor(Element element)
	{
		switch (element)
		{
		case Element::Fire:
			return Fx::HitFire;
		case Element::Cold:
			return Fx::HitCold;
		case Element::Lightning:
			return Fx::HitLightning;
		case Element::Poison:
			return Fx::HitPoison;
		default:
			return Fx::HitPhysical;
		}
	}

	void EffectSystem::Burst(Fx fx, const glm::vec3& position, const glm::vec3& direction, float scale, const glm::vec3& tint)
	{
		if (size_t(fx) >= size_t(Fx::Count))
			return;
		for (const FxLayer& layer : FxTable()[size_t(fx)])
		{
			ParticleSpawn spawn = MakeSpawn(layer, position, direction, scale, tint);
			spawn.Count = uint32_t(std::lround(layer.Count * std::clamp(scale, 0.5f, 3.0f)));
			m_Particles.Spawn(spawn);
		}
	}

	void EffectSystem::Trail(Fx fx, uint64_t key, const glm::vec3& position, float dt, float scale, const glm::vec3& tint)
	{
		if (size_t(fx) >= size_t(Fx::Count))
			return;
		const FxLayers& layers = FxTable()[size_t(fx)];
		const uint64_t id = (key << 8) | uint64_t(fx);
		const auto [it, inserted] = m_Trails.try_emplace(id);
		TrailState& state = it->second;
		if (inserted)
		{
			state.Last = position;
			state.Carry.assign(layers.size(), 0.0f);
		}
		state.Touched = true;
		const glm::vec3 travel = position - state.Last;
		const float distance = glm::length(travel);
		const glm::vec3 velocity = dt > 1e-4f && distance < 4.0f ? travel / dt : glm::vec3(0.0f);
		for (size_t i = 0; i < layers.size(); i++)
		{
			const FxLayer& layer = layers[i];
			state.Carry[i] += layer.Count * dt + layer.Density * std::min(distance, 4.0f);
			const uint32_t count = uint32_t(state.Carry[i]);
			if (count == 0)
				continue;
			state.Carry[i] -= float(count);
			ParticleSpawn spawn = MakeSpawn(layer, distance < 4.0f ? state.Last : position, glm::length(velocity) > 0.1f ? -glm::normalize(velocity) : Up, scale, tint);
			if (layer.Shape == SpawnShape::Segment)
				spawn.Segment = distance < 4.0f ? travel : glm::vec3(0.0f);
			spawn.Velocity = velocity * layer.Inherit;
			spawn.Count = count;
			m_Particles.Spawn(spawn);
		}
		state.Last = position;
	}

	void EffectSystem::Along(Fx fx, uint64_t key, const glm::vec3& from, const glm::vec3& to, float dt, float scale, const glm::vec3& tint)
	{
		if (size_t(fx) >= size_t(Fx::Count))
			return;
		const FxLayers& layers = FxTable()[size_t(fx)];
		const uint64_t id = (key << 8) | uint64_t(fx);
		const auto [it, inserted] = m_Trails.try_emplace(id);
		TrailState& state = it->second;
		if (inserted)
		{
			state.Last = from;
			state.Carry.assign(layers.size(), 0.0f);
		}
		state.Touched = true;
		const glm::vec3 travel = from - state.Last;
		const glm::vec3 velocity = dt > 1e-4f && glm::length(travel) < 4.0f ? travel / dt : glm::vec3(0.0f);
		const float length = glm::length(to - from);
		for (size_t i = 0; i < layers.size(); i++)
		{
			const FxLayer& layer = layers[i];
			state.Carry[i] += layer.Count * length * dt;
			const uint32_t count = uint32_t(state.Carry[i]);
			if (count == 0)
				continue;
			state.Carry[i] -= float(count);
			ParticleSpawn spawn = MakeSpawn(layer, from, Up, scale, tint);
			spawn.Segment = to - from;
			spawn.Velocity = velocity * layer.Inherit;
			spawn.Count = count;
			m_Particles.Spawn(spawn);
		}
		state.Last = from;
	}

	void EffectSystem::Stream(Fx fx, const glm::vec3& center, const glm::vec3& direction, float rate, float dt)
	{
		float& carry = m_StreamCarry[size_t(fx)];
		carry += rate * dt;
		const uint32_t count = uint32_t(carry);
		if (count == 0)
			return;
		carry -= float(count);
		for (const FxLayer& layer : FxTable()[size_t(fx)])
		{
			ParticleSpawn spawn = MakeSpawn(layer, center, direction, 1.0f, glm::vec3(1.0f));
			spawn.Count = count;
			m_Particles.Spawn(spawn);
		}
	}

	void EffectSystem::FlameRing(const glm::vec3& center, float radius, float power, const glm::vec3& hue, float spin)
	{
		constexpr float SparkDrag = 2.0f;
		constexpr float DustDrag = 3.0f;
		const glm::vec3 tint = hue / std::max({ hue.r, hue.g, hue.b, 1e-4f });
		const int segments = 28 + int(8.0f * power);
		const float twist = 0.35f * spin;
		const float start = 0.35f * radius;
		const float reach = (radius - start) / std::cos(twist);
		for (int i = 0; i < segments; i++)
		{
			const float angle = 6.2832f * float(i) / float(segments);
			const glm::vec3 radial(std::cos(angle), 0.0f, std::sin(angle));
			const glm::vec3 heading(std::cos(angle + twist), 0.0f, std::sin(angle + twist));
			ParticleSpawn spark;
			spark.Material = uint32_t(ParticleKind::HueSpark);
			spark.Count = 1u + uint32_t(2.0f * power);
			spark.Origin = center + radial * start + Up * 0.3f;
			spark.Radius = 0.1f * radius;
			spark.Direction = glm::normalize(heading + Up * 0.25f);
			spark.Cone = 0.3f;
			spark.Speed = glm::vec2(0.8f, 1.05f) * (reach * SparkDrag);
			spark.Life = { 0.35f, 0.6f + 0.3f * power };
			spark.Size = { 0.025f, 0.045f };
			spark.Tint = tint;
			m_Particles.Spawn(spark);
			if ((i & 1) != 0)
				continue;
			ParticleSpawn dust;
			dust.Material = uint32_t(ParticleKind::Dust);
			dust.Count = 1u + uint32_t(1.5f * power);
			dust.Origin = center + radial * (0.3f * radius) + Up * 0.15f;
			dust.Radius = 0.12f * radius;
			dust.Direction = glm::normalize(heading + Up * 0.1f);
			dust.Cone = 0.15f;
			dust.Speed = glm::vec2(0.85f, 1.05f) * ((radius * 0.95f - 0.3f * radius) * DustDrag);
			dust.Life = { 0.7f, 1.1f + 0.5f * power };
			dust.Size = glm::vec2(0.8f, 1.2f) * ((0.12f + 0.06f * power) * radius);
			dust.Tint = { 0.5f, 0.46f, 0.5f };
			m_Particles.Spawn(dust);
		}
		ParticleSpawn debris;
		debris.Material = uint32_t(ParticleKind::Bone);
		debris.Count = 4u + uint32_t(14.0f * power);
		debris.Origin = center + Up * 0.2f;
		debris.Radius = 0.3f * radius;
		debris.Direction = Up;
		debris.Cone = 0.9f;
		debris.Speed = { 3.0f, 5.0f + 4.0f * power };
		debris.Life = { 0.8f, 1.4f };
		debris.Size = glm::vec2(0.04f, 0.08f) * (0.8f + 0.6f * power);
		debris.Tint = { 0.32f, 0.28f, 0.3f };
		m_Particles.Spawn(debris);
		ParticleSpawn embers;
		embers.Material = uint32_t(ParticleKind::HueSpark);
		embers.Count = 4u + uint32_t(18.0f * power);
		embers.Origin = center + Up * 0.3f;
		embers.Radius = 0.4f * radius;
		embers.Direction = Up;
		embers.Cone = 0.7f;
		embers.Speed = { 3.0f, 6.0f + 3.0f * power };
		embers.Life = { 0.8f, 1.2f + 0.5f * power };
		embers.Size = { 0.02f, 0.04f };
		embers.Tint = tint;
		m_Particles.Spawn(embers);
	}

	void EffectSystem::CometCrater(const glm::vec3& center, float radius, float smoke)
	{
		constexpr float DustDrag = 3.0f;
		constexpr int Segments = 24;
		const float linger = 0.45f + 0.55f * smoke;
		for (int i = 0; i < Segments; i++)
		{
			const float angle = 6.2832f * float(i) / float(Segments);
			const glm::vec3 radial(std::cos(angle), 0.0f, std::sin(angle));
			ParticleSpawn surge;
			surge.Material = uint32_t(ParticleKind::Dust);
			surge.Count = std::max(1u, uint32_t(std::lround(3.0f * smoke)));
			surge.Origin = center + radial * (0.3f * radius) + Up * 0.15f;
			surge.Radius = 0.12f * radius;
			surge.Direction = glm::normalize(radial + Up * 0.12f);
			surge.Cone = 0.2f;
			surge.Speed = glm::vec2(0.8f, 1.05f) * (0.85f * radius * DustDrag);
			surge.Life = glm::vec2(1.4f, 2.4f) * linger;
			surge.Size = glm::vec2(0.18f, 0.28f) * radius * (0.7f + 0.3f * smoke);
			surge.Tint = { 1.0f, 0.95f, 0.9f };
			m_Particles.Spawn(surge);
		}
		ParticleSpawn plume;
		plume.Material = uint32_t(ParticleKind::Dust);
		plume.Count = uint32_t(std::lround(20.0f * smoke));
		plume.Origin = center + Up * 0.5f;
		plume.Radius = 0.3f * radius;
		plume.Direction = Up;
		plume.Cone = 0.5f;
		plume.Speed = { 2.5f, 5.5f };
		plume.Life = glm::vec2(1.8f, 2.8f) * linger;
		plume.Size = glm::vec2(0.22f, 0.34f) * radius * (0.7f + 0.3f * smoke);
		plume.Tint = { 0.75f, 0.7f, 0.66f };
		if (plume.Count > 0)
			m_Particles.Spawn(plume);
		ParticleSpawn grit;
		grit.Material = uint32_t(ParticleKind::Bone);
		grit.Count = 30;
		grit.Shape = SpawnShape::Sphere;
		grit.Outward = true;
		grit.Origin = center + Up * 0.25f;
		grit.Radius = 0.35f * radius;
		grit.Direction = Up;
		grit.Cone = 0.8f;
		grit.Speed = { 4.0f, 9.5f };
		grit.Life = { 1.0f, 1.6f };
		grit.Size = { 0.035f, 0.08f };
		grit.Tint = { 0.3f, 0.27f, 0.25f };
		m_Particles.Spawn(grit);
		Burst(Fx::MeteorImpact, center + Up * 0.4f, Up, radius / 2.8f);
	}

	void EffectSystem::DustSurge(const glm::vec3& center, float radius, const glm::vec3& tint, float amount, uint32_t seed)
	{
		constexpr float DustDrag = 3.0f;
		const int segments = std::clamp(int(radius * 6.0f), 8, 22);
		const float twist = float(seed % 997u) * 0.0063f;
		for (int i = 0; i < segments; i++)
		{
			const float angle = twist + 6.2832f * float(i) / float(segments);
			const glm::vec3 radial(std::cos(angle), 0.0f, std::sin(angle));
			ParticleSpawn surge;
			surge.Material = uint32_t(ParticleKind::Dust);
			surge.Count = std::max(1u, uint32_t(std::lround(2.0f * amount)));
			surge.Origin = center + radial * (0.25f * radius) + Up * 0.12f;
			surge.Radius = 0.1f * radius;
			surge.Direction = glm::normalize(radial + Up * 0.1f);
			surge.Cone = 0.25f;
			surge.Speed = glm::vec2(0.75f, 1.0f) * (0.8f * radius * DustDrag);
			surge.Life = { 0.7f, 1.3f };
			surge.Size = glm::vec2(0.13f, 0.2f) * std::min(radius, 3.0f);
			surge.Tint = tint;
			m_Particles.Spawn(surge);
		}
	}

	void EffectSystem::Converge(uint64_t key, const glm::vec3& target, float radius, float rate, float life, float dt, float size, ParticleKind kind, const glm::vec3& tint, float swirl, float arrive)
	{
		ConvergeState& state = m_Converges[key];
		state.Touched = true;
		state.Carry += rate * dt;
		for (; state.Carry >= 1.0f; state.Carry -= 1.0f)
		{
			const uint32_t n = state.Count++;
			const float height = 1.0f - 2.0f * std::fmod(float(n) * 0.618034f + 0.11f, 1.0f);
			const float spin = float(n) * 2.39996f;
			const float ring = std::sqrt(std::max(1.0f - height * height, 0.0f));
			const glm::vec3 start = target + glm::vec3(std::cos(spin) * ring, height * 0.75f, std::sin(spin) * ring) * radius;
			const glm::vec3 around = glm::vec3(-std::sin(spin), 0.0f, std::cos(spin)) * (swirl * radius);
			ParticleSpawn spawn;
			spawn.Material = uint32_t(kind);
			spawn.Count = 1;
			spawn.Origin = start;
			spawn.Velocity = (target + around - start) / life;
			spawn.Life = glm::vec2(life * 0.95f, life) * arrive;
			spawn.Size = glm::vec2(0.03f, 0.05f) * size;
			spawn.Tint = tint;
			m_Particles.Spawn(spawn);
		}
	}

	void EffectSystem::EndFrame()
	{
		std::erase_if(m_Trails, [](auto& item) { return !std::exchange(item.second.Touched, false); });
		std::erase_if(m_Converges, [](auto& item) { return !std::exchange(item.second.Touched, false); });
	}

	void EffectSystem::Clear()
	{
		m_Converges.clear();
		m_Trails.clear();
		m_Marks.clear();
		m_Spikes.clear();
		m_Waves.clear();
	}

	void EffectSystem::Mark(const GroundDecal& decal, float life, float fadeIn, float startScale, float endScale, float growTime, float cooling)
	{
		if (m_Marks.size() < 192)
			m_Marks.push_back({ .Decal = decal, .Life = life, .FadeIn = fadeIn, .StartScale = startScale, .EndScale = endScale, .GrowTime = growTime, .Cooling = cooling });
	}

	void EffectSystem::Spike(const glm::vec3& base, float height, float yaw, float lean, uint32_t variant, float life, float delay)
	{
		if (m_Spikes.size() < 256)
			m_Spikes.push_back({ .Base = base, .Height = height, .Lean = lean, .Yaw = yaw, .Variant = variant, .Life = life, .Age = -delay });
	}

	void EffectSystem::Shockwave(const glm::vec3& ground, float radius, float life, float strength, float width, float facing, float halfArc, bool real)
	{
		if (m_Waves.size() < 64)
			m_Waves.push_back({ .Ground = ground, .Radius = radius, .Life = life, .Strength = strength, .Width = width, .Facing = facing, .HalfArc = halfArc, .Real = real });
	}

	void EffectSystem::AirShockwave(const glm::vec3& center, float radius, float life, float strength, float width, bool real)
	{
		if (m_Waves.size() < 64)
			m_Waves.push_back({ .Ground = center, .Radius = radius, .Life = life, .Strength = strength, .Width = width, .Air = true, .Real = real });
	}

	void EffectSystem::Update(float dt, float real)
	{
		for (DecalMark& mark : m_Marks)
			mark.Age += dt;
		for (SpikeMark& spike : m_Spikes)
		{
			const float crumble = spike.Life - IceCrumbleSeconds;
			if (spike.Age < crumble && spike.Age + dt >= crumble)
				Burst(Fx::IceCrumble, spike.Base + Up * (0.3f * spike.Height), Up, spike.Height);
			spike.Age += dt;
		}
		std::erase_if(m_Marks, [](const DecalMark& mark) { return mark.Age >= mark.Life; });
		std::erase_if(m_Spikes, [](const SpikeMark& spike) { return spike.Age >= spike.Life; });
		for (WaveMark& wave : m_Waves)
			wave.Age += wave.Real ? real : dt;
		std::erase_if(m_Waves, [](const WaveMark& wave) { return wave.Age >= wave.Life; });
	}

	void EffectSystem::Draw(WorldRenderer& renderer, const SpellMeshes& meshes) const
	{
		const auto smooth = [](float edge0, float edge1, float x)
		{
			const float t = std::clamp((x - edge0) / std::max(edge1 - edge0, 1e-4f), 0.0f, 1.0f);
			return t * t * (3.0f - 2.0f * t);
		};
		for (const DecalMark& mark : m_Marks)
		{
			const float fade = (mark.FadeIn > 0.0f ? std::clamp(mark.Age / mark.FadeIn, 0.0f, 1.0f) : 1.0f) * (1.0f - smooth(mark.Life * 0.55f, mark.Life, mark.Age));
			const float grow = 1.0f - std::pow(1.0f - std::clamp(mark.Age / std::max(mark.GrowTime, 1e-3f), 0.0f, 1.0f), 3.0f);
			GroundDecal decal = mark.Decal;
			decal.Extent *= mark.StartScale + (mark.EndScale - mark.StartScale) * grow;
			decal.Color.a *= fade;
			decal.Tint.a *= fade;
			if (mark.Cooling > 0.0f)
				decal.Params.x *= std::exp(-mark.Age * mark.Cooling);
			renderer.DrawDecal(decal);
		}
		for (const SpikeMark& spike : m_Spikes)
		{
			if (spike.Age < 0.0f)
				continue;
			const float rise = std::max(SpikeThrust(spike.Age * 0.75f), 0.0f);
			const float melt = smooth(spike.Life - IceCrumbleSeconds, spike.Life, spike.Age);
			IceClusterLook look;
			look.Base = spike.Base;
			look.Yaw = spike.Yaw;
			look.Lean = spike.Lean;
			look.Scale = spike.Height * rise * (1.0f - 0.15f * melt);
			look.Sink = spike.Height * (0.35f * (1.0f - std::min(rise, 1.0f)) + 0.2f * melt);
			look.Melt = melt;
			look.Frost = 0.3f * smooth(0.3f, spike.Life, spike.Age) + 0.3f * melt;
			look.Glow = std::exp(-spike.Age * 4.0f);
			look.Variant = spike.Variant;
			DrawIceCluster(renderer, meshes, look);
		}
		for (const WaveMark& wave : m_Waves)
		{
			const float t = std::clamp(wave.Age / std::max(wave.Life, 1e-3f), 0.0f, 1.0f);
			const float grow = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
			const float fade = (1.0f - t) * (1.0f - t) * smooth(0.0f, 0.05f, wave.Age);
			if (wave.Air)
				DrawAirShockwave(renderer, wave.Ground, wave.Radius * (0.08f + 0.92f * grow), wave.Width * (0.6f + 0.8f * t), wave.Strength * fade);
			else
			{
				const float radius = wave.Radius * (0.08f + 0.92f * grow);
				const float width = wave.Width * (0.6f + 0.8f * t);
				DrawShockwave(renderer, wave.Ground, radius, width, wave.Strength * fade, wave.Facing, wave.HalfArc);
				renderer.GetGrass().Stamp({ .Kind = GrassStampKind::Wave, .Center = wave.Ground, .Extent = glm::vec2(radius), .Strength = std::clamp(wave.Strength * fade * 6.0f, 0.0f, 1.0f),
					.Width = std::max(2.0f * width, 0.35f), .Facing = wave.Facing, .HalfArc = wave.HalfArc });
			}
		}
	}

	void EffectSystem::Impact(AbilityId ability, const glm::vec3& ground, float facing, float scale, const glm::vec3& color, uint32_t seed, const HeightAt& heightAt, float power)
	{
		const AbilityDef& def = GetAbility(ability);
		const float radius = def.ImpactRadius * scale;
		const float reach = def.Reach * scale;
		const glm::vec3 forward = Heading(facing);
		const auto random = [seed](uint32_t index)
		{
			uint32_t x = seed * 0x9E3779B1u + index * 0x85EBCA77u + 0x165667B1u;
			x ^= x >> 15;
			x *= 0x2C1B3C6Du;
			x ^= x >> 12;
			x *= 0x297A2D39u;
			x ^= x >> 15;
			return float(x & 0xFFFFu) / 65535.0f;
		};
		const auto decal = [&](DecalShape shape, const glm::vec3& center, const glm::vec2& extent)
		{
			GroundDecal result;
			result.Center = center;
			result.Extent = extent;
			result.Depth = 0.75f;
			result.Shape = shape;
			result.Seed = seed;
			return result;
		};
		const auto runes = [&](const glm::vec3& center, float size, float life, float inner, float startScale, float endScale, float intensity = 1.0f)
		{
			GroundDecal result = decal(DecalShape::Runes, center, glm::vec2(size));
			result.Color = glm::vec4(color * intensity, 1.0f);
			result.Params = glm::vec4(-1.0f, 1.0f, inner, 0.9f);
			Mark(result, life, 0.03f, startScale, endScale, 0.25f);
		};
		const auto dust = [&](float size, float amount, const glm::vec3& tint)
		{
			DustSurge(ground, size, tint, amount, seed);
		};
		const glm::vec3 soot(0.55f, 0.5f, 0.46f);
		const auto scorch = [&](const glm::vec3& center, float size, float life, float cooling)
		{
			GroundDecal result = decal(DecalShape::Scorch, center, glm::vec2(size));
			result.Color = glm::vec4(1.7f, 0.6f, 0.16f, 1.0f);
			result.Tint = glm::vec4(0.025f, 0.02f, 0.018f, 0.8f);
			result.Roughness = 0.95f;
			result.Params = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
			Mark(result, life, 0.05f, 0.85f, 1.0f, 0.2f, cooling);
		};
		const auto frost = [&](const glm::vec3& center, float size, float life)
		{
			GroundDecal result = decal(DecalShape::Frost, center, glm::vec2(size));
			result.Color = glm::vec4(0.35f, 0.6f, 0.95f, 1.0f);
			result.Tint = glm::vec4(0.78f, 0.88f, 1.0f, 0.85f);
			result.Roughness = 0.3f;
			result.Params = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
			Mark(result, life, 0.08f, 0.5f, 1.0f, 0.25f, 1.2f);
		};
		const auto cracks = [&](const glm::vec3& center, float size, float life, float heat)
		{
			GroundDecal result = decal(DecalShape::Cracks, center, glm::vec2(size));
			result.Color = glm::vec4(1.6f, 0.5f, 0.13f, 1.0f);
			result.Tint = glm::vec4(0.03f, 0.025f, 0.02f, 0.85f);
			result.Roughness = 0.9f;
			result.Params = glm::vec4(heat, 0.0f, 0.0f, 0.0f);
			Mark(result, life, 0.02f, 0.6f, 1.0f, 0.12f, heat > 0.0f ? 0.8f : 0.0f);
		};
		const auto flash = [&](DecalShape shape, const glm::vec3& center, const glm::vec2& extent, float yaw, float halfArc, float life)
		{
			GroundDecal result = decal(shape, center, extent);
			result.Yaw = yaw;
			result.Color = glm::vec4(color * 1.0f, 1.0f);
			result.Params = glm::vec4(1.0f, 1.0f, halfArc, 0.0f);
			Mark(result, life, 0.02f, 1.0f, 1.0f, 0.1f);
		};
		const auto spike = [&](const glm::vec2& point, float height, uint32_t index, float life, float yaw, float lean)
		{
			Spike({ point.x, heightAt(point), point.y }, height, yaw, lean, uint32_t(random(index * 8u + 3u) * 4096.0f), life * (0.9f + 0.2f * random(index * 8u + 5u)));
		};
		const auto spikeRing = [&](uint32_t count, float inner, float outer, float low, float high, float life, float leanLow, float leanHigh)
		{
			for (uint32_t i = 0; i < count; i++)
			{
				const float angle = (float(i) + random(i * 8u)) / float(count) * 6.2832f;
				const glm::vec2 point = glm::vec2(ground.x, ground.z) + glm::vec2(std::cos(angle), std::sin(angle)) * (inner + (outer - inner) * random(i * 8u + 1u));
				spike(point, low + (high - low) * random(i * 8u + 2u), i, life, angle + 0.5f * (random(i * 8u + 6u) - 0.5f), leanLow + (leanHigh - leanLow) * random(i * 8u + 7u));
			}
		};
		switch (ability)
		{
		case AbilityId::IcePrison:
		{
			const float ring = GetAbility(AbilityId::GlacialEruption).Reach * scale;
			frost(ground, ring * 1.08f, PrisonSeconds + 0.6f);
			spikeRing(uint32_t(std::max(12.0f, ring * 6.5f)), ring - 0.08f, ring + 0.08f, 0.75f, 1.2f, PrisonSeconds, 0.02f, 0.22f);
			spikeRing(uint32_t(std::max(8.0f, ring * 3.5f)), ring - 0.3f, ring + 0.3f, 0.3f, 0.6f, PrisonSeconds, 0.15f, 0.4f);
			break;
		}
		case AbilityId::VioletFlame:
		{
			GroundDecal burn = decal(DecalShape::Glow, ground, glm::vec2(radius * 1.1f));
			burn.Color = glm::vec4(0.42f, 0.1f, 0.85f, 1.0f);
			Mark(burn, def.EffectDuration, 0.08f, 0.7f, 1.0f, 0.35f);
			scorch(ground, radius * 0.8f, def.EffectDuration + 1.5f, 1.2f);
			break;
		}
		case AbilityId::WarpWake:
			dust(reach * 0.8f, 0.9f, glm::vec3(0.16f, 0.12f, 0.22f));
			break;
		case AbilityId::HexBash:
			Shockwave(ground, reach * 1.02f, 0.28f, 0.1f, 0.22f, facing, def.HalfArc);
			break;
		case AbilityId::WardBurst:
		{
			GroundDecal split = decal(DecalShape::Cracks, ground, glm::vec2(reach * 0.9f));
			split.Color = glm::vec4(color * 0.85f, 1.0f);
			split.Tint = glm::vec4(0.03f, 0.05f, 0.05f, 0.7f);
			split.Roughness = 0.45f;
			split.Params = glm::vec4(0.75f, 1.0f, 0.0f, 0.0f);
			Mark(split, 2.0f, 0.02f, 0.45f, 1.0f, 0.14f, 1.4f);
			dust(reach * 0.7f, 0.6f, glm::vec3(0.8f, 0.9f, 1.0f));
			break;
		}
		case AbilityId::DarkBolt:
			dust(GetAbility(AbilityId::DarkField).ImpactRadius * scale, 1.0f, glm::vec3(0.18f, 0.1f, 0.25f));
			break;
		case AbilityId::Eclipse:
			Mark(EclipseScarDecal(ground, radius, seed), 1.6f, 0.3f, 1.0f, 1.0f, 0.1f, 0.7f);
			dust(radius * 0.7f, 0.6f, glm::vec3(0.5f, 0.44f, 0.56f));
			Shockwave(ground, radius * 1.15f, 0.34f, 0.12f, 0.3f);
			break;
		case AbilityId::AshlingBlast:
			scorch(ground, radius * 0.5f, 4.0f, 0.5f);
			dust(radius, 1.0f, soot);
			Shockwave(ground, radius * 1.4f, 0.42f, 0.12f, 0.24f);
			break;
		case AbilityId::PurpleFireball:
		{
			const float violet = std::clamp(power * 1.25f, 0.0f, 1.0f);
			Mark(FireballCraterDecal(ground, radius, power, seed), 6.0f + 4.0f * power, 0.03f, 0.75f, 1.0f, 0.15f, FireballCraterCooling(power));
			GroundDecal heat = decal(DecalShape::Glow, ground, glm::vec2(radius * 0.7f));
			heat.Color = glm::vec4(glm::mix(glm::vec3(0.5f, 0.18f, 0.05f), glm::vec3(0.32f, 0.08f, 0.62f), violet) * (0.25f + 0.2f * power), 1.0f);
			Mark(heat, 0.7f, 0.01f, 0.3f, 1.0f, 0.18f);
			Shockwave(ground, radius * 1.1f, 0.32f + 0.08f * power, 0.05f + 0.16f * power, 0.22f + 0.25f * power);
			break;
		}
		case AbilityId::Ashlings:
		{
			GroundDecal pool = decal(DecalShape::Glow, ground, glm::vec2(1.15f));
			pool.Color = glm::vec4(0.5f, 0.18f, 0.04f, 1.0f);
			Mark(pool, 0.75f, 0.05f, 0.35f, 1.0f, 0.3f);
			break;
		}
		case AbilityId::AshlingDive:
			scorch(ground, 0.32f, 2.2f, 0.9f);
			break;
		case AbilityId::RuneBlast:
			scorch(ground, radius * 0.45f, 3.0f, 0.8f);
			dust(radius, 1.0f, soot);
			Shockwave(ground, radius * 1.3f, 0.4f, 0.1f, 0.22f);
			break;
		case AbilityId::StormStrike:
		{
			GroundDecal burn = decal(DecalShape::Scorch, ground, glm::vec2(radius * 0.6f));
			burn.Color = glm::vec4(0.7f, 0.5f, 1.6f, 1.0f);
			burn.Tint = glm::vec4(0.02f, 0.02f, 0.03f, 0.8f);
			burn.Roughness = 0.95f;
			burn.Params = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
			Mark(burn, 4.0f, 0.02f, 0.85f, 1.0f, 0.12f, 3.0f);
			GroundDecal split = decal(DecalShape::Cracks, ground, glm::vec2(radius * 0.95f));
			split.Color = glm::vec4(0.75f, 0.55f, 1.8f, 1.0f);
			split.Tint = glm::vec4(0.03f, 0.03f, 0.035f, 0.85f);
			split.Roughness = 0.9f;
			split.Params = glm::vec4(0.6f, 0.0f, 0.0f, 0.0f);
			Mark(split, 3.0f, 0.02f, 0.6f, 1.0f, 0.1f, 2.5f);
			Shockwave(ground, radius * 1.7f, 0.32f, 0.1f, 0.3f);
			break;
		}
		case AbilityId::CrystalSword:
		case AbilityId::SwordSweep:
			Shockwave(ground, reach * 1.02f, 0.3f, 0.07f, 0.22f, facing, def.HalfArc);
			break;
		case AbilityId::SwordCleave:
		{
			const glm::vec3 middle = ground + forward * (reach * 0.55f);
			GroundDecal rift = decal(DecalShape::Fissure, middle, glm::vec2(reach * 0.5f, 0.32f));
			rift.Yaw = facing;
			rift.Color = glm::vec4(color * 0.5f, 1.0f);
			rift.Tint = glm::vec4(0.05f, 0.08f, 0.08f, 0.6f);
			rift.Roughness = 0.4f;
			rift.Params = glm::vec4(0.6f, 1.0f, 1.0f, 0.0f);
			Mark(rift, 1.6f, 0.02f, 0.8f, 1.0f, 0.08f, 2.5f);
			Shockwave(ground + forward * (reach * 0.92f), 1.6f * scale, 0.32f, 0.1f, 0.24f);
			break;
		}
		case AbilityId::SwordShatter:
		{
			if (scale < 0.5f)
				break;
			GroundDecal split = decal(DecalShape::Cracks, ground, glm::vec2(radius * 1.05f));
			split.Color = glm::vec4(color * 0.85f, 1.0f);
			split.Tint = glm::vec4(0.03f, 0.05f, 0.05f, 0.7f);
			split.Roughness = 0.45f;
			split.Params = glm::vec4(0.75f, 1.0f, 0.0f, 0.0f);
			Mark(split, 2.2f, 0.02f, 0.45f, 1.0f, 0.14f, 1.4f);
			Shockwave(ground, radius * 1.3f, 0.36f, 0.1f, 0.24f);
			break;
		}
		case AbilityId::Comet:
		{
			Mark(CraterDecal(ground, radius * 1.2f, CometCraterGlow, seed), CometCraterLife, 0.03f, 0.9f, 1.0f, 0.15f, CometCraterCooling);
			Mark(SpellMarkDecal({ .Center = ground, .Radius = radius, .Color = { 1.0f, 0.42f, 0.12f }, .Intensity = 0.6f, .Kind = SpellMarkKind::Comet, .Seed = seed }), 0.75f, 0.01f, 1.0f, 1.15f, 0.25f);
			Shockwave(ground, radius * 1.8f, 0.6f, 0.26f, 0.45f);
			break;
		}
		case AbilityId::GravityWell:
			break;
		case AbilityId::Gust:
			flash(DecalShape::Sector, ground, glm::vec2(reach), facing, def.HalfArc, 0.4f);
			Shockwave(ground, reach * 1.05f, 0.38f, 0.14f, 0.28f, facing, def.HalfArc);
			break;
		case AbilityId::Warp:
		case AbilityId::DiamondWard:
			runes(ground, 1.1f, 0.6f, 0.0f, 0.6f, 1.0f, 0.55f);
			break;
		case AbilityId::Firestrike:
			scorch(ground, radius * 0.8f, 5.0f, 1.5f);
			dust(radius, 1.0f, soot);
			break;
		case AbilityId::Eruption:
			scorch(ground, radius * 0.7f, 7.0f, 1.0f);
			cracks(ground, radius, 6.0f, 0.9f);
			break;
		case AbilityId::FrostSpear:
			frost(ground, 0.5f * scale, 2.8f);
			if (scale >= SpearFullSize - 0.05f)
				dust(SpearBurstRadius, 0.8f, glm::vec3(0.85f, 0.93f, 1.0f));
			spike({ ground.x, ground.z }, 0.26f * scale, 97u, 1.3f, facing, 0.3f);
			spikeRing(uint32_t(1.5f + 2.5f * scale), 0.16f * scale, 0.4f * scale, 0.11f * scale, 0.24f * scale, 1.2f, 0.35f, 0.75f);
			break;
		case AbilityId::CrystalRain:
			frost(ground, radius, 3.0f);
			spikeRing(7, 0.0f, radius * 0.85f, 0.3f, 0.7f, 1.2f, 0.1f, 0.5f);
			break;
		case AbilityId::CrystalSpike:
		{
			const float width = def.Width * scale;
			flash(DecalShape::Lane, ground + forward * (reach * 0.5f), { reach * 0.5f, width * 0.5f }, facing, 0.0f, 0.5f);
			const glm::vec3 side = Heading(facing + 1.5708f);
			const uint32_t count = std::max(2u, uint32_t(reach / 0.6f));
			for (uint32_t i = 0; i < count; i++)
			{
				const glm::vec3 point = ground + forward * (reach * (float(i) + 0.5f) / float(count)) + side * ((random(i * 8u) - 0.5f) * width * 0.6f);
				spike({ point.x, point.z }, 0.4f + 0.5f * random(i * 8u + 1u), i, 1.2f, facing + 0.8f * (random(i * 8u + 6u) - 0.5f), 0.15f + 0.25f * random(i * 8u + 7u));
			}
			break;
		}
		case AbilityId::ShelfCrush:
			flash(DecalShape::Lane, ground + forward * (reach * 0.5f), { reach * 0.5f, def.Width * scale * 0.5f }, facing, 0.0f, 0.45f);
			break;
		case AbilityId::TailSweep:
			flash(DecalShape::Sector, ground, glm::vec2(reach), facing, def.HalfArc, 0.45f);
			break;
		case AbilityId::Slam:
			cracks(ground, reach, 3.5f, 0.0f);
			dust(reach, 1.2f, soot);
			break;
		case AbilityId::PageStorm:
		case AbilityId::ArcaneBurst:
			runes(ground, radius, 0.8f, 0.0f, 0.85f, 1.05f);
			break;
		case AbilityId::ArcaneRing:
			runes(ground, radius, 0.8f, def.InnerRadius / std::max(def.ImpactRadius, 0.01f), 0.95f, 1.0f);
			break;
		default:
			break;
		}
	}
}
