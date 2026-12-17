#include "BasicVisuals.h"
#include "Rendering/Models.h"
#include "Rendering/SpellVisuals.h"
#include "Rendering/Void.h"
#include "Rendering/VoidGaze.h"
#include "Rendering/WorldRenderer.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float Tau = 6.28318531f;
		constexpr glm::vec3 Up{ 0.0f, 1.0f, 0.0f };
		constexpr glm::vec3 DarkBody{ 0.018f, 0.004f, 0.045f };
		constexpr glm::vec3 DarkWhite{ 1.25f, 1.05f, 1.75f };
		constexpr glm::vec3 IceEdge{ 0.7f, 1.5f, 2.6f };

		float Clamp01(float x)
		{
			return std::clamp(x, 0.0f, 1.0f);
		}

		float Smooth(float a, float b, float x)
		{
			const float t = Clamp01((x - a) / (b - a));
			return t * t * (3.0f - 2.0f * t);
		}

		float EaseOut(float t)
		{
			t = 1.0f - Clamp01(t);
			return 1.0f - t * t * t;
		}

		float Unit(uint32_t seed, uint32_t index)
		{
			uint32_t x = seed * 0x9E3779B1u ^ (index * 0x85EBCA77u + 0x7F4A7C15u);
			x ^= x >> 16;
			x *= 0x7FEB352Du;
			x ^= x >> 15;
			x *= 0x846CA68Bu;
			x ^= x >> 16;
			return float(x & 0xFFFFu) / 65535.0f;
		}

		glm::vec3 Dome(uint32_t seed, uint32_t index, uint32_t count, float low, float high)
		{
			const float angle = (float(index) + 0.7f * Unit(seed, index * 4u)) / float(count) * Tau;
			const float rise = low + (high - low) * Unit(seed, index * 4u + 1u);
			return glm::vec3(std::cos(angle) * std::cos(rise), std::sin(rise), std::sin(angle) * std::cos(rise));
		}

		void Beam(WorldRenderer& renderer, const glm::vec3& from, const glm::vec3& to, float width, const glm::vec3& color, float emission)
		{
			const glm::vec3 span = from - to;
			const float length = glm::length(span);
			if (length < 1e-3f)
				return;
			ParticleSprite sprite;
			sprite.Shape = ParticleShape::Beam;
			sprite.Align = ParticleAlign::Velocity;
			sprite.Position = (from + to) * 0.5f;
			sprite.Size = width;
			sprite.Color = glm::vec4(color, 1.0f);
			sprite.Axis = span / length;
			sprite.Stretch = std::max(length * 0.5f - width, 0.0f);
			sprite.Emission = emission;
			renderer.DrawSprite(sprite);
		}

		glm::vec3 SideOf(const glm::vec3& forward)
		{
			const glm::vec3 side = glm::cross(forward, Up);
			return glm::dot(side, side) > 1e-6f ? glm::normalize(side) : glm::vec3(1.0f, 0.0f, 0.0f);
		}

		glm::vec3 LightOf(const glm::vec3& color)
		{
			return glm::pow(color, glm::vec3(2.2f));
		}
	}

	void DrawIceSliver(WorldRenderer& renderer, const SpellMeshes& meshes, const IceSliverLook& look, uint32_t seed)
	{
		const uint32_t mesh = meshes.IceSlivers[look.Variant % meshes.IceSlivers.size()];
		if (mesh == UINT32_MAX || look.Size < 0.01f || look.Dissolve >= 1.0f)
			return;
		const glm::vec3 forward = glm::normalize(look.Forward);
		const glm::vec3 side = SideOf(forward);
		glm::mat4 transform(1.0f);
		transform[0] = glm::vec4(side * look.Size, 0.0f);
		transform[1] = glm::vec4(forward * look.Size, 0.0f);
		transform[2] = glm::vec4(glm::cross(side, forward) * look.Size, 0.0f);
		transform[3] = glm::vec4(look.Center, 1.0f);
		const glm::vec4 rim(glm::vec3(0.08f, 0.3f, 0.8f) * (0.55f + 0.7f * look.Glow), 1.0f);
		const ModelDissolve melt{ .Amount = look.Dissolve, .Edge = IceEdge, .Width = 0.08f, .Scale = 5.0f, .Seed = float(seed % 191u) };
		renderer.DrawModel(mesh, transform, NoPalette, { 0.9f, 0.96f, 1.0f, 0.0f }, 0.05f + 0.1f * look.Glow, look.Ground, rim, 0u, glm::vec4(0.0f), melt);
	}

	void RiftSpikes(const RiftShape& shape, uint32_t row, uint32_t seed, std::vector<RiftSpike>& spikes)
	{
		constexpr uint32_t Counts[RiftRows] = { 1, 2, 2, 2, 3, 3, 3, 4 };
		const uint32_t count = Counts[row];
		const uint32_t key = seed * 131u + row * 977u;
		const float t = float(row) / float(RiftRows - 1);
		const float step = (shape.GetReach() - RiftStart) / float(RiftRows - 1);
		const Vec2 side = Perpendicular(shape.Axis);
		const float tall = (0.46f + 0.98f * std::pow(t, 1.15f)) * std::sqrt(shape.Area);
		for (uint32_t i = 0; i < count; i++)
		{
			const auto random = [&](uint32_t index) { return Unit(key, i * 8u + index); };
			const float place = (float(i) + 0.5f + 0.45f * (random(0) - 0.5f)) / float(count) * 2.0f - 1.0f;
			const float along = shape.GetRow(row) + step * (0.55f * (random(1) - 0.5f) - 0.3f * std::abs(place));
			const float across = place * 0.92f * shape.GetHalfWidth(along);
			RiftSpike spike;
			spike.Point = shape.Origin + shape.Axis * along + side * across;
			spike.Along = along;
			spike.Height = tall * (1.0f - 0.42f * std::abs(place)) * (0.8f + 0.35f * random(2));
			spike.Yaw = std::atan2(shape.Axis.y, shape.Axis.x) + 0.75f * place + 0.3f * (random(3) - 0.5f);
			spike.Lean = 0.26f + 0.16f * t + 0.16f * (random(4) - 0.5f);
			spike.Row = row;
			spike.Variant = uint32_t(random(5) * 977.0f);
			spikes.push_back(spike);
		}
		constexpr uint32_t Sprouts[RiftRows] = { 2, 3, 3, 4, 4, 5, 5, 5 };
		for (uint32_t i = 0; i < Sprouts[row]; i++)
		{
			const auto random = [&](uint32_t index) { return Unit(key + 389u, i * 8u + index); };
			const float place = (float(i) + 0.5f + 0.5f * (random(0) - 0.5f)) / float(Sprouts[row]) * 2.0f - 1.0f;
			const float along = std::min(shape.GetRow(row) + step * (0.46f + 0.36f * (random(1) - 0.5f) - 0.3f * std::abs(place)), shape.GetReach() + 0.12f * shape.Area);
			RiftSpike spike;
			spike.Point = shape.Origin + shape.Axis * along + side * (place * shape.GetHalfWidth(along));
			spike.Along = along;
			spike.Height = (0.12f + tall * (0.38f + 0.26f * random(2))) * (1.0f - 0.2f * std::abs(place));
			spike.Yaw = std::atan2(shape.Axis.y, shape.Axis.x) + 0.9f * place + 0.5f * (random(3) - 0.5f);
			spike.Lean = 0.3f + 0.2f * random(4);
			spike.Row = row;
			spike.Variant = uint32_t(random(5) * 977.0f);
			spike.Sprout = true;
			spikes.push_back(spike);
		}
	}

	void DrawRift(WorldRenderer& renderer, const SpellMeshes& meshes, const RiftLook& look, const std::function<float(Vec2)>& ground, float lightGain)
	{
		const RiftShape& shape = look.Shape;
		const float reach = shape.GetReach();
		const uint32_t last = uint32_t(std::bit_width(uint32_t(look.Risen | look.Rows)));
		const float end = last >= RiftRows ? reach : last == 0 ? 0.5f * RiftStart : std::min(0.5f * (shape.GetRow(last - 1) + shape.GetRow(last)), reach);
		const float travel = end / RiftSpeed;
		const float life = reach / RiftSpeed + look.Stand;
		const float fade = 1.0f - Smooth(life - RiftMeltSeconds, life, look.Age);
		const float yaw = std::atan2(shape.Axis.y, shape.Axis.x);
		static thread_local std::vector<RiftSpike> spikes;
		spikes.clear();
		for (uint32_t row = 0; row < RiftRows; row++)
			if ((look.Rows & (1u << row)) != 0)
				RiftSpikes(shape, row, look.Seed, spikes);
		for (const RiftSpike& spike : spikes)
		{
			const uint32_t mesh = spike.Sprout ? meshes.Sprouts[spike.Variant % meshes.Sprouts.size()] : meshes.RiftSpikes[spike.Variant % meshes.RiftSpikes.size()];
			const float since = look.Age - spike.Along / RiftSpeed;
			if (since <= 0.0f || mesh == UINT32_MAX)
				continue;
			const float rise = std::max(SpikeThrust(since * 0.8f), 0.0f);
			const float start = life - RiftMeltSeconds + 0.22f * Unit(look.Seed, spike.Variant);
			const float melt = Smooth(start, start + 0.28f, look.Age);
			const glm::vec3 heading = Heading(spike.Yaw);
			const glm::vec3 axis = Up * std::cos(spike.Lean) + heading * std::sin(spike.Lean);
			const glm::vec3 out = glm::normalize(heading - axis * glm::dot(heading, axis));
			const float scale = spike.Height * std::min(rise, 1.25f);
			const float floor = ground(spike.Point);
			glm::mat4 transform(1.0f);
			transform[0] = glm::vec4(out * scale, 0.0f);
			transform[1] = glm::vec4(axis * scale, 0.0f);
			transform[2] = glm::vec4(glm::cross(out, axis) * scale, 0.0f);
			transform[3] = glm::vec4(spike.Point.x, floor - 0.3f * spike.Height * melt, spike.Point.y, 1.0f);
			const float fresh = std::exp(-since * 5.0f);
			const ModelDissolve thaw{ .Amount = melt, .Edge = IceEdge * 0.5f, .Width = 0.07f, .Scale = 4.0f, .Sweep = -1.2f, .Seed = float(spike.Variant % 199u) };
			renderer.DrawModel(mesh, transform, NoPalette, glm::vec4(1.0f, 1.0f, 1.0f, 0.0f), 0.17f + 0.26f * fresh, floor, glm::vec4(glm::vec3(0.05f, 0.24f, 0.62f) * (0.5f + 0.9f * fresh), 1.0f), 0u, glm::vec4(0.0f), thaw);
		}

		const float standing = float(std::popcount(look.Rows)) / float(std::max(std::popcount(uint32_t(look.Risen | look.Rows)), 1));
		constexpr float Pad = 0.6f;
		const Vec2 middle = shape.Origin + shape.Axis * (0.5f * reach);
		GroundDecal field;
		field.Center = { middle.x, ground(middle), middle.y };
		field.Yaw = yaw;
		field.Extent = { 0.5f * reach + Pad, RiftWide * shape.Area + Pad };
		field.Depth = 1.2f;
		field.Shape = DecalShape::FrostFan;
		field.Color = { 0.3f, 0.68f, 1.15f, fade };
		field.Tint = { 0.8f, 0.9f, 1.0f, 0.92f * fade };
		field.Roughness = 0.3f;
		field.Params = { look.Age * RiftSpeed / reach, end / reach, (0.3f + 0.45f * std::exp(-std::max(look.Age - travel, 0.0f) * 2.2f)) * (0.3f + 0.7f * standing), Pad };
		field.Seed = look.Seed;
		renderer.DrawDecal(field);

		const float lead = std::min(look.Age * RiftSpeed, end);
		const float gain = look.Age < travel ? 1.0f : std::exp(-(look.Age - travel) * 4.0f);
		const Vec2 head = shape.Origin + shape.Axis * lead;
		const float spread = shape.GetHalfWidth(lead);
		renderer.DrawLight({ .Position = { head.x, ground(head) + 0.7f, head.y }, .Radius = 1.8f + 1.8f * spread, .Color = BasicIce * (lightGain * (0.14f + 0.22f * spread) * gain * std::min(look.Age / 0.06f, 1.0f)) });
		const Vec2 rest = shape.Origin + shape.Axis * (0.68f * end);
		renderer.DrawLight({ .Position = { rest.x, ground(rest) + 0.5f, rest.y }, .Radius = 3.2f * shape.Area, .Color = BasicIce * (lightGain * 0.1f * fade * Smooth(0.5f * travel, travel, look.Age)) });
	}

	void DrawDarkOrb(WorldRenderer& renderer, const DarkOrbLook& look, float lightGain)
	{
		const glm::vec3 forward = glm::normalize(look.Forward);
		const glm::vec3 side = SideOf(forward);
		const float gone = Clamp01(look.Fade);
		const float crush = Clamp01((gone - 0.16f) / (DarkPinch - 0.16f));
		const float swell = 0.16f * std::sin(Pi * Clamp01(gone / 0.3f));
		const float born = EaseOut(look.Age / 0.14f);
		const float beat = 1.0f + 0.03f * std::sin(look.Time * 11.0f + float(look.Seed % 31u));
		const float radius = DarkOrbRadius * look.Scale * (0.4f + 0.6f * born) * beat * (1.0f + swell) * (1.0f - std::pow(crush, 1.8f));
		const float field = look.Field * (0.45f + 0.55f * born);
		const glm::vec3 core = look.Ground + Up * DarkOrbLift;
		const glm::vec3 floor = look.Ground + Up * DarkRingLift;
		const float shown = born * (1.0f - Smooth(0.0f, DarkPinch, gone));
		VoidRenderer& voids = renderer.GetVoid();

		voids.Draw(VoidOrbit{ .Center = floor, .Normal = look.Normal, .Radius = field, .Forward = forward, .Core = core, .CoreRadius = DarkOrbRadius * look.Scale, .Flow = look.Age * 4.2f, .Gone = gone, .Opacity = born, .Seed = look.Seed });
		Distorter current;
		current.Center = floor;
		current.Shape = DistortionShape::Current;
		current.Align = DistortionAlign::Ground;
		current.Extent = glm::vec2(field);
		current.Yaw = std::atan2(forward.z, forward.x);
		current.Strength = 0.1f * shown;
		current.Soft = 0.12f;
		current.Params = glm::vec4(0.8f * DarkOrbRadius * look.Scale, 3.6f, 4.5f / field, 0.3f * field);
		current.Seed = look.Seed;
		renderer.DrawDistortion(current);

		if (gone > 0.0f)
		{
			const float pull = Smooth(0.05f, 0.4f, gone) * (1.0f - Smooth(DarkPinch - 0.04f, DarkPinch + 0.08f, gone));
			if (pull > 0.01f)
				DrawImplosion(renderer, core, 0.95f * look.Field, -0.09f * pull, 0.0f, 0);
			constexpr uint32_t Threads = 11;
			std::array<VoidKnot, 8> thread;
			for (uint32_t i = 0; i < Threads; i++)
			{
				const glm::vec3 out = Dome(look.Seed + 7u, i, Threads, -0.35f, 0.7f);
				const glm::vec3 bend = glm::cross(out, Up) * (0.5f + 0.4f * Unit(look.Seed, 70u + i));
				const float late = 0.12f * Unit(look.Seed, 90u + i);
				const float lead = Clamp01((gone - late) / (DarkPinch - late));
				const float trail = Clamp01((gone - late - 0.14f) / (DarkPinch - late));
				if (lead <= 0.0f || trail >= 1.0f)
					continue;
				const float far = look.Field * (0.55f + 0.35f * Unit(look.Seed, 110u + i));
				for (uint32_t k = 0; k < thread.size(); k++)
				{
					const float s = float(k) / float(thread.size() - 1);
					const float at = glm::mix(trail, lead, s);
					const float r = far * (1.0f - at * at);
					thread[k] = { core + out * r + bend * (r * r / look.Field), 0.085f * (0.2f + 0.8f * s), s * Smooth(0.0f, 0.15f, at) };
				}
				voids.Draw(thread, { .Look = VoidRibbonLook::Stream, .Body = DarkBody, .Glow = VoidLavender, .Opacity = 0.0f, .Intensity = 1.7f, .Flow = 3.0f, .Seed = look.Seed + i });
			}
			const float spark = std::exp(-std::pow((gone - DarkPinch) / 0.075f, 2.0f));
			if (spark > 0.01f)
			{
				DrawGlow(renderer, core, 0.42f * look.Field * spark, VoidViolet * (0.35f * spark), 0.8f);
				DrawStar(renderer, core, 0.34f * look.Field * spark, VoidLavender * (0.4f * spark), 0.4f);
				renderer.DrawLight({ .Position = core, .Radius = 1.5f + 1.5f * look.Field, .Color = LightOf(VoidViolet) * (lightGain * 0.5f * spark) });
			}
			if (gone > DarkPinch)
			{
				const float t = (gone - DarkPinch) / (1.0f - DarkPinch);
				DrawAirShockwave(renderer, core, look.Field * (0.1f + 0.6f * EaseOut(t)), 0.16f, 0.05f * (1.0f - t));
			}
		}

		constexpr uint32_t Licks = 6;
		std::array<VoidKnot, 12> knots;
		for (uint32_t i = 0; i < Licks; i++)
		{
			const bool dark = i >= 4u;
			const float hand = i % 2u == 0u ? 1.0f : -1.0f;
			const float tilt = (i < 2u ? 0.15f : 0.75f) * (i % 4u < 2u ? 1.0f : -0.6f);
			const float reach = radius * (dark ? 3.0f : 2.2f + 0.5f * Unit(look.Seed, 30u + i));
			for (uint32_t k = 0; k < knots.size(); k++)
			{
				const float s = float(k) / float(knots.size() - 1);
				const float wrap = std::min(s / 0.6f, 1.0f) * 2.5f;
				const float past = Clamp01((s - 0.6f) / 0.4f);
				const float sway = 0.18f * std::sin(look.Time * 13.0f - s * 6.0f + float(i) * 2.1f) * s;
				const glm::vec3 out = side * (hand * std::cos(tilt)) + Up * std::sin(tilt);
				const float skin = radius * (1.14f + 0.14f * s);
				knots[k].Position = core + forward * (std::cos(wrap) * skin - past * reach) + out * (std::sin(wrap) * skin * (1.0f - 0.5f * past) + radius * sway);
				knots[k].Width = radius * (dark ? 0.8f : 0.5f) * std::sin(Pi * std::pow(s, 1.3f)) + 0.008f;
				knots[k].Alpha = shown * std::min(s * 5.0f, 1.0f) * (1.0f - s * s);
			}
			if (dark)
				voids.Draw(knots, { .Look = VoidRibbonLook::Tendril, .Body = DarkBody, .Glow = VoidViolet * 0.6f, .Opacity = 0.9f, .Intensity = 1.0f, .Flow = -3.0f, .Seed = look.Seed + i });
			else
				voids.Draw(knots, { .Look = VoidRibbonLook::Stream, .Body = DarkBody, .Glow = glm::mix(VoidViolet, VoidLavender, 0.35f + 0.2f * float(i % 2u)), .Opacity = 0.0f, .Intensity = 1.15f, .Flow = -4.0f, .Seed = look.Seed + i });
		}

		VoidSingularity ball;
		ball.Center = core;
		ball.Radius = radius;
		ball.Glow = 1.0f;
		ball.Cosmos = 1.0f - crush;
		ball.Point = 0.35f * crush * crush;
		ball.Seed = look.Seed;
		if (radius > 0.02f)
			voids.Draw(ball);
		renderer.DrawLight({ .Position = core, .Radius = 1.6f + 1.4f * look.Field, .Color = LightOf(VoidViolet) * (lightGain * 0.3f * shown) });
	}
}
