#pragma once
#include "App/GpuRating.h"
#include "Rendering/Grass.h"
#include "Rendering/ModelData.h"
#include "Rendering/Lighting.h"
#include "Rendering/PostProcess.h"
#include <RadianceEngine/Graphics/Device.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class GraphicsTier : uint8_t
	{
		Minimum,
		Low,
		Medium,
		MediumHigh,
		High,
		Ultra,
		Count,
	};

	struct GraphicsPreset
	{
		ShadowQuality Shadows = ShadowQuality::High;
		GiQuality Gi = GiQuality::Medium;
		uint32_t FrameCap = 240;
		uint32_t RenderScale = 100;
		AntiAliasing Aa = AntiAliasing::Smaa;
		GrassQuality Grass = GrassQuality::High;
	};

	inline constexpr uint32_t MinFrameCap = 30;
	inline constexpr uint32_t MaxFrameCap = 240;
	inline constexpr uint32_t MinRenderScale = 50;
	inline constexpr uint32_t MaxRenderScale = 100;

	inline constexpr const char* GraphicsTierNames[] = { "minimum", "low", "medium", "medium-high", "high", "ultra" };
	inline constexpr uint32_t GraphicsTierScores[] = { 0, 35, 85, 140, 200, 260 };
	inline constexpr float GraphicsTierMegapixels[] = { 0.9f, 2.5f, 4.0f, 5.0f, 6.7f, 9.5f };
	inline constexpr GraphicsPreset GraphicsPresets[] = {
		{ ShadowQuality::Low, GiQuality::Off, 60, 75, AntiAliasing::Off, GrassQuality::Low },
		{ ShadowQuality::Low, GiQuality::Off, 144, 100, AntiAliasing::Smaa, GrassQuality::Low },
		{ ShadowQuality::High, GiQuality::Medium, 144, 100, AntiAliasing::Smaa, GrassQuality::High },
		{ ShadowQuality::High, GiQuality::Medium, 240, 100, AntiAliasing::Smaa, GrassQuality::High },
		{ ShadowQuality::High, GiQuality::Medium, 240, 100, AntiAliasing::Smaa, GrassQuality::High },
		{ ShadowQuality::High, GiQuality::Medium, 240, 100, AntiAliasing::Smaa, GrassQuality::High },
	};
	static_assert(std::size(GraphicsTierNames) == size_t(GraphicsTier::Count) && std::size(GraphicsPresets) == size_t(GraphicsTier::Count));
	static_assert(std::size(GraphicsTierScores) == size_t(GraphicsTier::Count) && std::size(GraphicsTierMegapixels) == size_t(GraphicsTier::Count));

	inline constexpr const char* LegacyGraphicsTierNames[] = { "low", "medium", "high" };
	inline constexpr GraphicsPreset LegacyGraphicsPresets[] = {
		{ ShadowQuality::Low, GiQuality::Off, 60, 75, AntiAliasing::Off, GrassQuality::Low },
		{ ShadowQuality::High, GiQuality::Low, 144, 85, AntiAliasing::Smaa, GrassQuality::High },
		{ ShadowQuality::High, GiQuality::Medium, 240, 100, AntiAliasing::Smaa, GrassQuality::High },
	};

	inline GpuRating RateGpu(const Rdn::DeviceProperties& device)
	{
		return RateGpu(GpuFacts{ device.Name, device.VendorId, device.Integrated, device.Discrete, device.ShaderUnits, device.DeviceLocalMemory });
	}

	inline TextureQuality RecommendTextures(const Rdn::DeviceProperties& device)
	{
		constexpr uint64_t GiB = 1ull << 30;
		if (!device.Discrete || device.DeviceLocalMemory < 5 * GiB / 2)
			return TextureQuality::Low;
		return device.DeviceLocalMemory < 9 * GiB / 2 ? TextureQuality::Medium : TextureQuality::High;
	}

	inline GraphicsTier TierForScore(uint32_t score)
	{
		size_t tier = 0;
		while (tier + 1 < size_t(GraphicsTier::Count) && score >= GraphicsTierScores[tier + 1])
			tier++;
		return GraphicsTier(tier);
	}

	struct GraphicsCost
	{
		float Base = 0.0f;
		float Shadows = 0.0f;
		float Gi = 0.0f;
		float Grass = 0.0f;
		float Aa = 0.0f;

		float Total() const { return Base + Shadows + Gi + Grass + Aa; }
	};

	inline GraphicsCost EstimateGraphicsCost(ShadowQuality shadows, GiQuality gi, GrassQuality grass, AntiAliasing aa, uint32_t renderScale, uint32_t gpuScore, uint32_t width, uint32_t height)
	{
		constexpr float ReferenceScore = 190.0f;
		constexpr float BaseFixed = 0.8f, BasePerMegapixel = 0.47f, ApplyPerMegapixel = 0.1f, SmaaPerMegapixel = 0.06f;
		constexpr float ShadowMs[] = { 0.0f, 0.25f, 0.45f };
		constexpr float GiMs[] = { 0.0f, 0.45f, 2.0f, 7.0f };
		constexpr float GrassMs[] = { 0.0f, 0.25f, 0.3f };
		const float scale = float(renderScale) / 100.0f * SupersampleFactors[size_t(aa)];
		const float guard = 1.0f + 2.0f * GiPresets[size_t(gi)].GuardBand;
		const float renderHeight = float(height) * scale * guard;
		const float megapixels = float(width) * float(height) * scale * scale * guard * guard * 1e-6f;
		const float reference = std::min(renderHeight / 1080.0f, 1.0f);
		const float gpu = ReferenceScore / float(std::max(gpuScore, 1u));
		GraphicsCost cost;
		cost.Base = (BaseFixed + BasePerMegapixel * megapixels) * gpu;
		cost.Shadows = ShadowMs[size_t(shadows)] * gpu;
		cost.Gi = gi == GiQuality::Off ? 0.0f : (GiMs[size_t(gi)] * reference * reference + ApplyPerMegapixel * megapixels) * gpu;
		cost.Grass = GrassMs[size_t(grass)] * gpu;
		cost.Aa = aa == AntiAliasing::Off ? 0.0f : SmaaPerMegapixel * megapixels * gpu;
		if (SupersampleFactors[size_t(aa)] > 1.0f)
		{
			const float plain = float(width) * float(height) * (float(renderScale) / 100.0f) * (float(renderScale) / 100.0f) * guard * guard * 1e-6f;
			cost.Aa += BasePerMegapixel * (megapixels - plain) * gpu;
			cost.Base -= BasePerMegapixel * (megapixels - plain) * gpu;
		}
		return cost;
	}

	inline GraphicsPreset RecommendPreset(GraphicsTier tier, uint64_t displayPixels)
	{
		GraphicsPreset preset = GraphicsPresets[size_t(tier)];
		if (displayPixels == 0)
			return preset;
		const double budget = double(GraphicsTierMegapixels[size_t(tier)]) * 1e6, pixels = double(displayPixels);
		if (tier >= GraphicsTier::High && pixels * 4.0 <= budget)
			preset.Aa = AntiAliasing::Ssaa2;
		else if (tier >= GraphicsTier::High && pixels * 2.25 <= budget)
			preset.Aa = AntiAliasing::Ssaa15;
		const uint32_t fit = uint32_t(std::floor(std::sqrt(budget / pixels) * 20.0)) * 5;
		preset.RenderScale = std::clamp(fit, MinRenderScale, preset.RenderScale);
		return preset;
	}
}
