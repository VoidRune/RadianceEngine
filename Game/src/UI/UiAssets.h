#pragma once
#include "UI/UiTypes.h"
#include "UI/VectorAtlas.h"
#include <GameShared/Content/Brawl.h>
#include <GameShared/Content/Cosmetics.h>
#include <GameShared/Content/Definitions.h>
#include <GameShared/World/Level.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Game
{
	class UiRenderer;

	enum class UiFont : uint8_t
	{
		Body,
		Bold,
		Title,
		Count,
	};

	enum class UiIcon : uint16_t
	{
		CrystalWand,
		WizardStaff,
		Broadsword,
		BattleAxe,
		PlainDagger,
		PocketBow,
		Crossbow,
		PointyHat,
		Hood,
		VisoredHelm,
		Robe,
		LeatherVest,
		Breastplate,
		Sandal,
		LeatherBoot,
		Greaves,
		GemPendant,
		Ring,
		CutDiamond,
		Emerald,
		Gems,
		Sparkles,
		ArcingBolt,
		FrozenOrb,
		SwordSlice,
		AxeSwing,
		CurvyKnife,
		HighShot,
		ArrowFlights,
		Fireball,
		MeteorImpact,
		Snowflake,
		IceSpear,
		LightningArc,
		Teleport,
		Whirlwind,
		EarthCrack,
		StrikingArrows,
		ArrowCluster,
		TargetArrows,
		Healing,
		Dodge,
		HeartPlus,
		Drop,
		Shield,
		SkullCrossedBones,
		Backpack,
		Door,
		Upgrade,
		Biceps,
		Hourglass,
		Sprint,
		Run,
		Padlock,
		Cog,
		CrossedSwords,
		ExitDoor,
		MagicPortal,
		Crown,
		CrossMark,
		CheckMark,
		AnvilImpact,
		Hand,
		MagicSwirl,
		Droplets,
		Waves,
		HeartDrop,
		Crosshair,
		SkullCrack,
		SplitArrows,
		ThornedArrow,
		Aura,
		LifeInTheBalance,
		Stopwatch,
		CheckedShield,
		Laurels,
		ScrollUnfurled,
		HeartOrgan,
		Coins,
		Shard,
		Ingot,
		Dust,
		VoidShard,
		Chest,
		SpearHook,
		Fencer,
		ChessKing,
		ChessQueen,
		ChessRook,
		ChessBishop,
		ChessKnight,
		ChessPawn,
		PotionBall,
		Cycle,
		Vortex,
		FizzingFlask,
		BleedingHeart,
		BrokenShield,
		Heartburn,
		BurningEmbers,
		FireRing,
		FrozenBlock,
		IceBolt,
		LightningHelix,
		PowerLightning,
		EnergyShield,
		HeartBottle,
		OnTarget,
		StarSwirl,
		Sunbeams,
		PsychicWaves,
		DrippingBlade,
		EchoRipples,
		UnstableOrb,
		Meditation,
		Eye,
		FireSpellCast,
		HexShield,
		ObsidianBlades,
		Prism,
		Ashling,
		Eclipse,
		Count,
	};

	enum class UiImage : uint8_t
	{
		GemRare,
		GemLegendary,
		GemMythic,
		Count,
	};

	struct UiImageRegion
	{
		uint32_t Texture = 0;
		glm::vec2 UvMin{ 0.0f };
		glm::vec2 UvMax{ 0.0f };
		bool Valid = false;
	};

	class UiAssets
	{
	public:
		bool Load(UiRenderer& renderer, std::string& error);

		const FontFace& GetFont(UiFont font) const { return m_Atlas.Fonts[size_t(font)]; }
		float GetCapHeight(UiFont font) const { return m_CapHeights[size_t(font)]; }
		const AtlasIcon& GetIcon(UiIcon icon) const { return m_Atlas.Icons[size_t(icon)]; }
		const UiImageRegion& GetImage(UiImage image) const { return m_Images[size_t(image)]; }
		const UiImageRegion* FindArt(CardId card) const { return Art(m_CardArt[size_t(card)]); }
		const UiImageRegion* FindArt(AbilityId ability) const { return Art(m_SpellArt[size_t(ability)]); }
		uint32_t GetAtlasTexture() const { return m_AtlasTexture; }
		float GetDistanceRange() const { return m_Atlas.DistanceRange; }

	private:
		bool LoadImages(UiRenderer& renderer, std::string& error);
		void LoadArt(UiRenderer& renderer);
		const UiImageRegion* Art(int16_t index) const { return index >= 0 ? &m_Art[size_t(index)] : nullptr; }

		VectorAtlas m_Atlas;
		uint32_t m_AtlasTexture = 0;
		std::array<float, size_t(UiFont::Count)> m_CapHeights{};
		std::array<UiImageRegion, size_t(UiImage::Count)> m_Images{};
		std::vector<UiImageRegion> m_Art;
		std::array<int16_t, size_t(CardId::Count)> m_CardArt{};
		std::array<int16_t, size_t(AbilityId::Count)> m_SpellArt{};
	};

	UiIcon IconFor(AbilityId ability);
	UiIcon IconFor(CardId card);
	UiIcon IconFor(LootKind loot);
	UiIcon IconFor(StationKind station);
	UiIcon IconFor(Outfit outfit);
	UiIcon IconFor(Focus focus);
	UiIcon IconFor(Aura aura);
	UiIcon IconFor(Headpiece headpiece);
}
