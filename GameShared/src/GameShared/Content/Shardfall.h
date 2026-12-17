#pragma once
#include "GameShared/Content/Boons.h"
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/GameMode.h"
#include "GameShared/Content/Masters.h"
#include "GameShared/Content/Path.h"
#include "GameShared/Content/RunMap.h"
#include "GameShared/Content/RunItems.h"
#include "GameShared/Content/Runes.h"
#include "GameShared/World/Level.h"
#include "GameShared/Entity/Components.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <span>

namespace Game
{
	inline constexpr uint32_t ShardfallMaxPlayers = 4;
	inline constexpr uint32_t ShardfallEnemyCap = 96;
	inline constexpr size_t MasterEnemyCap = 64;
	inline constexpr float ActSeconds = 420.0f;
	inline constexpr float ScalingActSeconds = 270.0f;
	inline constexpr float RunDamagePerMinute = 0.012f;
	inline constexpr float MasterDamagePerMinute = 0.03f;
	inline constexpr float NextWaveLeft = 0.6f;
	inline constexpr uint8_t RunActs = 3;
	inline constexpr float RespiteSeconds = 45.0f;
	inline constexpr float GateRadius = 2.6f;
	inline constexpr float RiftHoldSeconds = 1.5f;
	inline constexpr float GuardianSpread = 5.5f;
	inline constexpr float GuardianHealth = 4.0f;
	inline constexpr float EscortHealth = 2.0f;
	inline constexpr uint8_t GuardianCount = 3;
	inline constexpr uint32_t EliteWorth = 2;
	inline constexpr float EliteFighterHealth = 2.5f;
	inline constexpr float EliteFighterDamage = 1.15f;
	inline constexpr uint8_t ActEncounters = 7;
	inline constexpr float FirstLull = 3.0f;
	inline constexpr float EncounterLull = 4.0f;
	inline constexpr float EncounterTimeout = 75.0f;
	inline constexpr float EncounterSpread = 2.2f;
	inline constexpr uint32_t ClearWorth = 12;
	inline constexpr uint32_t ClearWorthPerTier = 10;
	inline constexpr uint8_t ChestEvery = 3;
	inline constexpr uint32_t FighterOnlyGoal = 3;
	inline constexpr float ReinforceSeconds = 8.0f;
	inline constexpr uint32_t ReinforceCrawlers = 3;
	inline constexpr uint8_t ReinforceWaves = 2;
	inline constexpr uint32_t EncounterCrowd = 10;
	inline constexpr uint32_t EncounterCrowdPerPlayer = 4;
	inline constexpr uint32_t ClearStragglers = 2;
	inline constexpr float AscensionRadius = 4.5f;
	inline constexpr float AscensionStun = 0.5f;
	inline constexpr float ReviveBurstRadius = 3.5f;
	inline constexpr float ReviveBurstStun = 2.0f;
	inline constexpr float PickupReach = 14.0f;
	inline constexpr float BombEliteShare = 0.25f;
	inline constexpr float FrostSeconds = 4.0f;
	inline constexpr float PickupLifetime = 40.0f;
	inline constexpr float ChestLifetime = 90.0f;
	inline constexpr float MagnetChance = 0.005f;
	inline constexpr float BombChance = 0.004f;
	inline constexpr float FrostChance = 0.003f;
	inline constexpr float ReviveSeconds = 3.0f;
	inline constexpr float ReviveRange = 2.2f;
	inline constexpr float ReviveDecay = 0.5f;
	inline constexpr float ReviveHealth = 0.3f;
	inline constexpr float ReviveProtection = 2.0f;
	inline constexpr uint8_t SoloRevives = 0;
	inline constexpr float WipeSeconds = 2.0f;
	inline constexpr float RunEndSeconds = 120.0f;
	inline constexpr uint8_t RunRerolls = 2;
	inline constexpr uint8_t RunBanishes = 1;
	inline constexpr float BossHeal = 0.3f;
	inline constexpr uint8_t MaxSpellRank = 5;
	inline constexpr uint32_t RunStartSpells = 2;
	inline constexpr uint32_t RunSpellSlots = BrawlSlots;
	inline constexpr float RankDamage = 0.25f;
	inline constexpr float RunMana = 100.0f;
	inline constexpr float RunManaRegen = 10.0f;
	inline constexpr float RunKillMana = 5.0f;
	inline constexpr float RunMoveSpeed = 4.5f;
	inline constexpr float RunDodgeCooldown = 1.0f;
	inline constexpr uint8_t RunDodgeCharges = 1;
	inline constexpr float RunDodgeGuard = 0.2f;
	inline constexpr float RunCastScale = 0.75f;
	inline constexpr float RuneManaCap = 2.0f;
	inline constexpr uint16_t InsightBase = 5;
	inline constexpr uint16_t InsightChampion = 3;
	inline constexpr uint8_t MaxBankedOffers = 60;
	inline constexpr float ShardfallPlayerCrowd = 0.35f;
	inline constexpr float SocketNearest = 12.0f;
	inline constexpr float SocketFarthest = 16.0f;
	inline constexpr float SproutSeconds = 0.8f;
	inline constexpr float MasterRiseSeconds = 1.1f;
	inline constexpr float BroodReach = 5.0f;
	inline constexpr float BroodInterval = 6.0f;
	inline constexpr size_t BroodCrowdCap = 20;
	inline constexpr float ShieldScale = 0.5f;
	inline constexpr float EggHatchSeconds = 4.0f;
	inline constexpr float BurrowSeconds = 15.0f;
	inline constexpr float BurrowWarning = 0.9f;
	inline constexpr uint32_t RubyShards = 6;
	inline constexpr float OrbMagnet = 4.0f;
	inline constexpr float OrbRecall = 45.0f;
	inline constexpr float ShardsPerWorth = 0.04f;

	enum class RunPhase : uint8_t
	{
		Act,
		Gate,
		Boss,
		Respite,
		Victory,
		Defeat,
	};

	inline bool IsRunOver(RunPhase phase)
	{
		return phase == RunPhase::Victory || phase == RunPhase::Defeat;
	}

	struct RunStatus
	{
		RunPhase Phase = RunPhase::Act;
		uint8_t Act = 1;
		float ActClock = 0.0f;
		float RunClock = 0.0f;
		float PhaseClock = 0.0f;
		uint16_t Alive = 0;
		uint16_t Goal = 0;
		uint16_t Rooms = 0;
		uint8_t Guardians = 0;
		uint8_t Rift = 0;
		bool Paused = false;
		uint8_t Wave = 0;
		uint8_t Waves = 0;
		float Lull = 0.0f;
		uint8_t Room = NoRoom;
		uint64_t Route = 0;
		bool Cleared = false;
		float RoomClock = 0.0f;
		float Par = 0.0f;
		RoomMedal Medal = RoomMedal::None;
		float Momentum = 0.0f;
		std::array<uint8_t, DoorSlots> Votes{};
		uint16_t Golds = 0;
		uint32_t Champion = 0;
		uint8_t ChampionPhase = 0;
		bool Fighting = false;
		bool DoorsPlaced = false;
		std::array<Vec2, DoorSlots> Doors{};
		uint16_t Insight = 0;
		uint8_t InsightLevel = 0;
	};

	inline uint16_t InsightGoal(uint8_t level)
	{
		return uint16_t(InsightBase + level);
	}

	inline Vec2 DoorAt(const std::vector<Vec2>& doors, const RunStatus& run, uint8_t slot)
	{
		return run.DoorsPlaced ? run.Doors[slot] : doors[slot];
	}

	inline constexpr float RoomDepthMinutes = 1.1f;
	inline constexpr uint32_t ExtraEncounterDepth = 4;

	inline float RoomMinutes(uint8_t act, uint8_t room)
	{
		return float((std::max<uint8_t>(act, 1) - 1) * MapLayers + (room != NoRoom ? RoomLayer(room) : 0)) * RoomDepthMinutes;
	}

	inline uint32_t RoomEncounters(uint8_t act, uint8_t room)
	{
		return 1u + (uint32_t(std::max<uint8_t>(act, 1) - 1) + RoomLayer(room) >= ExtraEncounterDepth ? 1u : 0u);
	}

	struct EncounterMember
	{
		EntityKind Kind = EntityKind::QuartzCrawler;
		uint8_t Count = 0;
	};

	struct EncounterDef
	{
		const char* Name = "";
		uint8_t Tier = 1;
		std::array<EncounterMember, 4> Members{};
	};

	inline constexpr EncounterDef Encounters[] = {
		{ "A lone duelist and its crawlers", 1, { { { EntityKind::CrystalDuelist, 1 }, { EntityKind::QuartzCrawler, 8 } } } },
		{ "Two archers in the rocks", 1, { { { EntityKind::ShardArcher, 2 }, { EntityKind::QuartzCrawler, 6 }, { EntityKind::JadeCrawler, 1 } } } },
		{ "A prism mage and its pouncers", 1, { { { EntityKind::PrismMage, 1 }, { EntityKind::JadeCrawler, 3 }, { EntityKind::QuartzCrawler, 4 } } } },
		{ "A duelist with two archers", 2, { { { EntityKind::CrystalDuelist, 1 }, { EntityKind::ShardArcher, 2 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "Blade and prism", 2, { { { EntityKind::CrystalDuelist, 1 }, { EntityKind::PrismMage, 1 }, { EntityKind::QuartzCrawler, 6 }, { EntityKind::JadeCrawler, 2 } } } },
		{ "Twin duelists", 2, { { { EntityKind::CrystalDuelist, 2 }, { EntityKind::SapphireCrawler, 2 }, { EntityKind::QuartzCrawler, 4 } } } },
		{ "Crossfire", 3, { { { EntityKind::ShardArcher, 2 }, { EntityKind::PrismMage, 1 }, { EntityKind::JadeCrawler, 3 }, { EntityKind::QuartzCrawler, 4 } } } },
		{ "The vanguard", 3, { { { EntityKind::CrystalDuelist, 2 }, { EntityKind::ShardArcher, 1 }, { EntityKind::QuartzCrawler, 8 } } } },
		{ "The brood's guard", 3, { { { EntityKind::AmethystCrawler, 1 }, { EntityKind::CrystalDuelist, 1 }, { EntityKind::ShardArcher, 1 }, { EntityKind::JadeCrawler, 3 } } } },
		{ "A warband", 4, { { { EntityKind::CrystalDuelist, 2 }, { EntityKind::ShardArcher, 2 }, { EntityKind::PrismMage, 1 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "The coven", 4, { { { EntityKind::PrismMage, 2 }, { EntityKind::CrystalDuelist, 1 }, { EntityKind::SapphireCrawler, 2 }, { EntityKind::QuartzCrawler, 5 } } } },
		{ "Ruby vanguard", 4, { { { EntityKind::CrystalDuelist, 1 }, { EntityKind::ShardArcher, 2 }, { EntityKind::RubyCrawler, 2 }, { EntityKind::QuartzCrawler, 5 } } } },
		{ "A geode brute wakes", 1, { { { EntityKind::GeodeBrute, 1 }, { EntityKind::QuartzCrawler, 7 } } } },
		{ "Mirror moths", 1, { { { EntityKind::MirrorMoth, 2 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "A lens in the dark", 1, { { { EntityKind::LensWisp, 1 }, { EntityKind::QuartzCrawler, 6 }, { EntityKind::JadeCrawler, 1 } } } },
		{ "Brute and bow", 2, { { { EntityKind::GeodeBrute, 1 }, { EntityKind::ShardArcher, 1 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "Lens and blade", 2, { { { EntityKind::LensWisp, 1 }, { EntityKind::CrystalDuelist, 1 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "Glass wings", 2, { { { EntityKind::MirrorMoth, 2 }, { EntityKind::ShardArcher, 1 }, { EntityKind::JadeCrawler, 2 }, { EntityKind::QuartzCrawler, 3 } } } },
		{ "The obelisk's ward", 3, { { { EntityKind::ShardObelisk, 1 }, { EntityKind::CrystalDuelist, 1 }, { EntityKind::ShardArcher, 1 }, { EntityKind::QuartzCrawler, 6 } } } },
		{ "Lens battery", 3, { { { EntityKind::LensWisp, 2 }, { EntityKind::GeodeBrute, 1 }, { EntityKind::QuartzCrawler, 5 } } } },
		{ "Mirror and prism", 3, { { { EntityKind::MirrorMoth, 1 }, { EntityKind::PrismMage, 1 }, { EntityKind::CrystalDuelist, 1 }, { EntityKind::QuartzCrawler, 4 } } } },
		{ "The obelisk shrine", 4, { { { EntityKind::ShardObelisk, 1 }, { EntityKind::CrystalDuelist, 2 }, { EntityKind::LensWisp, 1 }, { EntityKind::QuartzCrawler, 5 } } } },
		{ "Siege line", 4, { { { EntityKind::GeodeBrute, 2 }, { EntityKind::LensWisp, 1 }, { EntityKind::ShardArcher, 1 }, { EntityKind::QuartzCrawler, 4 } } } },
		{ "The glass court", 4, { { { EntityKind::MirrorMoth, 2 }, { EntityKind::PrismMage, 1 }, { EntityKind::ShardObelisk, 1 }, { EntityKind::QuartzCrawler, 5 } } } },
	};

	inline constexpr EncounterDef VeyraEncounters[] = {
		{ "Frost hounds on the shore", 1, { { { EntityKind::FrostHound, 3 } } } },
		{ "A sworn duelist and its archer", 1, { { { EntityKind::IceDuelist, 1 }, { EntityKind::RimeArcher, 1 } } } },
		{ "Two rime archers and a hound", 1, { { { EntityKind::RimeArcher, 2 }, { EntityKind::FrostHound, 1 } } } },
		{ "A mender and her blade", 1, { { { EntityKind::IceDuelist, 1 }, { EntityKind::RimeMender, 1 } } } },
		{ "The hunting pack", 2, { { { EntityKind::FrostHound, 3 }, { EntityKind::RimeArcher, 1 } } } },
		{ "Blades and bows", 2, { { { EntityKind::IceDuelist, 2 }, { EntityKind::RimeArcher, 1 } } } },
		{ "A mended line", 2, { { { EntityKind::IceDuelist, 1 }, { EntityKind::RimeArcher, 1 }, { EntityKind::RimeMender, 1 } } } },
		{ "A herald's vanguard", 2, { { { EntityKind::FrostHerald, 1 }, { EntityKind::IceDuelist, 1 }, { EntityKind::FrostHound, 2 } } } },
		{ "The rime line", 3, { { { EntityKind::RimeArcher, 3 }, { EntityKind::IceDuelist, 1 }, { EntityKind::RimeMender, 1 } } } },
		{ "Herald and hounds", 3, { { { EntityKind::FrostHerald, 1 }, { EntityKind::FrostHound, 4 }, { EntityKind::RimeArcher, 1 } } } },
		{ "Veyra's vanguard", 3, { { { EntityKind::IceDuelist, 2 }, { EntityKind::RimeArcher, 2 }, { EntityKind::RimeMender, 1 } } } },
		{ "A frozen choir", 3, { { { EntityKind::FrostHerald, 1 }, { EntityKind::RimeMender, 1 }, { EntityKind::IceDuelist, 2 } } } },
		{ "The glacier guard", 4, { { { EntityKind::IceDuelist, 3 }, { EntityKind::RimeArcher, 2 }, { EntityKind::FrostHerald, 1 } } } },
		{ "The white hunt", 4, { { { EntityKind::FrostHound, 5 }, { EntityKind::FrostHerald, 1 }, { EntityKind::RimeArcher, 1 } } } },
		{ "A frozen phalanx", 4, { { { EntityKind::IceDuelist, 2 }, { EntityKind::RimeArcher, 2 }, { EntityKind::RimeMender, 1 }, { EntityKind::FrostHerald, 1 } } } },
		{ "Winter's court", 4, { { { EntityKind::IceDuelist, 2 }, { EntityKind::RimeMender, 2 }, { EntityKind::RimeArcher, 2 } } } },
	};

	inline constexpr EntityKind VeyraMinions[] = { EntityKind::IceDuelist, EntityKind::RimeArcher, EntityKind::FrostHound, EntityKind::RimeMender, EntityKind::FrostHerald };

	inline std::span<const EncounterDef> EncountersFor(MasterId master)
	{
		return master == MasterId::Veyra ? std::span<const EncounterDef>(VeyraEncounters) : std::span<const EncounterDef>(Encounters);
	}

	inline std::span<const EntityKind> MinionsOf(MasterId master)
	{
		return master == MasterId::Veyra ? std::span<const EntityKind>(VeyraMinions) : std::span<const EntityKind>();
	}

	inline bool IsMasterMinion(EntityKind kind)
	{
		return std::find(std::begin(VeyraMinions), std::end(VeyraMinions), kind) != std::end(VeyraMinions);
	}

	inline constexpr MapKind ActArenas[] = { MapKind::ProvingHollow, MapKind::CrystalQuarry, MapKind::GlassTerrace };
	static_assert(std::size(ActArenas) == RunActs);

	inline MapKind ArenaForAct(uint8_t act)
	{
		return ActArenas[std::clamp<uint8_t>(act, 1, RunActs) - 1];
	}

	inline constexpr uint8_t MidActElite = 3;
	inline constexpr float FighterToughness = 1.3f;
	inline constexpr float FighterPace = 1.3f;

	inline uint32_t EncounterAffixes(uint8_t act, uint32_t index)
	{
		if (index + 1u == ActEncounters)
			return act >= 3 ? 2u : 1u;
		return act >= 2 && index == MidActElite ? 1u : 0u;
	}

	inline uint32_t GuardianAffixes(uint8_t act)
	{
		return std::min<uint32_t>(std::max<uint8_t>(act, 1) - 1u, 2u);
	}

	inline uint8_t EncounterTier(uint8_t act, uint32_t index)
	{
		return uint8_t(std::min<uint32_t>(1u + index * 3u / (ActEncounters - 1u) + (std::max<uint8_t>(act, 1) - 1u), 4u));
	}

	inline float FighterHealth(float minutes, uint32_t players)
	{
		return FighterToughness * (1.0f + 0.12f * minutes) * (1.0f + 0.4f * float(std::max(players, 1u) - 1));
	}

	inline constexpr EntityKind RunOnlyKinds[] = { EntityKind::QuartzCrawler, EntityKind::JadeCrawler, EntityKind::SapphireCrawler, EntityKind::RubyCrawler, EntityKind::AmethystCrawler, EntityKind::PrismaticCrawler, EntityKind::CrystalDuelist, EntityKind::ShardArcher, EntityKind::PrismMage, EntityKind::GeodeBrute, EntityKind::MirrorMoth, EntityKind::LensWisp, EntityKind::ShardObelisk };
	inline constexpr uint8_t RandomAffix = 7;
	inline constexpr uint8_t MaxStartMinute = 20;
	inline constexpr uint8_t MaxStartLevel = 30;
	inline constexpr uint16_t MaxSpawnRate = 300;
	inline constexpr uint16_t MinShardRate = 25;
	inline constexpr uint16_t MaxShardRate = 500;
	inline constexpr float RunWaterDamagePerSecond = 12.0f;
	inline constexpr float RunWaterEnemyFraction = 0.08f;
	inline constexpr float RunHazardTickSeconds = 0.25f;

	struct RunRules
	{
		uint8_t StartMinute = 0;
		uint8_t StartLevel = 1;
		uint16_t Spawns = 100;
		uint16_t ShardRate = 100;
		uint8_t Only = 0;
		uint8_t Affix = 0;
		bool Immortal = false;
		bool Endless = false;
		bool AllRunes = false;
		MasterId Master = MasterId::None;
		uint32_t Seed = 0;

		bool operator==(const RunRules&) const = default;
	};

	inline bool UsesRooms(const RunRules& rules)
	{
		return rules.Master != MasterId::None || (!rules.Endless && rules.Only == 0 && rules.Spawns > 0);
	}

	inline uint8_t ActsFor(const RunRules& rules)
	{
		return rules.Master != MasterId::None ? uint8_t(1) : RunActs;
	}

	inline constexpr MapKind RoomMaps[] = { MapKind::HollowRoom, MapKind::QuarryRoom, MapKind::TerraceRoom };
	static_assert(std::size(RoomMaps) == RunActs);

	inline MapKind RoomMapFor(MasterId master, uint8_t act, uint8_t room, RoomKind kind)
	{
		if (master != MasterId::None)
		{
			const MasterDef& def = GetMaster(master);
			return kind == RoomKind::Guardian ? def.Sanctum : def.Zones[MasterZone(RoomLayer(room), def.Rooms)];
		}
		return kind == RoomKind::Guardian ? ArenaForAct(act) : RoomMaps[std::clamp<uint8_t>(act, 1, RunActs) - 1];
	}

	inline uint32_t RoomLevelSeed(uint32_t runSeed, uint8_t act, const ActMap& map, uint8_t room)
	{
		return RoomSeed(runSeed, act, room, DoorMaskOf(map, room), IsCalmRoom(map.At(room).Kind));
	}

	struct RoomPlace
	{
		uint8_t Act = 0;
		uint8_t Room = NoRoom;
	};

	inline RoomPlace FindRoom(uint32_t runSeed, uint32_t mapSeed, MasterId master = MasterId::None)
	{
		for (uint8_t act = 1; act <= (master != MasterId::None ? 1 : RunActs); act++)
		{
			const ActMap map = MakeActMap(runSeed, act, master);
			for (uint8_t room = 0; room < MapRooms; room++)
				if (map.At(room).Exists() && RoomLevelSeed(runSeed, act, map, room) == mapSeed)
					return { act, room };
		}
		return {};
	}

	inline void PrepareRunSession(MapKind& map, uint32_t& mapSeed, RunRules& run)
	{
		if (run.Seed == 0)
			run.Seed = mapSeed | 1u;
		if (!UsesRooms(run))
			return;
		const ActMap first = MakeActMap(run.Seed, 1, run.Master);
		map = RoomMapFor(run.Master, 1, 0, first.At(0).Kind);
		mapSeed = RoomLevelSeed(run.Seed, 1, first, 0);
	}

	inline RunRules SanitizeRunRules(RunRules rules)
	{
		rules.StartMinute = std::min(rules.StartMinute, MaxStartMinute);
		rules.StartLevel = std::clamp<uint8_t>(rules.StartLevel, 1, MaxStartLevel);
		rules.Spawns = std::min(rules.Spawns, MaxSpawnRate);
		rules.ShardRate = std::clamp(rules.ShardRate, MinShardRate, MaxShardRate);
		rules.Only = rules.Only > std::size(RunOnlyKinds) ? 0 : rules.Only;
		rules.Affix = rules.Affix > RandomAffix ? 0 : rules.Affix;
		rules.Master = rules.Master >= MasterId::Count ? MasterId::None : rules.Master;
		if (rules.Master != MasterId::None)
		{
			rules.Endless = false;
			rules.Only = 0;
			rules.Spawns = std::max<uint16_t>(rules.Spawns, 1);
		}
		return rules;
	}

	inline uint32_t GetPlayerCap(GameMode mode)
	{
		return mode == GameMode::Shardfall ? ShardfallMaxPlayers : MaxPlayers;
	}

	inline float PartyScale(uint32_t players)
	{
		return 1.0f + ShardfallPlayerCrowd * float(std::max(players, 1u) - 1);
	}

	inline float RunMinutes(uint8_t act, float actClock)
	{
		return (float(std::max<uint8_t>(act, 1) - 1) * ScalingActSeconds + actClock) / 60.0f;
	}

	inline uint32_t GetShardfallPopulation(float actClock, uint32_t players, uint8_t act = 1)
	{
		const float progress = std::clamp(actClock / ActSeconds, 0.0f, 1.0f);
		const float base = 14.0f + 6.0f * float(std::max<uint8_t>(act, 1) - 1);
		return std::min(uint32_t((base + 30.0f * progress) * PartyScale(players) + 0.5f), ShardfallEnemyCap);
	}

	inline float TrashHealth(float minutes, uint32_t players)
	{
		return (0.5f + 0.045f * minutes) * (1.0f + 0.15f * float(std::max(players, 1u) - 1));
	}

	inline bool IsFodder(EntityKind kind)
	{
		return kind == EntityKind::QuartzCrawler;
	}

	using SpellLoadout = std::array<AbilityId, SkillSlots>;

	struct RunSpellDef
	{
		AbilityId Spell = AbilityId::EmberBolt;
		int32_t Damage = 0;
		float Cooldown = 0.0f;
		float Mana = 0.0f;
		const char* Pitch = "";
	};

	inline constexpr RunSpellDef RunSpells[] = {
		{ AbilityId::EmberBolt, 20, 1.06f, 4.5f, "Two quick bolts, then a heavy fireball. Cheap and steady, at range." },
		{ AbilityId::CrystalSword, 21, 0.5f, 4.5f, "A conjured crystal sword. Three lunging strikes; the overhead cleave reaches farthest and hits hardest." },
		{ AbilityId::FrostRift, 16, 0.8f, 4.5f, "A wave of ice spikes that widens as it runs. The far end hits hardest, and the next wave shatters the spikes still standing." },
		{ AbilityId::DarkBolt, 27, 1.1f, 6.0f, "An orb that rolls through a whole pack. Its core hits hard, and its ring grinds and slows everyone inside." },
		{ AbilityId::Comet, 110, 2.5f, 26.0f, "Calls a heavy comet onto your cursor. Slow to land, and the crater hits hard." },
		{ AbilityId::Warp, 0, 4.0f, 15.0f, "Blink a short way to slip out of a pack or line up your area spells." },
		{ AbilityId::GlacialNova, 40, 3.0f, 25.0f, "Frost ripens around you, then erupts on recast. Your panic button and freezer." },
		{ AbilityId::GravityWell, 95, 2.5f, 25.0f, "A void eye pulls a pack together, then bursts." },
		{ AbilityId::ArcLightning, 55, 0.8f, 13.0f, "Lightning that jumps from enemy to enemy through a pack." },
		{ AbilityId::DiamondWard, 0, 10.0f, 30.0f, "Encase yourself in crystal. Shots and shards bounce back at whoever cast them." },
		{ AbilityId::FrostSpear, 34, 0.7f, 15.0f, "Charge a spear that pierces a whole lane, chilling and freezing." },
		{ AbilityId::Eclipse, 52, 1.8f, 20.0f, "Two arcs of energy cut through a pack from both sides and slam together on your cursor." },
		{ AbilityId::ObsidianBlades, 16, 0.9f, 16.0f, "A fan of seven blades. A shotgun for close range." },
		{ AbilityId::StormStrike, 75, 1.5f, 22.0f, "A delayed bolt on your cursor that jumps on. Good on elites and clumps." },
		{ AbilityId::EarthSpike, 120, 2.0f, 24.0f, "A rock spike bursts out of the ground in an angled lane." },
		{ AbilityId::PurpleFireball, 46, 1.5f, 24.0f, "Charge a fireball from orange to violet. Your boss nuke." },
		{ AbilityId::HexShield, 0, 0.6f, 8.0f, "Hold to raise a hex barrier in front of you." },
	};

	inline const RunSpellDef* FindRunSpell(AbilityId spell)
	{
		for (const RunSpellDef& def : RunSpells)
			if (def.Spell == spell)
				return &def;
		return nullptr;
	}

	enum class RunCardKind : uint8_t
	{
		None,
		Spell,
		Rank,
		Boon,
		Service,
		Rune,
	};

	struct RunCard
	{
		RunCardKind Kind = RunCardKind::None;
		uint8_t Id = 0;

		bool IsEmpty() const { return Kind == RunCardKind::None; }
		AbilityId Spell() const { return AbilityId(Id); }
		BoonId Boon() const { return BoonId(Id); }
		RuneId Rune() const { return RuneId(Id); }
		bool operator==(const RunCard&) const = default;
	};

	using RunOffer = std::array<RunCard, CardChoices>;

	inline uint16_t RunStage(uint8_t act, uint8_t room)
	{
		return uint16_t((uint16_t(act) << 8) | (room != NoRoom ? RoomLayer(room) + 1u : 0u));
	}

	struct RunPick
	{
		RunCard Card;
		uint16_t Stage = 0;
	};

	struct RunLoadout
	{
		AbilityId Basic = DefaultBasic;
		SpellLoadout Spells{ AbilityId::Count, AbilityId::Count, AbilityId::Count, AbilityId::Count };
		std::array<uint8_t, AbilitySlots> Ranks{ 1, 1, 1, 1, 1 };
		BoonStacks Boons{};
		RunOffer Offer{};
		uint8_t Offers = 0;
		uint8_t Rerolls = RunRerolls;
		uint8_t Banishes = RunBanishes;
		uint8_t Revives = 0;
		RunCardKind Focus = RunCardKind::None;
		uint8_t Rested = 0;
		uint16_t Shards = 0;
		std::array<RunCard, ShopSlots> Stock{};
		uint8_t Sold = 0;
		uint8_t Wounds = 0;
		uint8_t Draughts = 0;
		std::array<RuneSockets, AbilitySlots> Sockets = EmptyRuneBoard;
		RuneMask Runes = 0;
		PathMask Path = 0;

		bool HasOffer() const { return Offers > 0 && !Offer[0].IsEmpty(); }
		bool operator==(const RunLoadout&) const = default;
	};

	struct RunePlace
	{
		int8_t Slot = -1;
		int8_t Socket = -1;

		bool IsSet() const { return Slot >= 0; }
	};

	inline AbilityId SlotSpell(const RunLoadout& loadout, uint32_t slot)
	{
		return slot == 0 ? loadout.Basic : slot < AbilitySlots ? loadout.Spells[slot - 1] : AbilityId::Count;
	}

	inline uint8_t OpenSockets(const RunLoadout& loadout, uint32_t slot)
	{
		return SlotSpell(loadout, slot) < AbilityId::Count ? SocketsAt(loadout.Ranks[slot]) : uint8_t(0);
	}

	inline RuneMask SlotRunes(const RunLoadout& loadout, uint32_t slot)
	{
		const AbilityId spell = SlotSpell(loadout, slot);
		RuneMask runes = 0;
		for (uint32_t socket = 0; socket < OpenSockets(loadout, slot); socket++)
			if (const RuneId rune = loadout.Sockets[slot][socket]; RuneFits(rune, spell))
				runes |= RuneBit(rune);
		return runes;
	}

	inline RuneMask SocketedRunes(const RunLoadout& loadout)
	{
		RuneMask runes = 0;
		for (const RuneSockets& sockets : loadout.Sockets)
			runes |= SocketMask(sockets);
		return runes;
	}

	inline RuneMask LooseRunes(const RunLoadout& loadout)
	{
		return loadout.Runes & ~SocketedRunes(loadout);
	}

	inline RunePlace FindRune(const RunLoadout& loadout, RuneId rune)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			for (uint32_t socket = 0; socket < MaxSockets; socket++)
				if (rune < RuneId::Count && loadout.Sockets[slot][socket] == rune)
					return { int8_t(slot), int8_t(socket) };
		return {};
	}

	inline bool PathAllows(PathMask path, RuneId rune)
	{
		return !HasPath(path, GetRune(rune).Kind == RuneKind::Modifier ? PathNode::Overcharge : PathNode::Settled);
	}

	inline bool CanSocket(const RunLoadout& loadout, RuneId rune, uint32_t slot, uint32_t socket)
	{
		return PathAllows(loadout.Path, rune) && HasRune(loadout.Runes, rune) && slot < AbilitySlots && socket < OpenSockets(loadout, slot) && RuneFits(rune, SlotSpell(loadout, slot));
	}

	inline bool RuneFitsBuild(const RunLoadout& loadout, RuneId rune)
	{
		if (!PathAllows(loadout.Path, rune))
			return false;
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (RuneFits(rune, SlotSpell(loadout, slot)))
				return true;
		return false;
	}

	inline AbilityId LinkedSpell(const RunLoadout& loadout, uint32_t slot)
	{
		for (uint32_t step = 1; step < AbilitySlots; step++)
		{
			const uint32_t next = (slot + step) % AbilitySlots;
			if (const AbilityId spell = SlotSpell(loadout, next); next != 0 && IsLinkTarget(spell))
				return spell;
		}
		return AbilityId::Count;
	}

	inline float RuneManaScale(RuneMask runes)
	{
		float scale = 1.0f;
		for (const RuneDef& rune : Runes)
			if (HasRune(runes, rune.Id))
				scale += rune.ManaScale - 1.0f;
		return std::min(scale, RuneManaCap);
	}

	inline void ApplyRunes(SkillTraits& skill, RuneMask runes)
	{
		if (skill.IsEmpty() || runes == 0)
			return;
		if (HasRune(runes, RuneId::Multicast))
			skill.ExtraProjectiles = uint8_t(skill.ExtraProjectiles + (skill.Ability == AbilityId::ObsidianBlades ? 4 : 2));
		if (HasRune(runes, RuneId::Pierce))
			skill.ExtraPierce = uint8_t(skill.ExtraPierce + RunePierce);
		if (HasRune(runes, RuneId::Ricochet))
			skill.ExtraChain = uint8_t(skill.ExtraChain + RicochetJumps);
		if (HasRune(runes, RuneId::Enlarge))
			skill.AreaScale *= EnlargeArea;
		if (HasRune(runes, RuneId::Quickcast))
		{
			skill.CastTime *= QuickcastScale;
			skill.ChargeTime *= QuickcastScale;
		}
		skill.ManaCost *= RuneManaScale(runes);
	}

	inline constexpr uint16_t RankPrice = 60;

	inline uint16_t ItemPrice(const RunCard& card, uint8_t draughts = 0)
	{
		switch (card.Kind)
		{
		case RunCardKind::Boon:
			return BoonPrice(card.Boon());
		case RunCardKind::Service:
			return uint16_t(GetService(ServiceId(card.Id)).Price + (ServiceId(card.Id) == ServiceId::Heal ? DraughtPriceStep * draughts : 0));
		case RunCardKind::Rune:
			return RunePrices[std::min<size_t>(size_t(GetRune(card.Rune()).Rarity), std::size(RunePrices) - 1)];
		case RunCardKind::Rank:
			return RankPrice;
		default:
			return 0;
		}
	}

	inline uint16_t ShopPrice(const RunLoadout& loadout, const RunCard& card)
	{
		const uint16_t price = ItemPrice(card, loadout.Draughts);
		return HasPath(loadout.Path, PathNode::Haggler) ? uint16_t(std::max<long>(1, std::lround(float(price) * PathHagglerPrice))) : price;
	}

	inline uint16_t SellPrice(const RunLoadout& loadout, BoonId boon)
	{
		return HasPath(loadout.Path, PathNode::Haggler) ? BoonPrice(boon) : BoonSellPrice(boon);
	}

	inline bool RunCardValid(const RunCard& card)
	{
		switch (card.Kind)
		{
		case RunCardKind::None:
			return true;
		case RunCardKind::Spell:
		case RunCardKind::Rank:
			return card.Id < uint8_t(AbilityId::Count);
		case RunCardKind::Boon:
			return card.Id < uint8_t(BoonId::Count);
		case RunCardKind::Service:
			return card.Id < uint8_t(ServiceId::Count);
		case RunCardKind::Rune:
			return card.Id < uint8_t(RuneId::Count);
		default:
			return false;
		}
	}

	inline RunLoadout MakeRunLoadout(const BrawlSpells& chosen, AbilityId basic = DefaultBasic)
	{
		RunLoadout loadout;
		loadout.Basic = basic;
		for (uint32_t i = 0; i < RunStartSpells && i < chosen.size(); i++)
			if (IsBrawlSpell(chosen[i]) && FindRunSpell(chosen[i]))
				loadout.Spells[i] = chosen[i];
		return loadout;
	}

	inline int32_t FindRunSlot(const RunLoadout& loadout, AbilityId spell)
	{
		if (spell == loadout.Basic)
			return 0;
		for (uint32_t i = 0; i < SkillSlots; i++)
			if (loadout.Spells[i] == spell)
				return int32_t(i + 1);
		return -1;
	}

	inline uint32_t FreeRunSlots(const RunLoadout& loadout)
	{
		return uint32_t(std::count(loadout.Spells.begin(), loadout.Spells.begin() + RunSpellSlots, AbilityId::Count));
	}

	inline bool CanRank(AbilityId spell)
	{
		const RunSpellDef* def = FindRunSpell(spell);
		return def && def->Damage > 0;
	}

	inline uint8_t RankOf(const RunLoadout& loadout, AbilityId spell)
	{
		const int32_t slot = FindRunSlot(loadout, spell);
		return slot >= 0 ? loadout.Ranks[size_t(slot)] : uint8_t(0);
	}

	inline bool IsGuardSpell(AbilityId id)
	{
		const AbilityKind kind = GetAbility(id).Kind;
		return kind == AbilityKind::Ward || kind == AbilityKind::Shield;
	}

	inline bool IsSpellCast(AbilityId id)
	{
		return id < AbilityId::Count && !IsGuardSpell(id) && GetAbility(id).Kind != AbilityKind::Dash;
	}

	inline float RankDamageScale(uint8_t rank)
	{
		return 1.0f + RankDamage * float(std::max<uint8_t>(rank, 1) - 1);
	}

	inline CardMask RunCardsOf(const RunLoadout& loadout)
	{
		return BoonCards(loadout.Boons);
	}

	inline uint32_t SpellFamilies(AbilityId spell)
	{
		if (spell >= AbilityId::Count)
			return 0;
		const AbilityDef& def = GetAbility(spell);
		uint32_t families = 0;
		if (def.Kind == AbilityKind::Projectile)
			families |= 1u << uint32_t(BoonFamily::Volley);
		if (def.Damages == Element::Fire)
			families |= 1u << uint32_t(BoonFamily::Pyre);
		if (def.Damages == Element::Cold)
			families |= 1u << uint32_t(BoonFamily::Frost);
		if (def.Damages == Element::Lightning)
			families |= 1u << uint32_t(BoonFamily::Storm);
		if (spell == AbilityId::ObsidianBlades || spell == AbilityId::GravityWell || spell == AbilityId::EarthSpike || IsBasic(spell) && def.Damages == Element::Physical)
			families |= 1u << uint32_t(BoonFamily::Arcane);
		return families;
	}

	inline uint32_t RunFamiliesOf(const RunLoadout& loadout)
	{
		uint32_t families = BoonFamilies(loadout.Boons) | SpellFamilies(loadout.Basic);
		for (const AbilityId spell : loadout.Spells)
			families |= SpellFamilies(spell);
		return families;
	}

	template <typename Predicate>
	bool HasSpellWhere(const RunLoadout& loadout, Predicate predicate)
	{
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (const AbilityId spell = SlotSpell(loadout, slot); spell < AbilityId::Count && predicate(GetAbility(spell)))
				return true;
		return false;
	}

	inline bool BoonFits(const RunLoadout& loadout, BoonId id)
	{
		const BoonDef& def = GetBoon(id);
		if (id >= BoonId::Count || StackOf(loadout.Boons, id) >= def.Stack)
			return false;
		if (def.Needs != AbilityId::Count && FindRunSlot(loadout, def.Needs) < 0)
			return false;
		switch (id)
		{
		case BoonId::BloodMagic:
			return !HasPath(loadout.Path, PathNode::PyreLord);
		case BoonId::Cryomancy:
		case BoonId::Brittle:
		case BoonId::Shatter:
		case BoonId::AbsoluteZero:
			return HasSpellWhere(loadout, [](const AbilityDef& spell) { return spell.Damages == Element::Cold; });
		case BoonId::Electromancy:
		case BoonId::Static:
			return HasSpellWhere(loadout, [](const AbilityDef& spell) { return spell.Damages == Element::Lightning; });
		case BoonId::ChainReaction:
			return HasSpellWhere(loadout, [](const AbilityDef& spell) { return spell.Chain > 0; });
		case BoonId::ArcaneConduit:
		case BoonId::Recursion:
			return (loadout.Runes & TriggerRunes) != 0;
		case BoonId::EmberStorm:
			return GetAbility(loadout.Basic).Kind == AbilityKind::Projectile;
		case BoonId::WideSigils:
			return HasSpellWhere(loadout, [](const AbilityDef& spell) { return IsAreaSpell(spell.Id); });
		default:
			return true;
		}
	}

	inline const char* BoonText(BoonId id, PathMask path)
	{
		if (HasPath(path, PathNode::PyreLord))
			switch (id)
			{
			case BoonId::DeepWell:
				return "20 more max health.";
			case BoonId::ManaLeech:
				return "Every hit with any spell, your basic included, heals you for half a point, and your damage can heal you half a point a second faster.";
			case BoonId::Efficiency:
				return "Your spells cost 20% less health.";
			case BoonId::Brimming:
				return "Spells cast while you have over 70% of your health deal 50% more damage.";
			case BoonId::Overload:
				return "Your spells deal 60% more damage, but cost 60% more health.";
			case BoonId::Unbound:
				return "Your spells have no cooldowns. Health is the only limit, and spells cost 50% more.";
			case BoonId::EmberStorm:
				return "Your basic spell fires 4 more bolts and deals 30% more damage.";
			default:
				break;
			}
		return GetBoon(id).Text;
	}

	inline bool IsBedrockSpell(AbilityId spell)
	{
		return spell == AbilityId::FrostSpear || spell == AbilityId::PurpleFireball || spell == AbilityId::EarthSpike || spell == AbilityId::GlacialNova || spell == AbilityId::GravityWell;
	}

	inline bool IsHeavySpell(AbilityId spell)
	{
		return IsChargedShot(spell) || spell == AbilityId::DarkBolt || (GetAbility(spell).Kind == AbilityKind::Ground && !IsBasic(spell));
	}

	inline bool IsCloseSpell(AbilityId spell)
	{
		return spell == AbilityId::CrystalSword || spell == AbilityId::ObsidianBlades || spell == AbilityId::GlacialNova || spell == AbilityId::Warp || spell == AbilityId::ArcLightning;
	}

	inline SkillTraits MakeRunSkill(AbilityId id, uint8_t rank = 1)
	{
		SkillTraits skill = MakeBrawlSkill(id, 1.0f);
		if (const RunSpellDef* def = FindRunSpell(id))
		{
			const int32_t base = GetAbility(id).BrawlDamage;
			skill.DamageScale = base > 0 ? float(def->Damage) / float(base) : 1.0f;
			skill.Cooldown = def->Cooldown;
			skill.ManaCost = def->Mana;
		}
		skill.CastTime *= RunCastScale;
		skill.ChargeTime *= RunCastScale;
		rank = std::clamp<uint8_t>(rank, 1, MaxSpellRank);
		skill.Level = rank;
		skill.DamageScale *= RankDamageScale(rank);
		return skill;
	}

	inline void ApplyBoons(SkillTraits& skill, const BoonStacks& boons)
	{
		if (skill.IsEmpty())
			return;
		const AbilityDef& def = GetAbility(skill.Ability);
		const auto count = [&](BoonId id) { return float(StackOf(boons, id)); };
		const bool spell = !IsBasic(skill.Ability) && IsSpellCast(skill.Ability);
		float increased = 1.0f + MightDamage * count(BoonId::Might);
		if (def.Damages == Element::Fire)
			increased += ElementDamage * count(BoonId::Pyromancy);
		if (def.Damages == Element::Cold)
			increased += ElementDamage * count(BoonId::Cryomancy);
		if (def.Damages == Element::Lightning)
			increased += ElementDamage * count(BoonId::Electromancy);
		skill.DamageScale *= increased;
		if (HasBoon(boons, BoonId::GlassCannon))
			skill.DamageScale *= GlassCannonDealt;
		if (HasBoon(boons, BoonId::IronWill))
			skill.DamageScale *= IronWillDealt;
		if (def.Kind == AbilityKind::Projectile)
		{
			uint32_t volley = 0;
			for (const BoonDef& boon : Boons)
				if (boon.Family == BoonFamily::Volley)
					volley += StackOf(boons, boon.Id);
			const uint32_t swarm = HasBoon(boons, BoonId::Swarm) ? volley / SwarmEvery : 0u;
			skill.ExtraProjectiles = uint8_t(skill.ExtraProjectiles + uint32_t(count(BoonId::Multishot)) * (skill.Ability == AbilityId::ObsidianBlades ? 2u : 1u) + swarm);
			skill.ExtraPierce = uint8_t(skill.ExtraPierce + 2u * uint32_t(count(BoonId::Piercing)));
			skill.DamageScale *= 1.0f + VelocityDamage * count(BoonId::Velocity);
			skill.RangeScale *= std::pow(VelocityRange, count(BoonId::Velocity));
		}
		else if (def.Kind == AbilityKind::Ground)
			skill.ExtraProjectiles = uint8_t(skill.ExtraProjectiles + uint32_t(count(BoonId::Multishot)));
		if (IsBasic(skill.Ability) && HasBoon(boons, BoonId::EmberStorm))
		{
			skill.ExtraProjectiles = uint8_t(skill.ExtraProjectiles + EmberStormShots);
			skill.DamageScale *= EmberStormDamage;
			skill.ManaCost *= EmberStormCost;
		}
		if (def.Chain > 0)
			skill.ExtraChain = uint8_t(skill.ExtraChain + ChainReactionJumps * uint32_t(count(BoonId::ChainReaction)));
		if (IsAreaSpell(skill.Ability))
			skill.AreaScale = GrowArea(skill.AreaScale, 1.0f + WideArea * count(BoonId::WideSigils));
		const float quick = std::pow(QuickHandsScale, count(BoonId::QuickHands));
		skill.CastTime *= quick;
		skill.ChargeTime *= quick;
		skill.Cooldown *= quick;
		skill.ManaCost *= std::pow(EfficiencyScale, count(BoonId::Efficiency));
		if (!spell)
			return;
		if (HasBoon(boons, BoonId::Overload))
		{
			skill.DamageScale *= OverloadDamage;
			skill.ManaCost *= OverloadCost;
		}
		if (HasBoon(boons, BoonId::Unbound))
		{
			skill.Cooldown = std::min(skill.Cooldown, UnboundCooldown);
			skill.ManaCost *= UnboundCost;
		}
	}

	inline void FinishRunSkill(SkillTraits& skill, const RunLoadout& loadout)
	{
		if (skill.IsEmpty())
			return;
		if (HasBoon(loadout.Boons, BoonId::Concentration) && GetAbility(skill.Ability).Kind == AbilityKind::Projectile && skill.ExtraProjectiles > 0)
		{
			skill.DamageScale *= 1.0f + ConcentrationDamage * float(skill.ExtraProjectiles);
			skill.ExtraProjectiles = 0;
		}
		const auto path = [&](PathNode node) { return HasPath(loadout.Path, node); };
		const AbilityDef& def = GetAbility(skill.Ability);
		float increased = 1.0f;
		if (path(PathNode::Kindled) && def.Damages == Element::Fire)
			increased += PathBiasDamage;
		if (path(PathNode::Bedrock) && IsBedrockSpell(skill.Ability))
			increased += PathBiasDamage;
		if (path(PathNode::CloseQuarters) && IsCloseSpell(skill.Ability))
			increased += PathBiasDamage;
		if (path(PathNode::HeavyHand) && IsHeavySpell(skill.Ability))
			increased += PathBiasDamage;
		if (path(PathNode::Collector))
			increased += PathCollectorDamage * float(std::count_if(loadout.Boons.begin(), loadout.Boons.end(), [](uint8_t stack) { return stack > 1; }));
		skill.DamageScale *= increased;
		if (path(PathNode::GlassEdge))
			skill.DamageScale *= PathGlassDealt;
		if (path(PathNode::Settled) && IsAreaSpell(skill.Ability))
			skill.DamageScale *= PathSettledBlast;
		if (path(PathNode::Demolitionist) && def.Kind == AbilityKind::Ground)
			skill.AreaScale = GrowArea(skill.AreaScale, PathBiasArea);
		if (path(PathNode::QuickStudy))
		{
			skill.CastTime *= PathStudyHaste;
			skill.ChargeTime *= PathStudyHaste;
			skill.Cooldown *= PathStudyHaste;
		}
		if (path(PathNode::PyreLord))
		{
			skill.DamageScale *= PathPyreDamage;
			if (IsBasic(skill.Ability))
				skill.ManaCost = 0.0f;
		}
	}

	inline SkillTraits MakeSlotSkill(const RunLoadout& loadout, uint32_t slot, AbilityId spell)
	{
		SkillTraits skill = spell < AbilityId::Count && (IsBasic(spell) || IsBrawlSpell(spell)) ? MakeRunSkill(spell, loadout.Ranks[slot]) : SkillTraits{};
		ApplyBoons(skill, loadout.Boons);
		ApplyRunes(skill, SlotRunes(loadout, slot));
		FinishRunSkill(skill, loadout);
		return skill;
	}

	inline PlayerTraits MakeRunTraits(const RunLoadout& loadout)
	{
		PlayerTraits traits = MakeBrawlTraits(BrawlLoadout{});
		const auto count = [&](BoonId id) { return float(StackOf(loadout.Boons, id)); };
		const auto path = [&](PathNode node) { return HasPath(loadout.Path, node); };
		traits.MoveSpeed = RunMoveSpeed;
		traits.AreaScale *= path(PathNode::Settled) ? PathSettledArea : 1.0f;
		traits.ProjectileSpeedScale *= std::pow(VelocitySpeed, count(BoonId::Velocity));
		traits.MaxMana = RunMana + WellMana * count(BoonId::DeepWell);
		traits.ManaRegen = RunManaRegen + WellRegen * count(BoonId::DeepWell);
		traits.Dodge.Cooldown = RunDodgeCooldown * (path(PathNode::KnifesEdge) ? 0.5f : 1.0f);
		traits.DodgeCharges = RunDodgeCharges;
		traits.Dodge.Durability = RunDodgeGuard;
		traits.CritChance = PrecisionChance * count(BoonId::Precision);
		traits.BloodRate = HasBoon(loadout.Boons, BoonId::BloodMagic) ? RunBloodRate : 0.0f;
		if (path(PathNode::PyreLord))
		{
			traits.MaxMana = 0.0f;
			traits.ManaRegen = 0.0f;
			traits.BloodRate = PathPyreBlood;
		}
		traits.CritMultiplier = PrecisionCrit + PrecisionCritStep * std::max(count(BoonId::Precision) - 1.0f, 0.0f);
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			traits.Skills[slot] = MakeSlotSkill(loadout, slot, SlotSpell(loadout, slot));
		const int32_t extra = (HasBoon(loadout.Boons, BoonId::IronWill) ? IronWillHealth : 0) + (path(PathNode::PyreLord) ? PathPyreWell * int32_t(StackOf(loadout.Boons, BoonId::DeepWell)) : 0) - (path(PathNode::Gambler) ? PathGambleHealth : 0);
		traits.MaxHealth = std::max(traits.MaxHealth + extra - int32_t(loadout.Wounds), 20);
		return traits;
	}

	inline float CardCastScale(CardMask cards, float healthFraction, float manaBefore, float maxMana, bool overloaded, float weave)
	{
		float scale = overloaded ? OverloadScale : 1.0f;
		if (HasCard(cards, CardId::Brimming) && maxMana > 0.0f && manaBefore >= BrimmingShare * maxMana)
			scale *= BrimmingScale;
		if (HasCard(cards, CardId::LastStand) && healthFraction < LastStandHealth)
			scale *= LastStandScale;
		if (HasCard(cards, CardId::BloodMagic))
			scale *= BloodMagicDamage;
		if (HasCard(cards, CardId::Archmage))
			scale *= 1.0f + ArchmageDamage * weave;
		return scale;
	}
}
