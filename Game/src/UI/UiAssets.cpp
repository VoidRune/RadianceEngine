#include "UiAssets.h"
#include "UI/UiAtlasSources.h"
#include "UI/UiRenderer.h"
#include <RadianceEngine/Core/Log.h>
#include <RadianceEngine/Core/Timer.h>
#include <algorithm>
#include <cmath>

#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb/stb_image.h>
#pragma warning(pop)

namespace Game
{
	namespace
	{
		constexpr uint32_t ImagePadding = 8;
		constexpr uint32_t ImageAtlasWidth = 512;
		constexpr uint32_t ImageMipLevels = 4;

		static_assert(std::size(UiIconFiles) == size_t(UiIcon::Count));
		static_assert(std::size(UiFontFiles) == size_t(UiFont::Count));

		constexpr const char* ImageFiles[] = { "GemRare", "GemLegendary", "GemMythic" };
		static_assert(std::size(ImageFiles) == size_t(UiImage::Count));

		constexpr uint32_t ArtSize = 192;
		constexpr uint32_t ArtPadding = 16;
		constexpr uint32_t ArtAtlasWidth = 2048;
		constexpr uint32_t ArtMipLevels = 5;

		std::string ArtFile(std::string_view name)
		{
			std::string file;
			for (char c : name)
				if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
					file += c;
			return file;
		}

		struct LoadedImage
		{
			int Width = 0;
			int Height = 0;
			std::vector<uint8_t> Pixels;
			uint32_t X = 0;
			uint32_t Y = 0;
		};
	}

	bool UiAssets::Load(UiRenderer& renderer, std::string& error)
	{
		Rdn::Timer timer;
		const VectorAtlasDesc desc = MakeUiAtlasDesc();
		if (!LoadVectorAtlas(UiAtlasPath, m_Atlas))
		{
			error = std::string("Can't read ") + UiAtlasPath + ", building the UiAtlas project bakes it";
			return false;
		}
		if (m_Atlas.LayoutHash != HashAtlasLayout(desc) || m_Atlas.Fonts.size() != std::size(UiFontFiles) || m_Atlas.Icons.size() != std::size(UiIconFiles))
		{
			error = std::string(UiAtlasPath) + " was baked for other fonts or icons, building the UiAtlas project rebakes it";
			return false;
		}
#if !defined(DIST)
		if (m_Atlas.SourceHash != HashAtlasSources(desc))
			RDN_LOG_WARNING("The UI fonts or icons changed after {} was baked, building the UiAtlas project rebakes it", UiAtlasPath);
#endif
		for (size_t i = 0; i < m_Atlas.Icons.size(); i++)
			if (!m_Atlas.Icons[i].Valid)
				RDN_LOG_WARNING("UI icon {} failed to load", UiIconFiles[i]);

		const float padding = (UiDistanceRange * 0.5f + 1.0f) / UiGlyphSize;
		for (size_t font = 0; font < m_Atlas.Fonts.size(); font++)
		{
			const AtlasGlyph* capital = m_Atlas.Fonts[font].Find('H');
			m_CapHeights[font] = capital && capital->Visible ? -capital->PlaneMin.y - padding : 0.7f;
		}

		const std::optional<uint32_t> texture = renderer.CreateTexture(m_Atlas.Width, m_Atlas.Height, m_Atlas.Pixels.data());
		if (!texture)
		{
			error = "No texture slot left for the UI atlas";
			return false;
		}
		m_AtlasTexture = *texture;
		renderer.SetDistanceRange(m_Atlas.DistanceRange);
		m_Atlas.Pixels.clear();
		m_Atlas.Pixels.shrink_to_fit();
		if (!LoadImages(renderer, error))
			return false;
		LoadArt(renderer);
		RDN_LOG("UI assets ready in {:.0f} ms (atlas {}x{})", timer.ElapsedMilliseconds(), m_Atlas.Width, m_Atlas.Height);
		return true;
	}

	bool UiAssets::LoadImages(UiRenderer& renderer, std::string& error)
	{
		std::vector<LoadedImage> images(m_Images.size());
		uint32_t x = 0;
		uint32_t y = 0;
		uint32_t shelf = 0;
		for (size_t i = 0; i < images.size(); i++)
		{
			const std::string path = std::string("res/Textures/UI/") + ImageFiles[i] + ".png";
			int channels = 0;
			stbi_uc* pixels = stbi_load(path.c_str(), &images[i].Width, &images[i].Height, &channels, 4);
			if (!pixels)
			{
				RDN_LOG_WARNING("UI image {} failed to load: {}", path, stbi_failure_reason());
				continue;
			}
			LoadedImage& image = images[i];
			image.Pixels.assign(pixels, pixels + size_t(image.Width) * image.Height * 4);
			stbi_image_free(pixels);
			for (size_t p = 0; p < image.Pixels.size(); p += 4)
				for (size_t c = 0; c < 3; c++)
					image.Pixels[p + c] = uint8_t((uint32_t(image.Pixels[p + c]) * image.Pixels[p + 3] + 127) / 255);
			const uint32_t width = (uint32_t(image.Width) + 2 * ImagePadding + 7) / 8 * 8;
			const uint32_t height = (uint32_t(image.Height) + 2 * ImagePadding + 7) / 8 * 8;
			if (x + width > ImageAtlasWidth)
			{
				x = 0;
				y += shelf;
				shelf = 0;
			}
			image.X = x + ImagePadding;
			image.Y = y + ImagePadding;
			x += width;
			shelf = std::max(shelf, height);
		}
		const uint32_t atlasHeight = std::max((y + shelf + 7) / 8 * 8, 8u);
		std::vector<uint8_t> atlas(size_t(ImageAtlasWidth) * atlasHeight * 4, 0);
		for (const LoadedImage& image : images)
			for (int row = 0; row < image.Height; row++)
				std::copy_n(image.Pixels.begin() + ptrdiff_t(row) * image.Width * 4, size_t(image.Width) * 4, atlas.begin() + (ptrdiff_t(image.Y + uint32_t(row)) * ImageAtlasWidth + image.X) * 4);
		const std::optional<uint32_t> texture = renderer.CreateTexture(ImageAtlasWidth, atlasHeight, atlas.data(), ImageMipLevels);
		if (!texture)
		{
			error = "No texture slot left for the UI images";
			return false;
		}
		const glm::vec2 size{ float(ImageAtlasWidth), float(atlasHeight) };
		for (size_t i = 0; i < images.size(); i++)
		{
			if (images[i].Pixels.empty())
				continue;
			m_Images[i] = { *texture, glm::vec2(float(images[i].X), float(images[i].Y)) / size, glm::vec2(float(images[i].X + uint32_t(images[i].Width)), float(images[i].Y + uint32_t(images[i].Height))) / size, true };
		}
		return true;
	}

	void UiAssets::LoadArt(UiRenderer& renderer)
	{
		m_CardArt.fill(-1);
		m_SpellArt.fill(-1);
		std::vector<std::string> files;
		const auto find = [&](std::string_view folder, std::string_view name) -> int16_t
		{
			if (name.empty())
				return -1;
			const std::string file = std::string(folder) + ArtFile(name);
			const auto it = std::find(files.begin(), files.end(), file);
			if (it != files.end())
				return int16_t(it - files.begin());
			files.push_back(file);
			return int16_t(files.size() - 1);
		};
		for (const CardDef& card : Cards)
			m_CardArt[size_t(card.Id)] = find("Cards/", card.Name ? card.Name : "");
		for (const AbilityDef& ability : Abilities)
			m_SpellArt[size_t(ability.Id)] = find("", ability.Name ? ability.Name : "");

		constexpr uint32_t Cell = ArtSize + 2 * ArtPadding;
		constexpr uint32_t Columns = ArtAtlasWidth / Cell;
		std::vector<int16_t> slots(files.size(), -1);
		std::vector<std::vector<uint8_t>> pixels;
		for (size_t i = 0; i < files.size(); i++)
		{
			const std::string path = "res/Textures/Icons/" + files[i] + ".png";
			int width = 0;
			int height = 0;
			int channels = 0;
			stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channels, 4);
			if (!data)
				continue;
			if (uint32_t(width) != ArtSize || uint32_t(height) != ArtSize)
				RDN_LOG_WARNING("Icon art {} is {}x{}, expected {}x{}", path, width, height, ArtSize, ArtSize);
			else
			{
				slots[i] = int16_t(pixels.size());
				pixels.emplace_back(data, data + size_t(ArtSize) * ArtSize * 4);
			}
			stbi_image_free(data);
		}
		if (pixels.empty())
			return;
		const uint32_t rows = uint32_t(pixels.size() + Columns - 1) / Columns;
		const uint32_t height = rows * Cell;
		std::vector<uint8_t> atlas(size_t(ArtAtlasWidth) * height * 4, 0);
		for (size_t slot = 0; slot < pixels.size(); slot++)
		{
			const uint32_t x0 = uint32_t(slot % Columns) * Cell;
			const uint32_t y0 = uint32_t(slot / Columns) * Cell;
			for (uint32_t y = 0; y < Cell; y++)
				for (uint32_t x = 0; x < Cell; x++)
				{
					const uint32_t sx = std::clamp(int32_t(x) - int32_t(ArtPadding), 0, int32_t(ArtSize) - 1);
					const uint32_t sy = std::clamp(int32_t(y) - int32_t(ArtPadding), 0, int32_t(ArtSize) - 1);
					std::copy_n(pixels[slot].begin() + (ptrdiff_t(sy) * ArtSize + sx) * 4, 4, atlas.begin() + (ptrdiff_t(y0 + y) * ArtAtlasWidth + x0 + x) * 4);
				}
		}
		const std::optional<uint32_t> texture = renderer.CreateTexture(ArtAtlasWidth, height, atlas.data(), ArtMipLevels);
		if (!texture)
		{
			RDN_LOG_WARNING("No texture slot left for the icon art");
			return;
		}
		const glm::vec2 size{ float(ArtAtlasWidth), float(height) };
		m_Art.resize(files.size());
		for (size_t i = 0; i < files.size(); i++)
		{
			if (slots[i] < 0)
				continue;
			const glm::vec2 min{ float(uint32_t(slots[i]) % Columns * Cell + ArtPadding), float(uint32_t(slots[i]) / Columns * Cell + ArtPadding) };
			m_Art[i] = { *texture, min / size, (min + float(ArtSize)) / size, true };
		}
		for (int16_t& index : m_CardArt)
			if (index >= 0 && slots[size_t(index)] < 0)
				index = -1;
		for (int16_t& index : m_SpellArt)
			if (index >= 0 && slots[size_t(index)] < 0)
				index = -1;
		RDN_LOG("Icon art: {} of {} names have art ({}x{} atlas)", pixels.size(), files.size(), ArtAtlasWidth, height);
	}

	UiIcon IconFor(AbilityId ability)
	{
		switch (ability)
		{
		case AbilityId::Roll: return UiIcon::Dodge;
		case AbilityId::EmberBolt:
		case AbilityId::EmberFlare: return UiIcon::Fireball;
		case AbilityId::Comet: return UiIcon::MeteorImpact;
		case AbilityId::Warp: return UiIcon::Teleport;
		case AbilityId::GlacialNova: return UiIcon::Snowflake;
		case AbilityId::GravityWell: return UiIcon::MagicSwirl;
		case AbilityId::ArcLightning: return UiIcon::LightningArc;
		case AbilityId::DiamondWard: return UiIcon::CutDiamond;
		case AbilityId::SpearPin:
		case AbilityId::FrostSpear: return UiIcon::IceSpear;
		case AbilityId::FrostRift:
		case AbilityId::RiftShatter: return UiIcon::IceBolt;
		case AbilityId::DarkBolt:
		case AbilityId::DarkField: return UiIcon::UnstableOrb;
		case AbilityId::CrystalSword: return UiIcon::SwordSlice;
		case AbilityId::Eclipse: return UiIcon::Eclipse;
		case AbilityId::ObsidianBlades: return UiIcon::ObsidianBlades;
		case AbilityId::StormStrike: return UiIcon::ArcingBolt;
		case AbilityId::Ignite: return UiIcon::Fireball;
		case AbilityId::ShatterBurst: return UiIcon::Snowflake;
		case AbilityId::EarthSpike: return UiIcon::EarthCrack;
		case AbilityId::PurpleFireball: return UiIcon::FireSpellCast;
		case AbilityId::HexShield: return UiIcon::HexShield;
		case AbilityId::Ashlings: return UiIcon::Ashling;
		case AbilityId::AshlingDive: return UiIcon::Ashling;
		case AbilityId::Chronobreak: return UiIcon::Hourglass;
		default: return UiIcon::Gems;
		}
	}

	UiIcon IconFor(CardId card)
	{
		switch (card)
		{
		case CardId::SplittingEmber: return UiIcon::SplitArrows;
		case CardId::Aftershock: return UiIcon::EarthCrack;
		case CardId::TwinComets: return UiIcon::MeteorImpact;
		case CardId::Ambush: return UiIcon::Teleport;
		case CardId::Unseen: return UiIcon::Eye;
		case CardId::IceShrapnel: return UiIcon::Shard;
		case CardId::Implosion: return UiIcon::MagicSwirl;
		case CardId::Pinball: return UiIcon::ArcingBolt;
		case CardId::Overcharge: return UiIcon::LightningArc;
		case CardId::ThornedMirror: return UiIcon::ThornedArrow;
		case CardId::BlackIce: return UiIcon::Snowflake;
		case CardId::GlassCannon: return UiIcon::SkullCrack;
		case CardId::Echo: return UiIcon::Dodge;
		case CardId::HeavyRobes: return UiIcon::Robe;
		case CardId::ColossusBlade: return UiIcon::SwordSlice;
		case CardId::Riposte: return UiIcon::CheckedShield;
		case CardId::HurledEdge: return UiIcon::CurvyKnife;
		case CardId::Brood: return UiIcon::Ashling;
		case CardId::Stoked: return UiIcon::Heartburn;
		case CardId::Cinderfuse: return UiIcon::FireRing;
		case CardId::Chronobreak:
		case CardId::LongerSilence:
		case CardId::Unburdened:
		case CardId::GlassPrison:
		case CardId::Shatterpoint:
			return UiIcon::Hourglass;
		case CardId::ShatteringFinale: return UiIcon::Shard;
		case CardId::ReturnOrbit: return UiIcon::Cycle;
		case CardId::HarvestMoon: return UiIcon::Eclipse;
		case CardId::RazorGlass: return UiIcon::StrikingArrows;
		case CardId::SeekerBlades: return UiIcon::Crosshair;
		case CardId::ForkedLightning: return UiIcon::LightningArc;
		case CardId::StaticCharge: return UiIcon::Padlock;
		case CardId::DeepWell: return UiIcon::PotionBall;
		case CardId::Quickening: return UiIcon::Cycle;
		case CardId::Siphon: return UiIcon::Vortex;
		case CardId::Brimming: return UiIcon::FizzingFlask;
		case CardId::BloodPact: return UiIcon::BleedingHeart;
		case CardId::LastStand: return UiIcon::BrokenShield;
		case CardId::Vampirism: return UiIcon::HeartDrop;
		case CardId::Kindling: return UiIcon::BurningEmbers;
		case CardId::Brittle: return UiIcon::FrozenBlock;
		case CardId::Conductive: return UiIcon::LightningHelix;
		case CardId::Overload: return UiIcon::PowerLightning;
		case CardId::CrystalWard: return UiIcon::EnergyShield;
		case CardId::Rally: return UiIcon::HeartPlus;
		case CardId::Precise: return UiIcon::OnTarget;
		case CardId::WideSigils: return UiIcon::FireRing;
		case CardId::Epicenter: return UiIcon::Waves;
		case CardId::ResonantGround: return UiIcon::Aura;
		case CardId::SwiftRunes: return UiIcon::Hourglass;
		case CardId::Flow: return UiIcon::Whirlwind;
		case CardId::Rewind: return UiIcon::Stopwatch;
		case CardId::QuickTongue: return UiIcon::Sparkles;
		case CardId::Tempo: return UiIcon::Upgrade;
		case CardId::SnapCast: return UiIcon::HighShot;
		case CardId::ApexOfMagic: return UiIcon::StarSwirl;
		case CardId::BorrowedTime: return UiIcon::Hourglass;
		case CardId::EventHorizon: return UiIcon::Vortex;
		case CardId::MindOverMatter: return UiIcon::PsychicWaves;
		case CardId::BloodMagic: return UiIcon::DrippingBlade;
		case CardId::Refraction: return UiIcon::Prism;
		case CardId::UnstableArcana: return UiIcon::UnstableOrb;
		case CardId::Archmage: return UiIcon::PointyHat;
		case CardId::SpikeBloom: return UiIcon::SplitArrows;
		case CardId::StoneBarrage: return UiIcon::EarthCrack;
		case CardId::Bulwark: return UiIcon::ChessRook;
		case CardId::SpikeShrapnel: return UiIcon::Shard;
		case CardId::Fleet: return UiIcon::Sandal;
		case CardId::Ironhide: return UiIcon::Breastplate;
		case CardId::SecondBreath: return UiIcon::Run;
		case CardId::Nimble: return UiIcon::LeatherBoot;
		case CardId::Wellspring: return UiIcon::Droplets;
		case CardId::Stoneskin: return UiIcon::Greaves;
		case CardId::RecklessHaste: return UiIcon::Sprint;
		case CardId::MeteorShower: return UiIcon::MeteorImpact;
		case CardId::FallingStar: return UiIcon::StarSwirl;
		case CardId::SteeredDescent: return UiIcon::Crosshair;
		case CardId::UmbralBurst: return UiIcon::Dust;
		case CardId::ShadowRecall: return UiIcon::Teleport;
		case CardId::Nightfall: return UiIcon::VoidShard;
		case CardId::IcePrison: return UiIcon::FrozenBlock;
		case CardId::BlackFrost: return UiIcon::Snowflake;
		case CardId::DeepFreeze: return UiIcon::FrozenOrb;
		case CardId::MobileBloom: return UiIcon::Run;
		case CardId::Expulsion: return UiIcon::EchoRipples;
		case CardId::WanderingEye: return UiIcon::Eye;
		case CardId::SilencingGaze: return UiIcon::PsychicWaves;
		case CardId::RavenousGaze: return UiIcon::Vortex;
		case CardId::BallLightning: return UiIcon::UnstableOrb;
		case CardId::FinalJolt: return UiIcon::PowerLightning;
		case CardId::GroundedArc: return UiIcon::ArcingBolt;
		case CardId::Shatterburst: return UiIcon::CutDiamond;
		case CardId::PrismaticRefund: return UiIcon::Prism;
		case CardId::StillMind: return UiIcon::Meditation;
		case CardId::SharedFacets: return UiIcon::Gems;
		case CardId::Impaler: return UiIcon::IceSpear;
		case CardId::ShardVolley: return UiIcon::ArrowCluster;
		case CardId::HeldBreath: return UiIcon::Stopwatch;
		case CardId::LunarPull: return UiIcon::MagicSwirl;
		case CardId::Totality: return UiIcon::Eclipse;
		case CardId::SearingArcs: return UiIcon::Sunbeams;
		case CardId::Blackout: return UiIcon::SkullCrack;
		case CardId::BladeRecall: return UiIcon::Cycle;
		case CardId::BleedingEdge: return UiIcon::DrippingBlade;
		case CardId::GlassHalo: return UiIcon::ObsidianBlades;
		case CardId::RideTheBolt: return UiIcon::LightningHelix;
		case CardId::Supercell: return UiIcon::LightningArc;
		case CardId::QuickStrike: return UiIcon::Sprint;
		case CardId::Detonate: return UiIcon::Fireball;
		case CardId::ClusterCharge: return UiIcon::BurningEmbers;
		case CardId::VioletTrail: return UiIcon::FireSpellCast;
		case CardId::Overheat: return UiIcon::Heartburn;
		case CardId::PerfectBlock: return UiIcon::CheckedShield;
		case CardId::ShieldBash: return UiIcon::AnvilImpact;
		case CardId::Absorption: return UiIcon::PotionBall;
		case CardId::HexDome: return UiIcon::HexShield;
		case CardId::Wildfire: return UiIcon::FireRing;
		case CardId::RapidFire: return UiIcon::HighShot;
		case CardId::NarrowRift: return UiIcon::OnTarget;
		case CardId::GlacialWall: return UiIcon::ChessRook;
		case CardId::ShatterLine: return UiIcon::Shard;
		case CardId::Rimebite: return UiIcon::IceBolt;
		case CardId::GraviticCore: return UiIcon::MagicSwirl;
		case CardId::Collapse: return UiIcon::VoidShard;
		case CardId::LingeringVoid: return UiIcon::Hourglass;
		case CardId::VoidSiphon: return UiIcon::Droplets;
		default: return UiIcon::Upgrade;
		}
	}

	UiIcon IconFor(LootKind loot)
	{
		switch (loot)
		{
		case LootKind::Health: return UiIcon::HeartOrgan;
		case LootKind::Mana: return UiIcon::Drop;
		default: return UiIcon::Gems;
		}
	}

	UiIcon IconFor(StationKind station)
	{
		switch (station)
		{
		case StationKind::WishingVoid: return UiIcon::Coins;
		case StationKind::Chess: return UiIcon::ChessKnight;
		case StationKind::CalderaGate: return UiIcon::MagicPortal;
		case StationKind::Path: return UiIcon::StarSwirl;
		case StationKind::Spellbook: return UiIcon::ScrollUnfurled;
		default: return UiIcon::Chest;
		}
	}

	UiIcon IconFor(Outfit outfit)
	{
		switch (outfit)
		{
		case Outfit::Frostwarden: return UiIcon::Snowflake;
		case Outfit::Voidcaller: return UiIcon::VoidShard;
		default: return UiIcon::Hood;
		}
	}

	UiIcon IconFor(Focus focus)
	{
		switch (focus)
		{
		case Focus::Staff: return UiIcon::WizardStaff;
		case Focus::Hands: return UiIcon::Hand;
		default: return UiIcon::CrystalWand;
		}
	}

	UiIcon IconFor(Aura aura)
	{
		switch (aura)
		{
		case Aura::Ember: return UiIcon::BurningEmbers;
		case Aura::Astral: return UiIcon::StarSwirl;
		case Aura::Frost: return UiIcon::FrozenOrb;
		default: return UiIcon::CrossMark;
		}
	}

	UiIcon IconFor(Headpiece headpiece)
	{
		switch (headpiece)
		{
		case Headpiece::ShatteredCrown: return UiIcon::Crown;
		case Headpiece::FrostCrown: return UiIcon::IceSpear;
		default: return UiIcon::CrossMark;
		}
	}
}
