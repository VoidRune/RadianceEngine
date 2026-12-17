#pragma once
#include "Rendering/ModelData.h"
#include <filesystem>
#include <string>
#include <vector>

namespace Game
{
	struct RgbaImage
	{
		uint32_t Width = 0;
		uint32_t Height = 0;
		std::vector<uint8_t> Pixels;

		bool IsEmpty() const { return Pixels.empty(); }
	};

	bool LoadRgbaImage(const std::filesystem::path& path, RgbaImage& image);
	RgbaImage MakeRgbaImage(const uint8_t* data, int width, int height, int components);

	struct PbrBakeInput
	{
		std::string Name;
		const RgbaImage* Albedo = nullptr;
		const RgbaImage* Alpha = nullptr;
		const RgbaImage* Normal = nullptr;
		const RgbaImage* Surface = nullptr;
		const RgbaImage* Emission = nullptr;
		const RgbaImage* Cells = nullptr;
		uint32_t MaxSize = 1024;
		float AlphaCutoff = 0.0f;
		bool HeightInAlpha = false;
		bool Repeat = false;
	};

	struct DetailError
	{
		float Rms = 0.0f;
		float Peak = 0.0f;
	};

	struct MipDetail
	{
		DetailError Albedo;
		DetailError Normal;
		DetailError Surface;
	};

	struct PbrBakeOutput
	{
		ModelTexture Albedo;
		ModelTexture Normal;
		ModelTexture Surface;
		uint32_t FullWidth = 0;
		uint32_t FullHeight = 0;
		uint32_t Dropped = 0;
		std::vector<MipDetail> Detail;
	};

	void InitTextureEncoders(float entropyLambda);
	void SetAutoSize(bool enabled, bool report);
	std::string DescribeSize(const std::string& name, const PbrBakeOutput& output);
	PbrBakeOutput BakePbrTextures(const PbrBakeInput& input);
}
