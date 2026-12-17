#include "TextureBaker.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

#include "tinygltf/stb_image.h"
#include "bc7enc/bc7enc.h"
#include "bc7enc/bc7decomp.h"
#include "bc7enc/ert.h"
#define RGBCX_IMPLEMENTATION
#include "bc7enc/rgbcx.h"

namespace Game
{
	namespace
	{
		constexpr uint32_t EntropyChunkBlocks = 4096;
		constexpr uint32_t EntropyLookback = 128;
		float s_EntropyLambda = 0.0f;
		bool s_AutoSize = true;
		bool s_SizeReport = false;
		struct FloatImage
		{
			uint32_t Width = 0;
			uint32_t Height = 0;
			std::vector<glm::vec4> Pixels;

			glm::vec4& At(uint32_t x, uint32_t y) { return Pixels[size_t(y) * Width + x]; }
			const glm::vec4& At(uint32_t x, uint32_t y) const { return Pixels[size_t(y) * Width + x]; }
		};

		float SrgbToLinear(float c)
		{
			return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
		}

		float LinearToSrgb(float c)
		{
			c = std::clamp(c, 0.0f, 1.0f);
			return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
		}

		uint8_t ToByte(float value)
		{
			return uint8_t(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
		}

		FloatImage Resample(const RgbaImage& source, uint32_t width, uint32_t height)
		{
			FloatImage result{ width, height, std::vector<glm::vec4>(size_t(width) * height) };
			const float sx = float(source.Width) / float(width);
			const float sy = float(source.Height) / float(height);
			const auto fetch = [&](uint32_t x, uint32_t y)
			{
				const uint8_t* p = &source.Pixels[(size_t(std::min(y, source.Height - 1)) * source.Width + std::min(x, source.Width - 1)) * 4];
				return glm::vec4(p[0], p[1], p[2], p[3]) / 255.0f;
			};
			for (uint32_t y = 0; y < height; y++)
				for (uint32_t x = 0; x < width; x++)
				{
					if (sx <= 1.0f && sy <= 1.0f)
					{
						const float fx = std::max((float(x) + 0.5f) * sx - 0.5f, 0.0f);
						const float fy = std::max((float(y) + 0.5f) * sy - 0.5f, 0.0f);
						const uint32_t x0 = uint32_t(fx);
						const uint32_t y0 = uint32_t(fy);
						const float tx = fx - float(x0);
						const float ty = fy - float(y0);
						result.At(x, y) = glm::mix(glm::mix(fetch(x0, y0), fetch(x0 + 1, y0), tx), glm::mix(fetch(x0, y0 + 1), fetch(x0 + 1, y0 + 1), tx), ty);
						continue;
					}
					const uint32_t x0 = uint32_t(float(x) * sx);
					const uint32_t y0 = uint32_t(float(y) * sy);
					const uint32_t x1 = std::max(uint32_t(std::ceil(float(x + 1) * sx)), x0 + 1);
					const uint32_t y1 = std::max(uint32_t(std::ceil(float(y + 1) * sy)), y0 + 1);
					glm::vec4 sum(0.0f);
					for (uint32_t j = y0; j < y1; j++)
						for (uint32_t i = x0; i < x1; i++)
							sum += fetch(i, j);
					result.At(x, y) = sum / float((x1 - x0) * (y1 - y0));
				}
			return result;
		}

		FloatImage Halve(const FloatImage& source)
		{
			FloatImage result{ std::max(source.Width / 2, 1u), std::max(source.Height / 2, 1u), {} };
			result.Pixels.resize(size_t(result.Width) * result.Height);
			for (uint32_t y = 0; y < result.Height; y++)
				for (uint32_t x = 0; x < result.Width; x++)
				{
					const uint32_t sx = std::min(2 * x, source.Width - 1);
					const uint32_t sy = std::min(2 * y, source.Height - 1);
					const uint32_t ex = std::min(sx + 1, source.Width - 1);
					const uint32_t ey = std::min(sy + 1, source.Height - 1);
					result.At(x, y) = 0.25f * (source.At(sx, sy) + source.At(ex, sy) + source.At(sx, ey) + source.At(ex, ey));
				}
			return result;
		}

		float Coverage(const FloatImage& image, float cutoff, float scale)
		{
			size_t covered = 0;
			for (const glm::vec4& pixel : image.Pixels)
				covered += pixel.a * scale >= cutoff ? 1 : 0;
			return float(covered) / float(std::max<size_t>(image.Pixels.size(), 1));
		}

		void PreserveCoverage(FloatImage& image, float cutoff, float target)
		{
			float low = 0.0f;
			float high = 8.0f;
			for (int i = 0; i < 16; i++)
			{
				const float middle = 0.5f * (low + high);
				(Coverage(image, cutoff, middle) < target ? low : high) = middle;
			}
			for (glm::vec4& pixel : image.Pixels)
				pixel.a = std::min(pixel.a * high, 1.0f);
		}

		template<typename Function>
		void ParallelFor(uint32_t count, const Function& function)
		{
			const uint32_t threads = std::clamp(std::thread::hardware_concurrency(), 1u, 32u);
			std::atomic<uint32_t> next{ 0 };
			std::vector<std::thread> workers;
			for (uint32_t t = 0; t < threads; t++)
				workers.emplace_back([&]()
				{
					for (uint32_t i = next++; i < count; i = next++)
						function(i);
				});
			for (std::thread& worker : workers)
				worker.join();
		}

		bool UnpackBc7(const void* block, ert::color_rgba* pixels, uint32_t, void*)
		{
			return bc7decomp::unpack_bc7(block, reinterpret_cast<bc7decomp::color_rgba*>(pixels));
		}

		bool UnpackBc4(const void* block, ert::color_rgba* pixels, uint32_t, void*)
		{
			std::memset(pixels, 0, 16 * sizeof(ert::color_rgba));
			rgbcx::unpack_bc4(block, pixels[0].m_c, 4);
			return true;
		}

		void ReduceEntropy(uint8_t* blocks, uint32_t count, TextureFormat format, const std::vector<ert::color_rgba>& pixels)
		{
			const float lambda = s_EntropyLambda;
			if (lambda <= 0.0f || count < 16)
				return;
			ert::reduce_entropy_params params;
			params.m_lambda = lambda;
			params.m_lookback_window_size = EntropyLookback;
			params.m_try_two_matches = true;
			const uint32_t chunks = (count + EntropyChunkBlocks - 1) / EntropyChunkBlocks;
			if (format == TextureFormat::Bc5)
			{
				params.m_smooth_block_max_mse_scale = 10.0f + 20.0f * std::min(1.0f, lambda / 4.0f);
				params.m_color_weights[1] = params.m_color_weights[2] = params.m_color_weights[3] = 0;
				std::vector<ert::color_rgba> red(pixels.size());
				std::vector<ert::color_rgba> green(pixels.size());
				for (size_t i = 0; i < pixels.size(); i++)
				{
					red[i] = { { pixels[i].m_c[0], 0, 0, 0 } };
					green[i] = { { pixels[i].m_c[1], 0, 0, 0 } };
				}
				ParallelFor(chunks, [&](uint32_t chunk)
				{
					const uint32_t first = chunk * EntropyChunkBlocks;
					const uint32_t size = std::min(EntropyChunkBlocks, count - first);
					uint32_t modified = 0;
					ert::reduce_entropy(blocks + size_t(first) * 16, size, 16, 8, 4, 4, 1, &red[size_t(first) * 16], params, modified, UnpackBc4, nullptr);
					ert::reduce_entropy(blocks + size_t(first) * 16 + 8, size, 16, 8, 4, 4, 1, &green[size_t(first) * 16], params, modified, UnpackBc4, nullptr);
				});
				return;
			}
			params.m_smooth_block_max_mse_scale = 15.0f + 35.0f * std::min(1.0f, lambda / 4.0f);
			ParallelFor(chunks, [&](uint32_t chunk)
			{
				const uint32_t first = chunk * EntropyChunkBlocks;
				const uint32_t size = std::min(EntropyChunkBlocks, count - first);
				uint32_t modified = 0;
				ert::reduce_entropy(blocks + size_t(first) * 16, size, 16, 16, 4, 4, 4, &pixels[size_t(first) * 16], params, modified, UnpackBc7, nullptr);
			});
		}

		void EncodeLevel(const std::vector<uint8_t>& rgba, uint32_t width, uint32_t height, TextureFormat format, std::vector<uint8_t>& output)
		{
			if (format == TextureFormat::Rgba8 || format == TextureFormat::Rgba8Srgb)
			{
				output.insert(output.end(), rgba.begin(), rgba.end());
				return;
			}
			const uint32_t blocksX = (width + 3) / 4;
			const uint32_t blocksY = (height + 3) / 4;
			const uint32_t count = blocksX * blocksY;
			const size_t base = output.size();
			output.resize(base + size_t(count) * 16);
			std::vector<ert::color_rgba> pixels(size_t(count) * 16);
			bc7enc_compress_block_params params;
			bc7enc_compress_block_params_init(&params);
			params.m_uber_level = 1;
			if (format == TextureFormat::Bc7)
				bc7enc_compress_block_params_init_linear_weights(&params);
			ParallelFor(blocksY, [&](uint32_t by)
			{
				for (uint32_t bx = 0; bx < blocksX; bx++)
				{
					uint8_t* block = pixels[(size_t(by) * blocksX + bx) * 16].m_c;
					for (uint32_t y = 0; y < 4; y++)
						for (uint32_t x = 0; x < 4; x++)
						{
							const uint32_t sx = std::min(bx * 4 + x, width - 1);
							const uint32_t sy = std::min(by * 4 + y, height - 1);
							std::memcpy(&block[(y * 4 + x) * 4], &rgba[(size_t(sy) * width + sx) * 4], 4);
						}
					uint8_t* target = &output[base + (size_t(by) * blocksX + bx) * 16];
					if (format == TextureFormat::Bc5)
						rgbcx::encode_bc5(target, block, 0, 1, 4);
					else
						bc7enc_compress_block(target, block, &params);
				}
			});
			ReduceEntropy(&output[base], count, format, pixels);
		}

		ModelTexture Encode(const std::string& name, const std::vector<std::vector<uint8_t>>& levels, uint32_t width, uint32_t height, TextureFormat format, bool repeat)
		{
			ModelTexture texture;
			texture.Name = name;
			texture.Width = width;
			texture.Height = height;
			texture.MipCount = uint32_t(levels.size());
			texture.Format = format;
			texture.Repeat = repeat;
			for (uint32_t mip = 0; mip < levels.size(); mip++)
				EncodeLevel(levels[mip], std::max(width >> mip, 1u), std::max(height >> mip, 1u), format, texture.Pixels);
			return texture;
		}

		std::vector<uint8_t> Bytes(const FloatImage& image, const auto& convert)
		{
			std::vector<uint8_t> bytes(image.Pixels.size() * 4);
			for (size_t i = 0; i < image.Pixels.size(); i++)
			{
				const glm::vec4 value = convert(image.Pixels[i], i);
				for (int c = 0; c < 4; c++)
					bytes[i * 4 + size_t(c)] = ToByte(value[c]);
			}
			return bytes;
		}

		constexpr uint32_t AutoSizeFloor = 256;
		constexpr DetailError AlbedoLimit{ 1.5f, 6.0f };
		constexpr DetailError NormalLimit{ 1.5f, 6.0f };
		constexpr DetailError SurfaceLimit{ 2.0f, 8.0f };

		template<typename Function>
		DetailError TopDetail(const FloatImage& top, const FloatImage& half, bool wrap, const Function& error)
		{
			constexpr uint32_t Bins = 2048;
			constexpr float BinsPerUnit = 32.0f;
			std::vector<std::atomic<uint32_t>> histogram(Bins);
			std::vector<double> rowSums(top.Height, 0.0);
			const auto fetch = [&](int x, int y)
			{
				const int w = int(half.Width);
				const int h = int(half.Height);
				x = wrap ? ((x % w) + w) % w : std::clamp(x, 0, w - 1);
				y = wrap ? ((y % h) + h) % h : std::clamp(y, 0, h - 1);
				return half.At(uint32_t(x), uint32_t(y));
			};
			ParallelFor(top.Height, [&](uint32_t y)
			{
				std::vector<uint32_t> local(Bins, 0);
				double sum = 0.0;
				for (uint32_t x = 0; x < top.Width; x++)
				{
					const float fx = (float(x) + 0.5f) * float(half.Width) / float(top.Width) - 0.5f;
					const float fy = (float(y) + 0.5f) * float(half.Height) / float(top.Height) - 0.5f;
					const int x0 = int(std::floor(fx));
					const int y0 = int(std::floor(fy));
					const float tx = fx - float(x0);
					const float ty = fy - float(y0);
					const glm::vec4 up = glm::mix(glm::mix(fetch(x0, y0), fetch(x0 + 1, y0), tx), glm::mix(fetch(x0, y0 + 1), fetch(x0 + 1, y0 + 1), tx), ty);
					const float e = error(top.At(x, y), up);
					sum += double(e) * e;
					local[std::min(uint32_t(e * BinsPerUnit), Bins - 1)]++;
				}
				rowSums[y] = sum;
				for (uint32_t i = 0; i < Bins; i++)
					if (local[i])
						histogram[i] += local[i];
			});
			const double count = double(top.Width) * top.Height;
			double total = 0.0;
			for (double sum : rowSums)
				total += sum;
			const double target = count * 0.995;
			double seen = 0.0;
			uint32_t bin = 0;
			for (; bin < Bins; bin++)
				if ((seen += histogram[bin]) >= target)
					break;
			return { float(std::sqrt(total / count)), float(bin + 1) / BinsPerUnit };
		}

		void TargetSize(const PbrBakeInput& input, uint32_t& width, uint32_t& height)
		{
			const RgbaImage* source = input.Albedo ? input.Albedo : input.Normal ? input.Normal : input.Surface ? input.Surface : input.Emission;
			width = source ? source->Width : 1;
			height = source ? source->Height : 1;
			while ((width > input.MaxSize || height > input.MaxSize) && width > 1 && height > 1)
			{
				width = std::max(width / 2, 1u);
				height = std::max(height / 2, 1u);
			}
		}
	}

	bool LoadRgbaImage(const std::filesystem::path& path, RgbaImage& image)
	{
		int width = 0;
		int height = 0;
		int components = 0;
		stbi_uc* data = stbi_load(path.string().c_str(), &width, &height, &components, 4);
		if (!data)
			return false;
		image = MakeRgbaImage(data, width, height, 4);
		stbi_image_free(data);
		return true;
	}

	RgbaImage MakeRgbaImage(const uint8_t* data, int width, int height, int components)
	{
		RgbaImage image;
		image.Width = uint32_t(width);
		image.Height = uint32_t(height);
		image.Pixels.resize(size_t(width) * size_t(height) * 4);
		for (size_t i = 0; i < size_t(width) * size_t(height); i++)
			for (size_t c = 0; c < 4; c++)
				image.Pixels[i * 4 + c] = c < size_t(components) ? data[i * size_t(components) + c] : uint8_t(255);
		return image;
	}

	void SetAutoSize(bool enabled, bool report)
	{
		s_AutoSize = enabled;
		s_SizeReport = report;
	}

	std::string DescribeSize(const std::string& name, const PbrBakeOutput& output)
	{
		if (output.Detail.empty() || (output.Dropped == 0 && !s_SizeReport))
			return {};
		std::string text = name + ": " + std::to_string(output.FullWidth) + "x" + std::to_string(output.FullHeight);
		if (output.Dropped > 0)
			text += " -> " + std::to_string(std::max(output.FullWidth >> output.Dropped, 1u)) + "x" + std::to_string(std::max(output.FullHeight >> output.Dropped, 1u));
		char buffer[160];
		const MipDetail& last = output.Detail.back();
		std::snprintf(buffer, sizeof(buffer), "  top detail albedo %.2f/%.2f normal %.2f/%.2f surface %.2f/%.2f",
			last.Albedo.Rms, last.Albedo.Peak, last.Normal.Rms, last.Normal.Peak, last.Surface.Rms, last.Surface.Peak);
		return text + buffer;
	}

	void InitTextureEncoders(float entropyLambda)
	{
		s_EntropyLambda = entropyLambda;
		bc7enc_compress_block_init();
		rgbcx::init();
	}

	PbrBakeOutput BakePbrTextures(const PbrBakeInput& input)
	{
		uint32_t width = 0;
		uint32_t height = 0;
		TargetSize(input, width, height);
		uint32_t mipCount = 1;
		while ((std::max(width, height) >> mipCount) > 0)
			mipCount++;

		std::vector<FloatImage> normals;
		if (input.Normal)
		{
			FloatImage level = Resample(*input.Normal, width, height);
			for (glm::vec4& pixel : level.Pixels)
			{
				const glm::vec3 n = glm::vec3(pixel) * 2.0f - 1.0f;
				const float length = glm::length(n);
				pixel = glm::vec4(length > 1e-6f ? n / length : glm::vec3(0.0f, 0.0f, 1.0f), 0.0f);
			}
			normals.push_back(std::move(level));
			for (uint32_t mip = 1; mip < mipCount; mip++)
				normals.push_back(Halve(normals.back()));
		}

		std::vector<FloatImage> albedos;
		{
			FloatImage level;
			if (input.Albedo)
				level = Resample(*input.Albedo, width, height);
			else
				level = { width, height, std::vector<glm::vec4>(size_t(width) * height, glm::vec4(1.0f)) };
			for (glm::vec4& pixel : level.Pixels)
				pixel = glm::vec4(SrgbToLinear(pixel.r), SrgbToLinear(pixel.g), SrgbToLinear(pixel.b), pixel.a);
			if (input.Alpha)
			{
				const FloatImage alpha = Resample(*input.Alpha, width, height);
				for (size_t i = 0; i < level.Pixels.size(); i++)
					level.Pixels[i].a = alpha.Pixels[i].r;
			}
			else if (input.HeightInAlpha)
				for (glm::vec4& pixel : level.Pixels)
					pixel.a = 1.0f;
			const float coverage = input.AlphaCutoff > 0.0f ? Coverage(level, input.AlphaCutoff, 1.0f) : 0.0f;
			albedos.push_back(std::move(level));
			for (uint32_t mip = 1; mip < mipCount; mip++)
			{
				albedos.push_back(Halve(albedos.back()));
				if (input.AlphaCutoff > 0.0f)
					PreserveCoverage(albedos.back(), input.AlphaCutoff, coverage);
			}
		}

		std::vector<FloatImage> surfaces;
		if (input.Surface || input.Emission)
		{
			FloatImage level = input.Surface ? Resample(*input.Surface, width, height) : FloatImage{ width, height, std::vector<glm::vec4>(size_t(width) * height, glm::vec4(1.0f)) };
			for (glm::vec4& pixel : level.Pixels)
			{
				const float alpha = pixel.g * pixel.g;
				pixel.g = alpha * alpha;
				pixel.a = 1.0f;
			}
			if (input.Emission)
			{
				const FloatImage glow = Resample(*input.Emission, width, height);
				for (size_t i = 0; i < level.Pixels.size(); i++)
					level.Pixels[i].a = std::max({ glow.Pixels[i].r, glow.Pixels[i].g, glow.Pixels[i].b });
			}
			if (input.Cells)
			{
				const FloatImage cells = Resample(*input.Cells, width, height);
				for (size_t i = 0; i < level.Pixels.size(); i++)
				{
					level.Pixels[i].b = cells.Pixels[i].r;
					level.Pixels[i].a = cells.Pixels[i].g;
				}
			}
			surfaces.push_back(std::move(level));
			for (uint32_t mip = 1; mip < mipCount; mip++)
				surfaces.push_back(Halve(surfaces.back()));
		}

		PbrBakeOutput output;
		output.FullWidth = width;
		output.FullHeight = height;
		uint32_t top = 0;
		const bool alphaMatters = input.Alpha || input.AlphaCutoff > 0.0f;
		while (top + 1 < mipCount && std::max(width >> top, height >> top) > AutoSizeFloor)
		{
			const DetailError albedo = TopDetail(albedos[top], albedos[top + 1], input.Repeat, [&](const glm::vec4& a, const glm::vec4& b)
			{
				float error = std::max({ std::abs(LinearToSrgb(a.r) - LinearToSrgb(b.r)), std::abs(LinearToSrgb(a.g) - LinearToSrgb(b.g)), std::abs(LinearToSrgb(a.b) - LinearToSrgb(b.b)) });
				if (alphaMatters)
					error = std::max(error, std::abs(a.a - b.a));
				return error * 255.0f;
			});
			DetailError normal;
			if (!normals.empty())
				normal = TopDetail(normals[top], normals[top + 1], input.Repeat, [](const glm::vec4& a, const glm::vec4& b)
				{
					const float la = glm::length(glm::vec3(a));
					const float lb = glm::length(glm::vec3(b));
					if (la < 1e-6f || lb < 1e-6f)
						return 0.0f;
					return glm::degrees(std::acos(std::clamp(glm::dot(glm::vec3(a), glm::vec3(b)) / (la * lb), -1.0f, 1.0f)));
				});
			DetailError surface;
			if (!surfaces.empty())
				surface = TopDetail(surfaces[top], surfaces[top + 1], input.Repeat, [](const glm::vec4& a, const glm::vec4& b)
				{
					return std::max({ std::abs(a.r - b.r), std::abs(std::sqrt(std::sqrt(a.g)) - std::sqrt(std::sqrt(b.g))), std::abs(a.b - b.b), std::abs(a.a - b.a) }) * 255.0f;
				});
			output.Detail.push_back({ albedo, normal, surface });
			if (!s_AutoSize || albedo.Rms > AlbedoLimit.Rms || albedo.Peak > AlbedoLimit.Peak || normal.Rms > NormalLimit.Rms || normal.Peak > NormalLimit.Peak || surface.Rms > SurfaceLimit.Rms || surface.Peak > SurfaceLimit.Peak)
				break;
			top++;
		}
		output.Dropped = top;
		const uint32_t topWidth = std::max(width >> top, 1u);
		const uint32_t topHeight = std::max(height >> top, 1u);

		{
			std::vector<std::vector<uint8_t>> levels;
			for (uint32_t mip = top; mip < mipCount; mip++)
				levels.push_back(Bytes(albedos[mip], [](const glm::vec4& p, size_t) { return glm::vec4(LinearToSrgb(p.r), LinearToSrgb(p.g), LinearToSrgb(p.b), p.a); }));
			output.Albedo = Encode(input.Name + "_albedo", levels, topWidth, topHeight, TextureFormat::Bc7Srgb, input.Repeat);
		}

		if (!normals.empty())
		{
			std::vector<std::vector<uint8_t>> levels;
			for (uint32_t mip = top; mip < mipCount; mip++)
				levels.push_back(Bytes(normals[mip], [](const glm::vec4& p, size_t)
				{
					const glm::vec3 n = glm::length(glm::vec3(p)) > 1e-6f ? glm::normalize(glm::vec3(p)) : glm::vec3(0.0f, 0.0f, 1.0f);
					return glm::vec4(n.x * 0.5f + 0.5f, n.y * 0.5f + 0.5f, 0.0f, 1.0f);
				}));
			output.Normal = Encode(input.Name + "_normal", levels, topWidth, topHeight, TextureFormat::Bc5, input.Repeat);
		}

		if (!surfaces.empty())
		{
			std::vector<std::vector<uint8_t>> levels;
			for (uint32_t mip = top; mip < mipCount; mip++)
				levels.push_back(Bytes(surfaces[mip], [&](const glm::vec4& p, size_t i)
				{
					float alpha2 = p.g;
					if (!normals.empty())
					{
						const float length = std::clamp(glm::length(glm::vec3(normals[mip].Pixels[i])), 1e-4f, 1.0f);
						alpha2 += 2.0f * (1.0f - length) / length;
					}
					return glm::vec4(p.r, std::sqrt(std::sqrt(std::min(alpha2, 1.0f))), p.b, p.a);
				}));
			output.Surface = Encode(input.Name + "_surface", levels, topWidth, topHeight, TextureFormat::Bc7, input.Repeat);
		}
		return output;
	}
}
