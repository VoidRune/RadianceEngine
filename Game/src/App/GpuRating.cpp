#include "App/GpuRating.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <vector>

namespace Game
{
	namespace
	{
		struct KnownGpu
		{
			std::string_view Key;
			uint16_t Score;
		};

		constexpr KnownGpu KnownGpus[] = {
			{ "RTX 5090", 420 }, { "RTX 5080", 285 }, { "RTX 5070 TI", 240 }, { "RTX 5070", 190 }, { "RTX 5060 TI", 145 }, { "RTX 5060", 125 }, { "RTX 5050", 95 },
			{ "RTX 4090", 330 }, { "RTX 4080 SUPER", 270 }, { "RTX 4080", 260 }, { "RTX 4070 TI SUPER", 225 }, { "RTX 4070 TI", 205 }, { "RTX 4070 SUPER", 185 }, { "RTX 4070", 160 },
			{ "RTX 4060 TI", 120 }, { "RTX 4060", 105 },
			{ "RTX 3090 TI", 205 }, { "RTX 3090", 185 }, { "RTX 3080 TI", 180 }, { "RTX 3080", 165 }, { "RTX 3070 TI", 140 }, { "RTX 3070", 130 }, { "RTX 3060 TI", 120 }, { "RTX 3060", 100 },
			{ "RTX 3050", 68 },
			{ "RTX 2080 TI", 130 }, { "RTX 2080 SUPER", 115 }, { "RTX 2080", 110 }, { "RTX 2070 SUPER", 102 }, { "RTX 2070", 92 }, { "RTX 2060 SUPER", 88 }, { "RTX 2060", 78 },
			{ "TITAN RTX", 135 }, { "TITAN V", 120 }, { "TITAN XP", 100 },
			{ "GTX 1660 TI", 64 }, { "GTX 1660 SUPER", 64 }, { "GTX 1660", 58 }, { "GTX 1650 SUPER", 48 }, { "GTX 1650", 38 }, { "GTX 1630", 22 },
			{ "GTX 1080 TI", 100 }, { "GTX 1080", 80 }, { "GTX 1070 TI", 74 }, { "GTX 1070", 66 }, { "GTX 1060", 50 }, { "GTX 1050 TI", 30 }, { "GTX 1050", 23 },
			{ "GTX 980 TI", 62 }, { "GTX 980", 50 }, { "GTX 970", 42 }, { "GTX 960", 26 },
			{ "RTX 5090 LAPTOP", 215 }, { "RTX 5080 LAPTOP", 180 }, { "RTX 5070 TI LAPTOP", 140 }, { "RTX 5070 LAPTOP", 110 }, { "RTX 5060 LAPTOP", 105 }, { "RTX 5050 LAPTOP", 80 },
			{ "RTX 4090 LAPTOP", 190 }, { "RTX 4080 LAPTOP", 165 }, { "RTX 4070 LAPTOP", 110 }, { "RTX 4060 LAPTOP", 98 }, { "RTX 4050 LAPTOP", 80 },
			{ "RTX 3080 TI LAPTOP", 135 }, { "RTX 3080 LAPTOP", 120 }, { "RTX 3070 TI LAPTOP", 110 }, { "RTX 3070 LAPTOP", 100 }, { "RTX 3060 LAPTOP", 85 },
			{ "RTX 3050 TI LAPTOP", 50 }, { "RTX 3050 LAPTOP", 45 }, { "RTX 2050", 35 },
			{ "RTX 6000 ADA", 300 }, { "RTX 5000 ADA", 240 }, { "RTX 4500 ADA", 190 }, { "RTX 4000 ADA", 135 }, { "RTX 2000 ADA", 85 },
			{ "RTX A6000", 175 }, { "RTX A5000", 150 }, { "RTX A4000", 105 }, { "RTX A2000", 65 },
			{ "RX 9070 XT", 235 }, { "RX 9070 GRE", 180 }, { "RX 9070", 210 }, { "RX 9060 XT", 130 }, { "RX 9060", 110 },
			{ "RX 7900 XTX", 255 }, { "RX 7900 XT", 220 }, { "RX 7900 GRE", 185 }, { "RX 7800 XT", 170 }, { "RX 7700 XT", 145 }, { "RX 7700", 135 }, { "RX 7650 GRE", 110 },
			{ "RX 7600 XT", 105 }, { "RX 7600", 100 },
			{ "RX 6950 XT", 200 }, { "RX 6900 XT", 185 }, { "RX 6800 XT", 175 }, { "RX 6800", 150 }, { "RX 6750 XT", 130 }, { "RX 6750 GRE", 125 }, { "RX 6700 XT", 125 }, { "RX 6700", 110 },
			{ "RX 6650 XT", 100 }, { "RX 6600 XT", 95 }, { "RX 6600", 85 }, { "RX 6500 XT", 45 }, { "RX 6400", 35 },
			{ "RX 5700 XT", 92 }, { "RX 5700", 82 }, { "RX 5600 XT", 72 }, { "RX 5500 XT", 50 }, { "VII", 85 }, { "RX VEGA", 62 },
			{ "RX 590", 48 }, { "RX 580", 45 }, { "RX 570", 38 }, { "RX 480", 42 }, { "RX 470", 36 },
			{ "RX 7900M", 170 }, { "RX 7800M", 140 }, { "RX 7700S", 90 }, { "RX 7600M XT", 95 }, { "RX 7600M", 85 }, { "RX 7600S", 80 },
			{ "RX 6850M XT", 120 }, { "RX 6800M", 115 }, { "RX 6700M", 95 }, { "RX 6650M", 85 }, { "RX 6600M", 80 }, { "RX 6500M", 40 },
			{ "8060S", 115 }, { "8050S", 90 }, { "890M", 40 }, { "880M", 35 }, { "780M", 30 }, { "760M", 24 }, { "740M", 14 }, { "680M", 25 }, { "660M", 17 }, { "610M", 6 },
			{ "CUSTOM 0405", 16 }, { "CUSTOM 0932", 16 },
			{ "ARC B580", 110 }, { "ARC B570", 95 }, { "ARC A770", 95 }, { "ARC A750", 88 }, { "ARC A580", 78 }, { "ARC A380", 35 }, { "ARC A310", 25 },
			{ "ARC A770M", 80 }, { "ARC A730M", 70 }, { "ARC A550M", 50 }, { "ARC A370M", 30 },
			{ "ARC 140V", 35 }, { "ARC 130V", 28 }, { "ARC 140T", 32 }, { "ARC", 28 },
			{ "IRIS XE", 12 }, { "IRIS PLUS", 6 }, { "IRIS", 5 }, { "UHD", 5 }, { "HD", 3 },
		};

		constexpr std::string_view IgnoredWords[] = { "NVIDIA", "GEFORCE", "AMD", "ATI", "RADEON", "INTEL", "R", "TM", "GRAPHICS", "GPU", "WITH", "DESIGN" };

		std::vector<std::string> SplitWords(std::string_view text)
		{
			std::vector<std::string> words;
			std::string word;
			for (char c : text)
			{
				if (std::isalnum(static_cast<unsigned char>(c)))
					word += char(std::toupper(static_cast<unsigned char>(c)));
				else if (!word.empty())
					words.push_back(std::move(word)), word.clear();
			}
			if (!word.empty())
				words.push_back(std::move(word));
			return words;
		}

		bool ContainsRun(const std::vector<std::string>& words, const std::vector<std::string>& run)
		{
			if (run.empty() || run.size() > words.size())
				return false;
			for (size_t i = 0; i + run.size() <= words.size(); i++)
				if (std::equal(run.begin(), run.end(), words.begin() + ptrdiff_t(i)))
					return true;
			return false;
		}
	}

	GpuRating RateGpu(const GpuFacts& gpu)
	{
		std::vector<std::string> words = SplitWords(gpu.Name);
		std::erase_if(words, [](const std::string& word) { return std::ranges::find(IgnoredWords, word) != std::end(IgnoredWords); });

		GpuRating rating;
		rating.Laptop = std::ranges::any_of(words, [](const std::string& word) { return word == "LAPTOP" || word == "MOBILE" || word == "MAX"; });

		const KnownGpu* best = nullptr;
		size_t bestWords = 0;
		for (const KnownGpu& known : KnownGpus)
		{
			const std::vector<std::string> run = SplitWords(known.Key);
			if (run.size() > bestWords && ContainsRun(words, run))
			{
				best = &known;
				bestWords = run.size();
			}
		}
		const float mobile = rating.Laptop ? 0.7f : 1.0f;
		if (best)
		{
			const bool laptopKey = best->Key.ends_with("LAPTOP");
			rating.Score = uint32_t(float(best->Score) * (laptopKey ? 1.0f : mobile));
			rating.Source = GpuRatingSource::Model;
			return rating;
		}

		constexpr uint32_t Nvidia = 0x10DE, Amd = 0x1002;
		if (gpu.ShaderUnits > 0 && (gpu.VendorId == Nvidia || gpu.VendorId == Amd))
		{
			const float perUnit = gpu.VendorId == Nvidia ? 3.6f : gpu.Integrated ? 2.5f : 3.0f;
			rating.Score = std::min(uint32_t(float(gpu.ShaderUnits) * perUnit * mobile), 450u);
			rating.Source = GpuRatingSource::ShaderUnits;
			return rating;
		}

		constexpr uint64_t GiB = 1ull << 30;
		rating.Source = GpuRatingSource::Memory;
		if (!gpu.Discrete)
			rating.Score = 12;
		else if (gpu.Memory < 3 * GiB)
			rating.Score = 30;
		else if (gpu.Memory < 5 * GiB)
			rating.Score = 55;
		else if (gpu.Memory < 7 * GiB)
			rating.Score = 85;
		else if (gpu.Memory < 10 * GiB)
			rating.Score = 110;
		else if (gpu.Memory < 14 * GiB)
			rating.Score = 150;
		else
			rating.Score = 200;
		rating.Score = uint32_t(float(rating.Score) * mobile);
		return rating;
	}
}
