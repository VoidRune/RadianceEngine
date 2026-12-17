#include "BotBrain.h"
#include "GameShared/Simulation/Combat.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/Simulation/World.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <unordered_map>

namespace Game
{
	namespace
	{
		constexpr float GridStep = 0.5f;
		constexpr float NeverLava = 1e9f;
		constexpr float AlwaysLava = -1e9f;
		constexpr int32_t LavaSample = -2;
		constexpr int32_t SolidSample = -1;
		constexpr int32_t ForgeSample = -3;
		constexpr float MetalHorizon = 2.2f;
		constexpr float FieldInterval = 0.1f;
		constexpr float FieldLimit = 12.0f;
		constexpr float LandingDrag = 0.92f;
		constexpr float ChainReach = 5.5f;
		constexpr uint32_t VelocityTicks = 6;
		constexpr float EscapeClearance = 1.1f;
		constexpr float WanderSeconds = 3.0f;
		constexpr float PathInterval = 0.3f;
		constexpr float PathUnreached = 1e9f;
		constexpr float PathFooting = 0.05f;
		constexpr float StormPathCost = 1.5f;
		constexpr float QuietGrace = 2.5f;
		constexpr float QuietRamp = 5.0f;
		constexpr float DuelPress = 0.35f;
		constexpr float RefugeFooting = 0.9f;
		constexpr float ComboOffset = 1.0f;
		constexpr float ComboLate = 0.3f;
		constexpr float SwordComboWorth = 1.8f;
		constexpr float BoltComboWorth = 1.6f;
		constexpr float ComboMinChance = 0.3f;
		constexpr float SwordFooting = 0.6f;
		constexpr float BotDiveReach = 6.0f;
		constexpr float BotDiveRest = 2.7f;
		constexpr float AshlingCastWorth = 0.5f;
		constexpr float AshlingCastReach = 7.5f;
		constexpr float HarmScale = 30.0f;
		constexpr float FinishBonus = 0.35f;
		constexpr float ManaPrice = 0.2f;
		constexpr float BotOvercastReserve = 25.0f;
		constexpr float OvercastWeight = 1.5f;
		constexpr float WaryHealth = 0.35f;
		constexpr int32_t DodgeDamage = 10;

		float ChronoPace(const ChronoStatus& chrono, uint32_t owner, uint32_t self)
		{
			if (!chrono.Active())
				return 1.0f;
			const float own = chrono.ScaleFor(self);
			return own > 0.0f ? chrono.ShotScale(owner) / own : 0.0f;
		}

		constexpr float RollClearance = 0.3f;
		constexpr float RollTurns[] = { 0.4f, -0.4f, 0.8f, -0.8f };
		constexpr float BlinkReach = 3.5f;
		constexpr float BraceLinger = 0.25f;
		constexpr float BraceBlast = 15.0f;
		constexpr float BraceSlack = 4.0f;
		constexpr float BraceMargin = 0.6f;
		constexpr float BloodHealth = 0.7f;
		constexpr float BloodPrice = 0.15f;
		constexpr float BloodMagicFloor = 0.3f;
		constexpr float BloodMagicStrain = 2.0f;
		constexpr float BloodMagicThirst = 0.6f;
		constexpr float WeaveRepeat = 0.5f;
		constexpr float WeaveEager = 0.08f;
		constexpr float StrikeHorizon = BoltWarning + 0.2f;
		constexpr float StrikeLead = 0.4f;
		constexpr float StrikeMargin = 0.45f;
		constexpr float RingLook = 2.0f;
		constexpr float RingMargin = 1.2f;
		constexpr float NovaFollow = 0.8f;
		constexpr float NovaEruptLook = 0.1f;
		constexpr float NovaEruptLead = 0.35f;
		constexpr float NovaLastCall = 0.25f;

		struct SkillParams
		{
			float Reaction = 0.24f;
			float AimNoise = 0.06f;
			float ThinkInterval = 0.12f;
			float DodgeChance = 0.65f;
			float Eagerness = 1.0f;
			float Recovery = 0.7f;
			float Caution = 1.0f;
			float Combo = 0.5f;
			float Reserve = 1.0f;
		};

		constexpr SkillParams SkillTable[] = {
			{ 0.38f, 0.13f, 0.2f, 0.3f, 0.8f, 0.35f, 0.5f, 0.0f, 0.0f },
			{ 0.24f, 0.065f, 0.12f, 0.65f, 1.0f, 0.7f, 0.8f, 0.5f, 0.5f },
			{ 0.12f, 0.025f, 0.08f, 0.95f, 1.0f, 0.95f, 1.0f, 0.9f, 1.0f },
		};
		static_assert(std::size(SkillTable) == size_t(BotSkill::Count));

		const SkillParams& ParamsOf(BotSkill skill)
		{
			return SkillTable[size_t(skill) < std::size(SkillTable) ? size_t(skill) : 1];
		}

		constexpr BrawlSpells BalancedSets[] = {
			{ AbilityId::ArcLightning, AbilityId::Comet, AbilityId::GlacialNova },
			{ AbilityId::FrostSpear, AbilityId::GlacialNova, AbilityId::Warp },
			{ AbilityId::ArcLightning, AbilityId::Comet, AbilityId::DiamondWard },
			{ AbilityId::GlacialNova, AbilityId::GravityWell, AbilityId::Warp },
			{ AbilityId::Eclipse, AbilityId::StormStrike, AbilityId::Warp },
			{ AbilityId::ObsidianBlades, AbilityId::Comet, AbilityId::DiamondWard },
			{ AbilityId::EarthSpike, AbilityId::Comet, AbilityId::Warp },
			{ AbilityId::PurpleFireball, AbilityId::GlacialNova, AbilityId::Warp },
			{ AbilityId::HexShield, AbilityId::FrostSpear, AbilityId::Warp },
			{ AbilityId::Ashlings, AbilityId::ArcLightning, AbilityId::Comet },
		};
		constexpr BrawlSpells BruiserSets[] = {
			{ AbilityId::ObsidianBlades, AbilityId::GlacialNova, AbilityId::Warp },
			{ AbilityId::EarthSpike, AbilityId::GlacialNova, AbilityId::DiamondWard },
			{ AbilityId::ArcLightning, AbilityId::ObsidianBlades, AbilityId::Warp },
			{ AbilityId::Eclipse, AbilityId::EarthSpike, AbilityId::GlacialNova },
			{ AbilityId::ObsidianBlades, AbilityId::Eclipse, AbilityId::Warp },
			{ AbilityId::EarthSpike, AbilityId::GlacialNova, AbilityId::Warp },
			{ AbilityId::PurpleFireball, AbilityId::ObsidianBlades, AbilityId::GlacialNova },
			{ AbilityId::HexShield, AbilityId::ObsidianBlades, AbilityId::GlacialNova },
		};
		constexpr BrawlSpells SniperSets[] = {
			{ AbilityId::FrostSpear, AbilityId::Comet, AbilityId::Warp },
			{ AbilityId::ArcLightning, AbilityId::Comet, AbilityId::Warp },
			{ AbilityId::FrostSpear, AbilityId::ArcLightning, AbilityId::DiamondWard },
			{ AbilityId::StormStrike, AbilityId::Comet, AbilityId::Warp },
			{ AbilityId::Eclipse, AbilityId::ArcLightning, AbilityId::Warp },
			{ AbilityId::PurpleFireball, AbilityId::StormStrike, AbilityId::DiamondWard },
			{ AbilityId::HexShield, AbilityId::ArcLightning, AbilityId::Comet },
		};
		constexpr BrawlSpells TricksterSets[] = {
			{ AbilityId::StormStrike, AbilityId::GravityWell, AbilityId::Warp },
			{ AbilityId::GravityWell, AbilityId::Comet, AbilityId::DiamondWard },
			{ AbilityId::GravityWell, AbilityId::FrostSpear, AbilityId::Eclipse },
			{ AbilityId::FrostSpear, AbilityId::Eclipse, AbilityId::Warp },
			{ AbilityId::ObsidianBlades, AbilityId::GravityWell, AbilityId::Eclipse },
			{ AbilityId::Ashlings, AbilityId::GravityWell, AbilityId::Warp },
		};

		constexpr const char* BotNames[] = {
			"Ashwyn", "Brimble", "Cinder", "Dusk", "Fenwick", "Gale", "Hollis", "Ivy", "Jinx", "Kestrel", "Lumen", "Morrow",
			"Nyx", "Oriel", "Pyra", "Quill", "Rook", "Sable", "Thistle", "Umber", "Vesper", "Wren", "Yarrow", "Zephyr",
		};

		float Threshold(AbilityId spell)
		{
			switch (spell)
			{
			case AbilityId::EmberBolt:
			case AbilityId::FrostRift:
			case AbilityId::DarkBolt:
				return 0.05f;
			case AbilityId::FrostSpear:
				return 0.09f;
			case AbilityId::ArcLightning:
				return 0.1f;
			case AbilityId::GlacialNova:
				return 0.16f;
			case AbilityId::Comet:
				return 0.13f;
			case AbilityId::GravityWell:
				return 0.22f;
			case AbilityId::CrystalSword:
				return 0.06f;
			case AbilityId::Eclipse:
				return 0.14f;
			case AbilityId::ObsidianBlades:
				return 0.1f;
			case AbilityId::StormStrike:
				return 0.12f;
			case AbilityId::EarthSpike:
			case AbilityId::PurpleFireball:
				return 0.13f;
			case AbilityId::Ashlings:
				return 0.12f;
			default:
				return 1e9f;
			}
		}

		float StyleWeight(BotStyle style, AbilityId spell)
		{
			switch (style)
			{
			case BotStyle::Bruiser:
				return spell == AbilityId::GlacialNova || spell == AbilityId::CrystalSword || spell == AbilityId::ObsidianBlades ? 1.35f : IsBasic(spell) ? 0.9f : 1.0f;
			case BotStyle::Sniper:
				return spell == AbilityId::FrostSpear || spell == AbilityId::ArcLightning || spell == AbilityId::Comet || spell == AbilityId::StormStrike ? 1.2f : IsBasic(spell) ? 1.1f : 1.0f;
			case BotStyle::Trickster:
				return spell == AbilityId::GravityWell ? 1.4f : spell == AbilityId::Eclipse ? 1.15f : 1.0f;
			default:
				return 1.0f;
			}
		}

		void Chamfer(std::vector<float>& field, int32_t width, int32_t height)
		{
			constexpr float Diagonal = 1.41421356f;
			const auto at = [&](int32_t x, int32_t y) -> float& { return field[size_t(y) * size_t(width) + size_t(x)]; };
			for (int32_t y = 0; y < height; y++)
				for (int32_t x = 0; x < width; x++)
				{
					float& value = at(x, y);
					if (x > 0)
						value = std::min(value, at(x - 1, y) + 1.0f);
					if (y > 0)
					{
						value = std::min(value, at(x, y - 1) + 1.0f);
						if (x > 0)
							value = std::min(value, at(x - 1, y - 1) + Diagonal);
						if (x + 1 < width)
							value = std::min(value, at(x + 1, y - 1) + Diagonal);
					}
				}
			for (int32_t y = height - 1; y >= 0; y--)
				for (int32_t x = width - 1; x >= 0; x--)
				{
					float& value = at(x, y);
					if (x + 1 < width)
						value = std::min(value, at(x + 1, y) + 1.0f);
					if (y + 1 < height)
					{
						value = std::min(value, at(x, y + 1) + 1.0f);
						if (x + 1 < width)
							value = std::min(value, at(x + 1, y + 1) + Diagonal);
						if (x > 0)
							value = std::min(value, at(x - 1, y + 1) + Diagonal);
					}
				}
		}

		float Mobility(const PlayerController& controller)
		{
			const PlayerState& state = controller.State;
			if (state.IsStunned() || state.IsFalling())
				return 0.1f;
			float mobility = 1.0f;
			if (state.CastSlot >= 0)
				mobility *= std::max(controller.Traits.Skills[size_t(state.CastSlot)].MoveScale, 0.15f);
			if (state.Chill > 0.0f)
				mobility *= 0.75f;
			else if (state.Rime > 0.0f)
				mobility *= 0.85f;
			if (LengthSquared(state.Push) > PushControlSpeed * PushControlSpeed * 0.45f)
				mobility *= 0.35f;
			return std::clamp(mobility, 0.05f, 1.0f);
		}
	}

	BrawlSpells PickBotSpells(BotStyle style, Random& random, bool uniform)
	{
		BrawlSpells spells = DefaultBrawlSpells;
		if (uniform)
		{
			std::array<AbilityId, std::size(BrawlSpellPool)> pool{};
			std::copy(std::begin(BrawlSpellPool), std::end(BrawlSpellPool), pool.begin());
			for (size_t i = pool.size(); i > 1; i--)
				std::swap(pool[i - 1], pool[random.Below(uint32_t(i))]);
			std::copy(pool.begin(), pool.begin() + BrawlSlots, spells.begin());
			return spells;
		}
		switch (style)
		{
		case BotStyle::Bruiser:
			spells = BruiserSets[random.Below(uint32_t(std::size(BruiserSets)))];
			break;
		case BotStyle::Sniper:
			spells = SniperSets[random.Below(uint32_t(std::size(SniperSets)))];
			break;
		case BotStyle::Trickster:
			spells = TricksterSets[random.Below(uint32_t(std::size(TricksterSets)))];
			break;
		default:
			spells = BalancedSets[random.Below(uint32_t(std::size(BalancedSets)))];
			break;
		}
		if (random.Float() < 0.25f)
		{
			const AbilityId swap = BrawlSpellPool[random.Below(uint32_t(std::size(BrawlSpellPool)))];
			if (std::find(spells.begin(), spells.end(), swap) == spells.end())
				spells[random.Below(BrawlSlots)] = swap;
		}
		return spells;
	}

	AbilityId PickBotBasic(BotStyle style, Random& random, bool uniform)
	{
		static_assert(std::size(BasicSpells) == 4);
		const auto pick = [&](const std::array<float, 4>& odds)
		{
			float roll = random.Float() * (odds[0] + odds[1] + odds[2] + odds[3]);
			for (size_t i = 0; i + 1 < odds.size(); i++)
				if (roll -= odds[i]; roll < 0.0f)
					return BasicSpells[i];
			return BasicSpells[odds.size() - 1];
		};
		if (uniform)
			return pick({ 1.0f, 1.0f, 1.0f, 1.0f });
		switch (style)
		{
		case BotStyle::Bruiser:
			return pick({ 0.15f, 0.7f, 0.15f, 0.0f });
		case BotStyle::Sniper:
			return pick({ 0.3f, 0.0f, 0.3f, 0.4f });
		case BotStyle::Trickster:
			return pick({ 0.25f, 0.15f, 0.3f, 0.3f });
		default:
			return pick({ 0.4f, 0.15f, 0.25f, 0.2f });
		}
	}

	uint32_t PickBotCard(const BrawlLoadout& loadout, BotStyle style, Random& random)
	{
		const TagMask owned = CardTags(loadout.Cards);
		const TagMask liked = style == BotStyle::Bruiser ? TagBlood | TagFire : style == BotStyle::Sniper ? TagStorm | TagFrost : style == BotStyle::Trickster ? TagMana | TagGuard : TagMask(0);
		uint32_t best = 0;
		float bestScore = -1e9f;
		for (uint32_t i = 0; i < CardChoices; i++)
		{
			const CardId id = loadout.Offer[i];
			if (id == CardId::Count)
				continue;
			const CardDef& card = GetCard(id);
			float score = card.Rarity == CardRarity::Forbidden ? 3.5f : card.Rarity == CardRarity::Apex ? 3.0f : card.Rarity == CardRarity::Legendary ? 0.45f : card.Rarity == CardRarity::Rare ? 0.25f : 0.0f;
			if (card.Kind == CardKind::Upgrade)
				score += 0.6f + (IsBasic(card.Spell) ? 0.25f : 0.0f);
			else
				switch (id)
				{
				case CardId::GlassCannon:
					score += style == BotStyle::Bruiser ? 0.5f : 0.1f;
					break;
				case CardId::HeavyRobes:
					score += style == BotStyle::Sniper ? 0.4f : 0.2f;
					break;
				case CardId::Overload:
				case CardId::Conductive:
					score += 0.55f;
					break;
				case CardId::DeepWell:
				case CardId::Quickening:
				case CardId::Siphon:
				case CardId::Brimming:
				case CardId::Kindling:
				case CardId::Brittle:
				case CardId::WideSigils:
				case CardId::SwiftRunes:
				case CardId::QuickTongue:
				case CardId::Precise:
					score += 0.4f;
					break;
				case CardId::Vampirism:
				case CardId::CrystalWard:
				case CardId::Rally:
				case CardId::ResonantGround:
				case CardId::Rewind:
					score += 0.5f;
					break;
				case CardId::BloodPact:
				case CardId::LastStand:
				case CardId::Epicenter:
				case CardId::Flow:
				case CardId::Tempo:
				case CardId::SnapCast:
				case CardId::Wellspring:
				case CardId::Nimble:
					score += 0.3f;
					break;
				case CardId::Fleet:
				case CardId::SecondBreath:
					score += style == BotStyle::Sniper || style == BotStyle::Trickster ? 0.4f : 0.25f;
					break;
				case CardId::Ironhide:
				case CardId::Stoneskin:
					score += style == BotStyle::Bruiser ? 0.4f : 0.3f;
					break;
				case CardId::RecklessHaste:
					score += style == BotStyle::Bruiser ? 0.45f : 0.3f;
					break;
				default:
					score += 0.2f;
					break;
				}
			score += (card.Tags & owned) != 0 ? 0.25f : 0.0f;
			score += (card.Tags & liked) != 0 ? 0.15f : 0.0f;
			score += random.Float() * 0.5f;
			if (score > bestScore)
			{
				bestScore = score;
				best = i;
			}
		}
		return best;
	}

	const char* PickBotName(uint32_t index)
	{
		return BotNames[index % std::size(BotNames)];
	}

	void BotArena::Update(World& world)
	{
		const TileMap& map = world.GetMap();
		const int32_t width = int32_t(std::ceil(float(map.GetWidth()) / GridStep));
		const int32_t height = int32_t(std::ceil(float(map.GetHeight()) / GridStep));
		if (m_SampleCell.empty() || m_LevelSeed != world.GetSettings().Seed || m_LevelKind != world.GetLevel().Kind || width != m_Width || height != m_Height)
		{
			m_Width = width;
			m_Height = height;
			m_LevelSeed = world.GetSettings().Seed;
			m_LevelKind = world.GetLevel().Kind;
			BuildCells(world);
			m_PlanSeed = 0;
		}
		const BrawlStatus& brawl = world.GetMatch().GetBrawl();
		if (brawl.Plan.Seed != m_PlanSeed || brawl.Plan.Center != m_PlanCenter || brawl.Plan.StartRadius != m_PlanRadius || brawl.Plan.CraterCount != m_Craters)
		{
			m_PlanSeed = brawl.Plan.Seed;
			m_PlanCenter = brawl.Plan.Center;
			m_PlanRadius = brawl.Plan.StartRadius;
			m_Craters = brawl.Plan.CraterCount;
			PlanCollapse(world);
			m_FieldClock = -1e9f;
		}
		m_Clock = brawl.Phase == BrawlPhase::Fight || brawl.Phase == BrawlPhase::Over ? std::max(brawl.Clock, 0.0f) : 0.0f;
		if (std::abs(m_Clock - m_FieldClock) >= FieldInterval)
		{
			RefreshClearance(world);
			m_FieldClock = m_Clock;
		}
		RefreshPaths(world);
	}

	void BotArena::BuildCells(const World& world)
	{
		const TileMap& map = world.GetMap();
		const Plateau& peak = world.GetLevel().Peak;
		m_SampleCell.assign(size_t(m_Width) * size_t(m_Height), SolidSample);
		m_Slide.assign(m_SampleCell.size(), 1.0f);
		for (int32_t y = 0; y < m_Height; y++)
			for (int32_t x = 0; x < m_Width; x++)
			{
				const Vec2 sample((float(x) + 0.5f) * GridStep, (float(y) + 0.5f) * GridStep);
				const CellCoord cell = CellAt(sample);
				int32_t& code = m_SampleCell[size_t(Index(x, y))];
				const TerrainId terrain = map.GetTerrain(cell.X, cell.Y);
				if (!peak.IsEmpty())
				{
					const int32_t tileX = std::clamp(int32_t(sample.x), 0, map.GetWidth() - 1);
					const int32_t tileY = std::clamp(int32_t(sample.y), 0, map.GetHeight() - 1);
					code = peak.RimDistance(sample) < 0.0f ? LavaSample : !map.IsWalkable(tileX, tileY) ? SolidSample : tileY * map.GetWidth() + tileX;
				}
				else if (UsesForge(world.GetLevel()))
					code = OnForgePlate(sample) ? ForgeSample : LavaSample;
				else if (IsBrawlHazard(terrain))
					code = LavaSample;
				else if (IsBrawlFloor(terrain))
					code = cell.Y * map.GetWidth() + cell.X;
				else
					code = world.GetLevel().Skyborne || IsBrawlHazard(map.GetTerrain(int32_t(std::floor(sample.x)), int32_t(std::floor(sample.y)))) ? LavaSample : SolidSample;
				m_Slide[size_t(Index(x, y))] = 1.0f / SurfaceFriction(world.GetLevel(), sample);
			}
		m_Collapse.assign(m_SampleCell.size(), NeverLava);
		m_Clearance.assign(m_SampleCell.size(), FieldLimit);
		m_Footing.assign(m_SampleCell.size(), FieldLimit);
		m_Walkable.assign(m_SampleCell.size(), 0);
		for (int32_t y = 0; y < m_Height; y++)
			for (int32_t x = 0; x < m_Width; x++)
				m_Walkable[size_t(Index(x, y))] = map.IsWalkableAt(Vec2((float(x) + 0.5f) * GridStep, (float(y) + 0.5f) * GridStep)) ? 1 : 0;
		for (std::vector<float>& path : m_Paths)
			path.clear();
	}

	void BotArena::PlanCollapse(const World& world)
	{
		const TileMap& map = world.GetMap();
		const CollapsePlan& plan = world.GetMatch().GetBrawl().Plan;
		m_CellTime.assign(size_t(map.GetWidth()) * size_t(map.GetHeight()), NeverLava);
		for (int32_t y = 0; y < map.GetHeight(); y++)
			for (int32_t x = 0; x < map.GetWidth(); x++)
				if (IsBrawlFloor(map.GetTerrain(x, y)))
					m_CellTime[size_t(y) * size_t(map.GetWidth()) + size_t(x)] = TileCollapseTime(plan, x, y);
		for (size_t i = 0; i < m_SampleCell.size(); i++)
		{
			const int32_t code = m_SampleCell[i];
			if (code == ForgeSample)
			{
				const Vec2 sample((float(i % size_t(m_Width)) + 0.5f) * GridStep, (float(i / size_t(m_Width)) + 0.5f) * GridStep);
				m_Collapse[i] = PositionCollapseTime(world.GetLevel(), plan, sample);
				continue;
			}
			m_Collapse[i] = code >= 0 ? m_CellTime[size_t(code)] : code == LavaSample ? AlwaysLava : NeverLava;
		}
		if (const Rotunda& hall = world.GetLevel().Hall; !hall.IsEmpty())
			for (int32_t y = 0; y < m_Height; y++)
				for (int32_t x = 0; x < m_Width; x++)
				{
					const Vec2 sample((float(x) + 0.5f) * GridStep, (float(y) + 0.5f) * GridStep);
					m_Collapse[size_t(Index(x, y))] = hall.Outline.RimDistance(sample) >= 0.0f ? NeverLava : AlwaysLava;
				}
	}

	void BotArena::RefreshClearance(const World& world)
	{
		const float horizon = m_Clock + CollapseWarning;
		const CollapsePlan& plan = world.GetMatch().GetBrawl().Plan;
		m_Strike.assign(m_Collapse.size(), NeverLava);
		m_Storm.assign(m_Collapse.size(), 0);
		if ((plan.Shape == BrawlShape::Peak || plan.Shape == BrawlShape::Ruins || plan.Shape == BrawlShape::Caldera) && world.GetMatch().GetBrawl().Phase == BrawlPhase::Fight)
		{
			for (const LightningBolt& bolt : BoltsOf(plan))
			{
				if (bolt.Time <= m_Clock || bolt.Time > m_Clock + StrikeHorizon)
					continue;
				const float reach = BoltRadius + StrikeMargin;
				for (int32_t y = std::max(int32_t((bolt.Center.y - reach) / GridStep), 0); y <= std::min(int32_t((bolt.Center.y + reach) / GridStep), m_Height - 1); y++)
					for (int32_t x = std::max(int32_t((bolt.Center.x - reach) / GridStep), 0); x <= std::min(int32_t((bolt.Center.x + reach) / GridStep), m_Width - 1); x++)
						if (const size_t i = size_t(Index(x, y)); LengthSquared(Vec2((float(x) + 0.5f) * GridStep, (float(y) + 0.5f) * GridStep) - bolt.Center) <= reach * reach)
							m_Strike[i] = std::min(m_Strike[i], bolt.Time);
			}
			if (plan.Shape == BrawlShape::Caldera)
				for (size_t i = 0; i < m_SampleCell.size(); i++)
				{
					if (m_SampleCell[i] != ForgeSample)
						continue;
					const Vec2 local = ForgeLocal(Vec2((float(i % size_t(m_Width)) + 0.5f) * GridStep, (float(i / size_t(m_Width)) + 0.5f) * GridStep));
					if (TrenchDistance(local) < StrikeMargin && !OnBridge(local))
						m_Strike[i] = std::min(m_Strike[i], NextMetalTime(local, m_Clock, MetalHorizon));
				}
			if (const StormRing ring = RingAt(plan, m_Clock + RingLook); ring.Active)
				for (int32_t y = 0; y < m_Height; y++)
					for (int32_t x = 0; x < m_Width; x++)
						m_Storm[size_t(Index(x, y))] = ring.Outside(Vec2((float(x) + 0.5f) * GridStep, (float(y) + 0.5f) * GridStep)) ? 1 : 0;
		}
		m_ToDanger.resize(m_Collapse.size());
		m_ToSafety.resize(m_Collapse.size());
		for (size_t i = 0; i < m_Collapse.size(); i++)
		{
			const bool danger = m_Collapse[i] <= horizon || m_Strike[i] < NeverLava || m_Storm[i] != 0;
			m_ToDanger[i] = danger ? 0.0f : FieldLimit / GridStep;
			m_ToSafety[i] = danger ? FieldLimit / GridStep : 0.0f;
		}
		Chamfer(m_ToDanger, m_Width, m_Height);
		Chamfer(m_ToSafety, m_Width, m_Height);
		for (size_t i = 0; i < m_Collapse.size(); i++)
			m_Clearance[i] = m_ToDanger[i] > 0.0f ? (m_ToDanger[i] - 0.5f) * GridStep : -(m_ToSafety[i] - 0.5f) * GridStep;
		for (size_t i = 0; i < m_Collapse.size(); i++)
		{
			const bool fatal = m_Collapse[i] <= horizon;
			m_ToDanger[i] = fatal ? 0.0f : FieldLimit / GridStep;
			m_ToSafety[i] = fatal ? FieldLimit / GridStep : 0.0f;
		}
		Chamfer(m_ToDanger, m_Width, m_Height);
		Chamfer(m_ToSafety, m_Width, m_Height);
		m_Footing.resize(m_Collapse.size());
		for (size_t i = 0; i < m_Collapse.size(); i++)
			m_Footing[i] = m_ToDanger[i] > 0.0f ? (m_ToDanger[i] - 0.5f) * GridStep : -(m_ToSafety[i] - 0.5f) * GridStep;
	}

	void BotArena::RefreshPaths(World& world)
	{
		const bool fight = world.GetMatch().GetBrawl().Phase == BrawlPhase::Fight;
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.PlayerId >= MaxPlayers)
				return;
			std::vector<float>& field = m_Paths[controller.PlayerId];
			const Transform* place = world.GetEntities().TryGet<Transform>(entity);
			if (!fight || !place || !controller.State.Alive || controller.State.IsFalling())
			{
				field.clear();
				return;
			}
			if (!field.empty() && std::abs(m_Clock - m_PathClock[controller.PlayerId]) < PathInterval)
				return;
			m_PathClock[controller.PlayerId] = m_Clock;
			FloodPath(place->Position, field);
		});
	}

	void BotArena::FloodPath(Vec2 source, std::vector<float>& field)
	{
		constexpr float Diagonal = 1.41421356f;
		constexpr int32_t Steps[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 } };
		field.assign(m_Footing.size(), PathUnreached);
		const int32_t sx = std::clamp(int32_t(source.x / GridStep), 0, m_Width - 1);
		const int32_t sy = std::clamp(int32_t(source.y / GridStep), 0, m_Height - 1);
		const auto later = [](const std::pair<float, int32_t>& a, const std::pair<float, int32_t>& b) { return a.first > b.first; };
		m_Open.clear();
		field[size_t(Index(sx, sy))] = 0.0f;
		m_Open.push_back({ 0.0f, Index(sx, sy) });
		while (!m_Open.empty())
		{
			std::pop_heap(m_Open.begin(), m_Open.end(), later);
			const auto [distance, cell] = m_Open.back();
			m_Open.pop_back();
			if (distance > field[size_t(cell)])
				continue;
			const int32_t x = cell % m_Width;
			const int32_t y = cell / m_Width;
			for (uint32_t k = 0; k < 8; k++)
			{
				const int32_t nx = x + Steps[k][0];
				const int32_t ny = y + Steps[k][1];
				if (nx < 0 || ny < 0 || nx >= m_Width || ny >= m_Height)
					continue;
				const size_t next = size_t(Index(nx, ny));
				if (!m_Walkable[next] || m_Footing[next] < PathFooting)
					continue;
				const float step = (k < 4 ? 1.0f : Diagonal) * GridStep * (m_Storm[next] != 0 ? StormPathCost : 1.0f);
				if (distance + step < field[next])
				{
					field[next] = distance + step;
					m_Open.push_back({ distance + step, int32_t(next) });
					std::push_heap(m_Open.begin(), m_Open.end(), later);
				}
			}
		}
	}

	float BotArena::Sample(const std::vector<float>& field, Vec2 position) const
	{
		if (field.empty())
			return FieldLimit;
		const float fx = position.x / GridStep - 0.5f;
		const float fy = position.y / GridStep - 0.5f;
		const int32_t x = int32_t(std::floor(fx));
		const int32_t y = int32_t(std::floor(fy));
		if (x < 0 || y < 0 || x + 1 >= m_Width || y + 1 >= m_Height)
			return -FieldLimit;
		const float u = fx - float(x);
		const float v = fy - float(y);
		const float bottom = std::lerp(field[size_t(Index(x, y))], field[size_t(Index(x + 1, y))], u);
		const float top = std::lerp(field[size_t(Index(x, y + 1))], field[size_t(Index(x + 1, y + 1))], u);
		return std::lerp(bottom, top, v);
	}

	float BotArena::Clearance(Vec2 position) const
	{
		return Sample(m_Clearance, position);
	}

	float BotArena::Footing(Vec2 position) const
	{
		return Sample(m_Footing, position);
	}

	float BotArena::PathDistance(uint32_t playerId, Vec2 position) const
	{
		if (playerId >= MaxPlayers || m_Paths[playerId].empty())
			return -1.0f;
		const int32_t x = int32_t(position.x / GridStep);
		const int32_t y = int32_t(position.y / GridStep);
		if (x < 0 || y < 0 || x >= m_Width || y >= m_Height)
			return -1.0f;
		const float distance = m_Paths[playerId][size_t(Index(x, y))];
		return distance < PathUnreached ? distance : -1.0f;
	}

	float BotArena::Slide(Vec2 position) const
	{
		const int32_t x = int32_t(std::floor(position.x / GridStep));
		const int32_t y = int32_t(std::floor(position.y / GridStep));
		if (m_Slide.empty() || x < 0 || y < 0 || x >= m_Width || y >= m_Height)
			return 1.0f;
		return m_Slide[size_t(Index(x, y))];
	}

	float BotArena::CollapseIn(Vec2 position) const
	{
		const int32_t x = int32_t(std::floor(position.x / GridStep));
		const int32_t y = int32_t(std::floor(position.y / GridStep));
		if (m_Collapse.empty() || x < 0 || y < 0 || x >= m_Width || y >= m_Height)
			return AlwaysLava;
		const float strike = size_t(Index(x, y)) < m_Strike.size() && m_Strike[size_t(Index(x, y))] < NeverLava ? m_Strike[size_t(Index(x, y))] - m_Clock - StrikeLead : NeverLava;
		return std::min(m_Collapse[size_t(Index(x, y))] - m_Clock, strike);
	}

	BotBrain::BotBrain(uint32_t playerId, const BotProfile& profile)
		: m_PlayerId(playerId), m_Profile(profile), m_Random(uint64_t(profile.Seed) * 0x9E3779B97F4A7C15ULL + playerId)
	{
	}

	float BotBrain::Noise(float spread)
	{
		return (m_Random.Float() + m_Random.Float() + m_Random.Float() - 1.5f) * spread * 1.41f;
	}

	AbilityId BotBrain::SpellIn(uint32_t slot) const
	{
		return m_Traits && slot < AbilitySlots ? m_Traits->Skills[slot].Ability : AbilityId::Count;
	}

	bool BotBrain::Ready(uint32_t slot) const
	{
		return m_State && m_Traits && slot < AbilitySlots && m_State->CastSlot < 0 && !m_State->IsDashing() && !m_State->IsStunned() && CanCast(*m_State, *m_Traits, slot);
	}

	const BotBrain::Rival* BotBrain::FindRival(uint32_t playerId) const
	{
		const auto found = std::find_if(m_Rivals.begin(), m_Rivals.end(), [&](const Rival& rival) { return rival.PlayerId == playerId; });
		return found != m_Rivals.end() ? &*found : nullptr;
	}

	void BotBrain::Perceive(World& world, Entity self)
	{
		EntityRegistry& entities = world.GetEntities();
		const PlayerController* controller = entities.TryGet<PlayerController>(self);
		const Transform* transform = entities.TryGet<Transform>(self);
		const Health* health = entities.TryGet<Health>(self);
		m_State = controller ? &controller->State : nullptr;
		m_Traits = controller ? &controller->Traits : nullptr;
		m_Alive = controller && transform && health && controller->State.Alive;
		if (!m_Alive)
			return;
		const MatchDirector& match = world.GetMatch();
		m_Position = transform->Position;
		m_Push = controller->State.Push;
		m_Health = float(std::max(health->Current, 0)) / float(std::max(health->Max, 1));
		m_Life = std::max(health->Current, 0);
		m_SelfFling = match.GetKnockbackScale();
		m_Burning = match.IsBurning(m_PlayerId);
		m_Loadout = match.GetLoadout(m_PlayerId);
		m_Knockback = float(match.GetRules().Knockback) / 100.0f;
		m_Reserve = 0.0f;
		for (uint32_t slot = 1; slot < AbilitySlots; slot++)
			if (SpellIn(slot) == AbilityId::Warp)
				m_Reserve = m_Traits->Skills[slot].ManaCost * ParamsOf(m_Profile.Skill).Reserve;
		m_Reach = 0.0f;
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			const AbilityId spell = SpellIn(slot);
			if (spell == AbilityId::Count)
				continue;
			const AbilityDef& def = GetAbility(spell);
			if (def.Kind == AbilityKind::Projectile)
				m_Reach = std::max(m_Reach, def.ProjectileRange * m_Traits->Skills[slot].RangeScale + def.SpawnOffset);
			else if (def.Kind == AbilityKind::Ground && def.BrawlDamage > 0)
				m_Reach = std::max(m_Reach, def.Range);
		}
		m_Reach = std::clamp(m_Reach, 4.5f, 10.0f);
		if (m_Life < m_LastLife || m_PhaseTime <= 0.0f)
			m_Engaged = m_Time;
		m_LastLife = m_Life;

		const SkillParams& params = ParamsOf(m_Profile.Skill);
		const double now = double(world.GetTick());
		const double delay = double(params.Reaction) * double(world.GetSettings().TickRate);
		const float window = float(VelocityTicks) * world.GetTickSeconds();
		m_Rivals.clear();
		entities.Each<PlayerController>([&](Entity entity, PlayerController& other)
		{
			if (other.PlayerId == m_PlayerId || !other.State.Alive || other.State.IsFalling() || !match.IsPresent(other.PlayerId) || match.AreAllies(m_PlayerId, other.PlayerId))
				return;
			const Transform* place = entities.TryGet<Transform>(entity);
			const Health* life = entities.TryGet<Health>(entity);
			if (!place || !life)
				return;
			Rival rival;
			rival.Handle = entity;
			rival.PlayerId = other.PlayerId;
			Vec2 seen = place->Position;
			Vec2 before = place->Position;
			if (!world.GetPastPosition(entity, now - delay, seen))
				seen = place->Position;
			if (!world.GetPastPosition(entity, now - delay - double(VelocityTicks), before))
				before = seen;
			rival.Position = seen;
			rival.Velocity = ClampLength((seen - before) / window, 14.0f);
			const float fraction = float(std::max(life->Current, 0)) / float(std::max(life->Max, 1));
			rival.Fling = match.GetKnockbackScale();
			rival.Health = fraction;
			rival.Life = std::max(life->Current, 0);
			rival.Chilled = other.State.Chill > 0.0f || other.State.Rime > 0.0f;
			rival.Marked = match.GetMarkedBy(other.PlayerId) == m_PlayerId;
			rival.Mobility = Mobility(other);
			rival.Warded = IsWarded(other.State);
			rival.Shielded = other.State.Invulnerable > 0.0f || other.State.IsDashing();
			rival.CanDodge = other.State.DodgeCooldown <= 0.6f;
			rival.Points = match.GetPoints(other.PlayerId);
			m_Rivals.push_back(rival);
		});

		m_Missiles.clear();
		entities.Each<Projectile>([&](Entity entity, Projectile& projectile)
		{
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			const Transform* place = entities.TryGet<Transform>(entity);
			if (!replicated || !place || projectile.Lifetime <= 0.0f)
				return;
			if (replicated->Owner == m_PlayerId)
				return;
			if (match.AreAllies(m_PlayerId, replicated->Owner))
				return;
			const float pace = ChronoPace(world.GetChrono(), replicated->Owner, m_PlayerId);
			if (pace <= 0.0f)
				return;
			m_Missiles.push_back({ replicated->NetId, place->Position, projectile.Velocity * pace, projectile.Radius, projectile.Lifetime / pace, AbilityId(projectile.Ability), projectile.Damage });
		});
		entities.Each<RiftWave>([&](Entity entity, RiftWave& wave)
		{
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			const float left = wave.Shape.GetReach() - wave.Front;
			if (!replicated || left <= 0.0f || replicated->Owner == m_PlayerId || match.AreAllies(m_PlayerId, replicated->Owner))
				return;
			const float pace = ChronoPace(world.GetChrono(), replicated->Owner, m_PlayerId);
			if (pace <= 0.0f)
				return;
			const float ahead = std::clamp(Dot(m_Position - wave.Shape.Origin, wave.Shape.Axis), wave.Front, wave.Shape.GetReach());
			m_Missiles.push_back({ replicated->NetId, wave.Shape.Origin + wave.Shape.Axis * wave.Front, wave.Shape.Axis * (RiftSpeed * pace), wave.Shape.GetHalfWidth(ahead), left / (RiftSpeed * pace), AbilityId::FrostRift, wave.Hit.Damage });
		});
		const float dt = world.GetTickSeconds();
		for (Seen& seen : m_Seen)
			seen.Since += dt;
		for (const Missile& missile : m_Missiles)
			if (std::none_of(m_Seen.begin(), m_Seen.end(), [&](const Seen& seen) { return seen.NetId == missile.NetId; }))
				m_Seen.push_back({ missile.NetId, 0.0f, false });

		m_Zones.clear();
		m_HasWell = false;
		entities.Each<PendingStrike>([&](Entity entity, PendingStrike& strike)
		{
			const Transform* place = entities.TryGet<Transform>(entity);
			if (!place || strike.Remaining <= 0.0f)
				return;
			if (strike.Owner == m_PlayerId)
			{
				if (strike.Push < 0.0f)
				{
					m_HasWell = true;
					m_Well = place->Position;
					m_WellRemaining = strike.Remaining;
				}
				return;
			}
			const Replicated* replicated = entities.TryGet<Replicated>(entity);
			if (!replicated || strike.Shape != StrikeShape::Circle || match.AreAllies(m_PlayerId, strike.Owner))
				return;
			const float pace = ChronoPace(world.GetChrono(), strike.Owner, m_PlayerId);
			if (pace <= 0.0f)
				return;
			m_Zones.push_back({ replicated->NetId, place->Position, strike.Radius, strike.Remaining / pace });
		});
		std::erase_if(m_Seen, [&](const Seen& seen) { return std::none_of(m_Missiles.begin(), m_Missiles.end(), [&](const Missile& missile) { return missile.NetId == seen.NetId; }) && std::none_of(m_Zones.begin(), m_Zones.end(), [&](const Zone& zone) { return zone.NetId == seen.NetId; }); });
		for (const Zone& zone : m_Zones)
			if (std::none_of(m_Seen.begin(), m_Seen.end(), [&](const Seen& seen) { return seen.NetId == zone.NetId; }))
				m_Seen.push_back({ zone.NetId, 0.0f, false });
	}

	void BotBrain::Lobby(World& world, Entity self, const BrawlStatus& brawl)
	{
		if (brawl.Phase != BrawlPhase::Draft && brawl.Phase != BrawlPhase::Pick)
			return;
		if (brawl.Phase == BrawlPhase::Draft && !m_Drafted)
		{
			const BrawlSpells spells = PickBotSpells(m_Profile.Style, m_Random, m_Profile.RandomSpells);
			for (uint32_t slot = 0; slot < BrawlSlots; slot++)
				world.PickBrawlSpell(self, slot, spells[slot]);
			world.PickBrawlSpell(self, 0, PickBotBasic(m_Profile.Style, m_Random, m_Profile.RandomSpells));
			m_Drafted = true;
		}
		const BrawlLoadout& loadout = world.GetMatch().GetLoadout(m_PlayerId);
		if (loadout.OfferPending && m_PhaseTime >= m_CardDelay)
			world.ChooseCard(self, PickBotCard(loadout, m_Profile.Style, m_Random));
		if (!m_Readied && !world.GetMatch().GetLoadout(m_PlayerId).OfferPending && m_PhaseTime >= m_ReadyDelay)
			m_Readied = world.SetBrawlReady(self, true);
	}

	Vec2 BotBrain::SafeDirection(const BotArena& arena, Vec2 from, float step) const
	{
		const Vec2 gradient(arena.Clearance(from + Vec2(step, 0.0f)) - arena.Clearance(from - Vec2(step, 0.0f)), arena.Clearance(from + Vec2(0.0f, step)) - arena.Clearance(from - Vec2(0.0f, step)));
		return LengthSquared(gradient) > 1e-6f ? Normalize(gradient) : Vec2();
	}

	int32_t BotBrain::ComboSlot(uint32_t slot, float castTime) const
	{
		for (uint32_t other = 1; other < AbilitySlots; other++)
			if (other != slot && SpellIn(other) == AbilityId::Comet && m_State->Cooldowns[other] <= castTime + 0.1f)
				return int32_t(other);
		return -1;
	}

	Vec2 BotBrain::SafePoint(const BotArena& arena, float reach, float minimum) const
	{
		Vec2 best = m_Position;
		float bestScore = -1e9f;
		for (float radius = 0.75f; radius <= reach + 1e-3f; radius += 0.75f)
			for (uint32_t step = 0; step < 16; step++)
			{
				const Vec2 point = m_Position + FromAngle(2.0f * Pi * float(step) / 16.0f) * radius;
				const float clearance = arena.Clearance(point);
				const float footing = arena.Footing(point);
				const float score = std::min(clearance, 3.5f) - 0.12f * radius + (clearance >= minimum ? 2.0f : 0.0f) + (footing < RefugeFooting ? -6.0f + footing : 0.0f);
				if (score > bestScore)
				{
					bestScore = score;
					best = point;
				}
			}
		return best;
	}

	void BotBrain::PressDodge(const BotArena& arena, PlayerInput& input, Vec2 direction, bool path)
	{
		if (!m_State || m_State->DodgeCooldown > 0.0f || (m_State->HeldButtons & uint8_t(InputButton::Dodge)) != 0 || m_State->IsDashing() || LengthSquared(direction) < 1e-8f)
			return;
		const float reach = GetAbility(AbilityId::Roll).DashDistance;
		const float footing = arena.Footing(m_Position);
		const float clearance = std::min(arena.Clearance(m_Position), RollClearance);
		const auto clear = [&](Vec2 heading)
		{
			if (!path)
				return arena.Footing(m_Position + heading * reach) >= std::min(RollClearance, footing + 0.3f);
			for (float t = 0.25f; t <= 1.0f; t += 0.25f)
			{
				const Vec2 point = m_Position + heading * (reach * t);
				if (arena.Footing(point) < RollClearance || arena.Clearance(point) < clearance)
					return false;
			}
			return true;
		};
		Vec2 heading = Normalize(direction);
		if (!clear(heading))
		{
			const auto turned = std::find_if(std::begin(RollTurns), std::end(RollTurns), [&](float turn) { return clear(Rotate(heading, FromAngle(turn))); });
			if (turned == std::end(RollTurns))
				return;
			heading = Rotate(heading, FromAngle(*turned));
		}
		input.Buttons |= uint8_t(InputButton::Dodge);
		input.Move = heading;
	}

	void BotBrain::Cast(PlayerInput& input, uint32_t slot, float aim, float distance, float charge)
	{
		const SkillParams& params = ParamsOf(m_Profile.Skill);
		const SkillTraits& skill = m_Traits->Skills[slot];
		m_Casting = int32_t(slot);
		m_ChargeUntil = m_Time + skill.CastTime + charge * std::max(skill.ChargeTime - skill.CastTime, 0.0f);
		m_ChargeSpeed = ChargedShotOf(GetAbility(skill.Ability), charge).Speed;
		m_CastNoise = Noise(params.AimNoise);
		m_CastStretch = 1.0f + Noise(params.AimNoise * 0.6f);
		m_CastAim = aim + m_CastNoise;
		m_CastDistance = std::clamp(distance * m_CastStretch, 0.0f, MaxAimDistance);
		input.Buttons |= uint8_t(SlotButton(slot));
		input.Aim = m_CastAim;
		input.AimDistance = m_CastDistance;
	}

	bool BotBrain::Escape(const World& world, const BotArena& arena, PlayerInput& input)
	{
		const BrawlStatus& brawl = world.GetMatch().GetBrawl();
		const bool fatal = IsBrawlLava(world.GetLevel(), brawl, m_Position);
		const bool lava = fatal || m_Burning;
		const float collapse = arena.CollapseIn(m_Position);
		if (!lava && collapse > 0.9f)
		{
			m_Danger = 0.0f;
			return false;
		}
		const Vec2 safe = SafePoint(arena, lava ? 6.5f : 4.0f, EscapeClearance);
		if (!fatal && collapse > 0.9f && arena.Clearance(safe) < 0.0f)
		{
			m_Danger = 0.0f;
			return false;
		}
		if (m_Danger <= 0.0f)
			m_Composed = m_Random.Float() < ParamsOf(m_Profile.Skill).Recovery;
		m_Danger += m_TickSeconds;
		const bool act = m_Composed || m_Danger > 0.8f;
		const Vec2 offset = safe - m_Position;
		const float distance = Length(offset);
		const Vec2 heading = distance > 1e-3f ? offset / distance : Vec2();
		const float overshoot = arena.Footing(safe + heading * 0.6f) >= RefugeFooting ? 0.6f : 0.0f;
		input.Move = distance > 1e-3f ? offset / distance : SafeDirection(arena, m_Position, 0.5f);
		if (m_State->CastSlot < 0)
		{
			input.Aim = AngleOf(input.Move);
			input.AimDistance = distance;
		}
		for (uint32_t slot = 1; slot < AbilitySlots && lava && act; slot++)
			if (SpellIn(slot) == AbilityId::Warp && Ready(slot) && distance > 1.3f && arena.Footing(safe) >= RefugeFooting)
			{
				Glide(input, slot, m_Position + heading * std::min(distance + overshoot, GetAbility(AbilityId::Warp).Range));
				return true;
			}
		if ((lava || collapse < 0.5f) && distance > 1.0f && act)
			PressDodge(arena, input, input.Move, false);
		return true;
	}

	bool BotBrain::Recover(const BotArena& arena, PlayerInput& input)
	{
		if (LengthSquared(m_Push) < 2.5f * 2.5f)
			return false;
		const Vec2 landing = m_Position + m_Push * (LandingDrag * arena.Slide(m_Position) / PushFriction);
		const float danger = arena.Footing(landing);
		if (danger > 0.35f)
		{
			m_Flung = 0.0f;
			return false;
		}
		if (m_Flung <= 0.0f)
			m_FlingComposed = m_Random.Float() < ParamsOf(m_Profile.Skill).Recovery;
		m_Flung += m_TickSeconds;
		Vec2 best = SafeDirection(arena, landing, 0.5f);
		float bestClearance = danger;
		for (uint32_t step = 0; step < 16; step++)
		{
			const Vec2 direction = FromAngle(2.0f * Pi * float(step) / 16.0f);
			const float clearance = arena.Footing(m_Position + direction * GetAbility(AbilityId::Roll).DashDistance + m_Push * (0.5f * LandingDrag * arena.Slide(m_Position) / PushFriction));
			if (clearance > bestClearance)
			{
				bestClearance = clearance;
				best = direction;
			}
		}
		input.Move = LengthSquared(best) > 0.0f ? best : -Normalize(m_Push);
		if (m_State->CastSlot < 0)
			for (uint32_t slot = 1; slot < AbilitySlots; slot++)
				if (SpellIn(slot) == AbilityId::Warp && Ready(slot) && bestClearance < 0.6f && m_FlingComposed)
				{
					const Vec2 safe = SafePoint(arena, GetAbility(AbilityId::Warp).Range, EscapeClearance);
					Glide(input, slot, safe + Normalize(safe - m_Position) * 0.4f);
					return true;
				}
		if (bestClearance > danger + 0.3f && m_FlingComposed)
			PressDodge(arena, input, best, false);
		return true;
	}

	bool BotBrain::Evade(const World& world, const BotArena& arena, PlayerInput& input)
	{
		if (IsWarded(*m_State) || m_State->Invulnerable > 0.0f || m_State->IsDashing())
			return false;
		const SkillParams& params = ParamsOf(m_Profile.Skill);
		const float speed = m_Traits->MoveSpeed;
		for (const Missile& missile : m_Missiles)
		{
			const float speedSquared = LengthSquared(missile.Velocity);
			if (speedSquared < 1e-4f)
				continue;
			const Vec2 relative = missile.Position - m_Position;
			const float time = -Dot(relative, missile.Velocity) / speedSquared;
			if (time < 0.0f || time > std::min(missile.Lifetime, 0.55f))
				continue;
			const float miss = Length(relative + missile.Velocity * time);
			if (miss > missile.Radius + PlayerRadius + 0.25f)
				continue;
			const auto seen = std::find_if(m_Seen.begin(), m_Seen.end(), [&](const Seen& entry) { return entry.NetId == missile.NetId; });
			if (seen == m_Seen.end() || seen->Since < params.Reaction)
				continue;
			if (!seen->Answered)
			{
				seen->Answered = true;
				if (m_Random.Float() > params.DodgeChance)
					seen->Since = -1e9f;
			}
			if (seen->Since < 0.0f)
				continue;
			const Vec2 across = Normalize(Vec2(-missile.Velocity.y, missile.Velocity.x));
			const float left = arena.Clearance(m_Position + across * 2.0f);
			const float right = arena.Clearance(m_Position - across * 2.0f);
			const Vec2 side = left >= right ? across : -across;
			const Vec2 hitLanding = m_Position + Normalize(missile.Velocity) * (11.5f * m_SelfFling * LandingDrag * arena.Slide(m_Position) / PushFriction);
			const bool hurts = missile.Damage >= DodgeDamage || missile.Damage >= m_Life;
			const bool dangerous = arena.Clearance(hitLanding) < 0.5f || hurts;
			if (Brace(input, relative, time + BraceLinger, float(missile.Damage)))
			{
				input.Move = side;
				return true;
			}
			if ((dangerous || m_Profile.Style == BotStyle::Trickster) && RaiseWard(input, relative))
			{
				input.Move = side;
				return true;
			}
			input.Move = side;
			if (time < 0.3f && dangerous)
			{
				if (m_State->DodgeCooldown > 0.0f)
					Blink(arena, input, side);
				else
					PressDodge(arena, input, side);
			}
			m_Sidestep = side;
			m_SidestepTime = 0.25f;
			return true;
		}
		for (const Zone& zone : m_Zones)
		{
			const Vec2 offset = m_Position - zone.Center;
			const float distance = Length(offset);
			const auto seen = std::find_if(m_Seen.begin(), m_Seen.end(), [&](const Seen& entry) { return entry.NetId == zone.NetId; });
			if (distance > zone.Radius + 0.3f || seen == m_Seen.end() || seen->Since < params.Reaction)
				continue;
			if (!seen->Answered)
			{
				seen->Answered = true;
				if (m_Random.Float() > params.DodgeChance)
					seen->Since = -1e9f;
			}
			if (seen->Since < 0.0f)
				continue;
			Vec2 out =distance > 1e-3f ? offset / distance : SafeDirection(arena, m_Position, 0.5f);
			if (arena.Clearance(zone.Center + out * (zone.Radius + 0.6f)) < 0.5f)
			{
				const Vec2 across(-out.y, out.x);
				out = arena.Clearance(zone.Center + across * (zone.Radius + 0.6f)) > arena.Clearance(zone.Center - across * (zone.Radius + 0.6f)) ? across : -across;
			}
			input.Move = out;
			const float exit = (zone.Radius + 0.4f - Dot(offset, out)) / std::max(speed, 0.1f);
			if (exit > zone.Remaining && m_Random.Float() < params.DodgeChance)
			{
				if (distance > HexShieldOverhead + 0.2f && Brace(input, zone.Center - m_Position, zone.Remaining + BraceLinger, BraceBlast))
					return true;
				if (zone.Remaining < GetAbility(AbilityId::DiamondWard).Ward - 0.3f && RaiseWard(input, zone.Center - m_Position))
					return true;
				if (m_State->DodgeCooldown > 0.0f)
					Blink(arena, input, out);
				else
					PressDodge(arena, input, out);
			}
			return true;
		}
		(void)world;
		return false;
	}

	bool BotBrain::RaiseWard(PlayerInput& input, Vec2 threat)
	{
		if (m_State->CastSlot >= 0)
			return false;
		for (uint32_t slot = 1; slot < AbilitySlots; slot++)
			if (SpellIn(slot) == AbilityId::DiamondWard && Ready(slot))
			{
				Cast(input, slot, AngleOf(-threat), Length(threat));
				m_CastTarget = NoPlayer;
				return true;
			}
		return false;
	}

	bool BotBrain::Brace(PlayerInput& input, Vec2 threat, float until, float wear)
	{
		const int32_t slot = GuardSlot(*m_Traits);
		if (slot < 0 || m_State->IsDashing() || m_State->IsStunned() || LengthSquared(threat) < 1e-6f)
			return false;
		const bool up = IsGuarding(*m_State, *m_Traits);
		const float left = GuardLeft(*m_State, *m_Traits);
		if (up && wear > left + BraceSlack && m_State->DodgeCooldown <= 0.0f)
			return false;
		if (!up)
		{
			const SkillTraits& skill = m_Traits->Skills[size_t(slot)];
			if (!CanCast(*m_State, *m_Traits, uint32_t(slot)) || left < wear * BraceMargin)
				return false;
			if (m_Traits->BloodRate <= 0.0f && m_State->Mana - skill.ManaCost < m_Reserve)
				return false;
			m_CastNoise = Noise(ParamsOf(m_Profile.Skill).AimNoise * 0.5f);
		}
		m_Casting = slot;
		m_CastTarget = NoPlayer;
		m_CastAim = AngleOf(threat) + m_CastNoise;
		m_CastDistance = Length(threat);
		m_GuardUntil = std::max(m_GuardUntil, m_Time + until);
		input.Buttons |= uint8_t(SlotButton(uint32_t(slot)));
		input.Aim = m_CastAim;
		input.AimDistance = m_CastDistance;
		return true;
	}

	bool BotBrain::Blink(const BotArena& arena, PlayerInput& input, Vec2 direction)
	{
		if (m_State->CastSlot >= 0 || LengthSquared(direction) < 1e-4f)
			return false;
		for (uint32_t slot = 1; slot < AbilitySlots; slot++)
			if (SpellIn(slot) == AbilityId::Warp && Ready(slot))
			{
				const float reach = std::min(GetAbility(AbilityId::Warp).Range, BlinkReach);
				const Vec2 landing = m_Position + direction * reach;
				if (arena.Footing(landing) < EscapeClearance || arena.Clearance(landing) < std::min(EscapeClearance, arena.Clearance(m_Position)))
					return false;
				Glide(input, slot, landing);
				return true;
			}
		return false;
	}

	void BotBrain::Glide(PlayerInput& input, uint32_t slot, Vec2 target)
	{
		const Vec2 offset = target - m_Position;
		Cast(input, slot, AngleOf(offset), Length(offset));
		m_CastTarget = NoPlayer;
		m_Glide = target;
		m_GlideUntil = m_Time + m_Traits->ShadeTime + ShadeGrace;
		input.Move = Normalize(offset);
	}

	bool BotBrain::FollowUp(const BotArena& arena, PlayerInput& input, BotTally& tally)
	{
		if (m_FollowSlot < 0)
			return false;
		if (m_Time > m_FollowUntil)
		{
			m_FollowSlot = -1;
			return false;
		}
		if (m_State->CastSlot >= 0 || !m_HasWell)
			return true;
		const uint32_t slot = uint32_t(m_FollowSlot);
		m_FollowSlot = -1;
		if (!Ready(slot) || m_WellRemaining < ComboLate)
			return false;
		const Vec2 point = m_Well + SafeDirection(arena, m_Well, 0.75f) * ComboOffset;
		Cast(input, slot, AngleOf(point - m_Position), Length(point - m_Position));
		m_CastTarget = NoPlayer;
		tally.Combos++;
		return true;
	}

	bool BotBrain::PressCombo(const World& world, const BotArena& arena, PlayerInput& input)
	{
		const int32_t slot = m_State->ComboSlot;
		if (slot < 0 || !AwaitsCombo(*m_State, uint32_t(slot)) || m_State->CastSlot >= 0 || m_State->ComboAge < m_State->ComboReach + ParamsOf(m_Profile.Skill).Reaction * 0.25f)
			return false;
		const AbilityId swing = ComboStepOf(*m_State, *m_Traits, uint32_t(slot));
		const AbilityDef& def = GetAbility(swing);
		const SkillTraits& skill = m_Traits->Skills[size_t(slot)];
		const float windup = ComboWindup(skill, swing);
		if (def.Kind == AbilityKind::Projectile)
		{
			const float cost = skill.ManaCost * def.BrawlMana / std::max(GetAbility(skill.Ability).BrawlMana, 1.0f);
			if (m_State->Mana - cost < m_Reserve && m_Traits->BloodRate <= 0.0f)
				return false;
			const Rival* target = nullptr;
			Vec2 aimed;
			float likely = ComboMinChance;
			for (const Rival& rival : m_Rivals)
			{
				const Vec2 point = Lead(rival, windup, def.ProjectileSpeed);
				const float distance = Length(point - m_Position);
				if (rival.Warded || distance < 0.3f || distance > def.ProjectileRange + def.SpawnOffset - 0.2f || !HasLineOfFire(world.GetLevel(), m_Position, point))
					continue;
				if (const float chance = HitChance(windup + distance / def.ProjectileSpeed, distance, rival) + (rival.PlayerId == m_Target ? 0.15f : 0.0f); chance > likely)
				{
					likely = chance;
					target = &rival;
					aimed = point - m_Position;
				}
			}
			if (!target)
				return false;
			Cast(input, uint32_t(slot), AngleOf(aimed), Length(aimed));
			m_CastTarget = target->PlayerId;
			return true;
		}
		if (def.Kind == AbilityKind::Ground)
		{
			const float cost = skill.ManaCost * def.BrawlMana / std::max(GetAbility(skill.Ability).BrawlMana, 1.0f);
			if (m_State->Mana - cost < m_Reserve && m_Traits->BloodRate <= 0.0f)
				return false;
			const float delay = windup + (skill.Ability == AbilityId::Eclipse ? EclipseSpan(0.5f * def.Range) : def.ImpactDelay);
			const float span = def.Range + def.ImpactRadius * m_Traits->AreaScale * skill.AreaScale;
			const Rival* target = nullptr;
			float closest = span * span;
			for (const Rival& rival : m_Rivals)
				if (const float gap = LengthSquared(rival.Position + rival.Velocity * delay - m_Position); !rival.Warded && gap < closest && HasLineOfFire(world.GetLevel(), m_Position, rival.Position))
				{
					closest = gap;
					target = &rival;
				}
			if (!target)
				return false;
			m_CastOffset = target->Velocity * (delay * 0.55f);
			const Vec2 aim = target->Position + m_CastOffset - m_Position;
			Cast(input, uint32_t(slot), AngleOf(aim), Length(aim));
			m_CastTarget = target->PlayerId;
			return true;
		}
		const float reach = def.Lunge + def.Reach * m_Traits->AreaScale * skill.AreaScale + PlayerRadius;
		const Rival* best = nullptr;
		float nearest = reach * reach;
		for (const Rival& rival : m_Rivals)
			if (const float gap = LengthSquared(rival.Position + rival.Velocity * windup - m_Position); !rival.Warded && gap < nearest)
			{
				nearest = gap;
				best = &rival;
			}
		if (!best)
			return false;
		const Vec2 aim = best->Position + best->Velocity * windup - m_Position;
		if (LengthSquared(aim) > 1e-4f && arena.Clearance(m_Position + Normalize(aim) * SwordLungeDistance(swing, Length(aim))) < SwordFooting)
			return false;
		Cast(input, uint32_t(slot), AngleOf(aim), Length(aim));
		m_CastTarget = best->PlayerId;
		return true;
	}

	bool BotBrain::Erupt(const BotArena& arena, PlayerInput& input)
	{
		const int32_t slot = m_State->RecastSlot;
		if (slot < 0 || AbilityId(m_State->RecastAbility) != AbilityId::GlacialNova || m_State->RecastAge < ParamsOf(m_Profile.Skill).Reaction)
			return false;
		const float age = m_State->RecastAge;
		const float now = NovaValue(arena, m_State->RecastOrigin, AbilityId::GlacialEruption, NovaEruptLook, NovaEruptionPush(age), NovaEruptionScale(age));
		if (now <= 0.0f)
			return false;
		if (m_State->RecastTimer > NovaLastCall && NovaValue(arena, m_State->RecastOrigin, AbilityId::GlacialEruption, NovaEruptLead, NovaEruptionPush(age + NovaEruptLead), NovaEruptionScale(age + NovaEruptLead)) > now)
			return false;
		input.Buttons |= uint8_t(SlotButton(uint32_t(slot)));
		return true;
	}

	bool BotBrain::Barrage(PlayerInput& input)
	{
		const int32_t slot = m_State->BarrageSlot;
		if (slot < 0 || m_State->BarrageAge < m_State->BarrageReach + 0.1f)
			return false;
		const float range = GetAbility(AbilityId::EarthSpike).Range + 0.5f;
		const Rival* target = FindRival(m_Target);
		for (const Rival& rival : m_Rivals)
			if (!target || LengthSquared(rival.Position - m_Position) < LengthSquared(target->Position - m_Position))
				target = &rival;
		if (!target || target->Warded)
			return false;
		const Vec2 aim = target->Position + target->Velocity * 0.3f - m_Position;
		if (LengthSquared(aim) > range * range)
			return false;
		input.Aim = AngleOf(aim);
		input.AimDistance = Length(aim);
		input.Buttons |= uint8_t(SlotButton(uint32_t(slot)));
		return true;
	}

	bool BotBrain::Command(PlayerInput& input)
	{
		const int32_t slot = m_State->BroodSlot;
		if (slot < 0 || !CommandsBrood(*m_State, uint32_t(slot)) || m_Time < m_CommandAt || (m_State->HeldButtons & uint8_t(SlotButton(uint32_t(slot)))) != 0)
			return false;
		const Rival* best = nullptr;
		float nearest = BotDiveReach * BotDiveReach;
		for (const Rival& rival : m_Rivals)
			if (const float gap = LengthSquared(rival.Position - m_Position); !rival.Warded && gap < nearest)
			{
				nearest = gap;
				best = &rival;
			}
		if (!best)
			return false;
		const Vec2 aim = best->Position + best->Velocity * (AshlingWindup + 0.2f) - m_Position;
		input.Aim = AngleOf(aim) + Noise(ParamsOf(m_Profile.Skill).AimNoise);
		input.AimDistance = Length(aim);
		input.Buttons |= uint8_t(SlotButton(uint32_t(slot)));
		m_CommandAt = m_Time + BotDiveRest * (0.7f + 0.6f * m_Random.Float());
		return true;
	}

	float BotBrain::NovaValue(const BotArena& arena, Vec2 center, AbilityId spell, float lead, float push, float damage) const
	{
		const AbilityDef& def = GetAbility(spell);
		float value = 0.0f;
		for (const Rival& rival : m_Rivals)
		{
			const Vec2 position = rival.Position + rival.Velocity * lead;
			const Vec2 reach = position - center;
			const float range = Length(reach);
			if (rival.Warded || rival.Shielded || range > def.Reach || range < 1e-3f)
				continue;
			const Vec2 shove = reach / range * (def.Push * push * (1.0f - 0.4f * range / def.Reach) * rival.Fling);
			value += (range < def.Reach - 0.4f ? 0.85f : 0.55f) * (LandingValue(arena, position, shove) + Harm(float(def.BrawlDamage) * damage, rival));
		}
		return value;
	}

	float BotBrain::LandingValue(const BotArena& arena, Vec2 position, Vec2 impulse) const
	{
		const float magnitude = Length(impulse);
		if (magnitude < 0.1f)
			return 0.0f;
		const Vec2 landing = position + impulse * (LandingDrag * arena.Slide(position) / PushFriction);
		const float before = arena.Clearance(position);
		const float after = arena.Clearance(landing);
		if (after < 0.0f)
			return 0.6f + 0.4f * std::clamp(-after / 2.0f, 0.0f, 1.0f);
		return 0.04f + 0.3f * std::clamp((before - after) / 5.0f, 0.0f, 1.0f) + (after < 1.0f ? 0.12f : 0.0f);
	}

	float BotBrain::Harm(float damage, const Rival& rival, AbilityId spell) const
	{
		if (damage <= 0.0f || rival.Warded)
			return 0.0f;
		if (HasCard(m_Loadout.Cards, CardId::GlassCannon))
			damage *= GlassCannonDamageDealt;
		if (rival.Chilled && HasCard(m_Loadout.Cards, CardId::Brittle))
			damage *= BrittleScale;
		if (rival.Marked && IsBasic(spell))
			damage *= ConductiveScale;
		return damage / HarmScale + (damage >= float(rival.Life) ? FinishBonus : 0.0f);
	}

	float BotBrain::HitChance(float travel, float distance, const Rival& rival) const
	{
		float chance = 1.12f - travel * 0.85f * rival.Mobility - (distance > 8.0f ? 0.1f : 0.0f);
		if (rival.Shielded)
			chance *= 0.3f;
		return std::clamp(chance, 0.08f, 0.95f);
	}

	Vec2 BotBrain::Lead(const Rival& rival, float delay, float speed) const
	{
		Vec2 point = rival.Position + rival.Velocity * delay;
		for (int iteration = 0; iteration < 2; iteration++)
		{
			const float flight = speed > 0.0f ? Length(point - m_Position) / speed : 0.0f;
			point = rival.Position + rival.Velocity * (delay + flight);
		}
		return point;
	}

	BotBrain::Option BotBrain::PlanCast(const World& world, const BotArena& arena, uint32_t slot) const
	{
		Option best;
		best.Slot = int32_t(slot);
		const AbilityId spell = SpellIn(slot);
		if (spell == AbilityId::Count || !Ready(slot))
			return best;
		const AbilityDef& def = GetAbility(spell);
		const SkillTraits& skill = m_Traits->Skills[slot];
		const bool free = IsOverloaded(*m_State, *m_Traits, slot);
		if (!free && skill.ManaCost > 0.0f && m_State->Mana - skill.ManaCost < m_Reserve && m_Traits->BloodRate <= 0.0f)
			return best;
		const float overcast = OvercastPrice(*m_State, *m_Traits, slot);
		if (overcast > 0.0f && m_State->Mana - overcast - (free ? 0.0f : skill.ManaCost) < m_Reserve + BotOvercastReserve)
			return best;
		const bool bleeding = !free && m_State->Mana + 1e-3f < skill.ManaCost;
		const bool bloodMagic = m_Traits->MaxMana <= 0.0f && m_Traits->BloodRate > 0.0f;
		if (bleeding && !bloodMagic && m_Health < BloodHealth)
			return best;
		const float strain = bloodMagic ? 1.0f + BloodMagicStrain * std::max(BloodMagicFloor - m_Health, 0.0f) / BloodMagicFloor : 1.0f;
		const float basePrice = bloodMagic ? strain * skill.ManaCost * m_Traits->BloodRate / float(BrawlHealth) : ManaPrice * skill.ManaCost / std::max(m_Traits->MaxMana, 1.0f) + (bleeding ? BloodPrice : 0.0f);
		const float price = basePrice + OvercastWeight * ManaPrice * overcast / std::max(m_Traits->MaxMana, 1.0f);
		const float threshold = Threshold(spell) / ParamsOf(m_Profile.Skill).Eagerness + price;
		float weight = StyleWeight(m_Profile.Style, spell);
		if (bloodMagic)
			weight *= 1.0f + BloodMagicThirst * (1.0f - m_Health);
		if (m_Traits->WeaveStacks > 0)
			weight *= m_State->WeaveSpell == uint8_t(spell) && m_State->Weave > 0 ? WeaveRepeat : 1.0f + WeaveEager * float(m_State->Weave);
		const float damage = float(def.BrawlDamage);
		const Level& level = world.GetLevel();
		const auto setupReady = [&]
		{
			for (uint32_t other = 1; other < AbilitySlots; other++)
				if (other != slot && SpellIn(other) == AbilityId::Comet && m_State->Cooldowns[other] < 0.5f)
					return true;
			return false;
		};
		float charge = 0.0f;
		const auto consider = [&](float score, float aim, float distance, uint32_t target, Vec2 point, int32_t follow = -1)
		{
			if (score > best.Score)
			{
				best.Score = score;
				best.Aim = aim;
				best.Distance = distance;
				best.Target = target;
				best.Point = point;
				best.FollowSlot = follow;
				best.Charge = charge;
			}
		};
		if (spell == AbilityId::Chronobreak)
		{
			uint32_t close = 0;
			for (const Rival& rival : m_Rivals)
				close += LengthSquared(rival.Position - m_Position) < 7.5f * 7.5f ? 1u : 0u;
			if (close > 0 && !world.GetChrono().Active() && !world.IsChronoResting() && (m_Health < 0.6f || close >= 2))
				consider(1.5f, m_Aim, 0.0f, NoPlayer, m_Position);
			return best;
		}
		switch (def.Kind)
		{
		case AbilityKind::Projectile:
			if (IsCharged(skill))
			{
				const float span = std::max(skill.ChargeTime - skill.CastTime, 0.0f);
				const float fullRange = ChargedShotOf(def, 1.0f).Range;
				for (const Rival& rival : m_Rivals)
				{
					if (rival.Warded)
						continue;
					const float gap = Length(rival.Position - m_Position);
					const float needed = std::clamp((gap + 0.4f - def.ProjectileRange - def.SpawnOffset) / (fullRange - def.ProjectileRange), 0.0f, 1.0f);
					for (const float power : { needed, std::max(needed, 0.5f), 1.0f })
					{
						const ChargedShot shot = ChargedShotOf(def, power);
						const float hold = skill.CastTime + power * span;
						const Vec2 point = Lead(rival, hold, shot.Speed);
						const Vec2 offset = point - m_Position;
						const float distance = Length(offset);
						if (distance < 0.3f || distance > shot.Range + def.SpawnOffset - 0.2f || !HasLineOfFire(level, m_Position, point))
							continue;
						float value = LandingValue(arena, point, offset / distance * (shot.Push * rival.Fling)) + (shot.Chill > 0.0f ? 0.08f + (setupReady() ? 0.12f : 0.0f) : 0.0f);
						value += Harm(damage * shot.DamageScale, rival, spell);
						if (shot.Blast > 0.0f)
							for (const Rival& other : m_Rivals)
								if (other.PlayerId != rival.PlayerId && !other.Warded && LengthSquared(other.Position - point) < shot.Blast * shot.Blast)
									value += 0.6f * (LandingValue(arena, other.Position, Normalize(other.Position - point) * (shot.Push * other.Fling)) + Harm(damage * shot.DamageScale, other, spell));
						charge = power;
						consider(HitChance(hold + distance / shot.Speed, distance, rival) * value * weight - threshold, AngleOf(offset), distance, rival.PlayerId, point);
					}
				}
				break;
			}
			for (const Rival& rival : m_Rivals)
			{
				if (rival.Warded)
					continue;
				const Vec2 point = Lead(rival, skill.CastTime, def.ProjectileSpeed);
				const Vec2 offset = point - m_Position;
				const float distance = Length(offset);
				if (distance < 0.3f || distance > def.ProjectileRange + def.SpawnOffset - 0.2f || !HasLineOfFire(level, m_Position, point))
					continue;
				const Vec2 direction = offset / distance;
				float hits = 1.0f;
				if (spell == AbilityId::ObsidianBlades)
				{
					const ProjectilePattern fan = BladePattern();
					const float tolerance = std::atan2(def.ProjectileRadius + PlayerRadius * 0.8f, distance);
					hits = 0.0f;
					for (uint32_t i = 0; i < fan.Count; i++)
						hits += std::abs(ProjectileOffset(fan, i)) < tolerance ? 1.0f : 0.0f;
				}
				float value = LandingValue(arena, point, direction * (def.Push * hits * rival.Fling));
				if (def.Chain > 0)
				{
					float chained = 0.0f;
					for (const Rival& other : m_Rivals)
						if (other.PlayerId != rival.PlayerId && !other.Warded && LengthSquared(other.Position - point) < ChainReach * ChainReach)
							chained = std::max(chained, LandingValue(arena, other.Position, Normalize(other.Position - point) * (def.Push * other.Fling)) + Harm(damage, other));
					value += 0.5f * chained;
				}
				if (def.Chill > 0.0f)
					value += 0.08f + (setupReady() ? 0.12f : 0.0f);
				value += Harm(damage * hits, rival, spell);
				const float travel = skill.CastTime + distance / def.ProjectileSpeed;
				consider(HitChance(travel, distance, rival) * value * (IsBasic(spell) ? BoltComboWorth : 1.0f) * weight - threshold, AngleOf(direction), distance, rival.PlayerId, point);
			}
			break;
		case AbilityKind::Melee:
			if (spell == AbilityId::CrystalSword)
			{
				const float area = m_Traits->AreaScale * skill.AreaScale;
				for (const Rival& aimed : m_Rivals)
				{
					if (aimed.Warded)
						continue;
					const Vec2 point = aimed.Position + aimed.Velocity * skill.CastTime;
					const Vec2 offset = point - m_Position;
					const float distance = Length(offset);
					const float lunge = SwordLungeDistance(spell, distance);
					if (distance < 1e-3f || distance > lunge + def.Reach * area + PlayerRadius * 0.5f || !HasLineOfFire(level, m_Position, point))
						continue;
					const Vec2 axis = offset / distance;
					const Vec2 from = m_Position + axis * lunge;
					if (arena.Clearance(from) < SwordFooting)
						continue;
					const float aim = AngleOf(offset);
					float value = 0.0f;
					for (const Rival& rival : m_Rivals)
					{
						const Vec2 position = rival.Position + rival.Velocity * skill.CastTime;
						const Vec2 reach = position - from;
						const float range = Length(reach);
						if (rival.Warded || rival.Shielded || range > def.Reach * area || (range > PlayerRadius && std::abs(AngleBetween(aim, AngleOf(reach))) > def.HalfArc))
							continue;
						const Vec2 radial = range > 1e-3f ? reach / range : axis;
						value += (range < def.Reach * area - 0.5f ? 0.9f : 0.6f) * (LandingValue(arena, position, radial * (def.Push * rival.Fling)) + Harm(damage, rival));
					}
					consider(value * SwordComboWorth * weight - threshold, aim, distance, aimed.PlayerId, point);
				}
				break;
			}
			for (const Rival& aimed : m_Rivals)
			{
				const Vec2 point = aimed.Position + aimed.Velocity * skill.CastTime;
				const Vec2 offset = point - m_Position;
				const float distance = Length(offset);
				if (distance < 1e-3f || distance > def.Reach + PlayerRadius * 0.5f)
					continue;
				const float aim = AngleOf(offset);
				const Vec2 axis = offset / distance;
				float value = 0.0f;
				for (const Rival& rival : m_Rivals)
				{
					const Vec2 position = rival.Position + rival.Velocity * skill.CastTime;
					const Vec2 reach = position - m_Position;
					const float range = Length(reach);
					if (rival.Warded || rival.Shielded || range > def.Reach || std::abs(AngleBetween(aim, AngleOf(reach))) > def.HalfArc)
						continue;
					const Vec2 radial = range > 1e-3f ? reach / range : axis;
					const Vec2 push = Normalize(axis * 0.65f + radial * 0.35f) * (def.Push * rival.Fling);
					value += (range < def.Reach - 0.5f ? 0.9f : 0.6f) * (LandingValue(arena, position, push) + Harm(damage, rival));
				}
				consider(value * weight - threshold, aim, distance, aimed.PlayerId, point);
			}
			break;
		case AbilityKind::Nova:
		{
			float value = NovaValue(arena, m_Position, spell, skill.CastTime);
			if (spell == AbilityId::GlacialNova)
				value += NovaFollow * NovaValue(arena, m_Position, AbilityId::GlacialEruption, skill.CastTime + NovaEruptLead);
			if (def.Chill > 0.0f)
				for (const Rival& rival : m_Rivals)
					if (!rival.Warded && !rival.Shielded && Length(rival.Position + rival.Velocity * skill.CastTime - m_Position) < def.Reach)
						value += 0.08f + (setupReady() ? 0.12f : 0.0f);
			consider(value * weight - threshold, m_Aim, 0.0f, NoPlayer, m_Position);
			break;
		}
		case AbilityKind::Ground:
		{
			if (spell == AbilityId::FrostRift)
			{
				const RiftShape shape{ m_Position, { 1.0f, 0.0f }, m_Traits->AreaScale * skill.AreaScale };
				for (const Rival& rival : m_Rivals)
				{
					if (rival.Warded)
						continue;
					const Vec2 point = Lead(rival, skill.CastTime, RiftSpeed);
					const Vec2 offset = point - m_Position;
					const float distance = Length(offset);
					if (distance < 0.3f || distance > shape.GetReach() || !HasLineOfFire(level, m_Position, point))
						continue;
					const Vec2 axis = offset / distance;
					const auto worth = [&](const Rival& target, Vec2 at, float along)
					{
						return LandingValue(arena, at, axis * (def.Push * target.Fling)) + Harm(damage * (along >= RiftTip * shape.GetReach() ? RiftTipScale : 1.0f), target, spell);
					};
					float value = worth(rival, point, distance);
					for (const Rival& other : m_Rivals)
					{
						const Vec2 reach = other.Position - m_Position;
						const float along = Dot(reach, axis);
						if (other.PlayerId != rival.PlayerId && !other.Warded && along > 0.0f && along <= shape.GetReach() && std::abs(Dot(reach, Perpendicular(axis))) < shape.GetHalfWidth(along))
							value += 0.6f * worth(other, other.Position, along);
					}
					const float chance = std::min(HitChance(skill.CastTime + distance / RiftSpeed, distance, rival) + 0.12f * shape.GetHalfWidth(distance), 0.95f);
					consider(chance * value * BoltComboWorth * weight - threshold, AngleOf(offset), distance, rival.PlayerId, Vec2{});
				}
				break;
			}
			if (spell == AbilityId::EarthSpike)
			{
				const float quick = std::clamp(0.85f / skill.CastTime, 1.0f, 2.2f);
				const float lane = def.Width * 0.5f + PlayerRadius;
				for (const Rival& rival : m_Rivals)
				{
					if (rival.Warded)
						continue;
					const Vec2 position = rival.Position + rival.Velocity * (skill.CastTime * 0.6f);
					const Vec2 inward = SafeDirection(arena, position, 0.75f);
					const Vec2 away = LengthSquared(position - m_Position) > 1e-4f ? Normalize(position - m_Position) : FromAngle(m_Aim);
					const Vec2 drive = LengthSquared(inward) > 0.5f ? -inward : away;
					for (const float behind : { 0.4f, 1.4f })
					{
						const Vec2 origin = position - drive * behind;
						const Vec2 offset = origin - m_Position;
						const float distance = Length(offset);
						if (distance > def.Range - 0.2f || !HasLineOfFire(level, m_Position, origin))
							continue;
						float value = LandingValue(arena, position, drive * (def.Push * rival.Fling)) + Harm(damage, rival, spell);
						for (const Rival& other : m_Rivals)
						{
							const Vec2 along = other.Position - origin;
							const float ahead = Dot(along, drive);
							if (other.PlayerId == rival.PlayerId || other.Warded || ahead < -PlayerRadius || ahead > def.Reach + PlayerRadius || std::abs(Dot(along, Perpendicular(drive))) > lane)
								continue;
							value += 0.6f * (LandingValue(arena, other.Position, drive * (def.Push * other.Fling)) + Harm(damage, other));
						}
						const float chance = std::clamp((0.22f + 0.65f * (1.0f - rival.Mobility)) * quick * (behind > 1.0f ? 1.0f : 0.9f) + (rival.CanDodge ? 0.0f : 0.2f), 0.18f, 0.9f);
						consider(chance * value * weight - threshold, AngleOf(offset), distance, rival.PlayerId, drive * 1.5f);
					}
				}
				break;
			}
			const int32_t follow = def.Push < 0.0f && m_ComboArmed ? ComboSlot(slot, skill.CastTime) : -1;
			for (const Rival& rival : m_Rivals)
			{
				const float flight = spell == AbilityId::Eclipse ? EclipseSpan(Length(rival.Position - m_Position)) : def.ImpactDelay;
				const float delay = skill.CastTime + flight;
				const Vec2 position = rival.Position + rival.Velocity * (delay * 0.55f);
				const Vec2 inward = SafeDirection(arena, position, 0.75f);
				if (follow >= 0)
				{
					const AbilityDef& comet = GetAbility(SpellIn(uint32_t(follow)));
					const float clearance = arena.Clearance(position);
					const float distance = Length(position - m_Position);
					if (clearance > 0.6f && clearance < 4.5f && LengthSquared(inward) > 0.5f && distance > 1.5f && distance < std::min(def.Range, comet.Range) - 0.6f)
					{
						const float push = comet.Push * (1.0f - 0.4f * ComboOffset / comet.ImpactRadius);
						const float gather = (def.ImpactRadius - 0.4f) * (def.ImpactRadius - 0.4f);
						float value = 0.0f;
						for (const Rival& other : m_Rivals)
							if (!other.Warded && LengthSquared(other.Position - position) < gather)
								value += LandingValue(arena, position, -inward * (push * other.Fling)) + Harm(float(comet.BrawlDamage), other);
						const float chance = std::clamp((rival.CanDodge ? 0.3f : 0.7f) + 0.25f * (1.0f - rival.Mobility), 0.25f, 0.9f);
						consider(chance * value * weight - threshold, AngleOf(position - m_Position), distance, rival.PlayerId, position - rival.Position, follow);
					}
				}
				Vec2 center;
				float value = 0.0f;
				if (def.Push < 0.0f)
				{
					const float clearance = std::max(arena.Clearance(position), 0.0f);
					const float reach = def.ImpactRadius * 0.6f;
					const bool edge = clearance <= reach - 0.7f && LengthSquared(inward) >= 0.5f;
					center = edge ? position - inward * reach : position;
					const float lava = -arena.Clearance(center);
					for (const Rival& other : m_Rivals)
						if (!other.Warded && LengthSquared(other.Position - center) < def.ImpactRadius * def.ImpactRadius)
							value += (edge ? (lava > 0.0f ? 0.4f + 0.2f * std::min(lava, 2.0f) : 0.1f) : 0.0f) + Harm(damage, other);
				}
				else
				{
					center = position;
					for (const Rival& other : m_Rivals)
					{
						const Vec2 at = other.Position + other.Velocity * (delay * 0.55f);
						const Vec2 offset = at - center;
						const float range = Length(offset);
						if (other.Warded || range > def.ImpactRadius)
							continue;
						const Vec2 radial = range > 1e-3f ? offset / range : -inward;
						const float share = spell == AbilityId::Eclipse && range > def.ImpactRadius * EclipseCore + PlayerRadius ? EclipseOuterDamage : 1.0f;
						value += LandingValue(arena, at, radial * (def.Push * (1.0f - 0.4f * range / def.ImpactRadius) * other.Fling)) + Harm(damage * share, other);
					}
					if (spell == AbilityId::StormStrike)
					{
						const AbilityDef& jump = GetAbility(AbilityId::StormJump);
						const Rival* next = nullptr;
						float nearest = jump.Range * jump.Range;
						for (const Rival& other : m_Rivals)
							if (const float gap = LengthSquared(other.Position - center); gap > def.ImpactRadius * def.ImpactRadius && gap < nearest)
							{
								nearest = gap;
								next = &other;
							}
						if (next)
							value += 0.7f * Harm(float(jump.BrawlDamage), *next);
					}
					if (spell == AbilityId::Eclipse)
					{
						bool clear = true;
						for (const bool left : { true, false })
							for (float t = 0.25f; t < 1.0f && clear; t += 0.25f)
								clear = HasLineOfFire(level, EclipsePoint(m_Position, center, left, t - 0.25f), EclipsePoint(m_Position, center, left, t)) && HasLineOfFire(level, EclipsePoint(m_Position, center, left, t), EclipsePoint(m_Position, center, left, t + 0.25f));
						if (!clear)
							continue;
						value += 2.0f * Harm(float(GetAbility(AbilityId::EclipseSun).BrawlDamage), rival) + (rival.CanDodge ? 0.04f : 0.02f);
					}
				}
				const Vec2 offset = center - m_Position;
				const float distance = Length(offset);
				if (distance > def.Range || distance < 1.0f)
					continue;
				const float quick = std::clamp(0.85f / std::max(flight, 0.2f), 1.0f, 2.2f);
				const float chance = std::clamp((0.22f + 0.65f * (1.0f - rival.Mobility)) * quick + (rival.CanDodge ? 0.0f : 0.2f), 0.18f, 0.9f);
				consider(chance * value * (IsBasic(spell) ? BoltComboWorth : 1.0f) * weight - threshold, AngleOf(offset), distance, rival.PlayerId, center - rival.Position);
			}
			break;
		}
		case AbilityKind::Summon:
		{
			if (m_State->Brood > 0)
				break;
			const Rival* closest = nullptr;
			float nearest = AshlingCastReach * AshlingCastReach;
			for (const Rival& rival : m_Rivals)
				if (const float gap = LengthSquared(rival.Position - m_Position); gap < nearest)
				{
					nearest = gap;
					closest = &rival;
				}
			if (!closest)
				break;
			const float dive = float(GetAbility(AbilityId::AshlingDive).BrawlDamage * AshlingBrood) * 0.4f;
			consider((AshlingCastWorth + Harm(dive, *closest, spell)) * weight - threshold, AngleOf(closest->Position - m_Position), std::sqrt(nearest), NoPlayer, m_Position);
			break;
		}
		default:
			break;
		}
		return best;
	}

	void BotBrain::ChooseTarget(const BotArena& arena)
	{
		uint16_t leader = 0;
		for (const Rival& rival : m_Rivals)
			leader = std::max(leader, rival.Points);
		float bestScore = -1e9f;
		uint32_t best = NoPlayer;
		for (const Rival& rival : m_Rivals)
		{
			const float path = arena.PathDistance(rival.PlayerId, m_Position);
			const float distance = path >= 0.0f ? path : Length(rival.Position - m_Position);
			float score = 1.0f - std::clamp(distance / 12.0f, 0.0f, 1.0f);
			score += 0.8f * (1.0f - std::clamp(arena.Clearance(rival.Position) / 5.0f, 0.0f, 1.0f));
			score += 0.9f * (1.0f - rival.Health);
			score += rival.PlayerId == m_Target ? 0.35f : 0.0f;
			score -= rival.Warded ? 0.6f : 0.0f;
			score += leader > 0 && rival.Points == leader ? 0.15f : 0.0f;
			score += Noise(0.1f);
			if (score > bestScore)
			{
				bestScore = score;
				best = rival.PlayerId;
			}
		}
		m_Target = best;
	}

	void BotBrain::ChooseGoal(const World& world, const BotArena& arena)
	{
		const BrawlStatus& brawl = world.GetMatch().GetBrawl();
		const TileMap& map = world.GetMap();
		const StormRing ring = RingAt(brawl.Plan, brawl.Clock + RingLook);
		const float safe = std::max(ring.Radius - RingMargin, 0.0f);
		const float floorInner = world.GetLevel().Hall.IsEmpty() ? 0.0f : world.GetLevel().Hall.HoleRadius + 0.8f;
		const bool refuge = ring.Active && safe > floorInner + 0.3f;
		if (refuge && Length(m_Position - ring.Center) > safe + 3.0f)
		{
			const Vec2 inward = m_Position - ring.Center;
			const float clearOfHole = world.GetLevel().Hall.IsEmpty() ? 0.0f : world.GetLevel().Hall.HoleRadius + 1.4f;
			m_Goal = ring.Center + (LengthSquared(inward) > 1e-6f ? Normalize(inward) : Vec2(1.0f, 0.0f)) * std::max(safe * 0.5f, clearOfHole);
			m_HasGoal = true;
			return;
		}
		const Rival* target = FindRival(m_Target);
		bool closeIn = false;
		for (uint32_t slot = 1; slot < AbilitySlots; slot++)
			if (SpellIn(slot) == AbilityId::GlacialNova && m_State->Cooldowns[slot] < 0.6f)
				closeIn = true;
		const float caution = ParamsOf(m_Profile.Skill).Caution;
		const bool wary = m_Health < WaryHealth;
		float press = std::clamp((m_Time - m_Engaged - QuietGrace) / QuietRamp, 0.0f, 1.0f);
		if (m_Rivals.size() == 1 || (ring.Active && !refuge))
			press = std::max(press, DuelPress);
		const float standoff = (SpellIn(0) == AbilityId::CrystalSword ? 2.4f : m_Profile.Style == BotStyle::Sniper ? 5.5f : 4.2f) + (wary ? 1.5f : 0.0f);
		const float preferred = closeIn && !wary ? 2.4f : std::lerp(standoff, std::min(standoff, 0.7f * m_Reach), press);
		const float pull = 0.08f + 0.3f * press;
		const float radius = std::max(brawl.Plan.StartRadius, 1.0f);
		const auto score = [&](Vec2 point)
		{
			if (!map.IsWalkableAt(point))
				return -1e9f;
			const float footing = arena.Footing(point);
			if (footing < 0.5f)
				return -10.0f + footing;
			float value = 0.0f;
			if (refuge)
				if (const float outside = Length(point - ring.Center) - safe; outside > 0.0f)
					value -= 2.0f + 1.5f * outside;
			const float clearance = arena.Clearance(point);
			if (clearance < 0.5f)
			{
				if (Length(point - ring.Center) < ring.Radius - 0.6f)
					return -10.0f + clearance;
				if (refuge)
					value -= 1.0f + (0.5f - clearance);
			}
			value += 1.6f * caution * std::clamp(clearance, 0.0f, 4.0f) / 4.0f;
			value -= 0.25f * Length(point - brawl.Plan.Center) / radius;
			for (const Rival& rival : m_Rivals)
			{
				const Vec2 offset = point - rival.Position;
				const float distance = Length(offset);
				if (distance > 7.5f || distance < 1e-3f)
					continue;
				const float reach = (distance < 4.0f ? 6.5f : 3.6f) * m_SelfFling;
				const float landing = arena.Clearance(point + offset / distance * reach);
				if (landing < 0.3f)
					value -= 0.8f * caution * (1.0f - distance / 7.5f) * (landing < -1.0f ? 1.2f : 1.0f);
				if (distance < 2.2f && !closeIn)
					value -= 0.25f;
			}
			if (target)
			{
				const float straight = Length(point - target->Position);
				const float path = arena.PathDistance(target->PlayerId, point);
				const float distance = path >= 0.0f ? std::max(path, straight) : straight;
				value -= pull * std::abs(distance - preferred);
				if (distance > m_Reach)
					value -= 0.06f * (distance - m_Reach);
				if (straight < 1.6f)
					value -= 0.5f;
			}
			for (const Zone& zone : m_Zones)
				if (LengthSquared(point - zone.Center) < (zone.Radius + 0.4f) * (zone.Radius + 0.4f))
					value -= 2.0f;
			for (const Missile& missile : m_Missiles)
			{
				const float speedSquared = LengthSquared(missile.Velocity);
				if (speedSquared < 1e-4f)
					continue;
				const float time = std::clamp(-Dot(missile.Position - point, missile.Velocity) / speedSquared, 0.0f, missile.Lifetime);
				if (time < 1.2f && Length(missile.Position + missile.Velocity * time - point) < missile.Radius + PlayerRadius + 0.3f)
					value -= 0.8f;
			}
			value -= 0.05f * Length(point - m_Position);
			if (m_HasGoal && LengthSquared(point - m_Goal) < 0.64f)
				value += 0.15f;
			if (arena.Footing((point + m_Position) * 0.5f) < 0.3f)
				value -= 1.0f;
			return value;
		};
		Vec2 best = m_Position;
		float bestScore = score(m_Position);
		for (const float reach : { 1.2f, 2.4f, 3.6f })
			for (uint32_t step = 0; step < 16; step++)
			{
				const Vec2 point = m_Position + FromAngle(2.0f * Pi * (float(step) + (reach > 2.0f ? 0.5f : 0.0f)) / 16.0f) * reach;
				if (const float value = score(point); value > bestScore)
				{
					bestScore = value;
					best = point;
				}
			}
		m_Goal = best;
		m_HasGoal = true;
	}

	void BotBrain::Think(const World& world, const BotArena& arena)
	{
		ChooseTarget(arena);
		ChooseGoal(world, arena);
	}

	void BotBrain::Steer(PlayerInput& input) const
	{
		if (m_SidestepTime > 0.0f)
		{
			input.Move = m_Sidestep;
			return;
		}
		const Vec2 offset = m_Goal - m_Position;
		const float distance = Length(offset);
		Vec2 move = distance > 0.2f ? offset / std::max(distance, 0.6f) : Vec2();
		if (const Rival* target = FindRival(m_Target); target && LengthSquared(target->Position - m_Position) < 81.0f)
		{
			const Vec2 toward = Normalize(target->Position - m_Position);
			move += Vec2(-toward.y, toward.x) * (0.45f * m_Strafe);
		}
		input.Move = ClampLength(move, 1.0f);
	}

	void BotBrain::Update(World& world, const BotArena& arena, BotTally& tally)
	{
		const float dt = world.GetTickSeconds();
		m_Time += dt;
		m_TickSeconds = dt;
		const Entity self = world.FindPlayer(m_PlayerId);
		if (!self.IsValid())
			return;
		const BrawlStatus& brawl = world.GetMatch().GetBrawl();
		if (brawl.Phase != m_Phase || brawl.Round != m_Round)
		{
			m_Phase = brawl.Phase;
			m_Round = brawl.Round;
			m_PhaseTime = 0.0f;
			m_Readied = false;
			m_ReadyDelay = m_Profile.Patient ? 1.0f + 3.5f * m_Random.Float() : 0.0f;
			m_CardDelay = m_Profile.Patient ? 1.5f + 3.5f * m_Random.Float() : 0.0f;
			m_Casting = -1;
			m_HasGoal = false;
			m_Target = NoPlayer;
			m_Seen.clear();
			m_FollowSlot = -1;
			m_ComboArmed = m_Random.Float() < ParamsOf(m_Profile.Skill).Combo;
		}
		m_PhaseTime += dt;
		Perceive(world, self);
		Lobby(world, self, brawl);

		PlayerInput input;
		input.Aim = m_Aim;
		input.AimDistance = m_AimDistance;
		m_SidestepTime = std::max(m_SidestepTime - dt, 0.0f);
		m_StrafeTime -= dt;
		if (m_StrafeTime <= 0.0f)
		{
			m_StrafeTime = 0.6f + 0.8f * m_Random.Float();
			m_Strafe = m_Random.Float() < 0.5f ? -1.0f : 1.0f;
		}
		const bool fighting = brawl.Phase == BrawlPhase::Fight && m_Alive && m_State && m_Traits && arena.IsReady();
		if (fighting)
		{
			if (m_State->CastSlot < 0 && m_Casting >= 0 && m_PhaseTime > 0.0f)
				m_Casting = -1;
			Erupt(arena, input);
			Barrage(input);
			const bool urgent = Escape(world, arena, input) || Recover(arena, input) || Evade(world, arena, input);
			if (!urgent)
				PressCombo(world, arena, input);
			if (!urgent)
				Command(input);
			const bool holding = !urgent && FollowUp(arena, input, tally);
			m_Think -= dt;
			if (m_Think <= 0.0f || !m_HasGoal)
			{
				const SkillParams& params = ParamsOf(m_Profile.Skill);
				m_Think = params.ThinkInterval * (0.8f + 0.4f * m_Random.Float());
				Think(world, arena);
				if (!urgent && !holding && m_State->CastSlot < 0 && (input.Buttons & ~uint8_t(InputButton::Dodge)) == 0)
				{
					Option chosen;
					for (uint32_t slot = 0; slot < AbilitySlots; slot++)
						if (const Option option = PlanCast(world, arena, slot); option.Score > chosen.Score)
							chosen = option;
					if (chosen.Slot >= 0 && chosen.Score > 0.0f)
					{
						Cast(input, uint32_t(chosen.Slot), chosen.Aim, chosen.Distance, chosen.Charge);
						m_CastTarget = chosen.Target;
						if (chosen.Target != NoPlayer)
							m_Engaged = m_Time;
						m_CastOffset = chosen.Point;
						const AbilityDef& def = GetAbility(SpellIn(uint32_t(chosen.Slot)));
						if (def.Kind == AbilityKind::Ground && def.Push < 0.0f)
						{
							m_FollowSlot = chosen.FollowSlot;
							m_FollowUntil = m_Time + m_Traits->Skills[size_t(chosen.Slot)].CastTime + def.ImpactDelay + 0.3f;
							m_ComboArmed = m_Random.Float() < params.Combo;
						}
					}
				}
			}
			if (!urgent)
				Steer(input);
			if (m_State->IsShaded() && m_Time < m_GlideUntil && LengthSquared(m_Glide - m_Position) > 0.09f)
				input.Move = Normalize(m_Glide - m_Position);
			const bool charging = m_State->CastSlot >= 0 && m_Casting == m_State->CastSlot && IsCharged(m_Traits->Skills[size_t(m_Casting)]);
			if (charging && m_Time < m_ChargeUntil)
				input.Buttons |= uint8_t(SlotButton(uint32_t(m_Casting)));
			if (m_State->CastSlot >= 0 && m_Casting == m_State->CastSlot && IsGuard(m_Traits->Skills[size_t(m_Casting)]) && m_Time < m_GuardUntil)
				input.Buttons |= uint8_t(SlotButton(uint32_t(m_Casting)));
			if (m_State->CastSlot >= 0 && m_Casting >= 0)
			{
				const AbilityDef& def = GetAbility(ComboStepOf(*m_State, *m_Traits, uint32_t(m_Casting)));
				const Rival* target = FindRival(m_CastTarget);
				const float lead = charging ? std::max(m_ChargeUntil - m_Time, 0.0f) : m_State->CastTimer;
				const float speed = charging ? m_ChargeSpeed : def.Id == AbilityId::FrostRift ? RiftSpeed : def.ProjectileSpeed;
				if (target && (def.Kind == AbilityKind::Projectile || def.Kind == AbilityKind::Melee || def.Kind == AbilityKind::Ground))
				{
					const Vec2 point = def.Kind == AbilityKind::Ground && def.Id != AbilityId::FrostRift ? target->Position + m_CastOffset : def.Kind != AbilityKind::Melee ? Lead(*target, lead, speed) : target->Position + target->Velocity * lead;
					const Vec2 offset = point - m_Position;
					input.Aim = AngleOf(offset) + m_CastNoise;
					input.AimDistance = std::clamp(Length(offset) * m_CastStretch, 0.0f, MaxAimDistance);
				}
				else
				{
					input.Aim = m_CastAim;
					input.AimDistance = m_CastDistance;
				}
			}
		}
		else if (m_Alive && (brawl.Phase == BrawlPhase::Draft || brawl.Phase == BrawlPhase::Pick))
		{
			m_Wander -= dt;
			if (!m_HasGoal || m_Wander <= 0.0f || LengthSquared(m_Goal - m_Position) < 0.25f)
			{
				m_Goal = brawl.Plan.Center + FromAngle(m_Random.Float() * 2.0f * Pi) * (brawl.Plan.StartRadius * 0.45f * std::sqrt(m_Random.Float()));
				m_HasGoal = true;
				m_Wander = WanderSeconds * (0.6f + 0.8f * m_Random.Float());
			}
			const Vec2 offset = m_Goal - m_Position;
			input.Move = LengthSquared(offset) > 0.25f ? Normalize(offset) * 0.45f : Vec2();
			input.Aim = AngleOf(LengthSquared(offset) > 1e-4f ? offset : Vec2(1.0f, 0.0f));
		}
		else if (m_Alive)
			input.Aim = AngleOf(brawl.Plan.Center - m_Position);
		m_Aim = input.Aim;
		m_AimDistance = input.AimDistance;
		input.Sequence = ++m_Sequence;
		input.ViewTick = world.GetTick();
		input.ViewFraction = 0;
		std::array<AbilityId, AbilitySlots> spells{};
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			spells[slot] = SpellIn(slot);
		const PlayerActions actions = world.ApplyPlayerInput(self, input);
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (actions.HasReleased(slot) && size_t(spells[slot]) < tally.Casts.size())
				tally.Casts[size_t(spells[slot])]++;
		if (actions.Dodged)
			tally.Dodges++;
	}

	void BotSquad::Add(uint32_t playerId, const BotProfile& profile)
	{
		Remove(playerId);
		m_Brains.emplace_back(playerId, profile);
		m_Tallies.emplace_back();
	}

	void BotSquad::Remove(uint32_t playerId)
	{
		for (size_t i = 0; i < m_Brains.size(); i++)
			if (m_Brains[i].GetPlayerId() == playerId)
			{
				m_Brains.erase(m_Brains.begin() + ptrdiff_t(i));
				m_Tallies.erase(m_Tallies.begin() + ptrdiff_t(i));
				return;
			}
	}

	bool BotSquad::Contains(uint32_t playerId) const
	{
		return std::any_of(m_Brains.begin(), m_Brains.end(), [&](const BotBrain& brain) { return brain.GetPlayerId() == playerId; });
	}

	const BotTally* BotSquad::FindTally(uint32_t playerId) const
	{
		for (size_t i = 0; i < m_Brains.size(); i++)
			if (m_Brains[i].GetPlayerId() == playerId)
				return &m_Tallies[i];
		return nullptr;
	}

	void BotSquad::Update(World& world)
	{
		if (m_Brains.empty() || world.GetMode() != GameMode::Brawl)
			return;
		m_Arena.Update(world);
		for (size_t i = 0; i < m_Brains.size(); i++)
			m_Brains[i].Update(world, m_Arena, m_Tallies[i]);
	}
}
