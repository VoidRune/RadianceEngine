#include "RunDirector.h"
#include "GameShared/Content/Fighters.h"
#include "GameShared/Simulation/Combat.h"
#include "GameShared/Simulation/FighterAI.h"
#include "GameShared/Simulation/World.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace Game
{
	namespace
	{
		bool IsExplosion(AbilityId ability)
		{
			switch (ability)
			{
			case AbilityId::Comet: case AbilityId::Aftershock: case AbilityId::PurpleFireball: case AbilityId::RuneBlast: case AbilityId::RubyBurst:
				return true;
			default:
				return false;
			}
		}

		constexpr float BudgetRate = 0.85f;
		constexpr float BudgetReserve = 40.0f;
		constexpr float KillRefund = 0.6f;
		constexpr float MemberStagger = 0.09f;
		constexpr float PackSpread = 1.6f;
		constexpr float RecycleDistance = 30.0f;
		constexpr float RecycleSeconds = 10.0f;
		constexpr float TreasureInterval = 180.0f;
		constexpr float TreasureFirst = 150.0f;
		constexpr float HeadStartBudget = 6.0f;
		constexpr uint32_t OnlyGroupCost = 6;
		constexpr float SightClearance = 9.0f;
		constexpr float SpellOfferWeight = 1.0f;
		constexpr float SpellOfferPerSlot = 0.5f;
		constexpr float RankOfferWeight = 1.5f;
		constexpr float BoonOfferWeight = 2.5f;
		constexpr float RuneOfferWeight = 1.5f;
		constexpr int32_t CrumbleDamage = 1000000;

		constexpr std::pair<EntityKind, uint32_t> Caps[] = { { EntityKind::RubyCrawler, 8 }, { EntityKind::AmethystCrawler, 3 }, { EntityKind::PrismaticCrawler, 1 } };

		struct GuardianSlot
		{
			EntityKind Kind;
			float Health;
		};

		constexpr GuardianSlot Guardians[] = {
			{ EntityKind::AmethystCrawler, GuardianHealth },
			{ EntityKind::RubyCrawler, EscortHealth },
			{ EntityKind::JadeCrawler, EscortHealth },
		};
		static_assert(std::size(Guardians) == GuardianCount);

		void GainMana(PlayerController& controller, float amount)
		{
			if (controller.State.Alive)
				controller.State.Mana = std::min(controller.Traits.MaxMana, controller.State.Mana + amount);
		}

		uint64_t SpellBit(AbilityId spell)
		{
			return uint64_t(1) << (uint32_t(spell) & 63u);
		}

		std::string ActName(uint8_t act)
		{
			return "Act " + std::string(act == 1 ? "I" : act == 2 ? "II" : "III");
		}

		std::string ClockText(float seconds)
		{
			const uint32_t whole = uint32_t(std::max(seconds, 0.0f));
			return std::to_string(whole / 60u) + (whole % 60u < 10u ? ":0" : ":") + std::to_string(whole % 60u);
		}

		std::vector<Vec2> PackSockets(const Level& level, Random& random, size_t count)
		{
			std::vector<Vec2> pool = level.Sockets;
			if (pool.empty())
				pool.push_back(level.PlayerSpawn + Vec2(0.0f, 10.0f));
			std::vector<Vec2> chosen;
			while (chosen.size() < count)
			{
				float best = -1.0f;
				size_t pick = 0;
				for (size_t i = 0; i < pool.size(); i++)
				{
					float score = Length(pool[i] - level.PlayerSpawn) * (chosen.empty() ? 1.0f : 0.25f);
					for (const Vec2 other : chosen)
						score = std::min(score, Length(pool[i] - other));
					score += 3.0f * random.Float();
					if (score > best)
					{
						best = score;
						pick = i;
					}
				}
				chosen.push_back(pool[pick]);
			}
			return chosen;
		}

		bool Dry(const Level& level, Vec2 position, float radius)
		{
			const float reach = radius * 0.8f;
			for (const Vec2 offset : { Vec2(0.0f, 0.0f), Vec2(reach, 0.0f), Vec2(-reach, 0.0f), Vec2(0.0f, reach), Vec2(0.0f, -reach) })
				if (IsHazardLiquid(level.Map.GetTerrain(int32_t(std::floor(position.x + offset.x)), int32_t(std::floor(position.y + offset.y)))))
					return false;
			return true;
		}

		Vec2 PartyCenter(World& world, Vec2 fallback)
		{
			EntityRegistry& entities = world.GetEntities();
			Vec2 sum;
			uint32_t count = 0;
			entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
			{
				if (const Transform* transform = entities.TryGet<Transform>(entity); transform && controller.State.Alive)
				{
					sum += transform->Position;
					count++;
				}
			});
			return count > 0 ? sum / float(count) : fallback;
		}

		std::string ChampionText(uint8_t affixes)
		{
			std::string names;
			for (uint32_t affix = 0; affix < uint32_t(EliteAffix::Count); affix++)
				if (HasAffix(affixes, EliteAffix(affix)))
					names += std::string(names.empty() ? "" : ", ") + EliteAffixNames[affix];
			return ", led by a" + std::string(names.empty() ? "" : " ") + names + " champion";
		}
	}

	void RunDirector::Begin(const RunRules& rules)
	{
		m_Rules = rules;
		m_Status.ActClock = float(rules.StartMinute) * 60.0f;
		m_Status.RunClock = m_Status.ActClock;
		m_Treasure = std::max(TreasureFirst - m_Status.ActClock, 5.0f);
		m_Budget = std::min(m_Budget + float(rules.StartMinute) * HeadStartBudget, BudgetReserve);
		m_Spawned = uint8_t(std::min<uint32_t>(rules.StartMinute, ActEncounters - 1u));
		m_Status.Wave = m_Spawned;
		m_Status.Waves = UsesEncounters() ? ActEncounters : 0;
	}

	void RunDirector::OnPlayerSpawned(uint32_t playerId, const BrawlSpells& chosen, PathMask path, AbilityId basic)
	{
		if (playerId >= MaxPlayers)
			return;
		RunSeat& seat = m_Seats[playerId];
		seat = RunSeat{};
		seat.Present = true;
		seat.Rng.Seed(MixSeed(m_Rules.Seed, 0x0FFEu, playerId));
		seat.Loadout = MakeRunLoadout(chosen, basic);
		seat.Loadout.Revives = SoloRevives;
		seat.Loadout.Path = SanitizePath(path);
		if (HasPath(seat.Loadout.Path, PathNode::SecondLook))
		{
			seat.Loadout.Rerolls += PathLookRerolls;
			seat.Loadout.Banishes++;
		}
		if (HasPath(seat.Loadout.Path, PathNode::Gambler))
			seat.Gamble = PathGambles;
		if (m_Rules.AllRunes)
			seat.Loadout.Runes = (RuneMask(1) << uint32_t(RuneId::Count)) - 1;
		seat.Loadout.Offers = uint8_t(m_Started ? std::min<uint32_t>(m_Rules.StartLevel - 1u + m_Status.Rooms, MaxBankedOffers) : 0u);
		if (HasPath(seat.Loadout.Path, PathNode::Quarry))
		{
			seat.Loadout.Offers++;
			seat.Focused.push_back({ RunCardKind::Rank, CardRarity::Common });
		}
		m_Revision++;
	}

	float RunDirector::PoiseScale(uint32_t attacker, uint8_t ability) const
	{
		if (!HasNode(attacker, PathNode::HeavyHand))
			return 1.0f;
		const AbilityId spell = CreditOf(AbilityId(ability));
		return spell < AbilityId::Count && IsHeavySpell(spell) ? PathHeavyPoise : 1.0f;
	}

	bool RunDirector::IsRooted(uint32_t playerId) const
	{
		return HasNode(playerId, PathNode::Rooted) && m_Status.RunClock <= m_Seats[playerId].RootedUntil;
	}

	void RunDirector::UpdateRooted(World& world, float dt)
	{
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.PlayerId >= MaxPlayers || !HasNode(controller.PlayerId, PathNode::Rooted))
				return;
			RunSeat& seat = m_Seats[controller.PlayerId];
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			if (!transform || !controller.State.Alive)
			{
				seat.StillFor = 0.0f;
				seat.RootedUntil = -1e9f;
				return;
			}
			if (LengthSquared(transform->Position - seat.StillAt) > PathRootedDrift * PathRootedDrift)
			{
				seat.StillAt = transform->Position;
				seat.StillFor = 0.0f;
			}
			else if ((seat.StillFor += dt) >= PathRootedDelay)
				seat.RootedUntil = m_Status.RunClock + PathRootedHold;
		});
	}

	void RunDirector::Refill(PlayerController& controller, float mana)
	{
		if (HasNode(controller.PlayerId, PathNode::PyreLord))
			m_Seats[controller.PlayerId].Siphon += mana * PathPyreBlood;
		else
			GainMana(controller, mana);
	}

	void RunDirector::UpdateSiphon(World& world, float dt)
	{
		for (uint32_t id = 0; id < MaxPlayers; id++)
		{
			RunSeat& seat = m_Seats[id];
			if (!seat.Present || !HasPath(seat.Loadout.Path, PathNode::PyreLord))
				continue;
			Health* health = world.GetEntities().TryGet<Health>(world.FindPlayer(id));
			if (!health || health->IsDead() || health->Current >= health->Max)
			{
				seat.Siphon = 0.0f;
				seat.Drip = 0.0f;
				continue;
			}
			const float rate = PathPyreRate + PathPyreLeechRate * float(Count(id, BoonId::ManaLeech));
			seat.Siphon = std::min(seat.Siphon, rate * PathPyreBank);
			const float sip = std::min(seat.Siphon, rate * dt);
			seat.Siphon -= sip;
			seat.Drip += sip;
			const int32_t heal = int32_t(seat.Drip);
			seat.Drip -= float(heal);
			health->Current = std::min(health->Max, health->Current + heal);
		}
	}

	void RunDirector::FireEmbers(World& world, uint32_t playerId, Vec2 origin, Entity except, uint32_t shots, float reach, uint8_t depth)
	{
		std::vector<std::pair<float, Vec2>> prey;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			const Health* health = world.GetEntities().TryGet<Health>(entity);
			if (entity == except || !transform || !health || health->IsDead() || enemy.Sprout > 0.0f || !enemy.Awake)
				return;
			if (const float distance = LengthSquared(transform->Position - origin); distance <= reach * reach)
				prey.push_back({ distance, transform->Position });
		});
		std::sort(prey.begin(), prey.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		for (uint32_t shot = 0; shot < shots && !prey.empty(); shot++)
			CastFor(world, playerId, BoltOf(m_Seats[playerId].Loadout.Basic), origin, prey[shot % prey.size()].second, PathEmberShare, 0.04f * float(shot), depth);
	}

	void RunDirector::SelfBlast(World& world, uint32_t owner, Vec2 center, float radius)
	{
		if (!HasNode(owner, PathNode::BlastRadius) || m_Crumbling || m_Status.RunClock < m_Seats[owner].BlastReady)
			return;
		const Entity player = world.FindPlayer(owner);
		const Transform* transform = world.GetEntities().TryGet<Transform>(player);
		const PlayerController* controller = world.GetEntities().TryGet<PlayerController>(player);
		if (!transform || !controller || !controller->State.Alive || controller->State.Invulnerable > 0.0f)
			return;
		const float reach = radius + PlayerRadius;
		if (LengthSquared(transform->Position - center) > reach * reach)
			return;
		const Health* health = world.GetEntities().TryGet<Health>(player);
		const int32_t price = health ? std::min(PathBlastSelf, health->Current - 1) : 0;
		if (price <= 0)
			return;
		m_Seats[owner].BlastReady = m_Status.RunClock + PathBlastSpacing;
		ApplyDamage(world, player, { .Amount = price, .Damages = Element::Fire, .Ability = uint8_t(AbilityId::RuneBlast), .Unmitigated = true });
	}

	void RunDirector::OnImpact(World& world, AbilityId ability, Vec2 center, float radius, int32_t damage, uint32_t owner, Entity source, uint8_t depth)
	{
		if (owner >= MaxPlayers || m_Crumbling)
			return;
		const AbilityId spell = CreditOf(ability);
		if (spell != AbilityId::Comet && spell != AbilityId::PurpleFireball)
			return;
		SelfBlast(world, owner, center, radius);
		if (HasNode(owner, PathNode::ScorchedEarth))
			world.SpawnLinger(center, 0.0f, radius * LingerRadius, damage, Element::Fire, owner, source, Team::Players, 0, depth, PathScorchShare);
	}

	float RunDirector::BiasSpell(const RunLoadout& loadout, AbilityId spell) const
	{
		const auto path = [&](PathNode node) { return HasPath(loadout.Path, node); };
		float weight = 1.0f;
		const AbilityDef& def = GetAbility(spell);
		if (path(PathNode::Kindled) && def.Damages == Element::Fire)
			weight *= PathBias;
		if (path(PathNode::Demolitionist) && def.Kind == AbilityKind::Ground)
			weight *= PathBias;
		if (path(PathNode::Bedrock) && IsBedrockSpell(spell))
			weight *= PathBias;
		if (path(PathNode::CloseQuarters) && IsCloseSpell(spell))
			weight *= PathBias;
		return weight;
	}

	float RunDirector::BiasBoon(const RunLoadout& loadout, const BoonDef& boon) const
	{
		const auto path = [&](PathNode node) { return HasPath(loadout.Path, node); };
		float weight = 1.0f;
		if (path(PathNode::StormFront) && (boon.Family == BoonFamily::Volley || boon.Family == BoonFamily::Slinger))
			weight *= PathBias;
		if (path(PathNode::Kindled) && boon.Family == BoonFamily::Pyre)
			weight *= PathBias;
		if (path(PathNode::CloseQuarters) && boon.Family == BoonFamily::Arcane)
			weight *= PathBias;
		if (path(PathNode::QuickStudy) && (boon.Id == BoonId::QuickHands || boon.Id == BoonId::Efficiency || boon.Id == BoonId::ManaLeech))
			weight *= PathStrongBias;
		if (path(PathNode::Collector) && HasBoon(loadout.Boons, boon.Id))
			weight *= PathStrongBias;
		return weight;
	}

	float RunDirector::BiasRune(const RunLoadout& loadout, RuneId rune) const
	{
		const auto path = [&](PathNode node) { return HasPath(loadout.Path, node); };
		const RuneDef& def = GetRune(rune);
		float weight = 1.0f;
		if (path(PathNode::Gemcutter) && def.Kind == RuneKind::Trigger)
			weight *= PathStrongBias;
		const bool area = rune == RuneId::Linger || rune == RuneId::Enlarge || rune == RuneId::Encore || rune == RuneId::Starfall;
		if (path(PathNode::Demolitionist) && (area || rune == RuneId::Combustion))
			weight *= PathStrongBias;
		if (path(PathNode::Quarry) && (area || rune == RuneId::Multicast))
			weight *= PathStrongBias;
		if (path(PathNode::QuickStudy) && rune == RuneId::Quickcast)
			weight *= PathStrongBias;
		return weight;
	}

	void RunDirector::OnPlayerRemoved(uint32_t playerId)
	{
		if (playerId >= MaxPlayers)
			return;
		m_Seats[playerId].Present = false;
		m_Seats[playerId].Loadout.Offers = 0;
		m_Seats[playerId].Loadout.Offer = {};
		m_Seats[playerId].Focused.clear();
		m_Revision++;
	}

	void RunDirector::OnPlayerDowned(uint32_t playerId)
	{
		if (playerId >= MaxPlayers)
			return;
		m_Seats[playerId].Downs++;
		m_Seats[playerId].Revive = 0.0f;
		m_Revision++;
	}

	void RunDirector::NoteDamage(uint32_t attacker, uint8_t ability, int32_t amount)
	{
		if (attacker >= MaxPlayers || amount <= 0 || ability >= uint8_t(AbilityId::Count))
			return;
		m_Seats[attacker].Damage[size_t(CreditOf(AbilityId(ability)))] += uint32_t(amount);
	}

	void RunDirector::Update(World& world, float dt)
	{
		const uint32_t players = world.CountPlayers();
		if (players == 0)
			return;
		if (!m_Started)
		{
			m_Started = true;
			if (m_Rules.StartLevel > 1)
				GrantOffers(world, m_Rules.StartLevel - 1u);
			if (RoomsOn())
				StartRooms(world);
		}
		for (RunSeat& seat : m_Seats)
			if (seat.Present && seat.Loadout.Offers > 0 && seat.Loadout.Offer[0].IsEmpty())
				Deal(world, seat);
		if (IsRunOver(m_Status.Phase))
		{
			m_Status.PhaseClock += dt;
			return;
		}
		m_Status.RunClock += dt;
		m_Status.PhaseClock += dt;
		UpdateRooted(world, dt);
		UpdateSiphon(world, dt);
		switch (m_Status.Phase)
		{
		case RunPhase::Act:
			m_Status.ActClock += dt;
			if (!UsesEncounters() && !RoomsOn() && m_Status.ActClock >= ActSeconds)
				OpenGate(world);
			break;
		case RunPhase::Gate:
			UpdateGate(world);
			break;
		case RunPhase::Boss:
			UpdateBoss(world);
			break;
		case RunPhase::Respite:
			UpdateRespite(world, dt);
			break;
		default:
			break;
		}
		if (IsRunOver(m_Status.Phase))
			return;
		GainShards(world, m_Orbs.Update(world, dt));
		if (m_Status.Phase == RunPhase::Act && RoomsOn())
			UpdateRoom(world, dt);
		else if (m_Status.Phase == RunPhase::Act && UsesEncounters())
			UpdateEncounters(world, dt, players);
		else if (m_Status.Phase == RunPhase::Act)
			SpendOnly(world, dt, players);
		else
		{
			uint32_t alive = 0;
			world.GetEntities().Each<Enemy>([&](Entity entity, Enemy&)
			{
				const Health* health = world.GetEntities().TryGet<Health>(entity);
				alive += health && !health->IsDead() ? 1u : 0u;
			});
			m_Status.Alive = uint16_t(alive);
			m_Status.Goal = 0;
		}
		Arrive(world, dt, players);
		Recycle(world, dt);
		UpdateHazards(world, dt);
		UpdateStillness(world, dt);
		UpdateDowned(world, dt);
		UpdateCards(world, dt);
		UpdateRunes(world, dt);
		UpdateAutocast(world, dt);
		m_Status.Fighting = !CanArrange(world);
	}

	void RunDirector::OnKilled(World& world, const EnemyDef& def, Entity entity, const Enemy& enemy, Vec2 position, uint64_t seed, uint32_t attacker)
	{
		GainShards(world, def.Worth * (enemy.Elite ? EliteWorth : 1u));
		m_Budget = std::min(m_Budget + float(def.Cost) * KillRefund, BudgetReserve);
		if (std::find(m_Members.begin(), m_Members.end(), entity) != m_Members.end())
			m_LastFall = position;
		if (attacker < MaxPlayers)
			m_Seats[attacker].Kills++;
		if (!m_Crumbling && attacker < MaxPlayers)
			if (PlayerController* killer = world.GetEntities().TryGet<PlayerController>(world.FindPlayer(attacker)))
				Refill(*killer, RunKillMana);
		if (const int32_t heal = VampirismHeal * int32_t(Count(attacker, BoonId::Vampirism)); heal > 0 && !m_Crumbling)
			if (Health* health = world.GetEntities().TryGet<Health>(world.FindPlayer(attacker)); health && !health->IsDead())
				health->Current = std::min(health->Max, health->Current + heal);
		if (HasNode(attacker, PathNode::VolatileDead) && !m_Crumbling)
			if (const Health* health = world.GetEntities().TryGet<Health>(entity))
				m_Blasts.push_back({ position, std::max(PathVolatileFloor, int32_t(std::lround(float(health->Max) * PathVolatileShare))), attacker, CombustionDelay });
		if (const Health* health = world.GetEntities().TryGet<Health>(entity); health && (enemy.Chill > 0.0f || enemy.Rime > 0.0f) && Count(attacker, BoonId::Shatter) > 0 && !m_Crumbling)
			ShatterAt(world, position, std::max(1, int32_t(std::lround(float(health->Max) * ShatterShare))), attacker);
		if (Count(enemy.BurnBy, BoonId::EmberPyre) > 0 && enemy.Burn > 0.0f && !m_Crumbling)
			if (const Health* health = world.GetEntities().TryGet<Health>(entity))
				PyreAt(world, position, std::max(1, int32_t(std::lround(float(health->Max) * EmberPyreShare))), enemy.BurnBy);
		if (!m_Crumbling)
			DropPickups(world, def, enemy, std::find(m_Guardians.begin(), m_Guardians.end(), entity) != m_Guardians.end(), position);
		if (m_Crumbling)
			return;
		if (m_Rules.Master != MasterId::None && IsFighterKind(enemy.Type) && enemy.Type != EntityKind::Veyra)
		{
			m_Status.Insight = uint16_t(m_Status.Insight + (enemy.Champion ? InsightChampion : 1u));
			if (m_Status.Insight >= InsightGoal(m_Status.InsightLevel))
			{
				m_Status.Insight = uint16_t(m_Status.Insight - InsightGoal(m_Status.InsightLevel));
				m_Status.InsightLevel++;
				GrantOffers(world, 1);
				Announce(world, "Insight: you read the fight. A card for everyone", true);
			}
			m_Revision++;
		}
		if (HasAffix(enemy.Affixes, EliteAffix::Volatile))
		{
			AbilityContext context;
			context.Side = Team::Enemies;
			context.Origin = position;
			world.SpawnPendingStrike(GetAbility(AbilityId::VolatileBlast), position, ScaleDamage(GetAbility(AbilityId::VolatileBlast).Damage, enemy.DamageScale), context);
		}
		if (HasAffix(enemy.Affixes, EliteAffix::Splitting))
		{
			const bool member = std::find(m_Members.begin(), m_Members.end(), entity) != m_Members.end();
			for (uint32_t i = 0; i < SplitCount; i++)
				m_Arrivals.push_back({ enemy.Type, position + FromAngle(Pi * float(i) + world.GetRandom().Float()) * 0.8f, 0.0f, SplitHealth, false, member });
		}
	}

	uint8_t RunDirector::Count(uint32_t playerId, BoonId boon) const
	{
		return playerId < MaxPlayers ? StackOf(m_Seats[playerId].Loadout.Boons, boon) : uint8_t(0);
	}

	int32_t RunDirector::ShapeDealt(Entity target, Enemy& enemy, uint32_t attacker, uint8_t ability, int32_t amount)
	{
		if (attacker >= MaxPlayers || amount <= 0)
			return amount;
		float scaled = float(amount);
		if (const uint8_t brittle = Count(attacker, BoonId::Brittle); brittle > 0 && (enemy.Chill > 0.0f || enemy.Rime > 0.0f))
			scaled *= 1.0f + BrittleDamage * float(brittle);
		if (Count(attacker, BoonId::AbsoluteZero) > 0 && enemy.Chill > 0.0f && enemy.Stun > 0.0f)
			scaled *= FrozenDamage;
		if (Count(attacker, BoonId::GiantSlayer) > 0 && (enemy.Elite || enemy.Champion || enemy.Type == EntityKind::Veyra))
			scaled *= GiantSlayerDamage;
		if (enemy.Shock > 0.0f)
			scaled *= 1.0f + enemy.ShockBonus;
		if (enemy.Stagger > 0.0f || enemy.Exposed > 0.0f)
			scaled *= FighterStaggerDamage;
		if (HasNode(attacker, PathNode::BlastRadius) && IsExplosion(AbilityId(ability)))
			scaled *= PathBlastDamage;
		return std::max(1, int32_t(std::lround(scaled)));
	}

	int32_t RunDirector::ShapeTaken(World& world, Entity target, PlayerController& controller, bool unmitigated, int32_t amount)
	{
		const uint32_t id = controller.PlayerId;
		if (id >= MaxPlayers || amount <= 0)
			return amount;
		RunSeat& seat = m_Seats[id];
		seat.Hurt = true;
		float scaled = float(amount);
		if (!unmitigated)
		{
			scaled *= (Count(id, BoonId::GlassCannon) > 0 ? GlassCannonTaken : 1.0f) * (Count(id, BoonId::IronWill) > 0 ? IronWillTaken : 1.0f);
			scaled *= HasNode(id, PathNode::KnifesEdge) ? PathKnifeTaken : 1.0f;
			scaled *= IsRooted(id) ? PathRootedTaken : 1.0f;
		}
		const Health* health = world.GetEntities().TryGet<Health>(target);
		if (!unmitigated && health && HasNode(id, PathNode::GlassEdge))
			scaled = float(std::max(1, (health->Max + 3) / 4));
		int32_t result = std::max(1, int32_t(std::lround(scaled)));
		if (health && controller.State.Alive && result >= health->Current && Count(id, BoonId::SecondWind) > 0 && seat.Winds == 0)
		{
			seat.Winds++;
			result = std::max(health->Current - 1, 0);
			controller.State.Invulnerable = std::max(controller.State.Invulnerable, SecondWindSeconds);
			if (const Transform* transform = world.GetEntities().TryGet<Transform>(target))
				world.SpawnEffect(AbilityId::Ascension, transform->Position, 0.0f, id, 0, 1.0f);
			world.Notify(id, "Second Wind: you refuse to fall", true);
			m_Revision++;
		}
		return result;
	}

	float RunDirector::ChillScale(uint32_t attacker) const
	{
		return Count(attacker, BoonId::Cryomancy) > 0 ? CryomancyChill : 1.0f;
	}

	float RunDirector::CastScale(uint32_t playerId, float healthFraction, float manaBefore, float maxMana) const
	{
		const float well = HasNode(playerId, PathNode::PyreLord) ? healthFraction : maxMana > 0.0f ? manaBefore / maxMana : 0.0f;
		return (Count(playerId, BoonId::Brimming) > 0 && well >= BrimShare ? BrimDamage : 1.0f) * (IsRooted(playerId) ? PathRootedDealt : 1.0f);
	}

	void RunDirector::AfterDealt(World& world, Entity target, uint32_t attacker, uint8_t ability, int32_t dealt, RuneMask runes, uint8_t depth, bool killed)
	{
		if (attacker >= MaxPlayers || dealt <= 0)
			return;
		if (!m_Crumbling && HasNode(attacker, PathNode::PyreLord))
			m_Seats[attacker].Siphon += float(dealt) * PathPyreShare;
		if (killed && HasRune(runes, RuneId::Combustion) && !m_Crumbling)
		{
			const Transform* place = world.GetEntities().TryGet<Transform>(target);
			const Health* health = world.GetEntities().TryGet<Health>(target);
			if (place && health && world.GetEntities().Has<Enemy>(target))
				m_Blasts.push_back({ place->Position, std::max(CombustionFloor, int32_t(std::lround(float(health->Max) * CombustionShare))), attacker, CombustionDelay });
		}
		if (HasRune(runes, RuneId::Link) && depth < GemDepth(attacker))
			TriggerLink(world, m_Seats[attacker], attacker, target, AbilityId(ability), depth);
		if (HasRune(runes, RuneId::Cascade) && depth < CascadeJumps + Count(attacker, BoonId::Recursion) + (HasNode(attacker, PathNode::EndlessEcho) ? PathEchoDepth : 0u) && !m_Crumbling)
			TriggerCascade(world, m_Seats[attacker], attacker, target, AbilityId(ability), depth);
		const AbilityId source = CreditOf(AbilityId(ability));
		if (!m_Crumbling && depth == 0 && source == AbilityId(ability) && SweepsArea(source) && FindRunSlot(m_Seats[attacker].Loadout, source) > 0)
			if (PlayerController* controller = world.GetEntities().TryGet<PlayerController>(world.FindPlayer(attacker)))
				Refill(*controller, SweepMana);
		if (killed && !m_Crumbling && HasNode(attacker, PathNode::EmberWake) && source < AbilityId::Count && GetAbility(source).Kind == AbilityKind::Projectile && depth < GemDepth(attacker))
			if (const Transform* place = world.GetEntities().TryGet<Transform>(target))
				FireEmbers(world, attacker, place->Position, target, 1, PathEmberWakeReach, uint8_t(depth + 1));
		if (source == AbilityId::Ignite || source == AbilityId::Count || source == AbilityId::Ascension || source == AbilityId::ShardBomb || source == AbilityId::ShatterBurst || source == AbilityId::RuneBlast || source == AbilityId::RuneZone)
			return;
		EntityRegistry& entities = world.GetEntities();
		const Element element = GetAbility(AbilityId(ability)).Damages;
		if (Enemy* enemy = entities.TryGet<Enemy>(target))
		{
			const uint8_t kindling = Count(attacker, BoonId::Kindling);
			const bool inferno = Count(attacker, BoonId::Inferno) > 0;
			if ((kindling > 0 && element == Element::Fire) || inferno)
			{
				enemy->Burn += float(dealt) * BurnShare * float(std::max<uint8_t>(kindling, 1));
				enemy->BurnRate = enemy->Burn / BurnSeconds;
				enemy->BurnBy = attacker;
			}
			if (const uint8_t shock = Count(attacker, BoonId::Static); shock > 0 && element == Element::Lightning)
			{
				enemy->Shock = StaticSpan;
				enemy->ShockBonus = std::max(enemy->ShockBonus, StaticShock * float(shock));
			}
			if (Count(attacker, BoonId::AbsoluteZero) > 0 && element == Element::Cold && AbilityId(ability) != AbilityId::RiftShatter && (enemy->Chill > 0.0f || enemy->Rime > 0.0f) && enemy->FreezeGuard <= 0.0f && !enemy->Champion && enemy->Type != EntityKind::Veyra)
			{
				enemy->Stun = std::max(enemy->Stun, FreezeSeconds);
				enemy->FreezeGuard = FreezeGuard;
			}
		}
		const Entity caster = world.FindPlayer(attacker);
		PlayerController* controller = entities.TryGet<PlayerController>(caster);
		if (!controller || !controller->State.Alive)
			return;
		if (const uint8_t leech = Count(attacker, BoonId::ManaLeech); leech > 0)
			Refill(*controller, float(leech) * (IsBasic(source) ? LeechBasic : LeechSpell));
	}

	void RunDirector::NoteDodge(World& world, uint32_t playerId)
	{
		if (playerId >= MaxPlayers)
			return;
		RunSeat& seat = m_Seats[playerId];
		if (HasPath(seat.Loadout.Path, PathNode::Flow) && m_Status.RunClock >= seat.FlowReady)
			seat.FlowUntil = m_Status.RunClock + PathFlowSeconds;
		if (HasPath(seat.Loadout.Path, PathNode::Riposte))
			if (PlayerController* controller = world.GetEntities().TryGet<PlayerController>(world.FindPlayer(playerId)))
				controller->State.Cooldowns = {};
		if (m_Crumbling)
			return;
		TriggerReflex(world, playerId);
		if (HasPath(seat.Loadout.Path, PathNode::Recoil) && m_Status.RunClock >= seat.RecoilReady)
			if (const Transform* self = world.GetEntities().TryGet<Transform>(world.FindPlayer(playerId)); self && NearestEnemy(world, self->Position, PathRecoilReach))
			{
				seat.RecoilReady = m_Status.RunClock + PathRecoilCooldown;
				FireEmbers(world, playerId, self->Position, {}, PathEmberShots, PathRecoilReach, 1);
			}
	}

	void RunDirector::ShatterAt(World& world, Vec2 position, int32_t damage, uint32_t attacker)
	{
		world.SpawnEffect(AbilityId::ShatterBurst, position, 0.0f, attacker, 0, ShatterRadius / std::max(GetAbility(AbilityId::ShatterBurst).Reach, 0.1f));
		std::vector<Entity> struck;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			const Health* health = world.GetEntities().TryGet<Health>(entity);
			if (transform && health && !health->IsDead() && enemy.Sprout <= 0.0f && LengthSquared(transform->Position - position) <= ShatterRadius * ShatterRadius)
				struck.push_back(entity);
		});
		for (const Entity entity : struck)
			ApplyDamage(world, entity, { .Amount = damage, .Attacker = attacker, .Damages = Element::Cold, .Ability = uint8_t(AbilityId::ShatterBurst) });
	}

	void RunDirector::UpdateCards(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		m_BurnTick += dt;
		const bool tick = m_BurnTick >= BurnTickSeconds;
		if (tick)
			m_BurnTick -= BurnTickSeconds;
		struct Burning
		{
			Entity Handle;
			int32_t Damage = 0;
			uint32_t By = NoPlayer;
		};
		std::vector<Burning> burning;
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			enemy.Mark = std::max(enemy.Mark - dt, 0.0f);
			enemy.FreezeGuard = std::max(enemy.FreezeGuard - dt, 0.0f);
			enemy.Shock = std::max(enemy.Shock - dt, 0.0f);
			if (enemy.Shock <= 0.0f)
				enemy.ShockBonus = 0.0f;
			if (enemy.Burn <= 0.0f)
				return;
			const float burn = std::min(enemy.Burn, enemy.BurnRate * dt);
			enemy.Burn -= burn;
			enemy.BurnBank += burn;
			if (!tick)
				return;
			const int32_t damage = int32_t(enemy.BurnBank);
			if (damage <= 0)
				return;
			enemy.BurnBank -= float(damage);
			burning.push_back({ entity, Count(enemy.BurnBy, BoonId::Inferno) > 0 ? int32_t(float(damage) * InfernoBurn) : damage, enemy.BurnBy });
		});
		for (const Burning& burn : burning)
			ApplyDamage(world, burn.Handle, { .Amount = burn.Damage, .Attacker = burn.By, .Damages = Element::Fire, .Ability = uint8_t(AbilityId::Ignite), .Unmitigated = true });
	}

	void RunDirector::DropPickups(World& world, const EnemyDef& def, const Enemy& enemy, bool guardian, Vec2 position)
	{
		Random& random = world.GetRandom();
		std::array<uint32_t, size_t(LootKind::Count)> lying{};
		world.GetEntities().Each<Loot>([&](Entity, Loot& loot) { lying[size_t(loot.Kind)]++; });
		std::vector<LootKind> drops;
		if (def.Behavior == EnemyBehavior::Treasure)
			drops = { LootKind::Chest };
		else if (enemy.Elite && !guardian && !RoomsOn())
			drops = { LootKind::Chest };
		else if (!guardian)
		{
			const float roll = random.Float();
			if (roll < BombChance)
				drops.push_back(LootKind::Bomb);
			else if (roll < BombChance + FrostChance)
				drops.push_back(LootKind::Frost);
		}
		for (const LootKind kind : drops)
		{
			if (kind != LootKind::Chest && lying[size_t(kind)] > 0)
				continue;
			const Vec2 spot = world.PlaceDrop(position, position + FromAngle(random.Float() * 2.0f * Pi) * 0.6f);
			if (Loot* loot = world.GetEntities().TryGet<Loot>(world.SpawnLoot(kind, spot)))
				loot->Lifetime = kind == LootKind::Chest ? ChestLifetime : PickupLifetime;
		}
	}

	void RunDirector::Shockwave(World& world, Vec2 center, float radius, AbilityId visual, uint32_t owner, bool clear, float eliteShare, float stun)
	{
		EntityRegistry& entities = world.GetEntities();
		world.SpawnEffect(visual, center, 0.0f, owner, 0, radius / std::max(GetAbility(visual).Reach, 0.1f));
		struct Struck
		{
			Entity Handle;
			int32_t Damage = 0;
		};
		std::vector<Struck> struck;
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			const Health* health = entities.TryGet<Health>(entity);
			if (!transform || !health || health->IsDead() || enemy.Sprout > 0.0f || LengthSquared(transform->Position - center) > radius * radius)
				return;
			enemy.Stun = std::max(enemy.Stun, stun);
			enemy.Windup = 0.0f;
			const bool champion = enemy.Elite || entities.Has<Boss>(entity);
			if (clear && !champion)
				struck.push_back({ entity, health->Current });
			else if (eliteShare > 0.0f)
				struck.push_back({ entity, std::max(1, int32_t(std::lround(float(health->Max) * eliteShare))) });
		});
		for (const Struck& hit : struck)
			ApplyDamage(world, hit.Handle, { .Amount = hit.Damage, .Attacker = owner, .Damages = GetAbility(visual).Damages, .Ability = uint8_t(visual), .Unmitigated = true });
	}

	bool RunDirector::ApplyPickup(World& world, uint32_t playerId, Vec2 position, LootKind kind)
	{
		switch (kind)
		{
		case LootKind::Magnet:
			m_Orbs.Attract();
			world.SpawnEffect(AbilityId::Ascension, position, 0.0f, playerId, 0, 1.0f);
			Announce(world, "Shard magnet: every crystal shard flies to you", true);
			return true;
		case LootKind::Bomb:
			Shockwave(world, position, PickupReach, AbilityId::ShardBomb, playerId, true, BombEliteShare, 0.6f);
			return true;
		case LootKind::Frost:
		{
			world.SpawnEffect(AbilityId::FrostClock, position, 0.0f, playerId, 0, 1.0f);
			EntityRegistry& entities = world.GetEntities();
			entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
			{
				const Transform* transform = entities.TryGet<Transform>(entity);
				if (!transform || LengthSquared(transform->Position - position) > PickupReach * PickupReach)
					return;
				enemy.Stun = std::max(enemy.Stun, FrostSeconds);
				enemy.Chill = std::max(enemy.Chill, FrostSeconds + 2.0f);
				enemy.Windup = 0.0f;
			});
			return true;
		}
		case LootKind::Chest:
			world.SpawnEffect(AbilityId::Ascension, position, 0.0f, playerId, 0, 1.0f);
			if (m_Reward != RoomReward::None)
			{
				GiveReward(world, std::exchange(m_Reward, RoomReward::None));
				return true;
			}
			GrantOffers(world, 1);
			Announce(world, "A crystal chest cracks open: a card for everyone", true);
			return true;
		default:
			return false;
		}
	}

	EnemyScaling RunDirector::Scale(uint32_t players, EntityKind kind) const
	{
		const float minutes = RoomsOn() ? RoomMinutes(m_Status.Act, m_Status.Room) + (m_Rules.Master != MasterId::None ? 0.0f : float(m_Rules.StartMinute)) : RunMinutes(m_Status.Act, m_Status.ActClock);
		const auto hands = std::count_if(m_Seats.begin(), m_Seats.end(), [](const RunSeat& seat) { return seat.Present && HasPath(seat.Loadout.Path, PathNode::OpenHand); });
		const float open = 1.0f + PathOpenHealth * float(hands) / float(std::max(players, 1u));
		return { .Health = (IsFighterKind(kind) ? FighterHealth(minutes, players) : IsFodder(kind) ? 1.0f : TrashHealth(minutes, players)) * open, .Damage = 1.0f + (m_Rules.Master != MasterId::None ? MasterDamagePerMinute : RunDamagePerMinute) * minutes, .Level = 1 + uint32_t(minutes) };
	}

	void RunDirector::GainShards(World&, uint32_t worth)
	{
		m_ShardCarry += float(worth) * ShardsPerWorth * float(m_Rules.ShardRate) / 100.0f * (RoomsOn() ? 1.0f + MomentumShards * m_Status.Momentum : 1.0f);
		const uint32_t whole = uint32_t(m_ShardCarry);
		m_ShardCarry -= float(whole);
		if (whole > 0)
			GrantShards(whole);
	}

	void RunDirector::Announce(World& world, const std::string& text, bool success)
	{
		world.GetEntities().Each<PlayerController>([&](Entity, PlayerController& controller) { world.Notify(controller.PlayerId, text, success); });
	}

	void RunDirector::OpenGate(World& world)
	{
		m_Status.Phase = RunPhase::Gate;
		m_Status.PhaseClock = 0.0f;
		Crumble(world);
		if (world.GetLevel().BossArenaRadius <= 0.0f)
		{
			StartBoss(world);
			return;
		}
		Announce(world, "The waves are spent and the crystals shatter. Step onto the guardian stone in the cobbled ring to face the guardian", true);
	}

	void RunDirector::UpdateGate(World& world)
	{
		const Level& level = world.GetLevel();
		bool entered = false;
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			if (controller.State.Alive && transform && LengthSquared(transform->Position - level.BossArena) <= GateRadius * GateRadius)
				entered = true;
		});
		if (entered)
			StartBoss(world);
	}

	void RunDirector::StartBoss(World& world)
	{
		m_Status.Phase = RunPhase::Boss;
		m_Status.PhaseClock = 0.0f;
		Crumble(world);
		if (const MasterDef& master = GetMaster(m_Rules.Master); master.Id != MasterId::None)
		{
			m_Waves.clear();
			m_Probe = false;
			ReleaseWave(world, { Recruit{ .Kind = EntityKind::Veyra, .Champion = true } }, 1.5f);
			m_Status.Guardians = 1;
			Announce(world, std::string("The ") + master.SanctumName + ": " + master.Name + " rises to face you herself", false);
			return;
		}
		const Level& level = world.GetLevel();
		const Vec2 center = level.BossArenaRadius > 0.0f ? level.BossArena : ChooseSocket(world, 0.6f).value_or(world.FindSpawnPosition(0));
		const uint32_t players = std::max(world.CountPlayers(), 1u);
		const float act = float(m_Status.Act);
		for (size_t i = 0; i < std::size(Guardians); i++)
		{
			const GuardianSlot& slot = Guardians[i];
			const EnemyDef* def = FindEnemyDef(slot.Kind);
			EnemyScaling scaling = Scale(players);
			scaling.Health *= slot.Health * act;
			scaling.Elite = true;
			const Vec2 spot = i == 0 ? center : center + FromAngle(2.0f * Pi * float(i - 1) / float(std::size(Guardians) - 1)) * GuardianSpread;
			const Entity entity = world.SpawnEnemy(slot.Kind, world.FindFreeSpotNear(spot, def->Radius * EliteSize), scaling);
			if (Enemy* enemy = world.GetEntities().TryGet<Enemy>(entity))
			{
				enemy->Sprout = SproutSeconds;
				enemy->OffspringHealth = Scale(players).Health;
			}
			if (const uint32_t count = GuardianAffixes(m_Status.Act); count > 0)
				ApplyAffixes(world, entity, RollAffixes(world.GetRandom(), slot.Kind, count, AffixBit(EliteAffix::Splitting)));
			m_Guardians.push_back(entity);
		}
		m_Status.Guardians = uint8_t(m_Guardians.size());
		Announce(world, ActName(m_Status.Act) + " guardian: the brood rises from the stone", false);
	}

	void RunDirector::UpdateBoss(World& world)
	{
		if (m_Rules.Master != MasterId::None)
		{
			UpdateChampion(world);
			const bool coming = std::any_of(m_Arrivals.begin(), m_Arrivals.end(), [](const Arrival& arrival) { return arrival.Kind == EntityKind::Veyra; });
			const Health* health = world.GetEntities().TryGet<Health>(m_Champion);
			const bool standing = coming || (health && !health->IsDead());
			m_Status.Guardians = standing ? 1 : 0;
			if (!standing)
				EndBoss(world);
			return;
		}
		uint32_t alive = 0;
		for (const Entity entity : m_Guardians)
			if (const Health* health = world.GetEntities().TryGet<Health>(entity); health && !health->IsDead())
				alive++;
		m_Status.Guardians = uint8_t(alive);
		if (alive == 0)
			EndBoss(world);
	}

	void RunDirector::Crumble(World& world)
	{
		std::vector<Entity> doomed;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy&)
		{
			if (const Health* health = world.GetEntities().TryGet<Health>(entity); health && !health->IsDead())
				doomed.push_back(entity);
		});
		m_Crumbling = true;
		for (const Entity entity : doomed)
			ApplyDamage(world, entity, { .Amount = CrumbleDamage, .Unmitigated = true });
		m_Crumbling = false;
		m_Arrivals.clear();
		m_Guardians.clear();
		m_Members.clear();
		m_Open = 0;
	}

	void RunDirector::EndBoss(World& world)
	{
		Crumble(world);
		m_Status.Guardians = 0;
		if (m_Status.Act >= ActsFor(m_Rules))
		{
			EndRun(world, true);
			return;
		}
		m_Status.Phase = RunPhase::Respite;
		m_Status.PhaseClock = 0.0f;
		m_RiftHold = 0.0f;
		EntityRegistry& entities = world.GetEntities();
		std::vector<Entity> downed;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (!controller.State.Alive)
				downed.push_back(entity);
			else if (Health* health = entities.TryGet<Health>(entity))
				health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(std::lround(float(health->Max) * BossHeal))));
		});
		for (const Entity entity : downed)
			world.RevivePlayer(entity, BossHeal);
		for (RunSeat& seat : m_Seats)
			seat.Revive = 0.0f;
		for (RunSeat& seat : m_Seats)
			GrantFocused(world, seat, RunCardKind::Boon, CardRarity::Legendary);
		Announce(world, ActName(m_Status.Act) + " cleared. Take the guardian's card, then step into the rift", true);
	}

	uint32_t RunDirector::CountInRift(World& world, uint32_t& living) const
	{
		const Level& level = world.GetLevel();
		const Vec2 center = level.BossArenaRadius > 0.0f ? level.BossArena : world.FindSpawnPosition(0);
		uint32_t inside = 0;
		living = 0;
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			if (!controller.State.Alive || !transform)
				return;
			living++;
			inside += LengthSquared(transform->Position - center) <= GateRadius * GateRadius ? 1u : 0u;
		});
		return inside;
	}

	void RunDirector::UpdateRespite(World& world, float dt)
	{
		uint32_t living = 0;
		const uint32_t inside = CountInRift(world, living);
		m_Status.Rift = uint8_t(inside);
		m_RiftHold = living > 0 && inside == living ? m_RiftHold + dt : 0.0f;
		if (m_RiftHold >= RiftHoldSeconds || m_Status.PhaseClock >= RespiteSeconds)
			StartAct(world);
	}

	void RunDirector::StartAct(World& world)
	{
		m_Status.Act++;
		m_Status.Phase = RunPhase::Act;
		m_Status.ActClock = 0.0f;
		m_Status.PhaseClock = 0.0f;
		m_Status.Rift = 0;
		m_RiftHold = 0.0f;
		m_Budget = 4.0f;
		m_Treasure = TreasureFirst;
		m_Lull = FirstLull;
		m_Spawned = 0;
		m_Open = 0;
		m_Members.clear();
		m_Status.Wave = 0;
		if (RoomsOn())
		{
			m_Map = MakeActMap(m_Rules.Seed, m_Status.Act, m_Rules.Master);
			m_Status.Route = 0;
			TravelTo(world, RoomIndex(0, 0));
			Announce(world, ActName(m_Status.Act) + ": the rift opens onto the " + GetMapDef(RoomMapFor(m_Rules.Master, m_Status.Act, RoomIndex(m_Map.Guardian(), 0), RoomKind::Guardian)).Name, false);
			return;
		}
		const MapKind arena = ArenaForAct(m_Status.Act);
		if (arena != world.GetLevel().Kind)
		{
			m_PendingArena = ArenaChange{ arena, world.GetSettings().Seed };
			Announce(world, ActName(m_Status.Act) + ": the rift opens onto the " + GetMapDef(arena).Name, false);
			return;
		}
		Announce(world, ActName(m_Status.Act) + ": the crystals stir again, stronger", false);
	}

	void RunDirector::OnArenaChanged(World& world)
	{
		uint32_t banked = 0;
		for (const Orb& orb : m_Orbs.GetOrbs())
			banked += orb.Value;
		m_Orbs.Clear();
		if (banked > 0)
			GainShards(world, banked);
		m_Arrivals.clear();
		m_Members.clear();
		m_Guardians.clear();
		m_LastFall = world.FindSpawnPosition(0);
		m_RiftHold = 0.0f;
		m_Revision++;
		if (RoomsOn())
			EnterRoom(world);
	}

	void RunDirector::EndRun(World& world, bool victory)
	{
		m_Status.Phase = victory ? RunPhase::Victory : RunPhase::Defeat;
		m_Status.PhaseClock = 0.0f;
		m_Arrivals.clear();
		for (RunSeat& seat : m_Seats)
		{
			seat.Paused = false;
			seat.Loadout.Offers = 0;
			seat.Loadout.Offer = {};
			seat.Loadout.Focus = RunCardKind::None;
			seat.Focused.clear();
		}
		m_Revision++;
		if (const MasterDef& master = GetMaster(m_Rules.Master); master.Id != MasterId::None)
			Announce(world, victory ? std::string(master.Name) + "'s trial is passed" : std::string(master.Name) + " has seen enough. The trial is over", victory);
		else
			Announce(world, victory ? "The hollow falls silent. The run is won" : "The party has fallen. The run is over", victory);
	}

	void RunDirector::UpdateDowned(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		struct Living
		{
			uint32_t PlayerId;
			Vec2 Position;
		};
		std::vector<Living> living;
		uint32_t present = 0;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			present++;
			if (const Transform* transform = entities.TryGet<Transform>(entity); transform && controller.State.Alive)
				living.push_back({ controller.PlayerId, transform->Position });
		});
		const bool solo = present == 1;
		struct Rising
		{
			Entity Handle;
			uint32_t PlayerId;
			uint32_t Helper;
		};
		std::vector<Rising> rising;
		bool hope = !living.empty();
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.State.Alive || controller.PlayerId >= MaxPlayers)
				return;
			RunSeat& seat = m_Seats[controller.PlayerId];
			const Transform* transform = entities.TryGet<Transform>(entity);
			uint32_t helper = NoPlayer;
			if (solo)
			{
				if (seat.Loadout.Revives == 0)
					return;
				hope = true;
				helper = controller.PlayerId;
			}
			else if (transform)
				for (const Living& ally : living)
					if (LengthSquared(ally.Position - transform->Position) <= ReviveRange * ReviveRange)
						helper = ally.PlayerId;
			if (helper != NoPlayer)
				seat.Revive += dt / ReviveSeconds;
			else
				seat.Revive = std::max(seat.Revive - ReviveDecay * dt / ReviveSeconds, 0.0f);
			if (seat.Revive >= 1.0f)
				rising.push_back({ entity, controller.PlayerId, helper });
		});
		for (const Rising& rise : rising)
		{
			RunSeat& seat = m_Seats[rise.PlayerId];
			seat.Revive = 0.0f;
			if (rise.Helper == rise.PlayerId)
				seat.Loadout.Revives--;
			else if (rise.Helper < MaxPlayers)
				m_Seats[rise.Helper].Revived++;
			world.RevivePlayer(rise.Handle, ReviveHealth);
			if (const Transform* transform = world.GetEntities().TryGet<Transform>(rise.Handle))
				Shockwave(world, transform->Position, ReviveBurstRadius, AbilityId::Ascension, rise.PlayerId, true, 0.0f, ReviveBurstStun);
			m_Revision++;
		}
		m_Wipe = hope || !rising.empty() ? 0.0f : m_Wipe + dt;
		if (m_Wipe >= WipeSeconds)
			EndRun(world, false);
	}

	uint8_t RunDirector::PicksFor(RunSeat& seat) const
	{
		return HasPath(seat.Loadout.Path, PathNode::OpenHand) && ++seat.Rewards % 2 == 0 ? 2 : 1;
	}

	void RunDirector::GrantOffers(World& world, uint32_t count)
	{
		for (RunSeat& seat : m_Seats)
		{
			if (!seat.Present)
				continue;
			uint32_t offers = seat.Loadout.Offers;
			for (uint32_t i = 0; i < count; i++)
				offers += PicksFor(seat);
			seat.Loadout.Offers = uint8_t(std::min<uint32_t>(offers, MaxBankedOffers));
			if (seat.Loadout.Offer[0].IsEmpty())
				Deal(world, seat);
		}
		m_Revision++;
	}

	void RunDirector::GrantFocused(World& world, RunSeat& seat, RunCardKind focus, CardRarity floor)
	{
		if (!seat.Present)
			return;
		const uint8_t picks = PicksFor(seat);
		seat.Loadout.Offers = uint8_t(std::min<uint32_t>(uint32_t(seat.Loadout.Offers) + picks, MaxBankedOffers));
		for (uint8_t i = 0; i < picks && focus != RunCardKind::None && seat.Focused.size() < seat.Loadout.Offers; i++)
			seat.Focused.push_back({ focus, floor });
		if (seat.Loadout.Offer[0].IsEmpty())
			Deal(world, seat);
		m_Revision++;
	}

	void RunDirector::ConsumeOffer(World& world, RunSeat& seat)
	{
		if (seat.Gambling)
			seat.Gamble--;
		else if (seat.Lift > 0)
			seat.Lift--;
		if (seat.Loadout.Focus != RunCardKind::None && !seat.Focused.empty())
			seat.Focused.erase(seat.Focused.begin());
		seat.Loadout.Offers--;
		seat.Loadout.Offer = {};
		seat.Loadout.Focus = RunCardKind::None;
		if (seat.Loadout.Offers > 0)
			Deal(world, seat);
		else
			seat.Focused.clear();
	}

	void RunDirector::Deal(World& world, RunSeat& seat)
	{
		seat.Loadout.Offer = {};
		seat.Loadout.Focus = seat.Focused.empty() ? RunCardKind::None : seat.Focused.front().Kind;
		seat.Floor = seat.Focused.empty() ? CardRarity::Common : seat.Focused.front().Floor;
		seat.Gambling = seat.Gamble > 0 && seat.Floor < CardRarity::Legendary && (seat.Focused.empty() || seat.Focused.front().Kind == RunCardKind::Boon);
		if (seat.Gambling)
		{
			seat.Loadout.Focus = RunCardKind::Boon;
			seat.Floor = CardRarity::Legendary;
		}
		else if (seat.Lift > 0)
			seat.Floor = CardRarity(std::min<uint8_t>(uint8_t(seat.Floor) + 1u, uint8_t(CardRarity::Legendary)));
		for (uint32_t slot = 0; slot < CardChoices; slot++)
			DealSlot(world, seat, slot);
		std::stable_partition(seat.Loadout.Offer.begin(), seat.Loadout.Offer.end(), [](const RunCard& card) { return !card.IsEmpty(); });
		if (seat.Loadout.Offer[0].IsEmpty())
		{
			seat.Loadout.Offers = 0;
			seat.Loadout.Focus = RunCardKind::None;
			seat.Focused.clear();
		}
	}

	void RunDirector::DealSlot(World& world, RunSeat& seat, uint32_t slot)
	{
		RunLoadout& loadout = seat.Loadout;
		loadout.Offer[slot] = {};
		const auto offered = [&](const RunCard& card)
		{
			for (uint32_t i = 0; i < CardChoices; i++)
				if (i != slot && loadout.Offer[i] == card)
					return true;
			return false;
		};
		struct Candidate
		{
			RunCard Card;
			float Weight = 0.0f;
			CardRarity Rarity = CardRarity::Common;
		};
		const auto keepFloor = [&](std::vector<Candidate>& list)
		{
			for (CardRarity floor = seat.Floor; floor > CardRarity::Common; floor = CardRarity(uint8_t(floor) - 1))
				if (std::any_of(list.begin(), list.end(), [floor](const Candidate& candidate) { return candidate.Rarity >= floor; }))
				{
					std::erase_if(list, [floor](const Candidate& candidate) { return candidate.Rarity < floor; });
					return;
				}
		};
		const uint32_t depth = uint32_t(std::max<uint8_t>(m_Status.Act, 1) - 1) * m_Map.Layers + (m_Status.Room != NoRoom ? RoomLayer(m_Status.Room) : 0u);
		std::vector<Candidate> spells;
		std::vector<Candidate> ranks;
		std::vector<Candidate> boons;
		std::vector<Candidate> runes;
		const uint32_t free = FreeRunSlots(loadout);
		if (free > 0)
			for (const AbilityId spell : BrawlSpellPool)
			{
				const RunCard card{ RunCardKind::Spell, uint8_t(spell) };
				if (FindRunSpell(spell) && FindRunSlot(loadout, spell) < 0 && (seat.BannedSpells & SpellBit(spell)) == 0 && !offered(card))
					spells.push_back({ card, BiasSpell(loadout, spell) });
			}
		for (uint32_t i = 0; i < AbilitySlots; i++)
		{
			const AbilityId spell = SlotSpell(loadout, i);
			const RunCard card{ RunCardKind::Rank, uint8_t(spell) };
			if (CanRank(spell) && loadout.Ranks[i] < MaxSpellRank && (seat.BannedRanks & SpellBit(spell)) == 0 && !offered(card))
				ranks.push_back({ card, float(MaxSpellRank + 1 - loadout.Ranks[i]) * (HasPath(loadout.Path, PathNode::Bedrock) && IsBedrockSpell(spell) ? PathBias : 1.0f) });
		}
		const uint32_t families = RunFamiliesOf(loadout);
		for (const BoonDef& def : Boons)
		{
			const RunCard card{ RunCardKind::Boon, uint8_t(def.Id) };
			if (!BoonFits(loadout, def.Id) || (seat.BannedBoons & (uint64_t(1) << uint32_t(def.Id))) != 0 || offered(card))
				continue;
			const bool onFamily = (families & (1u << uint32_t(def.Family))) != 0 || def.Family == BoonFamily::Slinger;
			boons.push_back({ card, BoonRarityWeight(def.Rarity, depth) * (onFamily ? BoonFamilyWeight : 1.0f) * BiasBoon(loadout, def), def.Rarity });
		}
		for (const RuneDef& rune : Runes)
		{
			const RunCard card{ RunCardKind::Rune, uint8_t(rune.Id) };
			if (HasRune(loadout.Runes, rune.Id) || HasRune(seat.BannedRunes, rune.Id) || offered(card) || !RuneFitsBuild(loadout, rune.Id))
				continue;
			if (const float bias = BiasRune(loadout, rune.Id); bias > 0.0f)
				runes.push_back({ card, BoonRarityWeight(rune.Rarity, depth) * bias, rune.Rarity });
		}
		keepFloor(boons);
		if (loadout.Focus == RunCardKind::Rune)
			keepFloor(runes);
		std::array<std::pair<const std::vector<Candidate>*, float>, 4> kinds = { {
			{ &spells, spells.empty() ? 0.0f : SpellOfferWeight + SpellOfferPerSlot * float(free) },
			{ &ranks, ranks.empty() ? 0.0f : RankOfferWeight * (HasPath(loadout.Path, PathNode::Quarry) ? PathBias : 1.0f) },
			{ &boons, boons.empty() ? 0.0f : BoonOfferWeight },
			{ &runes, runes.empty() ? 0.0f : RuneOfferWeight * (HasPath(loadout.Path, PathNode::Gemcutter) ? PathBias : 1.0f) },
		} };
		if (loadout.Focus != RunCardKind::None)
		{
			const size_t wanted = loadout.Focus == RunCardKind::Spell ? 0 : loadout.Focus == RunCardKind::Rank ? 1 : loadout.Focus == RunCardKind::Boon ? 2 : 3;
			const size_t keep = kinds[wanted].second > 0.0f ? wanted : kinds[2].second > 0.0f ? 2 : 1;
			for (size_t i = 0; i < kinds.size(); i++)
				if (i != keep)
					kinds[i].second = 0.0f;
		}
		float kindTotal = 0.0f;
		for (const auto& kind : kinds)
			kindTotal += kind.second;
		if (kindTotal <= 0.0f)
			return;
		Random& random = seat.Rng;
		float roll = random.Float() * kindTotal;
		const std::vector<Candidate>* chosen = nullptr;
		for (const auto& [list, weight] : kinds)
		{
			if (weight <= 0.0f)
				continue;
			chosen = list;
			if ((roll -= weight) < 0.0f)
				break;
		}
		float total = 0.0f;
		for (const Candidate& candidate : *chosen)
			total += candidate.Weight;
		float pick = random.Float() * total;
		for (const Candidate& candidate : *chosen)
		{
			loadout.Offer[slot] = candidate.Card;
			if ((pick -= candidate.Weight) < 0.0f)
				break;
		}
	}

	bool RunDirector::Pick(World& world, uint32_t playerId, uint32_t choice)
	{
		if (playerId >= MaxPlayers || choice >= CardChoices || IsRunOver(m_Status.Phase))
			return false;
		RunSeat& seat = m_Seats[playerId];
		RunLoadout& loadout = seat.Loadout;
		if (!seat.Present || !loadout.HasOffer() || loadout.Offer[choice].IsEmpty())
			return false;
		const RunCard card = loadout.Offer[choice];
		if (!Grant(loadout, card))
			return false;
		seat.Picks.push_back({ card, RunStage(m_Status.Act, m_Status.Room) });
		ConsumeOffer(world, seat);
		world.RefreshTraits(world.FindPlayer(playerId));
		m_Revision++;
		return true;
	}

	bool RunDirector::Grant(RunLoadout& loadout, const RunCard& card)
	{
		switch (card.Kind)
		{
		case RunCardKind::Spell:
		{
			const auto free = std::find(loadout.Spells.begin(), loadout.Spells.begin() + RunSpellSlots, AbilityId::Count);
			if (free == loadout.Spells.begin() + RunSpellSlots || FindRunSlot(loadout, card.Spell()) >= 0)
				return false;
			*free = card.Spell();
			loadout.Ranks[size_t(free - loadout.Spells.begin()) + 1] = 1;
			return true;
		}
		case RunCardKind::Rank:
		{
			const int32_t slot = FindRunSlot(loadout, card.Spell());
			if (slot < 0 || loadout.Ranks[size_t(slot)] >= MaxSpellRank)
				return false;
			loadout.Ranks[size_t(slot)]++;
			return true;
		}
		case RunCardKind::Boon:
			if (!BoonFits(loadout, card.Boon()))
				return false;
			loadout.Boons[size_t(card.Boon())]++;
			return true;
		case RunCardKind::Rune:
			if (HasRune(loadout.Runes, card.Rune()))
				return false;
			loadout.Runes |= RuneBit(card.Rune());
			return true;
		default:
			return false;
		}
	}

	bool RunDirector::Build(World& world, uint32_t playerId, const RunLoadout& loadout)
	{
		if (playerId >= MaxPlayers || !m_Seats[playerId].Present)
			return false;
		m_Seats[playerId].Loadout = loadout;
		world.RefreshTraits(world.FindPlayer(playerId));
		m_Revision++;
		return true;
	}

	bool RunDirector::Reroll(World& world, uint32_t playerId)
	{
		if (playerId >= MaxPlayers)
			return false;
		RunSeat& seat = m_Seats[playerId];
		if (!seat.Present || !seat.Loadout.HasOffer() || seat.Loadout.Rerolls == 0)
			return false;
		seat.Loadout.Rerolls--;
		const uint8_t offers = seat.Loadout.Offers;
		Deal(world, seat);
		seat.Loadout.Offers = seat.Loadout.Offer[0].IsEmpty() ? uint8_t(0) : offers;
		m_Revision++;
		return true;
	}

	bool RunDirector::Banish(World& world, uint32_t playerId, uint32_t choice)
	{
		if (playerId >= MaxPlayers || choice >= CardChoices)
			return false;
		RunSeat& seat = m_Seats[playerId];
		RunLoadout& loadout = seat.Loadout;
		if (!seat.Present || !loadout.HasOffer() || loadout.Banishes == 0 || loadout.Offer[choice].IsEmpty())
			return false;
		const RunCard card = loadout.Offer[choice];
		if (card.Kind == RunCardKind::Spell)
			seat.BannedSpells |= SpellBit(card.Spell());
		else if (card.Kind == RunCardKind::Rank)
			seat.BannedRanks |= SpellBit(card.Spell());
		else if (card.Kind == RunCardKind::Rune)
			seat.BannedRunes |= RuneBit(card.Rune());
		else
			seat.BannedBoons |= uint64_t(1) << card.Id;
		loadout.Banishes--;
		DealSlot(world, seat, choice);
		std::stable_partition(loadout.Offer.begin(), loadout.Offer.end(), [](const RunCard& offered) { return !offered.IsEmpty(); });
		if (loadout.Offer[0].IsEmpty())
			ConsumeOffer(world, seat);
		m_Revision++;
		return true;
	}

	bool RunDirector::Skip(World& world, uint32_t playerId)
	{
		if (playerId >= MaxPlayers)
			return false;
		RunSeat& seat = m_Seats[playerId];
		if (!seat.Present || !seat.Loadout.HasOffer())
			return false;
		seat.Picks.push_back({ RunCard{}, RunStage(m_Status.Act, m_Status.Room) });
		ConsumeOffer(world, seat);
		m_Revision++;
		return true;
	}

	bool RunDirector::SetPaused(const World&, uint32_t playerId, bool paused)
	{
		if (playerId >= MaxPlayers || !m_Seats[playerId].Present)
			return false;
		m_Seats[playerId].Paused = paused;
		return true;
	}

	bool RunDirector::IsPaused(const World&) const
	{
		if (IsRunOver(m_Status.Phase))
			return false;
		const RunSeat* only = nullptr;
		for (const RunSeat& seat : m_Seats)
		{
			if (!seat.Present)
				continue;
			if (only)
				return false;
			only = &seat;
		}
		return only && only->Paused;
	}

	void RunDirector::UpdateEncounters(World& world, float dt, uint32_t players)
	{
		EntityRegistry& entities = world.GetEntities();
		uint32_t alive = 0;
		entities.Each<Enemy>([&](Entity entity, Enemy&)
		{
			const Health* health = entities.TryGet<Health>(entity);
			alive += health && !health->IsDead() ? 1u : 0u;
		});
		m_Status.Alive = uint16_t(alive);
		m_Status.Goal = 0;
		std::erase_if(m_Members, [&](Entity entity)
		{
			const Health* health = entities.TryGet<Health>(entity);
			return !health || health->IsDead();
		});
		if ((m_Treasure -= dt) <= 0.0f)
		{
			m_Treasure = TreasureInterval;
			if (const std::optional<Vec2> socket = ChooseSocket(world, FindEnemyDef(EntityKind::PrismaticCrawler)->Radius))
			{
				m_Arrivals.push_back({ EntityKind::PrismaticCrawler, *socket, 0.0f });
				Announce(world, "A prismatic crawler surfaces. Catch it before it burrows away", true);
			}
		}
		if (m_Open > 0)
		{
			m_EncounterClock += dt;
			uint32_t fighters = 0;
			uint32_t crawlers = 0;
			for (const Entity entity : m_Members)
				if (const Enemy* enemy = entities.TryGet<Enemy>(entity))
					(IsFighterKind(enemy->Type) ? fighters : crawlers)++;
			const bool arriving = std::any_of(m_Arrivals.begin(), m_Arrivals.end(), [](const Arrival& arrival) { return arrival.Member; });
			if (!arriving && fighters == 0 && crawlers <= ClearStragglers)
			{
				ClearEncounter(world);
				return;
			}
			const uint32_t crowd = EncounterCrowd + EncounterCrowdPerPlayer * (players > 1 ? players - 1 : 0);
			const uint32_t present = alive + uint32_t(m_Arrivals.size());
			if (fighters > 0 && m_Reinforcements < ReinforceWaves && (m_Reinforce -= dt) <= 0.0f)
			{
				m_Reinforce = ReinforceSeconds;
				m_Reinforcements++;
				const uint32_t count = std::min(ReinforceCrawlers + m_OpenTier - 1u, crowd > present ? crowd - present : 0u);
				if (const std::optional<Vec2> socket = count > 0 ? ChooseSocket(world, FindEnemyDef(EntityKind::JadeCrawler)->Radius) : std::nullopt)
				{
					Random& random = world.GetRandom();
					for (uint32_t i = 0; i < count; i++)
						m_Arrivals.push_back({ i == 0 && m_OpenTier >= 2 ? EntityKind::JadeCrawler : EntityKind::QuartzCrawler, *socket + FromAngle(random.Float() * 2.0f * Pi) * (PackSpread * std::sqrt(random.Float())), MemberStagger * float(i) });
				}
			}
			if (m_EncounterClock >= EncounterTimeout && m_Spawned < ActEncounters && present < crowd)
				SpawnEncounter(world, players);
			m_Status.Lull = 0.0f;
			return;
		}
		m_Lull -= dt;
		m_Status.Lull = std::max(m_Lull, 0.0f);
		if (m_Lull <= 0.0f && m_Spawned < ActEncounters)
			SpawnEncounter(world, players);
	}

	const EncounterDef* RunDirector::ChooseEncounter(uint8_t tier, Random& random) const
	{
		uint32_t options = 0;
		const EncounterDef* chosen = nullptr;
		for (const EncounterDef& encounter : EncountersFor(m_Rules.Master))
			if (encounter.Tier == tier && random.Below(++options) == 0)
				chosen = &encounter;
		return chosen;
	}

	std::vector<RunDirector::Recruit> RunDirector::Muster(const EncounterDef& encounter, uint32_t players, uint32_t affixes, Random& random) const
	{
		const uint32_t extra = players > 1 ? players - 1 : 0;
		std::vector<Recruit> roster;
		std::vector<EntityKind> mobile;
		for (const EncounterMember& member : encounter.Members)
		{
			const FighterKit* kit = FindFighterKit(member.Kind);
			const uint32_t count = kit ? member.Count : uint32_t(std::lround(float(member.Count) * (1.0f + 0.5f * float(extra))));
			for (uint32_t i = 0; i < count; i++)
				roster.push_back({ member.Kind });
			if (kit && !kit->Rooted && member.Count > 0)
				mobile.push_back(member.Kind);
		}
		for (uint32_t i = 0; i < extra && !mobile.empty(); i++)
			roster.push_back({ mobile[i % mobile.size()] });
		if (affixes > 0 && !mobile.empty())
			for (Recruit& recruit : roster)
				if (recruit.Kind == mobile.front())
				{
					recruit.Elite = true;
					recruit.Affixes = RollAffixes(random, recruit.Kind, affixes);
					break;
				}
		return roster;
	}

	void RunDirector::SpawnEncounter(World& world, uint32_t players)
	{
		Random& random = world.GetRandom();
		const uint32_t index = m_Spawned++;
		const uint8_t tier = EncounterTier(m_Status.Act, index);
		const EncounterDef* chosen = ChooseEncounter(tier, random);
		if (!chosen)
			return;
		float radius = 0.0f;
		for (const EncounterMember& member : chosen->Members)
			if (member.Count > 0)
				radius = std::max(radius, FindEnemyDef(member.Kind)->Radius);
		const std::optional<Vec2> socket = ChooseSocket(world, radius);
		if (!socket)
			return;
		const std::vector<Recruit> roster = Muster(*chosen, players, EncounterAffixes(m_Status.Act, index), random);
		float delay = 0.0f;
		for (const Recruit& recruit : roster)
		{
			m_Arrivals.push_back({ recruit.Kind, *socket + FromAngle(random.Float() * 2.0f * Pi) * (EncounterSpread * std::sqrt(random.Float())), delay, recruit.Elite ? EliteFighterHealth : 1.0f, recruit.Elite, true, recruit.Affixes });
			delay += MemberStagger;
		}
		m_OpenTier = m_Open == 0 ? tier : std::max(m_OpenTier, tier);
		m_EncounterClock = 0.0f;
		m_Reinforce = ReinforceSeconds;
		m_Reinforcements = 0;
		m_Open++;
		uint8_t leader = 0;
		for (const Recruit& recruit : roster)
			leader = recruit.Elite && leader == 0 ? uint8_t(recruit.Affixes | 0x80u) : leader;
		Announce(world, "Encounter " + std::to_string(index + 1) + " of " + std::to_string(ActEncounters) + ": " + chosen->Name + (leader ? ChampionText(uint8_t(leader & 0x7Fu)) : std::string()), false);
	}

	void RunDirector::ClearEncounter(World& world)
	{
		const uint8_t cleared = m_Open;
		m_Open = 0;
		m_Status.Wave = uint8_t(std::min<uint32_t>(m_Status.Wave + cleared, ActEncounters));
		m_Lull = EncounterLull;
		GainShards(world, (ClearWorth + ClearWorthPerTier * m_OpenTier) * cleared);
		if (m_Status.Wave % ChestEvery == 0 && m_Status.Wave < ActEncounters)
		{
			GrantOffers(world, 1);
			Announce(world, "A card for everyone", true);
		}
		if (m_Status.Wave >= ActEncounters)
		{
			OpenGate(world);
			return;
		}
		Announce(world, "Encounter cleared. Catch your breath", true);
	}

	void RunDirector::SpendOnly(World& world, float dt, uint32_t players)
	{
		EntityRegistry& entities = world.GetEntities();
		const EntityKind kind = RunOnlyKinds[std::max<uint8_t>(m_Rules.Only, 1) - 1];
		const EnemyDef* def = FindEnemyDef(kind);
		uint32_t alive = 0;
		uint32_t count = 0;
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Health* health = entities.TryGet<Health>(entity);
			if (!health || health->IsDead())
				return;
			alive++;
			count += enemy.Type == kind ? 1u : 0u;
		});
		for (const Arrival& arrival : m_Arrivals)
			count += arrival.Kind == kind ? 1u : 0u;
		const uint32_t pending = uint32_t(m_Arrivals.size());
		const float rate = float(m_Rules.Spawns) / 100.0f;
		const bool fighter = IsFighterKind(kind);
		m_Status.Alive = uint16_t(alive);
		m_Status.Goal = uint16_t(std::min<uint32_t>(uint32_t(std::lround(float(fighter ? FighterOnlyGoal : GetShardfallPopulation(m_Status.ActClock, players, m_Status.Act)) * (fighter ? PartyScale(players) : rate))), ShardfallEnemyCap));
		const float minutes = RunMinutes(m_Status.Act, m_Status.ActClock);
		m_Budget = std::min(m_Budget + BudgetRate * (1.0f + 0.1f * minutes) * PartyScale(players) * rate * dt, BudgetReserve);
		if (rate <= 0.0f || (kind != EntityKind::PrismaticCrawler && alive + pending >= m_Status.Goal))
			return;
		uint32_t cap = ShardfallEnemyCap;
		for (const auto& [capped, limit] : Caps)
			cap = capped == kind ? limit : cap;
		const uint32_t cost = std::max<uint32_t>(def->Cost, 1u);
		const uint32_t room = m_Status.Goal > alive + pending ? m_Status.Goal - alive - pending : 1u;
		const uint32_t group = std::min({ std::max(OnlyGroupCost / cost, 1u), cap > count ? cap - count : 0u, fighter ? room : ShardfallEnemyCap, ShardfallEnemyCap > alive + pending ? ShardfallEnemyCap - alive - pending : 0u });
		if (group == 0)
			return;
		const bool afford = float(cost * group) <= m_Budget;
		if (kind != EntityKind::PrismaticCrawler && !fighter && !afford && alive + pending >= uint32_t(m_Status.Goal) / 3u)
			return;
		const std::optional<Vec2> socket = ChooseSocket(world, def->Radius);
		if (!socket)
			return;
		if (afford)
			m_Budget -= float(cost * group);
		Random& random = world.GetRandom();
		for (uint32_t i = 0; i < group; i++)
		{
			uint8_t affixes = 0;
			if (m_Rules.Affix == RandomAffix)
				affixes = RollAffixes(random, kind, 1);
			else if (m_Rules.Affix > 0 && AffixFits(kind, EliteAffix(m_Rules.Affix - 1)))
				affixes = AffixBit(EliteAffix(m_Rules.Affix - 1));
			const bool elite = m_Rules.Affix > 0;
			m_Arrivals.push_back({ kind, *socket + FromAngle(random.Float() * 2.0f * Pi) * (PackSpread * std::sqrt(random.Float())), float(i) * MemberStagger, elite && fighter ? EliteFighterHealth : 1.0f, elite, false, affixes });
		}
	}

	void RunDirector::Arrive(World& world, float dt, uint32_t players)
	{
		for (size_t i = 0; i < m_Arrivals.size();)
		{
			Arrival& arrival = m_Arrivals[i];
			if ((arrival.Delay -= dt) > 0.0f)
			{
				i++;
				continue;
			}
			const EnemyDef* def = FindEnemyDef(arrival.Kind);
			EnemyScaling scaling = Scale(players, arrival.Kind);
			scaling.Health *= arrival.Health;
			scaling.Elite = arrival.Elite;
			if (arrival.Elite && IsFighterKind(arrival.Kind))
				scaling.Damage *= arrival.Champion ? ChampionDamage : EliteFighterDamage;
			const bool veyra = arrival.Kind == EntityKind::Veyra;
			const float size = veyra ? 1.0f : arrival.Champion ? ChampionSize : arrival.Elite ? EliteSize : 1.0f;
			const Entity entity = world.SpawnEnemy(arrival.Kind, world.FindFreeSpotNear(arrival.Position, def->Radius * size), scaling);
			if (Enemy* enemy = world.GetEntities().TryGet<Enemy>(entity))
			{
				enemy->Sprout = m_Rules.Master != MasterId::None ? MasterRiseSeconds : SproutSeconds;
				enemy->Rank = arrival.Rank;
				if (IsFighterKind(arrival.Kind))
					enemy->CooldownScale *= FighterPace;
				if (arrival.Rank > 0)
					enemy->CooldownScale *= VeteranCooldown;
				if (arrival.Champion)
				{
					enemy->Champion = true;
					enemy->PoiseScale = ChampionPoise;
					m_Champion = entity;
					if (Replicated* replicated = world.GetEntities().TryGet<Replicated>(entity))
						replicated->Scale = uint8_t(std::lround(size * 16.0f));
					if (Collider* collider = world.GetEntities().TryGet<Collider>(entity))
						collider->Radius = def->Radius * size;
				}
				enemy->Strafe = world.GetRandom().Below(2) == 0 ? 1.0f : -1.0f;
				if (const FighterKit* kit = FindFighterKit(arrival.Kind))
					enemy->GuardLeft = kit->Guard;
				if (arrival.Pack != 0)
				{
					enemy->Awake = false;
					enemy->Pack = arrival.Pack;
					if (const Transform* transform = world.GetEntities().TryGet<Transform>(entity))
						enemy->Home = transform->Position;
					enemy->Wander = 1.0f + 2.0f * world.GetRandom().Float();
				}
			}
			if (arrival.Affixes != 0)
				ApplyAffixes(world, entity, arrival.Affixes);
			if (arrival.Member && entity.IsValid())
				m_Members.push_back(entity);
			m_Arrivals.erase(m_Arrivals.begin() + ptrdiff_t(i));
		}
	}

	void RunDirector::Recycle(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const EnemyDef* def = FindEnemyDef(enemy.Type);
			Transform* transform = entities.TryGet<Transform>(entity);
			if (!def || !transform || def->Behavior == EnemyBehavior::Treasure || def->Behavior == EnemyBehavior::Egg || enemy.Sprout > 0.0f || !enemy.Awake)
				return;
			if (std::find(m_Guardians.begin(), m_Guardians.end(), entity) != m_Guardians.end())
				return;
			const float travel = world.GetNavigation(def->Radius).GetTravelDistance(transform->Position);
			enemy.Far = std::isfinite(travel) && travel <= RecycleDistance ? 0.0f : enemy.Far + dt;
			if (enemy.Far < RecycleSeconds)
				return;
			enemy.Far = 0.0f;
			const std::optional<Vec2> socket = ChooseSocket(world, def->Radius);
			if (!socket)
				return;
			transform->Position = world.FindFreeSpotNear(*socket, def->Radius);
			enemy.Anchor = transform->Position;
			enemy.Sprout = SproutSeconds;
			if (MotionHistory* history = entities.TryGet<MotionHistory>(entity))
			{
				history->Positions.fill(transform->Position);
				history->FirstTick = world.GetTick() + 1;
			}
		});
	}

	void RunDirector::UpdateHazards(World& world, float dt)
	{
		const Level& level = world.GetLevel();
		if (!IsFrostMap(level.Kind))
			return;
		EntityRegistry& entities = world.GetEntities();
		const auto inWater = [&](Vec2 position)
		{
			return IsHazardLiquid(level.Map.GetTerrain(int32_t(std::floor(position.x)), int32_t(std::floor(position.y))));
		};
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.PlayerId >= MaxPlayers)
				return;
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (!controller.State.Alive || !transform || controller.State.IsDashing() || controller.State.IsFalling() || !inWater(transform->Position))
				m_ColdBank[controller.PlayerId] = 0.0f;
			else
				m_ColdBank[controller.PlayerId] += RunWaterDamagePerSecond * dt;
		});
		m_HazardTick += dt;
		if (m_HazardTick < RunHazardTickSeconds)
			return;
		const float tick = m_HazardTick;
		m_HazardTick = 0.0f;
		std::vector<std::pair<Entity, int32_t>> victims;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.PlayerId >= MaxPlayers)
				return;
			const int32_t damage = int32_t(m_ColdBank[controller.PlayerId]);
			if (damage <= 0)
				return;
			m_ColdBank[controller.PlayerId] -= float(damage);
			victims.emplace_back(entity, damage);
		});
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			const Health* health = entities.TryGet<Health>(entity);
			if (!transform || !health || health->IsDead() || enemy.Sprout > 0.0f || !inWater(transform->Position))
				return;
			victims.emplace_back(entity, std::max(int32_t(std::ceil(float(health->Max) * RunWaterEnemyFraction * tick)), 1));
		});
		for (const auto& [entity, damage] : victims)
			ApplyDamage(world, entity, { .Amount = damage, .Damages = Element::Cold, .Unmitigated = true });
	}

	void RunDirector::StartRooms(World& world)
	{
		m_Map = MakeActMap(m_Rules.Seed, m_Status.Act, m_Rules.Master);
		uint8_t layer = m_Rules.Master != MasterId::None ? std::min<uint8_t>(m_Rules.StartMinute, m_Map.Guardian()) : uint8_t(0);
		uint8_t entry = NoRoom;
		for (; layer < m_Map.Guardian() && entry == NoRoom; layer++)
			for (uint8_t column = m_Map.Width[layer]; column-- > 0;)
				if (!IsCalmRoom(m_Map.At(RoomIndex(layer, column)).Kind))
					entry = RoomIndex(layer, column);
		if (entry == NoRoom)
			entry = RoomIndex(m_Map.Guardian(), 0);
		const MapKind map = RoomMapFor(m_Rules.Master, m_Status.Act, entry, m_Map.At(entry).Kind);
		if (world.GetSettings().Map != map || world.GetSettings().Seed != RoomLevelSeed(m_Rules.Seed, m_Status.Act, m_Map, entry))
		{
			TravelTo(world, entry);
			return;
		}
		m_Status.Room = entry;
		m_Status.Route = RoomBit(entry);
		EnterRoom(world);
	}

	void RunDirector::TravelTo(World& world, uint8_t room)
	{
		if (m_Reward != RoomReward::None)
			GiveReward(world, std::exchange(m_Reward, RoomReward::None));
		m_Status.Room = room;
		m_Status.Route |= RoomBit(room);
		m_Status.DoorsPlaced = false;
		m_Status.Cleared = false;
		m_Status.Votes = {};
		m_DoorHold = 0.0f;
		m_DoorPick = NoRoom;
		for (RunSeat& seat : m_Seats)
			seat.Door = NoRoom;
		m_PendingArena = ArenaChange{ RoomMapFor(m_Rules.Master, m_Status.Act, room, m_Map.At(room).Kind), RoomLevelSeed(m_Rules.Seed, m_Status.Act, m_Map, room) };
		m_Revision++;
	}

	void RunDirector::EnterRoom(World& world)
	{
		for (RunSeat& seat : m_Seats)
			seat.Hurt = false;
		const MapRoom& node = m_Map.At(m_Status.Room);
		m_Status.DoorsPlaced = false;
		m_Status.Cleared = false;
		m_Status.RoomClock = 0.0f;
		m_Status.Par = 0.0f;
		m_Status.Medal = RoomMedal::None;
		m_Status.Votes = {};
		m_Status.PhaseClock = 0.0f;
		m_DoorHold = 0.0f;
		m_DoorPick = NoRoom;
		m_SinceClear = 0.0f;
		m_Reward = RoomReward::None;
		m_Champion = {};
		m_Status.Champion = 0;
		m_Status.ChampionPhase = 0;
		EntityRegistry& entities = world.GetEntities();
		std::vector<Entity> downed;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (!controller.State.Alive)
				downed.push_back(entity);
		});
		for (const Entity entity : downed)
			world.RevivePlayer(entity, RoomReviveHealth);
		for (RunSeat& seat : m_Seats)
		{
			seat.Revive = 0.0f;
			seat.Loadout.Rested = 0;
			seat.Winds = 0;
			if (seat.Present && node.Kind == RoomKind::Shop)
				FillShop(seat);
		}
		switch (node.Kind)
		{
		case RoomKind::Guardian:
			if (m_Rules.Master != MasterId::None)
			{
				StartBoss(world);
				break;
			}
			m_Status.Phase = RunPhase::Gate;
			Announce(world, ActName(m_Status.Act) + " guardian: step onto the guardian stone in the cobbled ring when you are ready", false);
			break;
		case RoomKind::Rest:
			m_Status.Phase = RunPhase::Act;
			m_Status.Cleared = true;
			Announce(world, "A quiet place. Rest at the left altar to heal, or train at the right one to rank up a spell, then pick a door", true);
			break;
		case RoomKind::Shop:
			m_Status.Phase = RunPhase::Act;
			m_Status.Cleared = true;
			Announce(world, m_Rules.Master != MasterId::None ? "The Forge. Spend your shards on gems, a rank or a draught, then pick a door" : "A crystal merchant. Spend your shards, sell or reorder sigils, then pick a door", true);
			break;
		case RoomKind::Shrine:
			m_Status.Phase = RunPhase::Act;
			m_Status.Cleared = true;
			Announce(world, "An old shrine. Each of you may ask one boon of it, then pick a door", true);
			break;
		default:
			m_Status.Phase = RunPhase::Act;
			SpawnRoom(world, std::max(world.CountPlayers(), 1u));
			break;
		}
		m_Revision++;
	}

	void RunDirector::SpawnRoom(World& world, uint32_t players)
	{
		const MapRoom& node = m_Map.At(m_Status.Room);
		const bool elite = node.Kind == RoomKind::Elite;
		const bool master = m_Rules.Master != MasterId::None;
		Random random(MixSeed(m_Rules.Seed, 0xF16u + m_Status.Act, m_Status.Room));
		m_RoomTier = RoomTier(m_Map, m_Status.Act, m_Status.Room, node.Kind);
		const uint8_t rank = m_Status.Act >= 2 || m_RoomTier >= 3 ? 1 : 0;
		const uint32_t extra = players > 1 ? players - 1 : 0;
		std::vector<std::vector<Recruit>> packs;
		std::string title;
		if (master)
		{
			m_Waves.clear();
			m_Probe = false;
			std::vector<std::vector<Recruit>> waves;
			if (!m_Probed && RoomLayer(m_Status.Room) == ProbeLayer(m_Map))
			{
				m_Probed = true;
				m_Probe = true;
				waves.push_back({ Recruit{ .Kind = EntityKind::Veyra, .Champion = true } });
				title = "Veyra steps onto the ice to take your measure";
			}
			else if (elite)
			{
				std::vector<const ChampionDef*> options;
				for (const ChampionDef& champion : Champions)
					if (champion.MinAct <= m_Status.Act && IsMasterMinion(champion.Kind))
						options.push_back(&champion);
				const ChampionDef& champion = *options[random.Below(uint32_t(options.size()))];
				const EntityKind partner = champion.Kind == EntityKind::IceDuelist ? EntityKind::RimeArcher : EntityKind::IceDuelist;
				const EntityKind support = random.Below(2) == 0 ? EntityKind::RimeMender : EntityKind::FrostHerald;
				waves.push_back({ Recruit{ champion.Kind, true, 0, ChampionRank, true }, Recruit{ partner, false, 0, 1 }, Recruit{ support, false, 0, 1 } });
				waves.push_back({ Recruit{ EntityKind::FrostHound, false, 0, 1 }, Recruit{ EntityKind::FrostHound, false, 0, 1 }, Recruit{ EntityKind::FrostHound, false, 0, 1 }, Recruit{ partner, false, 0, 1 } });
				title = std::string("Champion: ") + champion.Name;
			}
			else
			{
				const uint8_t layer = RoomLayer(m_Status.Room);
				const uint32_t count = 1u + (layer >= 2 ? 1u : 0u) + (layer >= m_Map.Guardian() / 2 ? 1u : 0u) + (layer >= m_Map.Guardian() * 3 / 4 ? 1u : 0u);
				const uint8_t veteran = m_RoomTier >= 4 ? 2 : m_RoomTier >= 3 ? 1 : 0;
				for (uint32_t e = 0; e < count; e++)
					if (const EncounterDef* chosen = ChooseEncounter(uint8_t(std::max<int32_t>(int32_t(m_RoomTier) - int32_t(e % 2), 1)), random))
					{
						std::vector<Recruit> roster = Muster(*chosen, players, 0, random);
						for (Recruit& recruit : roster)
							recruit.Rank = veteran;
						waves.push_back(std::move(roster));
						if (title.empty())
							title = chosen->Name;
					}
			}
			uint32_t fighters = 0;
			for (const std::vector<Recruit>& wave : waves)
				for (const Recruit& recruit : wave)
					fighters += recruit.Champion ? 8u : recruit.Elite ? 2u : 1u;
			m_Status.Par = RoomPar(fighters, 0);
			if (!waves.empty())
			{
				ReleaseWave(world, waves.front(), 1.0f);
				m_Waves.assign(std::make_move_iterator(waves.begin() + 1), std::make_move_iterator(waves.end()));
			}
			Announce(world, title, false);
			return;
		}
		if (elite)
		{
			std::vector<const ChampionDef*> options;
			for (const ChampionDef& champion : Champions)
				if (champion.MinAct <= m_Status.Act && !IsMasterMinion(champion.Kind))
					options.push_back(&champion);
			const ChampionDef& champion = *options[random.Below(uint32_t(options.size()))];
			const uint32_t affixes = m_Status.Act >= 2 ? m_Status.Act - 1u : 0u;
			packs.push_back({ Recruit{ champion.Kind, true, affixes > 0 ? RollAffixes(random, champion.Kind, affixes, AffixBit(EliteAffix::Splitting)) : uint8_t(0), ChampionRank, true } });
			std::vector<Recruit> brood;
			const uint32_t crawlers = uint32_t(std::lround(float(3u + m_Status.Act) * (1.0f + 0.5f * float(extra))));
			for (uint32_t i = 0; i < crawlers; i++)
				brood.push_back({ i < m_Status.Act - 1u ? EntityKind::JadeCrawler : EntityKind::QuartzCrawler });
			if (!brood.empty())
				packs.push_back(std::move(brood));
			if (m_Status.Act >= 2)
			{
				constexpr EntityKind Guards[] = { EntityKind::CrystalDuelist, EntityKind::ShardArcher, EntityKind::PrismMage };
				EntityKind guard = Guards[random.Below(uint32_t(std::size(Guards)))];
				if (guard == champion.Kind)
					guard = champion.Kind == EntityKind::ShardArcher ? EntityKind::CrystalDuelist : EntityKind::ShardArcher;
				packs.push_back({ Recruit{ guard, false, 0, 1 } });
			}
			title = std::string("Champion: ") + champion.Name;
		}
		else
		{
			const uint32_t encounters = RoomEncounters(m_Status.Act, m_Status.Room);
			for (uint32_t e = 0; e < encounters; e++)
			{
				const EncounterDef* chosen = ChooseEncounter(uint8_t(std::max<int32_t>(int32_t(m_RoomTier) - int32_t(e), 1)), random);
				if (!chosen)
					continue;
				title += (title.empty() ? "" : ", and ") + std::string(chosen->Name);
				std::vector<Recruit> roster = Muster(*chosen, players, 0, random);
				std::vector<Recruit> lead;
				std::vector<Recruit> crawlers;
				for (Recruit& recruit : roster)
				{
					recruit.Rank = IsFighterKind(recruit.Kind) ? rank : 0;
					(IsFighterKind(recruit.Kind) ? lead : crawlers).push_back(recruit);
				}
				const size_t half = crawlers.size() / 2;
				lead.insert(lead.end(), crawlers.begin(), crawlers.begin() + ptrdiff_t(half));
				packs.push_back(std::move(lead));
				if (crawlers.size() > half)
					packs.emplace_back(crawlers.begin() + ptrdiff_t(half), crawlers.end());
			}
			const uint32_t count = uint32_t(std::lround(float(ReinforceCrawlers + m_RoomTier) * (1.0f + 0.5f * float(extra))));
			std::vector<Recruit> swarm;
			for (uint32_t i = 0; i < count; i++)
				swarm.push_back({ i == 0 && m_RoomTier >= 2 ? EntityKind::JadeCrawler : i == 1 && m_RoomTier >= 3 ? EntityKind::SapphireCrawler : EntityKind::QuartzCrawler });
			if (!swarm.empty())
				packs.push_back(std::move(swarm));
		}
		const std::vector<Vec2> sockets = PackSockets(world.GetLevel(), random, packs.size());
		uint32_t fighters = 0;
		uint32_t others = 0;
		uint8_t leader = 0;
		for (size_t p = 0; p < packs.size(); p++)
		{
			if (m_NextPack == 0)
				m_NextPack = 1;
			const uint16_t pack = m_NextPack++;
			float delay = 0.0f;
			for (const Recruit& recruit : packs[p])
			{
				const float health = recruit.Champion ? ChampionHealthOf(recruit.Kind) : recruit.Elite ? EliteFighterHealth : 1.0f;
				m_Arrivals.push_back({ recruit.Kind, sockets[p] + FromAngle(random.Float() * 2.0f * Pi) * (recruit.Champion ? 0.0f : EncounterSpread * std::sqrt(random.Float())), delay, health, recruit.Elite, true, recruit.Affixes, pack, recruit.Rank, recruit.Champion });
				delay += MemberStagger;
				(IsFighterKind(recruit.Kind) ? fighters : others) += recruit.Champion ? 8u : recruit.Elite ? 2u : 1u;
				leader = recruit.Elite && leader == 0 ? uint8_t(recruit.Affixes | 0x80u) : leader;
			}
		}
		m_Status.Par = RoomPar(fighters, others);
		Announce(world, title + (leader && (leader & 0x7Fu) ? ChampionText(uint8_t(leader & 0x7Fu)) : std::string()), false);
	}

	void RunDirector::UpdateRoom(World& world, float dt)
	{
		if (m_PendingArena)
			return;
		EntityRegistry& entities = world.GetEntities();
		uint32_t alive = 0;
		entities.Each<Enemy>([&](Entity entity, Enemy&)
		{
			const Health* health = entities.TryGet<Health>(entity);
			alive += health && !health->IsDead() ? 1u : 0u;
		});
		m_Status.Alive = uint16_t(alive);
		m_Status.Goal = 0;
		std::erase_if(m_Members, [&](Entity entity)
		{
			const Health* health = entities.TryGet<Health>(entity);
			return !health || health->IsDead();
		});
		if (!m_Status.Cleared)
		{
			m_Status.RoomClock += dt;
			UpdateChampion(world);
			if (const Health* health = m_Probe ? entities.TryGet<Health>(m_Champion) : nullptr; health && !health->IsDead() && float(health->Current) <= VeyraWithdraw * float(health->Max))
			{
				if (const Transform* transform = entities.TryGet<Transform>(m_Champion))
					world.SpawnEffect(AbilityId::Warp, transform->Position, transform->Facing, NoPlayer, 0, 1.0f);
				world.DestroyEntity(m_Champion);
				std::erase(m_Members, m_Champion);
				m_Champion = {};
				m_Status.Champion = 0;
				m_Probe = false;
				Announce(world, "Veyra: \"Enough. I have seen how you fight. Find me at the Glacier Throne.\"", false);
			}
			UpdateWaves(world);
			uint32_t fighters = 0;
			uint32_t crawlers = 0;
			for (const Entity entity : m_Members)
				if (const Enemy* enemy = entities.TryGet<Enemy>(entity))
					(IsFighterKind(enemy->Type) ? fighters : crawlers)++;
			const bool arriving = std::any_of(m_Arrivals.begin(), m_Arrivals.end(), [](const Arrival& arrival) { return arrival.Member; });
			if (!arriving && m_Waves.empty() && fighters == 0 && crawlers <= ClearStragglers)
				ClearRoom(world);
			return;
		}
		m_SinceClear += dt;
		if (m_SinceClear > MomentumGrace)
			m_Status.Momentum = std::max(m_Status.Momentum - MomentumDecay * dt, 0.0f);
		if (!world.GetLevel().Altars.empty() && m_Map.At(m_Status.Room).Kind == RoomKind::Rest)
			UpdateRest(world);
		UpdateDoors(world, dt);
	}

	void RunDirector::ClearRoom(World& world)
	{
		const MapRoom& node = m_Map.At(m_Status.Room);
		const RoomMedal medal = MedalFor(m_Status.RoomClock, m_Status.Par);
		m_Status.Cleared = true;
		m_Status.Medal = medal;
		m_Status.Momentum = std::min(m_Status.Momentum + MomentumGain[size_t(medal)], 1.0f);
		m_Status.Golds = uint16_t(m_Status.Golds + (medal == RoomMedal::Gold ? 1 : 0));
		m_Status.Champion = 0;
		GrantShards(uint32_t(ShardsPerRoom + ShardsPerTier * m_RoomTier + MedalShards[size_t(medal)] + (node.Kind == RoomKind::Elite ? EliteShards : 0)));
		m_Status.Rooms++;
		m_SinceClear = 0.0f;
		Crumble(world);
		const float share = node.Kind == RoomKind::Elite ? EliteClearWorth : 1.0f;
		GainShards(world, uint32_t(std::lround(float(ClearWorth + ClearWorthPerTier * m_RoomTier) * share)));
		if (node.Reward == RoomReward::Cache)
			GainShards(world, uint32_t(std::lround(float(CacheShards) / ShardsPerWorth)));
		std::string text = "Room cleared in " + ClockText(m_Status.RoomClock);
		if (medal != RoomMedal::None)
			text += ", " + std::string(RoomMedalNames[size_t(medal)]) + " medal";
		Announce(world, text + ". Pick a door when you are ready", true);
		for (uint32_t id = 0; id < MaxPlayers; id++)
			if (RunSeat& seat = m_Seats[id]; seat.Present && !seat.Hurt && HasPath(seat.Loadout.Path, PathNode::CleanHands))
			{
				seat.Lift = uint8_t(std::min<uint32_t>(seat.Lift + 1u, 3u));
				world.Notify(id, "Clean Hands: your next offer is one rarity higher", true);
			}
		for (uint32_t id = 0; id < MaxPlayers; id++)
			if (HasNode(id, PathNode::GlassEdge))
				if (Health* health = world.GetEntities().TryGet<Health>(world.FindPlayer(id)); health && !health->IsDead())
					health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(std::lround(float(health->Max) * PathGlassShare))));
		if (node.Reward != RoomReward::None && node.Reward != RoomReward::Cache)
			GiveReward(world, node.Reward);
		if (m_Rules.Master != MasterId::None)
			PlaceDoors(world);
		m_Revision++;
	}

	std::vector<Vec2> RunDirector::RingSpots(World& world, Vec2 center, size_t count, float radius, float nearest, float farthest)
	{
		const Level& level = world.GetLevel();
		const FlowField& field = world.GetNavigation(radius);
		EntityRegistry& entities = world.GetEntities();
		std::vector<Vec2> players;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (const Transform* transform = entities.TryGet<Transform>(entity); transform && controller.State.Alive)
				players.push_back(transform->Position);
		});
		const float keep = std::max(nearest - 1.5f, 0.0f);
		std::vector<Vec2> pool;
		for (float ring = nearest; ring <= farthest + 0.01f; ring += 1.0f)
			for (uint32_t step = 0; step < 24; step++)
			{
				const Vec2 candidate = center + FromAngle(float(step) * (2.0f * Pi / 24.0f) + ring) * ring;
				const Vec2 spot = world.FindFreeSpotNear(candidate, radius);
				if (LengthSquared(spot - candidate) > 1.0f || !field.IsReachable(spot) || !Dry(level, spot, radius))
					continue;
				if (std::all_of(players.begin(), players.end(), [&](Vec2 player) { return LengthSquared(player - spot) >= keep * keep; }))
					pool.push_back(spot);
			}
		Random& random = world.GetRandom();
		std::vector<Vec2> chosen;
		while (chosen.size() < count && !pool.empty())
		{
			float best = -1e9f;
			size_t pick = 0;
			for (size_t i = 0; i < pool.size(); i++)
			{
				const Vec2 offset = pool[i] - center;
				float score = 2.0f * random.Float() + 0.25f * offset.y - (std::abs(offset.y) > 6.0f ? 4.0f : 0.0f) - (std::abs(offset.x) > 10.5f ? 4.0f : 0.0f) - (offset.y < -4.0f ? 2.0f : 0.0f);
				float gap = 6.0f;
				for (const Vec2 other : chosen)
					gap = std::min(gap, Length(pool[i] - other));
				score += chosen.empty() ? 0.0f : 1.5f * gap;
				if (score > best)
				{
					best = score;
					pick = i;
				}
			}
			chosen.push_back(pool[pick]);
			pool.erase(pool.begin() + ptrdiff_t(pick));
		}
		while (chosen.size() < count)
			chosen.push_back(ChooseSocket(world, radius).value_or(center));
		return chosen;
	}

	void RunDirector::ReleaseWave(World& world, const std::vector<Recruit>& wave, float delay)
	{
		if (wave.empty())
			return;
		const size_t pending = size_t(std::count_if(m_Arrivals.begin(), m_Arrivals.end(), [](const Arrival& arrival) { return arrival.Member; }));
		const size_t room = MasterEnemyCap > m_Members.size() + pending ? MasterEnemyCap - m_Members.size() - pending : 0;
		if (room < wave.size())
		{
			if (room > 0)
				ReleaseWave(world, std::vector<Recruit>(wave.begin(), wave.begin() + ptrdiff_t(room)), delay);
			return;
		}
		float radius = 0.4f;
		for (const Recruit& recruit : wave)
			if (const EnemyDef* def = FindEnemyDef(recruit.Kind))
				radius = std::max(radius, def->Radius * (recruit.Champion && recruit.Kind != EntityKind::Veyra ? ChampionSize : 1.0f));
		const std::vector<Vec2> spots = RingSpots(world, PartyCenter(world, world.GetLevel().PlayerSpawn), wave.size(), radius, 7.0f, 10.0f);
		for (size_t i = 0; i < wave.size(); i++)
		{
			const Recruit& recruit = wave[i];
			const float health = recruit.Kind == EntityKind::Veyra ? (m_Probe ? VeyraProbeHealth : VeyraFinalHealth) : recruit.Champion ? ChampionHealthOf(recruit.Kind) : recruit.Elite ? EliteFighterHealth : 1.0f;
			m_Arrivals.push_back({ recruit.Kind, spots[i], delay + 0.35f * float(i), health, recruit.Elite, true, recruit.Affixes, 0, recruit.Rank, recruit.Champion });
		}
		m_WaveSize = uint32_t(wave.size());
	}

	void RunDirector::UpdateWaves(World& world)
	{
		if (m_Waves.empty() || std::any_of(m_Arrivals.begin(), m_Arrivals.end(), [](const Arrival& arrival) { return arrival.Member; }))
			return;
		if (float(m_Members.size()) > NextWaveLeft * float(m_WaveSize))
			return;
		ReleaseWave(world, m_Waves.front(), 0.6f);
		m_Waves.erase(m_Waves.begin());
		Announce(world, "More of Veyra's servants rise from the ice", false);
	}

	void RunDirector::PlaceDoors(World& world)
	{
		const Level& level = world.GetLevel();
		const uint8_t mask = DoorMaskOf(m_Map, m_Status.Room);
		if (mask == 0 || level.Doors.size() != DoorSlots)
			return;
		const Vec2 center = PartyCenter(world, level.PlayerSpawn);
		const FlowField& field = world.GetNavigation(0.4f);
		std::vector<uint8_t> slots;
		for (uint8_t slot = 0; slot < DoorSlots; slot++)
			if (mask & (1u << slot))
				slots.push_back(slot);
		const Vec2 middle(float(level.Map.GetWidth()) * 0.5f, float(level.Map.GetHeight()) * 0.5f);
		const float inward = middle.x >= center.x ? 1.0f : -1.0f;
		for (uint32_t attempt = 0; attempt < 8; attempt++)
		{
			const float side = attempt % 2 == 0 ? 1.0f : -1.0f;
			const Vec2 row = center + Vec2(inward * 3.0f * float(attempt / 2), 0.0f);
			std::array<Vec2, DoorSlots> placed = m_Status.Doors;
			std::vector<Vec2> taken;
			bool fits = true;
			for (size_t i = 0; i < slots.size() && fits; i++)
			{
				const float spread = (float(i) - 0.5f * float(slots.size() - 1)) * DoorSpacing;
				const Vec2 want = row + Vec2(spread, side * (DoorRise + (slots.size() == 3 && i == 1 ? 0.8f : 0.0f)));
				fits = false;
				for (float ring = 0.0f; ring <= 4.0f && !fits; ring += 0.5f)
					for (uint32_t step = 0; step < (ring > 0.0f ? 12u : 1u) && !fits; step++)
					{
						const Vec2 candidate = want + FromAngle(float(step) * (2.0f * Pi / 12.0f)) * ring;
						const Vec2 spot = world.FindFreeSpotNear(candidate, DoorRadius * 0.5f);
						if (LengthSquared(spot - candidate) > 0.5f || !field.IsReachable(spot) || !Dry(level, spot, DoorRadius * 0.7f) || LengthSquared(spot - center) < 3.0f * 3.0f)
							continue;
						if (std::any_of(taken.begin(), taken.end(), [&](Vec2 other) { return LengthSquared(other - spot) < (DoorSpacing - 0.6f) * (DoorSpacing - 0.6f); }))
							continue;
						placed[slots[i]] = spot;
						taken.push_back(spot);
						fits = true;
					}
			}
			if (!fits)
				continue;
			m_Status.Doors = placed;
			m_Status.DoorsPlaced = true;
			return;
		}
	}

	void RunDirector::UpdateStillness(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		const Enemy* veyra = entities.TryGet<Enemy>(m_Champion);
		const Health* health = entities.TryGet<Health>(m_Champion);
		if (!veyra || veyra->Type != EntityKind::Veyra || veyra->Sprout > 0.0f || !health || health->IsDead())
		{
			m_Still = {};
			return;
		}
		std::vector<Vec2> strikes;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (controller.PlayerId >= MaxPlayers || !transform || !controller.State.Alive)
				return;
			float& still = m_Still[controller.PlayerId];
			Vec2& anchor = m_StillAt[controller.PlayerId];
			if (LengthSquared(transform->Position - anchor) > VeyraStillRadius * VeyraStillRadius)
			{
				anchor = transform->Position;
				still = 0.0f;
				return;
			}
			if ((still += dt) < VeyraStillSeconds)
				return;
			still = 0.0f;
			strikes.push_back(transform->Position);
		});
		const float scale = veyra->DamageScale;
		for (const Vec2 target : strikes)
		{
			AbilityContext context;
			context.Origin = target;
			context.Target = target;
			context.Direction = Vec2(0.0f, 1.0f);
			context.Side = Team::Enemies;
			context.Source = m_Champion;
			context.DamageScale = scale;
			context.BaseDamage = VeyraStillDamage;
			context.PushScale = 0.5f;
			ExecuteAbility(world, AbilityId::CrystalRain, context);
		}
	}

	void RunDirector::UpdateRest(World& world)
	{
		const std::vector<Vec2>& altars = world.GetLevel().Altars;
		EntityRegistry& entities = world.GetEntities();
		struct Visit
		{
			Entity Handle;
			uint32_t PlayerId = 0;
			uint8_t Altar = 0;
		};
		std::vector<Visit> visits;
		entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			if (!transform || !controller.State.Alive || controller.PlayerId >= MaxPlayers || m_Seats[controller.PlayerId].Loadout.Rested != 0)
				return;
			for (size_t i = 0; i < altars.size() && i < 2; i++)
				if (LengthSquared(transform->Position - altars[i]) <= AltarRadius * AltarRadius)
				{
					visits.push_back({ entity, controller.PlayerId, uint8_t(i + 1) });
					break;
				}
		});
		for (const Visit& visit : visits)
		{
			RunSeat& seat = m_Seats[visit.PlayerId];
			seat.Loadout.Rested = visit.Altar;
			world.SpawnEffect(AbilityId::Ascension, altars[visit.Altar - 1u], 0.0f, visit.PlayerId, 0, 1.0f);
			if (visit.Altar == 1)
			{
				if (Health* health = entities.TryGet<Health>(visit.Handle))
					health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(std::lround(float(health->Max) * RestHeal))));
				world.Notify(visit.PlayerId, "You rest by the altar and recover", true);
			}
			else
			{
				GrantFocused(world, seat, RunCardKind::Rank);
				world.Notify(visit.PlayerId, "You train at the altar: choose a spell to rank up", true);
			}
			m_Revision++;
		}
	}

	void RunDirector::UpdateDoors(World& world, float dt)
	{
		const Level& level = world.GetLevel();
		const uint8_t mask = DoorMaskOf(m_Map, m_Status.Room);
		std::array<uint8_t, DoorSlots> votes{};
		uint32_t living = 0;
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			if (!transform || !controller.State.Alive)
				return;
			living++;
			if (controller.PlayerId >= MaxPlayers)
				return;
			uint8_t& door = m_Seats[controller.PlayerId].Door;
			if (door < DoorSlots && door < level.Doors.size() && (mask & (1u << door)) && LengthSquared(transform->Position - DoorAt(level.Doors, m_Status, door)) <= DoorLeave * DoorLeave)
				votes[door]++;
			else
				door = NoRoom;
		});
		m_Status.Votes = votes;
		uint8_t pick = NoRoom;
		for (uint8_t slot = 0; slot < DoorSlots; slot++)
			if (living > 0 && votes[slot] == living)
				pick = slot;
		if (pick != NoRoom && pick == m_DoorPick)
			m_DoorHold += dt;
		else
		{
			m_DoorPick = pick;
			m_DoorHold = 0.0f;
		}
		if (pick == NoRoom || m_DoorHold < DoorHoldSeconds)
			return;
		if (const uint8_t target = DoorTarget(m_Map, m_Status.Room, pick); target != NoRoom)
			TravelTo(world, target);
	}

	void RunDirector::GiveReward(World& world, RoomReward reward)
	{
		const auto grant = [&](RunCardKind focus, CardRarity floor = CardRarity::Common)
		{
			for (RunSeat& seat : m_Seats)
				GrantFocused(world, seat, focus, floor);
		};
		switch (reward)
		{
		case RoomReward::Spell:
			grant(RunCardKind::Spell);
			break;
		case RoomReward::Rank:
			grant(RunCardKind::Rank);
			break;
		case RoomReward::Boon:
			grant(RunCardKind::Boon);
			break;
		case RoomReward::Treasure:
			grant(RunCardKind::Boon, CardRarity::Rare);
			grant(RunCardKind::Rune, CardRarity::Rare);
			break;
		case RoomReward::Rune:
			grant(RunCardKind::Rune);
			break;
		default:
			return;
		}
		Announce(world, std::string("Reward: ") + RoomRewardNames[size_t(reward)] + " for everyone", true);
	}

	void RunDirector::ShapeCast(World& world, PlayerController& controller, uint32_t slot, AbilityId ability, AbilityContext& context)
	{
		if (controller.PlayerId >= MaxPlayers)
			return;
		RunSeat& seat = m_Seats[controller.PlayerId];
		context.Runes = SlotRunes(seat.Loadout, slot);
		context.Depth = 0;
		const uint8_t forms = SpellForms(ability);
		if (Count(controller.PlayerId, BoonId::Seeker) > 0 && (forms & FormShots) != 0)
			context.Runes |= RuneBit(RuneId::Homing);
		if (Count(controller.PlayerId, BoonId::Splinter) > 0 && (forms & FormBolt) != 0)
			context.Runes |= RuneBit(RuneId::Split);
		if (slot == 0 || !IsSpellCast(ability))
			return;
		if (HasPath(seat.Loadout.Path, PathNode::Flow) && m_Status.RunClock <= seat.FlowUntil)
		{
			seat.FlowUntil = -1e9f;
			seat.FlowReady = m_Status.RunClock + PathFlowCooldown;
			context.DamageScale *= PathFlowDamage;
			const float cost = slot < AbilitySlots ? controller.Traits.Skills[slot].ManaCost : 0.0f;
			if (!HasPath(seat.Loadout.Path, PathNode::PyreLord))
				GainMana(controller, cost);
			else if (Health* health = world.GetEntities().TryGet<Health>(world.FindPlayer(controller.PlayerId)); health && cost > 0.0f)
				health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(std::lround(cost * PathPyreBlood))));
		}
		seat.Casts++;
		if (Count(controller.PlayerId, BoonId::Cadence) > 0)
			context.DamageScale *= seat.Casts % 2 == 0 ? CadenceStrong : CadenceWeak;
	}

	void RunDirector::AfterCast(World& world, Entity player, PlayerController& controller, uint32_t slot, AbilityId ability, const AbilityContext& context)
	{
		if (controller.PlayerId >= MaxPlayers)
			return;
		const uint32_t id = controller.PlayerId;
		RunSeat& seat = m_Seats[id];
		const auto again = [&](float delay)
		{
			AbilityContext copy = context;
			copy.Runes &= ~RuneBit(RuneId::Echo);
			copy.Depth = 1;
			copy.Tag = 0;
			copy.Rewind = 0.0f;
			world.QueueCast(player, ability, copy, delay);
		};
		if (slot < AbilitySlots && HasRune(context.Runes, RuneId::Echo) && ++seat.SlotCasts[slot] % EchoEvery == 0)
			again(EchoRuneDelay);
		if (HasPath(seat.Loadout.Path, PathNode::StormFront) && GetAbility(ability).Kind == AbilityKind::Projectile && ++seat.Shots % PathStormEvery == 0)
		{
			AbilityContext copy = context;
			copy.Runes &= ~(RuneBit(RuneId::Echo) | RuneBit(RuneId::Volley) | RuneBit(RuneId::Halo));
			copy.ExtraProjectiles = 0;
			copy.DamageScale *= PathStormShare;
			copy.Depth = 1;
			copy.Tag = 0;
			copy.Rewind = 0.0f;
			world.QueueCast(player, ability, copy, PathStormDelay);
		}
		if (slot == 0)
		{
			if (Count(id, BoonId::Barrage) > 0)
				again(BarrageDelay);
			if (Count(id, BoonId::Starburst) > 0 && context.Depth == 0 && (IsFinisher(ability) || (!FindCombo(ability) && IsBasic(ability) && ++seat.Waves % ComboEvery == 0)))
				for (uint32_t ray = 1; ray <= StarburstRays; ray++)
				{
					const Vec2 direction = FromAngle(AngleOf(context.Direction) + 2.0f * Pi * float(ray) / float(StarburstRays + 1));
					CastFor(world, id, BoltOf(seat.Loadout.Basic), context.Origin, context.Origin + direction * 8.0f, 1.0f, 0.0f, 1);
				}
			if (Count(id, BoonId::GlassEcho) == 0 || seat.LastSpell == AbilityId::Count || m_Status.RunClock - seat.EchoAt < GlassEchoSpacing)
				return;
			seat.EchoAt = m_Status.RunClock;
			AbilityContext recast = seat.LastContext;
			const float reach = Length(recast.Target - recast.Origin);
			recast.Origin = context.Origin;
			recast.Departure = context.Origin;
			recast.Direction = context.Direction;
			recast.Target = context.Origin + context.Direction * reach;
			recast.Rewind = 0.0f;
			recast.Tag = 0;
			recast.Depth = 1;
			recast.DamageScale *= GlassEchoShare;
			world.QueueCast(player, seat.LastSpell, recast, 0.08f);
			return;
		}
		if (!IsSpellCast(ability))
			return;
		seat.LastSpell = ability;
		seat.LastContext = context;
		if (Count(id, BoonId::Echo) > 0 && seat.Casts % EchoCastEvery == 0)
			again(EchoCastDelay);
		if (Count(id, BoonId::Thunderlord) > 0 && seat.Casts % ThunderEvery == 0)
			if (const Transform* self = world.GetEntities().TryGet<Transform>(player))
				if (const std::optional<Entity> prey = NearestEnemy(world, self->Position, ThunderReach))
				{
					const Vec2 at = world.GetEntities().TryGet<Transform>(*prey)->Position;
					CastFor(world, id, AbilityId::StormStrike, at, at, 1.0f, 0.05f);
				}
	}

	void RunDirector::PyreAt(World& world, Vec2 position, int32_t damage, uint32_t attacker)
	{
		world.SpawnEffect(AbilityId::RubyBurst, position, 0.0f, attacker, 0, EmberPyreRadius / std::max(GetAbility(AbilityId::RubyBurst).Reach, 0.1f));
		std::vector<Entity> struck;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			const Health* health = world.GetEntities().TryGet<Health>(entity);
			if (transform && health && !health->IsDead() && enemy.Sprout <= 0.0f && LengthSquared(transform->Position - position) <= EmberPyreRadius * EmberPyreRadius)
				struck.push_back(entity);
		});
		for (const Entity entity : struck)
			ApplyDamage(world, entity, { .Amount = damage, .Attacker = attacker, .Damages = Element::Fire, .Ability = uint8_t(AbilityId::Ignite), .Unmitigated = true });
	}

	std::optional<Entity> RunDirector::NearestEnemy(World& world, Vec2 position, float range, Entity except) const
	{
		std::optional<Entity> best;
		float bestDistance = range * range;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = world.GetEntities().TryGet<Transform>(entity);
			const Health* health = world.GetEntities().TryGet<Health>(entity);
			if (entity == except || !transform || !health || health->IsDead() || enemy.Sprout > 0.0f || !enemy.Awake)
				return;
			if (const float distance = LengthSquared(transform->Position - position); distance < bestDistance)
			{
				bestDistance = distance;
				best = entity;
			}
		});
		return best;
	}

	void RunDirector::CastFor(World& world, uint32_t playerId, AbilityId ability, Vec2 origin, Vec2 target, float share, float delay, uint8_t depth, float charge, RuneMask carry)
	{
		const Entity player = world.FindPlayer(playerId);
		const PlayerController* controller = world.GetEntities().TryGet<PlayerController>(player);
		if (!controller || playerId >= MaxPlayers)
			return;
		const RunLoadout& loadout = m_Seats[playerId].Loadout;
		const int32_t slot = FindRunSlot(loadout, CreditOf(ability));
		const SkillTraits skill = slot >= 0 ? controller->Traits.Skills[size_t(slot)] : IsBasic(ability) ? MakeSlotSkill(loadout, 0, ability) : MakeRunSkill(ability, 1);
		AbilityContext context;
		context.Origin = origin;
		context.Departure = origin;
		context.Direction = LengthSquared(target - origin) > 1e-4f ? Normalize(target - origin) : Vec2(1.0f, 0.0f);
		context.Target = target;
		context.Side = Team::Players;
		context.Owner = playerId;
		context.Source = player;
		context.DamageScale = skill.DamageScale * share * (IsRooted(playerId) ? PathRootedDealt : 1.0f);
		context.AreaScale = controller->Traits.AreaScale * skill.AreaScale;
		context.PushScale = skill.PushScale * share;
		context.CritChance = controller->Traits.CritChance;
		context.CritMultiplier = controller->Traits.CritMultiplier;
		context.Cards = GetCards(playerId);
		context.ExtraProjectiles = uint8_t(controller->Traits.ExtraProjectiles + skill.ExtraProjectiles);
		context.ExtraPierce = uint8_t(controller->Traits.ExtraPierce + skill.ExtraPierce);
		context.ExtraChain = skill.ExtraChain;
		context.RangeScale = skill.RangeScale;
		context.ProjectileSpeedScale = controller->Traits.ProjectileSpeedScale;
		context.Charge = charge;
		context.Runes = ((slot >= 0 ? SlotRunes(loadout, uint32_t(slot)) : 0) | carry) & ~RuneBit(RuneId::Echo);
		context.Depth = depth;
		world.QueueCast(player, ability, context, delay);
	}

	void RunDirector::FireGem(World& world, uint32_t playerId, AbilityId ability, Vec2 origin, Vec2 target, float share, float delay, uint8_t depth, float charge, RuneMask carry)
	{
		share = GemShare(playerId, share);
		CastFor(world, playerId, ability, origin, target, share, delay, depth, charge, carry);
		if (HasNode(playerId, PathNode::EndlessEcho))
			CastFor(world, playerId, ability, origin, target, share * PathEchoShare, delay + PathEchoDelay, LastCastDepth, charge);
	}

	void RunDirector::TriggerLink(World& world, RunSeat& seat, uint32_t playerId, Entity target, AbilityId ability, uint8_t depth)
	{
		float& ready = seat.LinkReady[std::min<size_t>(depth, seat.LinkReady.size() - 1)];
		if (m_Status.RunClock < ready)
			return;
		const int32_t from = FindRunSlot(seat.Loadout, CreditOf(ability));
		const RunePlace place = FindRune(seat.Loadout, RuneId::Link);
		const int32_t slot = from >= 0 ? from : place.Slot;
		const AbilityId linked = slot >= 0 ? LinkedSpell(seat.Loadout, uint32_t(slot)) : AbilityId::Count;
		EntityRegistry& entities = world.GetEntities();
		const Transform* struck = entities.TryGet<Transform>(target);
		const Transform* caster = entities.TryGet<Transform>(world.FindPlayer(playerId));
		if (linked == AbilityId::Count || !struck || !caster)
			return;
		ready = m_Status.RunClock + GemRecharge(playerId, LinkCooldown);
		const Vec2 at = struck->Position;
		Vec2 origin = at;
		Vec2 to = at;
		if (GetAbility(linked).Kind == AbilityKind::Projectile)
		{
			if (const std::optional<Entity> next = NearestEnemy(world, at, LinkReach, target))
				to = entities.TryGet<Transform>(*next)->Position;
			else
				origin = at - (LengthSquared(at - caster->Position) > 1e-4f ? Normalize(at - caster->Position) : Vec2(1.0f, 0.0f)) * 0.9f;
		}
		const AbilityId cast = linked == AbilityId::GlacialNova ? AbilityId::GlacialEruption : linked;
		FireGem(world, playerId, cast, origin, to, LinkShare, 0.05f, uint8_t(depth + 1), IsChargedShot(linked) ? 0.6f : 0.0f, RuneBit(RuneId::Link));
	}

	uint8_t RunDirector::GemDepth(uint32_t playerId) const
	{
		return uint8_t(MaxCastDepth + Count(playerId, BoonId::Recursion) + (HasNode(playerId, PathNode::EndlessEcho) ? PathEchoDepth : 0u));
	}

	float RunDirector::GemShare(uint32_t playerId, float share) const
	{
		share *= Count(playerId, BoonId::ArcaneConduit) > 0 ? ConduitDamage : 1.0f;
		share *= HasNode(playerId, PathNode::Overcharge) ? PathOverchargeDamage : 1.0f;
		return share * (HasNode(playerId, PathNode::Gemcutter) ? PathGemDamage : 1.0f);
	}

	float RunDirector::GemRecharge(uint32_t playerId, float seconds) const
	{
		seconds *= Count(playerId, BoonId::ArcaneConduit) > 0 ? ConduitRecharge : 1.0f;
		return seconds * (HasNode(playerId, PathNode::Overcharge) ? PathOverchargeRecharge : 1.0f);
	}

	void RunDirector::TriggerCascade(World& world, RunSeat& seat, uint32_t playerId, Entity target, AbilityId ability, uint8_t depth)
	{
		const size_t gate = std::min<size_t>(depth, seat.CascadeAt.size() - 1);
		if (m_Status.RunClock - seat.CascadeAt[gate] < CascadeGap)
			return;
		const AbilityId spell = CreditOf(ability);
		if (FindRunSlot(seat.Loadout, spell) < 0 || !IsLinkTarget(spell))
			return;
		EntityRegistry& entities = world.GetEntities();
		const Transform* struck = entities.TryGet<Transform>(target);
		if (!struck)
			return;
		const float now = m_Status.RunClock;
		std::erase_if(seat.CascadeTrail, [&](const std::pair<Entity, float>& mark) { return now - mark.second > CascadeMemory; });
		if (std::none_of(seat.CascadeTrail.begin(), seat.CascadeTrail.end(), [&](const std::pair<Entity, float>& mark) { return mark.first == target; }))
			seat.CascadeTrail.push_back({ target, now });
		std::optional<Entity> next;
		float nearest = CascadeReach * CascadeReach;
		entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = entities.TryGet<Transform>(entity);
			const Health* health = entities.TryGet<Health>(entity);
			if (entity == target || !transform || !health || health->IsDead() || enemy.Sprout > 0.0f || !enemy.Awake)
				return;
			if (std::any_of(seat.CascadeTrail.begin(), seat.CascadeTrail.end(), [&](const std::pair<Entity, float>& mark) { return mark.first == entity; }))
				return;
			if (const float distance = LengthSquared(transform->Position - struck->Position); distance < nearest)
			{
				nearest = distance;
				next = entity;
			}
		});
		if (!next)
			return;
		seat.CascadeAt[gate] = now;
		seat.CascadeTrail.push_back({ *next, now });
		const Vec2 at = struck->Position;
		const Vec2 to = entities.TryGet<Transform>(*next)->Position;
		Vec2 from = at;
		const AbilityKind kind = GetAbility(spell).Kind;
		if (kind == AbilityKind::Projectile)
		{
			const Collider* body = entities.TryGet<Collider>(target);
			from = at + (LengthSquared(to - at) > 1e-4f ? Normalize(to - at) : Vec2(1.0f, 0.0f)) * ((body ? body->Radius : 0.5f) + 0.35f);
		}
		else if (kind == AbilityKind::Nova)
			from = to;
		const AbilityId cast = spell == AbilityId::GlacialNova ? AbilityId::GlacialEruption : spell;
		FireGem(world, playerId, cast, from, to, std::pow(CascadeShare, float(depth + 1)), 0.08f, uint8_t(depth + 1), IsChargedShot(spell) ? 0.6f : 0.0f);
	}

	void RunDirector::GemCast(World& world, uint32_t playerId, uint32_t slot, Vec2 from, Vec2 at, float share)
	{
		const AbilityId spell = SlotSpell(m_Seats[playerId].Loadout, slot);
		if (spell >= AbilityId::Count)
			return;
		const AbilityId cast = spell == AbilityId::GlacialNova ? AbilityId::GlacialEruption : spell;
		FireGem(world, playerId, cast, GetAbility(spell).Kind == AbilityKind::Nova ? at : from, at, share, 0.05f, 1, IsChargedShot(spell) ? 0.6f : 0.0f);
	}

	void RunDirector::TriggerReflex(World& world, uint32_t playerId)
	{
		RunSeat& seat = m_Seats[playerId];
		const Transform* self = world.GetEntities().TryGet<Transform>(world.FindPlayer(playerId));
		if (!self)
			return;
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			if (!HasRune(SlotRunes(seat.Loadout, slot), RuneId::Reflex) || m_Status.RunClock < seat.ReflexReady[slot])
				continue;
			const std::optional<Entity> prey = NearestEnemy(world, self->Position, ReflexReach);
			if (!prey)
				return;
			seat.ReflexReady[slot] = m_Status.RunClock + GemRecharge(playerId, ReflexCooldown);
			GemCast(world, playerId, slot, self->Position, world.GetEntities().TryGet<Transform>(*prey)->Position, 1.0f);
		}
	}

	void RunDirector::UpdateAutocast(World& world, float dt)
	{
		EntityRegistry& entities = world.GetEntities();
		for (uint32_t id = 0; id < MaxPlayers; id++)
		{
			RunSeat& seat = m_Seats[id];
			if (!seat.Present)
				continue;
			const Entity player = world.FindPlayer(id);
			PlayerController* controller = entities.TryGet<PlayerController>(player);
			const Transform* self = entities.TryGet<Transform>(player);
			if (!controller || !self || !controller->State.Alive)
				continue;
			for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			{
				if (!HasRune(SlotRunes(seat.Loadout, slot), RuneId::Autocast) || (seat.AutoAt[slot] -= dt) > 0.0f)
					continue;
				seat.AutoAt[slot] = 0.0f;
				const std::optional<Entity> prey = NearestEnemy(world, self->Position, AutocastReach);
				if (!prey)
					continue;
				const SkillTraits& skill = controller->Traits.Skills[slot];
				seat.AutoAt[slot] = GemRecharge(id, std::max(AutocastInterval, (skill.Cooldown + skill.CastTime + skill.ChargeTime) * AutocastPace));
				GemCast(world, id, slot, self->Position, entities.TryGet<Transform>(*prey)->Position, AutocastShare);
			}
		}
	}

	bool RunDirector::SwapSpells(World& world, uint32_t playerId, uint32_t from, uint32_t to)
	{
		if (playerId >= MaxPlayers || !m_Seats[playerId].Present || from == to || from < 1 || to < 1 || from > RunSpellSlots || to > RunSpellSlots)
			return false;
		const Entity player = world.FindPlayer(playerId);
		PlayerController* controller = world.GetEntities().TryGet<PlayerController>(player);
		if (!controller)
			return false;
		PlayerState& state = controller->State;
		const auto busy = [&](int8_t slot) { return slot == int8_t(from) || slot == int8_t(to); };
		if (busy(state.CastSlot) || busy(state.RecastSlot) || busy(state.ComboSlot) || busy(state.BarrageSlot) || busy(state.BroodSlot))
			return false;
		RunSeat& seat = m_Seats[playerId];
		RunLoadout& loadout = seat.Loadout;
		std::swap(loadout.Spells[from - 1], loadout.Spells[to - 1]);
		std::swap(loadout.Ranks[from], loadout.Ranks[to]);
		std::swap(loadout.Sockets[from], loadout.Sockets[to]);
		std::swap(state.Cooldowns[from], state.Cooldowns[to]);
		std::swap(seat.SlotCasts[from], seat.SlotCasts[to]);
		std::swap(seat.ReflexReady[from], seat.ReflexReady[to]);
		std::swap(seat.AutoAt[from], seat.AutoAt[to]);
		world.RefreshTraits(player);
		m_Revision++;
		return true;
	}

	bool RunDirector::CanArrange(World& world) const
	{
		bool fighting = false;
		world.GetEntities().Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Health* health = world.GetEntities().TryGet<Health>(entity);
			fighting = fighting || (enemy.Awake && health && !health->IsDead());
		});
		return (!fighting || m_Rules.AllRunes) && !IsRunOver(m_Status.Phase);
	}

	bool RunDirector::Socket(World& world, uint32_t playerId, RuneId rune, uint32_t slot, uint32_t socket)
	{
		if (playerId >= MaxPlayers || !m_Seats[playerId].Present || !CanArrange(world))
			return false;
		RunLoadout& loadout = m_Seats[playerId].Loadout;
		if (!CanSocket(loadout, rune, slot, socket))
			return false;
		const RunePlace old = FindRune(loadout, rune);
		const RuneId displaced = loadout.Sockets[slot][socket];
		if (displaced == rune)
			return false;
		if (old.IsSet())
			loadout.Sockets[size_t(old.Slot)][size_t(old.Socket)] = RuneId::None;
		loadout.Sockets[slot][socket] = rune;
		if (old.IsSet() && CanSocket(loadout, displaced, uint32_t(old.Slot), uint32_t(old.Socket)))
			loadout.Sockets[size_t(old.Slot)][size_t(old.Socket)] = displaced;
		world.RefreshTraits(world.FindPlayer(playerId));
		m_Revision++;
		return true;
	}

	bool RunDirector::Unsocket(World& world, uint32_t playerId, RuneId rune)
	{
		if (playerId >= MaxPlayers || !m_Seats[playerId].Present || !CanArrange(world))
			return false;
		RunLoadout& loadout = m_Seats[playerId].Loadout;
		const RunePlace place = FindRune(loadout, rune);
		if (!place.IsSet())
			return false;
		loadout.Sockets[size_t(place.Slot)][size_t(place.Socket)] = RuneId::None;
		world.RefreshTraits(world.FindPlayer(playerId));
		m_Revision++;
		return true;
	}

	void RunDirector::UpdateRunes(World& world, float dt)
	{
		std::vector<Blast> ready;
		for (size_t i = 0; i < m_Blasts.size();)
		{
			if ((m_Blasts[i].Delay -= dt) > 0.0f)
			{
				i++;
				continue;
			}
			ready.push_back(m_Blasts[i]);
			m_Blasts.erase(m_Blasts.begin() + ptrdiff_t(i));
		}
		EntityRegistry& entities = world.GetEntities();
		for (const Blast& blast : ready)
		{
			world.SpawnEffect(AbilityId::RuneBlast, blast.Position, 0.0f, blast.By, 0, CombustionRadius / std::max(GetAbility(AbilityId::RuneBlast).Reach, 0.1f));
			SelfBlast(world, blast.By, blast.Position, CombustionRadius);
			std::vector<Entity> struck;
			entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
			{
				const Transform* transform = entities.TryGet<Transform>(entity);
				const Collider* body = entities.TryGet<Collider>(entity);
				const Health* health = entities.TryGet<Health>(entity);
				const float reach = CombustionRadius + (body ? body->Radius : 0.0f);
				if (transform && health && !health->IsDead() && enemy.Sprout <= 0.0f && LengthSquared(transform->Position - blast.Position) <= reach * reach)
					struck.push_back(entity);
			});
			for (const Entity entity : struck)
				ApplyDamage(world, entity, { .Amount = blast.Damage, .Attacker = blast.By, .Damages = Element::Fire, .Ability = uint8_t(AbilityId::RuneBlast), .Runes = RuneBit(RuneId::Combustion) });
		}
	}

	void RunDirector::UpdateChampion(World& world)
	{
		EntityRegistry& entities = world.GetEntities();
		Enemy* enemy = entities.TryGet<Enemy>(m_Champion);
		const Health* health = entities.TryGet<Health>(m_Champion);
		const Transform* transform = entities.TryGet<Transform>(m_Champion);
		if (!enemy || !health || health->IsDead() || !transform)
		{
			m_Status.Champion = 0;
			return;
		}
		if (const Replicated* replicated = entities.TryGet<Replicated>(m_Champion))
			m_Status.Champion = replicated->NetId;
		m_Status.ChampionPhase = enemy->Phase;
		if (enemy->Phase >= std::size(ChampionPhases) || enemy->Sprout > 0.0f)
			return;
		const bool veyra = enemy->Type == EntityKind::Veyra;
		if (veyra && m_Probe)
			return;
		if (float(health->Current) > ChampionPhases[enemy->Phase] * float(health->Max))
			return;
		enemy->Phase++;
		m_Status.ChampionPhase = enemy->Phase;
		if (veyra)
			enemy->Rank = enemy->Phase;
		if (veyra)
			StartHeart(*enemy, health->Max, transform->Position);
		else if (const int32_t roar = FindRoarMove(enemy->Type); roar >= 0)
		{
			const FighterMove& move = FindFighterKit(enemy->Type)->Moves[size_t(roar)];
			enemy->Move = int8_t(roar);
			enemy->Windup = move.Windup;
			enemy->DashLeft = 0.0f;
			enemy->Recovery = 0.0f;
			enemy->Stun = 0.0f;
			enemy->Stagger = 0.0f;
			enemy->GuardUp = false;
			enemy->Push = {};
			enemy->AimPoint = transform->Position;
			enemy->Evade = move.Windup + RoarGrace;
		}
		const ChampionDef* def = FindChampion(enemy->Type);
		const std::string name = def ? def->Name : "The champion";
		const bool enraged = enemy->Phase >= std::size(ChampionPhases);
		if (enraged)
		{
			enemy->SpeedScale *= ChampionEnrageSpeed;
			enemy->CooldownScale *= ChampionEnrageCooldown;
		}
		const uint32_t crawlers = m_Rules.Master != MasterId::None ? 0u : RoarCrawlers + m_Status.Act - 1u;
		Random& random = world.GetRandom();
		for (uint32_t i = 0; i < crawlers; i++)
			m_Arrivals.push_back({ i == 0 && m_Status.Act >= 2 ? EntityKind::JadeCrawler : EntityKind::QuartzCrawler, transform->Position + FromAngle(2.0f * Pi * float(i) / float(crawlers) + random.Float()) * 3.8f, 0.1f * float(i), 1.0f, false, true });
		if (m_Rules.Master != MasterId::None)
		{
			std::vector<Recruit> aid = { Recruit{ veyra || enemy->Type == EntityKind::RimeArcher ? EntityKind::IceDuelist : EntityKind::RimeArcher, false, 0, uint8_t(enraged ? 1 : 0) } };
			if (veyra && enraged)
				aid.push_back({ EntityKind::RimeArcher, false, 0, 1 });
			ReleaseWave(world, aid, veyra ? FindFighterKit(EntityKind::Veyra)->Moves[size_t(FindHeartMove(EntityKind::Veyra))].Windup + 1.0f : 0.5f);
		}
		else if (enraged && m_Status.Act >= 2)
		{
			constexpr EntityKind Guards[] = { EntityKind::CrystalDuelist, EntityKind::ShardArcher, EntityKind::PrismMage };
			EntityKind guard = Guards[random.Below(uint32_t(std::size(Guards)))];
			if (guard == enemy->Type)
				guard = EntityKind::ShardArcher == enemy->Type ? EntityKind::CrystalDuelist : EntityKind::ShardArcher;
			m_Arrivals.push_back({ .Kind = guard, .Position = transform->Position + FromAngle(random.Float() * 2.0f * Pi) * 4.5f, .Delay = 0.4f, .Health = 1.0f, .Member = true, .Rank = 1 });
		}
		if (veyra)
			Announce(world, enraged ? "Veyra seals herself in ice. Shatter it before the lake freezes over" : "Veyra: \"Patient, aren't you? So am I.\" She seals herself in ice. Break it before it breaks you", false);
		else
			Announce(world, enraged ? name + " is enraged and calls its guard" : m_Rules.Master != MasterId::None ? name + " shatters its armour and calls for aid" : name + " shatters its armour and summons the brood", false);
		m_Revision++;
	}

	void RunDirector::GrantShards(uint32_t amount)
	{
		for (RunSeat& seat : m_Seats)
			if (seat.Present)
				seat.Loadout.Shards = uint16_t(std::min<uint32_t>(seat.Loadout.Shards + amount, MaxShards));
		m_Revision++;
	}

	void RunDirector::FillShop(RunSeat& seat)
	{
		RunLoadout& loadout = seat.Loadout;
		loadout.Stock = {};
		loadout.Sold = 0;
		std::vector<BoonId> boons;
		for (const BoonDef& def : Boons)
			if (BoonFits(loadout, def.Id) && (seat.BannedBoons & (uint64_t(1) << uint32_t(def.Id))) == 0)
				boons.push_back(def.Id);
		std::vector<RuneId> runes;
		for (const RuneDef& rune : Runes)
			if (!HasRune(loadout.Runes, rune.Id) && RuneFitsBuild(loadout, rune.Id))
				runes.push_back(rune.Id);
		for (uint32_t i = 0; i < 3 && !boons.empty(); i++)
		{
			const size_t pick = seat.Rng.Below(uint32_t(boons.size()));
			loadout.Stock[i] = { RunCardKind::Boon, uint8_t(boons[pick]) };
			boons.erase(boons.begin() + ptrdiff_t(pick));
		}
		if (!runes.empty())
			loadout.Stock[2] = { RunCardKind::Rune, uint8_t(runes[seat.Rng.Below(uint32_t(runes.size()))]) };
		if (m_Rules.Master != MasterId::None)
		{
			for (uint32_t i = 2; i < 4 && !runes.empty(); i++)
			{
				const size_t pick = seat.Rng.Below(uint32_t(runes.size()));
				loadout.Stock[i] = { RunCardKind::Rune, uint8_t(runes[pick]) };
				runes.erase(runes.begin() + ptrdiff_t(pick));
			}
			std::vector<AbilityId> ranks;
			for (uint32_t slot = 0; slot < AbilitySlots; slot++)
				if (const AbilityId spell = SlotSpell(loadout, slot); CanRank(spell) && loadout.Ranks[slot] < MaxSpellRank)
					ranks.push_back(spell);
			loadout.Stock[4] = ranks.empty() ? RunCard{} : RunCard{ RunCardKind::Rank, uint8_t(ranks[seat.Rng.Below(uint32_t(ranks.size()))]) };
			loadout.Stock[5] = { RunCardKind::Service, uint8_t(ServiceId::Heal) };
			return;
		}
		loadout.Stock[3] = { RunCardKind::Service, uint8_t(ServiceId::Heal) };
		loadout.Stock[4] = { RunCardKind::Service, uint8_t(ServiceId::Reroll) };
		loadout.Stock[5] = { RunCardKind::Service, uint8_t(ServiceId::Banish) };
	}

	bool RunDirector::Buy(World& world, uint32_t playerId, uint32_t slot)
	{
		if (playerId >= MaxPlayers || slot >= ShopSlots || !RoomsOn() || m_Map.At(m_Status.Room).Kind != RoomKind::Shop)
			return false;
		RunSeat& seat = m_Seats[playerId];
		RunLoadout& loadout = seat.Loadout;
		const RunCard item = loadout.Stock[slot];
		const uint16_t price = ShopPrice(loadout, item);
		if (!seat.Present || item.IsEmpty() || (loadout.Sold & (1u << slot)) || loadout.Shards < price)
			return false;
		const Entity player = world.FindPlayer(playerId);
		if (item.Kind == RunCardKind::Service)
		{
			if (ServiceId(item.Id) == ServiceId::Heal)
			{
				Health* health = world.GetEntities().TryGet<Health>(player);
				if (!health)
					return false;
				health->Current = std::min(health->Max, health->Current + std::max(1, int32_t(std::lround(float(health->Max) * ShopHeal))));
				loadout.Draughts++;
			}
			else if (ServiceId(item.Id) == ServiceId::Reroll)
				loadout.Rerolls++;
			else
				loadout.Banishes++;
		}
		else if (Grant(loadout, item))
			seat.Picks.push_back({ item, RunStage(m_Status.Act, m_Status.Room) });
		else
			return false;
		loadout.Shards = uint16_t(loadout.Shards - price);
		loadout.Sold |= uint8_t(1u << slot);
		world.RefreshTraits(player);
		m_Revision++;
		return true;
	}

	bool RunDirector::SellBoon(World& world, uint32_t playerId, BoonId boon)
	{
		if (playerId >= MaxPlayers || boon >= BoonId::Count || !RoomsOn() || m_Map.At(m_Status.Room).Kind != RoomKind::Shop)
			return false;
		RunLoadout& loadout = m_Seats[playerId].Loadout;
		if (!HasBoon(loadout.Boons, boon))
			return false;
		loadout.Boons[size_t(boon)]--;
		loadout.Shards = uint16_t(std::min<uint32_t>(loadout.Shards + SellPrice(loadout, boon), MaxShards));
		world.RefreshTraits(world.FindPlayer(playerId));
		m_Revision++;
		return true;
	}

	bool RunDirector::VoteDoor(World& world, uint32_t playerId, uint32_t slot)
	{
		if (playerId >= MaxPlayers || !RoomsOn() || m_Status.Phase != RunPhase::Act || !m_Status.Cleared)
			return false;
		uint8_t& door = m_Seats[playerId].Door;
		if (slot >= DoorSlots)
		{
			door = NoRoom;
			return true;
		}
		const Level& level = world.GetLevel();
		const Transform* transform = world.GetEntities().TryGet<Transform>(world.FindPlayer(playerId));
		if (!transform || slot >= level.Doors.size() || !(DoorMaskOf(m_Map, m_Status.Room) & (1u << slot)) || DoorTarget(m_Map, m_Status.Room, uint8_t(slot)) == NoRoom)
			return false;
		if (LengthSquared(transform->Position - DoorAt(level.Doors, m_Status, uint8_t(slot))) > DoorReach * DoorReach)
			return false;
		door = uint8_t(slot);
		return true;
	}

	bool RunDirector::UseShrine(World& world, uint32_t playerId, uint32_t choice)
	{
		if (playerId >= MaxPlayers || choice == 0 || choice >= uint32_t(ShrineChoice::Count) || !RoomsOn() || m_Map.At(m_Status.Room).Kind != RoomKind::Shrine)
			return false;
		RunSeat& seat = m_Seats[playerId];
		RunLoadout& loadout = seat.Loadout;
		if (!seat.Present || loadout.Rested != 0)
			return false;
		const Entity player = world.FindPlayer(playerId);
		switch (ShrineChoice(choice))
		{
		case ShrineChoice::Bless:
			GrantFocused(world, seat, RunCardKind::Boon, CardRarity::Rare);
			break;
		case ShrineChoice::Transform:
		{
			std::vector<BoonId> owned;
			for (const BoonDef& def : Boons)
				if (HasBoon(loadout.Boons, def.Id))
					owned.push_back(def.Id);
			if (owned.empty())
				return false;
			const BoonId gone = owned[seat.Rng.Below(uint32_t(owned.size()))];
			loadout.Boons[size_t(gone)]--;
			std::vector<BoonId> fresh;
			for (const BoonDef& def : Boons)
				if (def.Id != gone && !HasBoon(loadout.Boons, def.Id) && BoonFits(loadout, def.Id) && def.Rarity == GetBoon(gone).Rarity)
					fresh.push_back(def.Id);
			if (fresh.empty())
			{
				loadout.Boons[size_t(gone)]++;
				return false;
			}
			const BoonId gained = fresh[seat.Rng.Below(uint32_t(fresh.size()))];
			loadout.Boons[size_t(gained)]++;
			seat.Picks.push_back({ RunCard{ RunCardKind::Boon, uint8_t(gained) }, RunStage(m_Status.Act, m_Status.Room) });
			world.Notify(playerId, std::string("The shrine turns ") + GetBoon(gone).Name + " into " + GetBoon(gained).Name, true);
			break;
		}
		case ShrineChoice::BloodRank:
		{
			const PlayerController* controller = world.GetEntities().TryGet<PlayerController>(player);
			if (!controller)
				return false;
			loadout.Wounds = uint8_t(std::min<uint32_t>(loadout.Wounds + uint32_t(std::lround(float(controller->Traits.MaxHealth) * BloodRankShare)), 200u));
			GrantFocused(world, seat, RunCardKind::Rank);
			break;
		}
		default:
			return false;
		}
		loadout.Rested = uint8_t(choice);
		if (const Transform* transform = world.GetEntities().TryGet<Transform>(player))
			world.SpawnEffect(AbilityId::Ascension, transform->Position, 0.0f, playerId, 0, 1.0f);
		world.RefreshTraits(player);
		if (Health* health = world.GetEntities().TryGet<Health>(player))
			health->Current = std::min(health->Current, health->Max);
		m_Revision++;
		return true;
	}

	std::optional<Vec2> RunDirector::ChooseSocket(World& world, float radius)
	{
		const FlowField& field = world.GetNavigation(radius);
		Random& random = world.GetRandom();
		std::vector<Vec2> players;
		world.GetEntities().Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.State.Alive)
				if (const Transform* transform = world.GetEntities().TryGet<Transform>(entity))
					players.push_back(transform->Position);
		});
		std::optional<Vec2> chosen;
		std::optional<Vec2> nearest;
		float nearestMiss = 1e30f;
		uint32_t inBand = 0;
		for (const Vec2 socket : world.GetLevel().Sockets)
		{
			const float distance = field.GetTravelDistance(socket);
			if (!std::isfinite(distance))
				continue;
			bool seen = false;
			for (const Vec2 player : players)
				seen = seen || (LengthSquared(player - socket) < SightClearance * SightClearance && HasLineOfFire(world.GetLevel(), player, socket));
			if (seen)
				continue;
			const float miss = distance < SocketNearest ? SocketNearest - distance : std::max(distance - SocketFarthest, 0.0f);
			if (miss == 0.0f && random.Below(++inBand) == 0)
				chosen = socket;
			if (miss < nearestMiss)
			{
				nearestMiss = miss;
				nearest = socket;
			}
		}
		return chosen ? chosen : nearest;
	}
}
