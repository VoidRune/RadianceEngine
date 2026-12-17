#pragma once
#include "GameShared/Core/Math.h"
#include "GameShared/Entity/EntityRegistry.h"
#include "GameShared/World/TileMap.h"
#include <array>
#include <cstdint>

namespace Game
{
	constexpr uint32_t NoPlayer = UINT32_MAX;
	constexpr uint32_t MaxPlayers = 12;
	constexpr uint8_t NoTeam = 255;
	constexpr uint32_t HistoryLength = 32;
	constexpr float MaxRewindTicks = 28.0f;
	constexpr float MaxPlayerRewindTicks = 8.0f;
	constexpr uint32_t SkillSlots = 4;
	constexpr uint32_t BrawlSlots = 3;
	constexpr uint32_t AbilitySlots = SkillSlots + 1;

	enum class EntityKind : uint8_t
	{
		Player,
		Chaser,
		Shooter,
		Brute,
		Caster,
		Archivist,
		Wyrm,
		Projectile,
		Effect,
		Loot,
		Dummy,
		QuartzCrawler,
		JadeCrawler,
		SapphireCrawler,
		RubyCrawler,
		AmethystCrawler,
		PrismaticCrawler,
		CrawlerEgg,
		CrystalDuelist,
		ShardArcher,
		PrismMage,
		GeodeBrute,
		MirrorMoth,
		LensWisp,
		ShardObelisk,
		Ashling,
		IceDuelist,
		RimeArcher,
		Veyra,
		Apprentice,
		FrostHound,
		RimeMender,
		FrostHerald,
		Count,
	};

	enum class Team : uint8_t
	{
		Players,
		Enemies,
	};

	enum class Element : uint8_t
	{
		Physical,
		Fire,
		Cold,
		Lightning,
		Poison,
		Count,
	};

	enum class LootKind : uint8_t
	{
		Health,
		Mana,
		Magnet,
		Bomb,
		Frost,
		Chest,
		Count,
	};

	struct Transform
	{
		Vec2 Position;
		float Facing = 0.0f;
	};

	struct Collider
	{
		float Radius = 0.35f;
	};

	struct Replicated
	{
		uint32_t NetId = 0;
		EntityKind Kind = EntityKind::Player;
		uint32_t Owner = NoPlayer;
		uint16_t Tag = 0;
		uint8_t Variant = 0;
		uint8_t Scale = 16;
		uint8_t Charge = 0;
		uint32_t Visibility = NoPlayer;
	};

	struct Health
	{
		int32_t Current = 1;
		int32_t Max = 1;
		Team Side = Team::Players;

		bool IsDead() const { return Current <= 0; }
	};

	struct PlayerState
	{
		Vec2 DashDirection;
		float DashDistance = 0.0f;
		float DashSpeed = 0.0f;
		float Shade = 0.0f;
		float ShadeGrace = 0.0f;
		float ShadeAge = 0.0f;
		float ShadeSettle = 0.0f;
		Vec2 Push;
		float Ward = 0.0f;
		float WardLeft = 0.0f;
		float WardShatter = 0.0f;
		float Invulnerable = 0.0f;
		float PortalCooldown = 0.0f;
		std::array<float, AbilitySlots> Cooldowns{};
		float DodgeCooldown = 0.0f;
		float Mana = 0.0f;
		float CastTimer = 0.0f;
		float Charge = 0.0f;
		Vec2 CastPoint;
		Vec2 CastAim;
		float Stun = 0.0f;
		float Chill = 0.0f;
		float Rime = 0.0f;
		float Slick = 0.0f;
		float StunGuard = 0.0f;
		float Fall = 0.0f;
		Vec2 Ledge;
		float Footing = 0.0f;
		int8_t CastSlot = -1;
		uint8_t HeldButtons = 0;
		uint8_t Pending = 0;
		int8_t RecastSlot = -1;
		float RecastTimer = 0.0f;
		float RecastAge = 0.0f;
		Vec2 RecastOrigin;
		Vec2 RecastAim;
		float RecastReach = 0.0f;
		float Static = 0.0f;
		float Quake = 0.0f;
		uint8_t Overload = 0;
		uint8_t RecastAbility = UINT8_MAX;
		int8_t BarrageSlot = -1;
		uint8_t BarrageCharges = 0;
		float BarrageTimer = 0.0f;
		float BarrageAge = 0.0f;
		float BarrageReach = 0.0f;
		Vec2 BarrageOrigin;
		int8_t ComboSlot = -1;
		uint8_t ComboCharges = 0;
		float ComboTimer = 0.0f;
		float ComboAge = 0.0f;
		float ComboReach = 0.0f;
		float Resolve = 0.0f;
		float ResolveHold = 0.0f;
		uint8_t Weave = 0;
		uint8_t WeaveSpell = UINT8_MAX;
		float WeaveFade = 0.0f;
		float Tempo = 0.0f;
		uint8_t TempoStacks = 0;
		float Snap = 0.0f;
		float Breath = 0.0f;
		uint8_t Surge = 0;
		float GuardLost = 0.0f;
		float GuardIdle = 0.0f;
		bool GuardUp = false;
		bool ComboQueued = false;
		bool Alive = true;
		bool Airborne = false;
		int8_t BroodSlot = -1;
		uint8_t Brood = 0;
		float Hush = 0.0f;
		float Ambush = 0.0f;
		float Blind = 0.0f;
		float GuardAge = 0.0f;
		float GuardHit = 0.0f;
		float Overheat = 0.0f;
		float Debt = 0.0f;

		bool IsCasting() const { return CastSlot >= 0; }
		bool IsStunned() const { return Stun > 0.0f; }
		bool IsFalling() const { return Fall > 0.0f; }
		bool IsShaded() const { return Shade > 0.0f || ShadeGrace > 0.0f; }
		bool IsDashing() const { return DashDistance > 0.0f || IsShaded(); }
	};

	struct Enemy
	{
		EntityKind Type = EntityKind::Chaser;
		Entity Target;
		Entity Ally;
		float RetargetTimer = 0.0f;
		float AttackCooldown = 0.0f;
		float Windup = 0.0f;
		Vec2 AimDirection;
		Vec2 AimPoint;
		float DamageScale = 1.0f;
		float SpeedScale = 1.0f;
		float CooldownScale = 1.0f;
		float PortalCooldown = 0.0f;
		float Chill = 0.0f;
		float Rime = 0.0f;
		float FreezeGuard = 0.0f;
		float Stun = 0.0f;
		Vec2 Anchor;
		float Stuck = 0.0f;
		bool Elite = false;
		bool Awake = true;
		uint16_t Pack = 0;
		Vec2 Home;
		float Wander = 0.0f;
		uint32_t Level = 1;
		uint8_t ExtraProjectiles = 0;
		float Sprout = 0.0f;
		float Lunge = 0.0f;
		float Age = 0.0f;
		float Brood = 0.0f;
		float Far = 0.0f;
		float OffspringHealth = 0.0f;
		float Burn = 0.0f;
		float BurnRate = 0.0f;
		float BurnBank = 0.0f;
		uint32_t BurnBy = NoPlayer;
		float Mark = 0.0f;
		uint32_t MarkBy = NoPlayer;
		float Shock = 0.0f;
		float ShockBonus = 0.0f;
		bool Shielded = false;
		int8_t Move = -1;
		float Recovery = 0.0f;
		std::array<float, 10> MoveCooldowns{};
		Vec2 DashDirection;
		float DashLeft = 0.0f;
		float DashSpeed = 0.0f;
		float Evade = 0.0f;
		float DodgeCooldown = 0.0f;
		bool GuardUp = false;
		float GuardLeft = 0.0f;
		float GuardBroken = 0.0f;
		float Poise = 0.0f;
		float PoiseIdle = 0.0f;
		float Stagger = 0.0f;
		float Strafe = 1.0f;
		float StrafeTimer = 0.0f;
		float Alarm = 0.0f;
		uint8_t Reaction = 0;
		float BlinkCooldown = 0.0f;
		float Blink = 0.0f;
		uint8_t Affixes = 0;
		float Mirror = 0.0f;
		float MirrorWait = 0.0f;
		float Cracked = 0.0f;
		float Empowered = 0.0f;
		float Mend = 0.0f;
		float Ward = 0.0f;
		float WardMax = 0.0f;
		float WardIdle = 0.0f;
		uint8_t Rank = 0;
		bool Champion = false;
		uint8_t Phase = 0;
		float PoiseScale = 1.0f;
		float Broken = 0.0f;
		float BrokenSpan = 0.0f;
		float Exposed = 0.0f;
		float Heart = 0.0f;
		float HeartMax = 0.0f;
		float Shatter = 0.0f;
		float Rally = 0.0f;
		float RallyMax = 0.0f;
		float RallyTime = 0.0f;
		Vec2 Push;
		uint32_t PushBy = NoPlayer;
		float Crashed = 0.0f;
	};

	enum class DummyKind : uint8_t
	{
		Straw,
		Golden,
		Duck,
		Balloon,
	};

	struct Dummy
	{
		uint32_t Spot = 0;
		DummyKind Kind = DummyKind::Straw;
		Vec2 Home;
		Vec2 Patrol;
		Vec2 Push;
		float Phase = 0.0f;
		float Idle = 0.0f;
		float Away = 0.0f;
		float LavaBank = 0.0f;
		float MendBank = 0.0f;
		float SinceHurt = 0.0f;
		float Fall = 0.0f;
		bool Burning = false;
		uint32_t LastAttacker = NoPlayer;
	};

	enum class AshlingMode : uint8_t
	{
		Rise,
		Idle,
		Post,
		Hunt,
		Windup,
		Pounce,
		Dying,
	};

	struct Ashling
	{
		uint32_t Owner = NoPlayer;
		Entity Caster;
		uint8_t Index = 0;
		uint8_t Count = 3;
		bool Volatile = false;
		AshlingMode Mode = AshlingMode::Rise;
		float Timer = 0.0f;
		float Life = 0.0f;
		float Rest = 0.0f;
		float Wait = 0.0f;
		float Hop = -1.0f;
		float HopSeconds = 0.34f;
		Vec2 From;
		Vec2 To;
		Vec2 Post;
		Vec2 Heading;
		Entity Prey;
		float Chase = 0.0f;
		float Stuck = 0.0f;
		AshlingMode Queued = AshlingMode::Rise;
		int32_t Damage = 0;
		float Push = 0.0f;
		float PvpScale = 1.0f;
		Team Side = Team::Players;
		bool Killed = false;
		bool Struck = false;
		bool Ordered = false;
	};

	struct Projectile
	{
		Vec2 Velocity;
		float Turn = 0.0f;
		float Lifetime = 0.0f;
		float Span = 0.0f;
		float Radius = 0.1f;
		int32_t Damage = 0;
		Team Side = Team::Players;
		uint8_t Pierce = 0;
		uint8_t Chain = 0;
		uint8_t HitCount = 0;
		std::array<Entity, 8> Hits{};
		float Rewind = 0.0f;
		float CritChance = 0.0f;
		float CritMultiplier = 1.5f;
		float LifeSteal = 0.0f;
		float ImpactRadius = 0.0f;
		float Field = 0.0f;
		float FieldTimer = 0.0f;
		int32_t FieldDamage = 0;
		float Chill = 0.0f;
		float Stun = 0.0f;
		float PvpScale = 1.0f;
		float Push = 0.0f;
		Element Damages = Element::Physical;
		uint8_t Ability = 0;
		Entity Source;
		float Floor = NoFloor;
		uint32_t Perks = 0;
		uint32_t Returned = NoPlayer;
		uint8_t Reflections = 0;
		uint32_t Runes = 0;
		uint8_t Depth = 0;
		uint8_t Bounces = 0;
		uint8_t Charge = 0;
		float Arming = 0.0f;
		bool Hunts = false;
		uint8_t Hold = 0;
		float HoldAngle = 0.0f;
		float HoldTimer = 0.0f;
		float TrailBank = 0.0f;
	};

	struct Effect
	{
		float Remaining = 0.0f;
	};

	struct SpikeSeed
	{
		float Remaining = 0.0f;
	};

	enum class StrikeShape : uint8_t
	{
		Circle,
		Line,
		Ring,
		Cone,
	};

	struct PendingStrike
	{
		float Remaining = 0.0f;
		float Radius = 0.0f;
		StrikeShape Shape = StrikeShape::Circle;
		float Length = 0.0f;
		float Width = 0.0f;
		float Inner = 0.0f;
		float HalfArc = 0.0f;
		int32_t Damage = 0;
		Team Side = Team::Players;
		uint32_t Owner = NoPlayer;
		Entity Source;
		Element Damages = Element::Physical;
		float CritChance = 0.0f;
		float CritMultiplier = 1.5f;
		float LifeSteal = 0.0f;
		float Chill = 0.0f;
		float Stun = 0.0f;
		float PvpScale = 1.0f;
		float Push = 0.0f;
		uint8_t Ability = 0;
		uint8_t Perks = 0;
		float Lead = 0.0f;
		float Close = 0.0f;
		uint32_t Runes = 0;
		uint8_t Depth = 0;
		Vec2 Anchor;
		std::array<Entity, 2> Blades{};
		std::array<Projectile, 2> Returning{};
		bool Locked = false;
	};

	struct Boss
	{
		uint8_t Phase = 0;
		int8_t Move = -1;
		uint8_t Stage = 0;
		float StageTimer = 0.0f;
		uint8_t Step = 0;
		float StepTimer = 0.0f;
		float Idle = 2.0f;
		std::array<float, 8> Cooldowns{};
		Vec2 Aim;
		Vec2 Goal;
		bool Burrowed = false;
		Vec2 Arena;
		float ArenaRadius = 10.0f;
		uint32_t Level = 1;
		float Leash = 0.0f;
	};

	struct MotionHistory
	{
		std::array<Vec2, HistoryLength> Positions{};
		uint32_t FirstTick = 0;
	};
}
