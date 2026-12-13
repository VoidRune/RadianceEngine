#pragma once
#include "UI/UiAssets.h"
#include "UI/UiTypes.h"
#include <string>
#include <string_view>
#include <vector>

namespace Game
{
	enum class OrbAuraStyle : uint8_t
	{
		None,
		BloodShield,
		CrystalWard,
	};

	struct RectStyle
	{
		UiColor Fill{ 0.0f };
		UiColor FillBottom{ -1.0f };
		float Radius = 0.0f;
		UiColor Border{ 0.0f };
		float BorderWidth = 0.0f;
		float Softness = 0.0f;
		UiColor Glow{ 0.0f };
		float GlowSize = 8.0f;
		float Sweep = 0.0f;
		float Rotation = 0.0f;
		bool Horizontal = false;
		float Chamfer = 0.0f;
		float Flow = 0.0f;
		float Aether = 0.0f;
		float Seed = 0.0f;
		float Additive = 0.0f;
		float Stars = 0.0f;
		float Lit = 0.0f;
	};

	struct TextStyle
	{
		UiFont Font = UiFont::Body;
		float Size = 16.0f;
		UiColor Color{ 1.0f };
		UiColor ColorBottom{ -1.0f };
		float Weight = 0.0f;
		float Outline = 0.0f;
		UiColor OutlineColor{ 0.0f, 0.0f, 0.0f, 0.85f };
		glm::vec2 ShadowOffset{ 0.0f, 1.0f };
		UiColor ShadowColor{ 0.0f };
		float ShadowBlur = 1.0f;
		float Tracking = 0.0f;
		UiColor GlowColor{ 0.0f };
		float GlowBlur = 6.0f;
		float Shimmer = 0.0f;
	};

	struct IconStyle
	{
		UiColor Color{ 1.0f };
		UiColor ColorBottom{ -1.0f };
		float Weight = 0.0f;
		float Outline = 0.0f;
		UiColor OutlineColor{ 0.0f, 0.0f, 0.0f, 0.85f };
		glm::vec2 ShadowOffset{ 0.0f, 1.5f };
		UiColor ShadowColor{ 0.0f };
		float ShadowBlur = 2.0f;
		UiColor GlowColor{ 0.0f };
		float GlowBlur = 5.0f;
	};

	enum SigilLayer : uint32_t
	{
		SigilRings = 1,
		SigilRunes = 2,
		SigilStar = 4,
		SigilCore = 8,
		SigilAll = 15,
	};

	struct SigilStyle
	{
		UiColor Color{ 1.0f };
		UiColor Accent{ -1.0f };
		UiColor Fill{ 0.0f };
		float Speed = 1.0f;
		float Phase = 0.0f;
		float LineWidth = 1.2f;
		float Glow = 0.6f;
		uint32_t Layers = SigilAll;
		uint32_t Points = 7;
		uint32_t Skip = 2;
		float Progress = 1.0f;
		float Additive = 1.0f;
	};

	struct CardStyle
	{
		UiColor Color{ 1.0f };
		uint32_t Rarity = 0;
		float Chamfer = 16.0f;
		float Margin = 56.0f;
		float Hover = 0.0f;
		float Fade = 1.0f;
		float Taken = 0.0f;
		float Reveal = 1.0f;
		float Dissolve = 0.0f;
		glm::vec2 Mouse{ -1e4f };
		float MedallionY = 0.0f;
		float MedallionRadius = 0.0f;
		float Seed = 0.0f;
		uint32_t Theme = 0;
	};

	enum class ArtTier : uint32_t
	{
		None,
		Common,
		Rare,
		Legendary,
		Apex,
		Forbidden,
	};

	enum class ArtMask : uint32_t
	{
		Chamfer,
		Circle,
	};

	struct ArtStyle
	{
		ArtTier Tier = ArtTier::None;
		ArtMask Mask = ArtMask::Chamfer;
		float Chamfer = 8.0f;
		UiColor Tint{ 1.0f };
		UiColor Accent{ 0.0f };
		float Saturation = 1.0f;
		float Brightness = 1.0f;
		float Hover = 0.0f;
		glm::vec2 Mouse{ -1e4f };
		float Seed = 0.0f;
	};

	inline ArtTier ArtTierFor(CardRarity rarity)
	{
		return ArtTier(uint32_t(rarity) + 1u);
	}

	struct TextLine
	{
		std::string_view Text;
		float Width = 0.0f;
	};

	class UiDrawList
	{
	public:
		UiDrawList() = default;
		explicit UiDrawList(const UiAssets& assets) : m_Assets(&assets) {}

		void Reset(float scale);
		void SetHalo(UiColor halo) { m_Halo = halo; }
		void PushClip(const UiRect& rect);
		void PopClip();
		UiRect GetClip() const;

		void Rect(const UiRect& rect, const RectStyle& style);
		void Shadow(const UiRect& rect, float radius, float blur, UiColor color, glm::vec2 offset = { 0.0f, 4.0f });
		void Circle(glm::vec2 center, float radius, UiColor fill, UiColor border = UiColor(0.0f), float borderWidth = 0.0f);
		void Line(glm::vec2 from, glm::vec2 to, float width, UiColor color);
		void Triangle(glm::vec2 center, glm::vec2 size, float rotation, UiColor color, UiColor border = UiColor(0.0f), float borderWidth = 0.0f);
		void Orb(glm::vec2 center, float radius, float fill, UiColor light, UiColor deep, UiColor glass, UiColor highlight, float phase, float wave = 0.035f);
		void OrbAura(glm::vec2 center, float radius, OrbAuraStyle style, float amount, UiColor light, UiColor deep, float phase = 0.0f);
		void Sigil(glm::vec2 center, float radius, const SigilStyle& style);
		void Veil(const UiRect& rect, float appear);
		void Primitive(const UiPrimitive& primitive) { m_Primitives.push_back(primitive); }
		void Card(const UiRect& rect, const CardStyle& style);
		void Diamond(glm::vec2 center, float size, UiColor fill, UiColor border = UiColor(0.0f), float borderWidth = 0.0f);
		void Icon(UiIcon icon, const UiRect& rect, const IconStyle& style);
		void Image(UiImage image, const UiRect& rect, UiColor tint = UiColor(1.0f), float saturation = 1.0f, float radius = 0.0f);
		bool Art(const UiImageRegion* art, const UiRect& rect, const ArtStyle& style);
		bool Art(CardId card, const UiRect& rect, const ArtStyle& style) { return Art(m_Assets->FindArt(card), rect, style); }
		bool Art(AbilityId ability, const UiRect& rect, const ArtStyle& style) { return Art(m_Assets->FindArt(ability), rect, style); }

		glm::vec2 Text(glm::vec2 topLeft, std::string_view text, const TextStyle& style);
		void TextAligned(const UiRect& rect, std::string_view text, const TextStyle& style, glm::vec2 align = { 0.5f, 0.5f });
		float TextWrapped(const UiRect& rect, std::string_view text, const TextStyle& style, float align = 0.0f, float lineSpacing = 1.0f);
		void TextFit(const UiRect& rect, std::string_view text, const TextStyle& style, glm::vec2 align = { 0.0f, 0.5f });

		float MeasureWidth(std::string_view text, const TextStyle& style) const;
		float LineHeight(const TextStyle& style) const;
		float CapHeight(const TextStyle& style) const;
		std::vector<TextLine> WrapText(std::string_view text, const TextStyle& style, float width) const;
		std::string Ellipsize(std::string_view text, const TextStyle& style, float width) const;

		const std::vector<UiPrimitive>& GetPrimitives() const { return m_Primitives; }
		const UiAssets& GetAssets() const { return *m_Assets; }

	private:
		UiPrimitive& Add(UiMode mode, glm::vec2 center, glm::vec2 halfSize);
		void Glyphs(glm::vec2 pen, std::string_view text, const TextStyle& style, UiColor top, UiColor bottom, glm::vec2 offset, float outline, float softness, bool additive = false);
		float Snap(float value) const;

		const UiAssets* m_Assets = nullptr;
		std::vector<UiPrimitive> m_Primitives;
		std::vector<UiRect> m_Clips;
		float m_Scale = 1.0f;
		UiColor m_Halo{ 0.0f };
	};

	uint32_t DecodeUtf8(std::string_view text, size_t& index);
}
