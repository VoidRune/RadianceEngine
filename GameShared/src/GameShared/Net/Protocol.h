#pragma once
#include "GameShared/Content/Achievements.h"
#include "GameShared/Content/Cosmetics.h"
#include "GameShared/Content/Emotes.h"
#include "GameShared/Content/Brawl.h"
#include "GameShared/Content/GameMode.h"
#include "GameShared/Content/Traits.h"
#include "GameShared/Core/ByteStream.h"
#include "GameShared/Entity/Components.h"
#include "GameShared/Simulation/GameStatus.h"
#include "GameShared/Simulation/HitEvent.h"
#include "GameShared/Simulation/OrbField.h"
#include "GameShared/Simulation/PlayerInput.h"
#include "GameShared/World/Level.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Game
{
	constexpr uint32_t ProtocolVersion = 169;
	constexpr uint16_t DefaultPort = 27020;
	constexpr uint32_t InputRedundancy = 4;
	static_assert(uint8_t(AbilityId::Count) < EmoteFlag);

	enum class MessageType : uint8_t
	{
		ClientHello,
		ClientInput,
		ClientAction,
		ServerWelcome,
		ServerReject,
		ServerPlayerList,
		ServerSnapshot,
		ServerTravel,
		ServerNotice,
		ServerKillFeed,
		ServerChess,
		ServerAchievement,
		ServerRunRecap,
		Count,
	};

	enum class EntityFlags : uint32_t
	{
		None = 0,
		Dead = 1 << 0,
		Dashing = 1 << 1,
		Attacking = 1 << 2,
		Elite = 1 << 3,
		Pending = 1 << 4,
		Chilled = 1 << 5,
		Stunned = 1 << 6,
		Warded = 1 << 7,
		Burning = 1 << 8,
		Flung = 1 << 9,
		Falling = 1 << 10,
		Lifted = 1 << 11,
		Static = 1 << 12,
		Ignited = 1 << 13,
		Marked = 1 << 14,
		Barrier = 1 << 15,
		Archmage = 1u << 16,
		Shattered = 1u << 17,
		WardShattered = 1u << 18,
		Guard = 1u << 19,
		Staggered = 1u << 20,
		Mirror = 1u << 21,
		Shell = 1u << 22,
		Empowered = 1u << 23,
		Champion = 1u << 24,
		Enraged = 1u << 25,
		BloodShield = 1u << 26,
		Quaking = 1u << 27,
		Shade = 1u << 28,
		Unseen = 1u << 29,
		Roaring = 1u << 30,
		Exposed = 1u << 31,
	};

	enum class ActionType : uint8_t
	{
		ReturnToHub,
		StartMatch,
		Spectate,
		BrawlSpell,
		BrawlCard,
		BrawlReady,
		Wish,
		SetHonors,
		Chess,
		SetCosmetics,
		JoinMatch,
		StartRun,
		RunPick,
		RunReroll,
		RunBanish,
		RunSkip,
		RunPause,
		RunBuy,
		RunShrine,
		RunSellBoon,
		RunSwapSpells,
		RunSocket,
		RunUnsocket,
		Rematch,
		Emote,
		SetPath,
		RunDoor,
		Count,
	};

	struct ClientHello
	{
		static constexpr MessageType Type = MessageType::ClientHello;
		uint32_t Version = ProtocolVersion;
		std::string Name;
		uint8_t Honors = 0;
		Cosmetics Style;
		AbilityId Basic = DefaultBasic;
		BrawlSpells Spells = DefaultBrawlSpells;
		PathMask Path = 0;
	};

	struct ClientInput
	{
		static constexpr MessageType Type = MessageType::ClientInput;
		std::vector<PlayerInput> Inputs;
		uint32_t Acked = 0;
	};

	struct ClientAction
	{
		static constexpr MessageType Type = MessageType::ClientAction;
		ActionType Action = ActionType::ReturnToHub;
		uint16_t Value = 0;
		uint16_t Target = 0;
		uint32_t Extra = 0;
		MatchRules Rules;
	};

	constexpr uint16_t AnySlot = UINT16_MAX;
	constexpr float NetAngleScale = 65536.0f / (2.0f * Pi);

	inline uint16_t QuantizeAngle(float angle)
	{
		return uint16_t(int32_t(std::lround(std::remainder(angle, 2.0f * Pi) * NetAngleScale)) & 0xFFFF);
	}

	inline float DequantizeAngle(uint16_t value)
	{
		return float(int16_t(value)) / NetAngleScale;
	}

	inline uint8_t QuantizeOwner(uint32_t owner)
	{
		return owner < 255 ? uint8_t(owner) : uint8_t(255);
	}

	inline uint32_t DequantizeOwner(uint8_t owner)
	{
		return owner == 255 ? NoPlayer : owner;
	}

	inline ClientAction PackRunRules(const RunRules& rules)
	{
		return { .Action = ActionType::StartRun, .Value = uint16_t(rules.StartMinute | (rules.StartLevel << 8)), .Target = rules.Spawns, .Extra = rules.ShardRate | (uint32_t(rules.Only) << 16) | (rules.Immortal ? 1u << 24 : 0u) | (rules.Endless ? 1u << 25 : 0u) | (rules.AllRunes ? 1u << 26 : 0u) | (uint32_t(rules.Master) << 27) };
	}

	inline RunRules UnpackRunRules(const ClientAction& action)
	{
		return SanitizeRunRules({ .StartMinute = uint8_t(action.Value & 0xFFu), .StartLevel = uint8_t(action.Value >> 8), .Spawns = action.Target, .ShardRate = uint16_t(action.Extra & 0xFFFFu), .Only = uint8_t((action.Extra >> 16) & 0xFFu), .Immortal = ((action.Extra >> 24) & 1u) != 0, .Endless = ((action.Extra >> 25) & 1u) != 0, .AllRunes = ((action.Extra >> 26) & 1u) != 0, .Master = MasterId((action.Extra >> 27) & 7u) });
	}

	struct SessionInfo
	{
		GameMode Mode = GameMode::Hub;
		MapKind Map = MapKind::Hub;
		uint32_t MapSeed = 0;
		MatchRules Rules;
		RunRules Run;
		uint32_t Epoch = 0;
	};

	struct ServerWelcome
	{
		static constexpr MessageType Type = MessageType::ServerWelcome;
		uint32_t PlayerId = 0;
		uint32_t PlayerNetId = 0;
		SessionInfo Session;
		uint32_t TickRate = 0;
		uint32_t SnapshotInterval = 1;
		uint32_t ServerTick = 0;
		uint32_t PropHash = 0;
	};

	struct ServerTravel
	{
		static constexpr MessageType Type = MessageType::ServerTravel;
		uint32_t PlayerNetId = 0;
		SessionInfo Session;
		uint32_t ServerTick = 0;
	};

	struct ServerNotice
	{
		static constexpr MessageType Type = MessageType::ServerNotice;
		std::string Text;
		bool Success = true;
	};

	struct ServerChess
	{
		static constexpr MessageType Type = MessageType::ServerChess;
		uint32_t Revision = 0;
		std::array<uint8_t, 2> Seats{ Chess::NoSeat, Chess::NoSeat };
		Chess::Verdict Result = Chess::Verdict::Playing;
		uint8_t Winner = Chess::NoWinner;
		uint8_t DrawOffer = 0;
		std::vector<uint16_t> Moves;
	};

	struct ServerReject
	{
		static constexpr MessageType Type = MessageType::ServerReject;
		std::string Reason;
	};

	struct ServerKillFeed
	{
		static constexpr MessageType Type = MessageType::ServerKillFeed;
		std::vector<KillRecord> Kills;
	};

	struct ServerAchievement
	{
		static constexpr MessageType Type = MessageType::ServerAchievement;
		Achievement Id = Achievement::FirstFling;
		uint32_t Detail = 0;
	};

	struct RunRecapPlayer
	{
		uint32_t PlayerId = 0;
		std::string Name;
		uint32_t Kills = 0;
		uint16_t Downs = 0;
		uint16_t Revived = 0;
		RunLoadout Loadout;
		std::vector<RunPick> Picks;
		std::vector<std::pair<AbilityId, uint32_t>> Damage;
	};

	struct ServerRunRecap
	{
		static constexpr MessageType Type = MessageType::ServerRunRecap;
		bool Victory = false;
		uint8_t Act = 1;
		float RunClock = 0.0f;
		uint16_t Rooms = 0;
		std::vector<RunRecapPlayer> Players;
	};

	struct PlayerLook
	{
		Cosmetics Style;
	};

	struct PlayerInfo
	{
		uint32_t PlayerId = 0;
		std::string Name;
		uint32_t Kills = 0;
		uint32_t Deaths = 0;
		uint16_t Assists = 0;
		uint32_t Damage = 0;
		int32_t Ping = -1;
		PlayerLook Look;
		uint8_t Team = NoTeam;
		uint8_t Placement = 0;
		bool Host = false;
		uint16_t Score = 0;
		uint8_t Rounds = 0;
		uint8_t Honors = 0;
		CardMask Cards = 0;
		bool Choosing = false;
		bool Bot = false;
		bool Spectator = false;
		bool Rematch = false;
	};

	struct ServerPlayerList
	{
		static constexpr MessageType Type = MessageType::ServerPlayerList;
		std::vector<PlayerInfo> Players;
	};

	struct EntityState
	{
		uint32_t NetId = 0;
		EntityKind Kind = EntityKind::Player;
		Vec2 Position;
		float Facing = 0.0f;
		uint32_t Owner = NoPlayer;
		uint16_t Tag = 0;
		uint8_t Variant = 0;
		uint8_t Scale = 16;
		uint8_t Health = 255;
		uint32_t Flags = 0;
		uint8_t Charge = 0;
		uint8_t Ward = 0;
		uint8_t Poise = 0;
		Vec2 CastPoint;
		float CastAim = 0.0f;

		bool Has(EntityFlags flag) const { return (Flags & uint32_t(flag)) != 0; }
		bool Warded() const { return (Kind == EntityKind::Player || Kind == EntityKind::Veyra) && Has(EntityFlags::Warded) && !Has(EntityFlags::Dead); }
		float GetWard() const { return float(Ward) / 255.0f; }
		bool AimsFromPoint() const { return Kind == EntityKind::Player && Has(EntityFlags::Attacking) && Variant == uint8_t(AbilityId::EarthSpike); }
		bool Guarding() const { return ((Kind == EntityKind::Player && Has(EntityFlags::Attacking) && Variant == uint8_t(AbilityId::HexShield)) || Has(EntityFlags::Guard)) && !Has(EntityFlags::Dead); }
		float GetGuard() const { return float(Charge) / 255.0f; }
		float GetScale() const { return float(Scale) / 16.0f; }
		float GetChargePower() const { return float(Charge) / 255.0f; }
		float GetPoise() const { return float(Poise) / 255.0f; }
	};

	inline uint8_t PackCharge(float power)
	{
		return uint8_t(std::lround(std::clamp(power, 0.0f, 1.0f) * 255.0f));
	}

	inline constexpr float ReachStep = 0.05f;

	inline uint8_t PackReach(float reach)
	{
		return uint8_t(std::lround(std::clamp(reach / ReachStep, 0.0f, 255.0f)));
	}

	inline float UnpackReach(uint8_t packed)
	{
		return float(packed) * ReachStep;
	}

	inline constexpr float LeadStep = 0.02f;

	inline uint8_t PackLead(float lead)
	{
		return uint8_t(int8_t(std::lround(std::clamp(lead / LeadStep, -128.0f, 127.0f))));
	}

	inline float UnpackLead(uint8_t packed)
	{
		return float(int8_t(packed)) * LeadStep;
	}

	inline uint8_t PackGuard(float left, float durability)
	{
		return durability > 0.0f ? uint8_t(std::lround(std::clamp(left / durability, 0.0f, 1.0f) * 255.0f)) : uint8_t(0);
	}

	struct LocalPlayerState
	{
		bool Valid = false;
		Transform Motion;
		PlayerState State;
		PlayerTraits Traits;
		int32_t Health = 0;
		int32_t MaxHealth = 0;
		float RespawnTime = 0.0f;
		uint32_t Watching = NoPlayer;
		uint32_t KilledBy = NoPlayer;
		BrawlLoadout Brawl;
		RunLoadout Run;
		uint8_t Revive = 0;
		uint16_t Starlit = 0;
		uint8_t Shield = 0;
		int32_t BloodShield = 0;
	};

	struct ServerSnapshot
	{
		static constexpr MessageType Type = MessageType::ServerSnapshot;
		uint32_t Epoch = 0;
		uint32_t Tick = 0;
		uint32_t LastProcessedInput = 0;
		GameStatus Status;
		LocalPlayerState LocalPlayer;
		std::vector<EntityState> Entities;
		std::vector<HitEvent> Hits;
		std::vector<Orb> Orbs;
	};

	void WriteSnapshotBlock(ByteWriter& writer, const ServerSnapshot& message);
	bool ReadSnapshotBlock(ByteReader& reader, ServerSnapshot& message);

	void Write(ByteWriter& writer, const ClientHello& message);
	void Write(ByteWriter& writer, const ClientInput& message);
	void Write(ByteWriter& writer, const ClientAction& message);
	void Write(ByteWriter& writer, const ServerWelcome& message);
	void Write(ByteWriter& writer, const ServerReject& message);
	void Write(ByteWriter& writer, const ServerPlayerList& message);
	void Write(ByteWriter& writer, const ServerTravel& message);
	void Write(ByteWriter& writer, const ServerNotice& message);
	void Write(ByteWriter& writer, const ServerKillFeed& message);
	void Write(ByteWriter& writer, const ServerChess& message);
	void Write(ByteWriter& writer, const ServerAchievement& message);
	void Write(ByteWriter& writer, const ServerRunRecap& message);

	bool Read(ByteReader& reader, ClientHello& message);
	bool Read(ByteReader& reader, ClientInput& message);
	bool Read(ByteReader& reader, ClientAction& message);
	bool Read(ByteReader& reader, ServerWelcome& message);
	bool Read(ByteReader& reader, ServerReject& message);
	bool Read(ByteReader& reader, ServerPlayerList& message);
	bool Read(ByteReader& reader, ServerTravel& message);
	bool Read(ByteReader& reader, ServerNotice& message);
	bool Read(ByteReader& reader, ServerKillFeed& message);
	bool Read(ByteReader& reader, ServerChess& message);
	bool Read(ByteReader& reader, ServerAchievement& message);
	bool Read(ByteReader& reader, ServerRunRecap& message);

	template<typename T>
	std::vector<uint8_t> Encode(const T& message)
	{
		ByteWriter writer;
		writer.Write(T::Type);
		Write(writer, message);
		return writer.Take();
	}

	std::optional<MessageType> PeekType(std::span<const uint8_t> data);

	template<typename T>
	bool Decode(std::span<const uint8_t> data, T& message)
	{
		ByteReader reader(data);
		return reader.Read<MessageType>() == T::Type && Read(reader, message) && !reader.Failed();
	}
}
