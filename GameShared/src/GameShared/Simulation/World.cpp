#include "World.h"
#include "GameShared/Content/Hub.h"
#include "GameShared/Content/Pvp.h"
#include "GameShared/Simulation/Combat.h"
#include "GameShared/Simulation/EnemyAI.h"
#include "GameShared/Simulation/PlayerSimulation.h"
#include "GameShared/World/Collision.h"
#include <algorithm>
#include <cmath>

namespace Game
{
	namespace
	{
		constexpr float NavigationInterval = 0.25f;
		constexpr float SpotSearchStep = 0.5f;
		constexpr int32_t SpotSearchRings = 40;

		constexpr float StationSlack = 2.5f;
		constexpr float BossHealthPerPlayer = 0.7f;
		constexpr float BodyCollectRange = 4.0f;

		constexpr float DummyShoveOverVoid = 1.5f;
		constexpr float DummyFallSeconds = 1.6f;
		constexpr float DummyFallDrag = 1.1f;
		constexpr float BalloonSpeed = 1.3f;
		constexpr float BalloonFallSeconds = 2.6f;
		constexpr float BalloonFirstDelay = 75.0f;
		constexpr float BalloonInterval = 210.0f;
		constexpr uint32_t BalloonJitter = 150;

		constexpr const char* LandingLines[] = {
			"A gust catches you and sets you back on the island.",
			"The ember winds carry you home. They sound amused.",
			"An updraft lifts you back to the ledge. The Sun's Cradle keeps its own.",
			"The void spits you back out.",
			"Wind howls up from below and drops you on solid stone.",
		};

		constexpr const char* Fortunes[] = {
			"The coin tumbles into the clouds. A distant voice says: \"Your next fireball will fly true.\"",
			"The void whispers: \"The lava remembers everyone it has met.\"",
			"Far below, something catches the coin. It says thank you.",
			"The void whispers: \"Duck.\" You are not sure if it means the bird.",
			"The coin falls for a very long time. You stop listening.",
			"The void whispers: \"Stand still and the island will forget you. Keep moving.\"",
			"A warm wind rises: luck favours the one who dodges last.",
			"The void whispers: \"The cat knows a way.\"",
			"Your coin joins a great many others in the dark. Somewhere, a dragon smiles.",
			"The void whispers: \"Every edge is a door, if you are brave or careless.\"",
			"The coin glints once, then is gone. You feel slightly heavier with destiny.",
			"The void whispers: \"Count the stars above the observatory.\"",
			"A faint chime answers from the deep. Good omens for your next round.",
			"The void whispers: \"Not every wall is a wall. Not every floor is a floor.\"",
			"The coin vanishes into the mist. The mist seems pleased.",
			"The void whispers: \"Seek the fallen champion beneath the plaza.\"",
		};

		uint8_t ScaleByte(float scale)
		{
			return uint8_t(std::clamp(std::lround(scale * 16.0f), 1l, 255l));
		}
	}

	World::World(const WorldSettings& settings)
		: m_Settings(settings),
		  m_Level(BuildLevel(settings.Map, settings.Seed)),
		  m_Random(uint64_t(settings.Seed) * 0x9E3779B97F4A7C15ULL + 1)
	{
		m_Settings.Rules = SanitizeRules(m_Settings.Rules);
		m_Settings.Run = SanitizeRunRules(m_Settings.Run);
		m_NavGrid.Build(m_Level);
		m_Chosen.fill(DefaultBrawlSpells);
		m_Basics.fill(DefaultBasic);
		if (IsShardfall())
		{
			if (m_Settings.Run.Seed == 0)
				m_Settings.Run.Seed = m_Settings.Seed | 1u;
			m_Run.Begin(m_Settings.Run);
		}
		else if (IsPvp())
			m_Match.Begin(*this);
		else if (IsTutorial())
		{
			m_Tutorial.Begin(*this, m_Settings.Shore);
			m_Level.SetOpenSpans(OpenBridges(m_Tutorial.GetStatus()));
		}
		else if (IsHub())
		{
			for (uint32_t spot = 0; spot < m_Level.Dummies.size(); spot++)
			{
				if (!m_Level.Dummies[spot].Duck)
					SpawnDummy(spot, m_Random.Below(GoldenDummyOdds) == 0 ? DummyKind::Golden : DummyKind::Straw);
				else if (m_Random.Below(2) == 0)
					SpawnDummy(spot, DummyKind::Duck);
			}
			m_BalloonTimer = BalloonFirstDelay + float(m_Random.Below(BalloonJitter));
			m_BalloonLane = m_Level.DriftLanes.empty() ? 0u : m_Random.Below(uint32_t(m_Level.DriftLanes.size()));
		}
	}

	void World::Step()
	{
		const float dt = GetTickSeconds();
		if (IsPaused())
		{
			m_Tick++;
			RecordHistory();
			return;
		}
		if (m_Chrono.Active() && m_Settings.Mode == GameMode::Brawl && m_Match.GetBrawl().Phase != BrawlPhase::Fight)
			m_Chrono = {};
		const float flow = dt * m_Chrono.WorldScale();
		RefreshHorizons();
		MarkTargetsMoved();
		UpdateNavigation(dt);
		UpdateRespawns(*this, flow);
		UpdateRegeneration(*this, flow);
		UpdateEnemies(*this, flow);
		m_LiveShots = 0;
		m_Entities.Each<Projectile>([&](Entity, Projectile& projectile) { m_LiveShots += projectile.Side == Team::Players ? 1u : 0u; });
		MarkTargetsMoved();
		UpdateEchoes(flow);
		UpdateBlooms(flow);
		UpdateAshlings(*this, flow);
		UpdateProjectiles(*this, dt);
		UpdateStrikes(*this, dt);
		UpdateRifts(*this, dt);
		UpdateEffects(*this, dt);
		UpdateLoot(*this, flow);
		if (IsPvp())
			m_Match.Update(*this, flow);
		else if (IsHub())
			UpdateHub(flow);
		else if (IsShardfall())
			m_Run.Update(*this, flow);
		else if (IsTutorial())
		{
			UpdateDummies(flow);
			m_Tutorial.Update(*this, flow);
			m_Level.SetOpenSpans(OpenBridges(m_Tutorial.GetStatus()));
		}
		m_ChronoRest = std::max(m_ChronoRest - dt, 0.0f);
		if (m_Chrono.Clock >= 0.0f && (m_Chrono.Clock += dt) >= m_Chrono.Seconds())
		{
			m_Chrono = {};
			m_ChronoRest = BotChronoRest;
		}
		MarkTargetsMoved();
		if (const ArenaState arena = GetArena(); arena.Field)
			SinkFallenProps(m_Level, *arena.Field, arena.Clock);
		FlushDestroyed();
		RefreshHorizons();
		if (IsShardfall())
			if (const std::optional<ArenaChange> arena = m_Run.TakeArenaChange())
				ChangeArena(arena->Map, arena->Seed);
		m_Tick++;
		RecordHistory();
	}

	GameStatus World::GetStatus() const
	{
		GameStatus status;
		status.Mode = m_Settings.Mode;
		status.Map = m_Settings.Map;
		status.Chrono = m_Chrono;
		if (IsPvp())
			m_Match.Describe(*this, status);
		else if (IsHub())
			status.HubFalls = uint16_t(std::min<uint32_t>(m_HubFalls, UINT16_MAX));
		else if (IsShardfall())
		{
			status.Run = m_Run.GetStatus();
			status.Run.Paused = IsPaused();
		}
		else if (IsTutorial())
			status.Shore = m_Tutorial.GetStatus();
		return status;
	}

	ArenaState World::GetArena() const
	{
		if (m_Settings.Mode != GameMode::Brawl)
			return {};
		const BrawlStatus& brawl = m_Match.GetBrawl();
		if (!m_Level.Skyborne)
			return { .Clock = brawl.Clock, .Deadly = brawl.Phase == BrawlPhase::Fight, .Field = &brawl.Plan };
		return { &brawl.Plan, brawl.Clock, brawl.Phase == BrawlPhase::Fight, &brawl.Plan };
	}

	bool World::AreRivals(uint32_t a, uint32_t b) const
	{
		if (!IsPvp() || a == b || !m_Match.IsFighting() || !m_Match.IsPresent(a) || !m_Match.IsPresent(b))
			return false;
		const uint8_t team = m_Match.GetTeam(a);
		return team == NoTeam || team != m_Match.GetTeam(b);
	}

	PlayerActions World::ApplyPlayerInput(Entity player, const PlayerInput& input)
	{
		Transform* transform = m_Entities.TryGet<Transform>(player);
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		if (!transform || !controller || IsPaused())
			return {};
		const float chrono = m_Chrono.ScaleFor(controller->PlayerId) * HorizonScale(transform->Position, controller->PlayerId);
		if (chrono <= 0.0f)
			return {};
		const PlayerTraits& traits = controller->Traits;
		CollectBodies(transform->Position, m_Bodies, controller->PlayerId);
		if (InSwordCombo(controller->State, traits))
			m_Entities.Each<PlayerController>([&](Entity other, PlayerController& rival)
			{
				const Transform* place = m_Entities.TryGet<Transform>(other);
				if (other != player && place && rival.State.Alive && !rival.State.IsFalling() && AreRivals(controller->PlayerId, rival.PlayerId))
					m_Bodies.push_back({ place->Position, PlayerRadius });
			});
		const Vec2 origin = transform->Position;
		const PlayerActions actions = SimulatePlayer(m_Level, *transform, controller->State, traits, input, GetTickSeconds() * chrono, m_Bodies, GetArena());
		if (controller->PlayerId < MaxPlayers)
			m_Cursors[controller->PlayerId] = transform->Position + FromAngle(input.Aim) * input.AimDistance;
		MarkTargetsMoved();
		if (actions.Teleported())
			Emit({ WorldEventType::Teleported, controller->PlayerId, uint8_t(actions.Portal) });
		if (actions.Fell && IsHub())
			m_HubFalls++;
		if (actions.Landed && IsHub())
			Notify(controller->PlayerId, LandingLines[m_HubFalls % std::size(LandingLines)], true);
		if (actions.Dodged && IsShardfall())
			m_Run.NoteDodge(*this, controller->PlayerId);
		else if (actions.Dodged && IsTutorial())
			m_Tutorial.NoteRoll(*this, origin, controller->State.DashDirection);
		else if (actions.Dodged)
			m_Match.ArmEcho(controller->PlayerId);
		Health* life = m_Entities.TryGet<Health>(player);
		if (actions.BloodCost > 0.0f && life && life->Current > 1)
		{
			const int32_t price = std::min(life->Current - 1, std::max(1, int32_t(std::lround(actions.BloodCost))));
			life->Current -= price;
			if (const Replicated* replicated = m_Entities.TryGet<Replicated>(player))
				RecordHit({ .Target = replicated->NetId, .Position = transform->Position, .Damage = uint16_t(price), .OnPlayer = true, .Damages = Element::Physical, .Attacker = controller->PlayerId });
		}
		if (actions.Raised)
			m_Match.NoteCast(controller->PlayerId);
		if (actions.Command != 0)
			CommandAshlings(*this, controller->PlayerId, actions.CommandPoint);
		ApplyCardActions(player, *controller, transform->Position, actions);
		const bool erupts = actions.Recast != 0 && actions.RecastAbility == AbilityId::GlacialNova;
		const bool barrage = actions.Barraged != 0;
		if (actions.Released == 0 && actions.FollowUps == 0 && !erupts && !barrage)
			return actions;
		if (actions.Released != 0)
			m_Match.NoteCast(controller->PlayerId);
		if (IsHub() && actions.Released != 0)
			StargazeAt(*controller, origin, actions);
		const float healthFraction = life ? float(std::max(life->Current, 0)) / float(std::max(life->Max, 1)) : 1.0f;

		AbilityContext context;
		context.Origin = transform->Position;
		context.Direction = actions.Direction;
		context.Side = Team::Players;
		context.Owner = controller->PlayerId;
		context.Source = player;
		context.Tag = uint16_t(input.Sequence);
		context.ExtraProjectiles = traits.ExtraProjectiles;
		context.ExtraPierce = traits.ExtraPierce;
		context.AreaScale = traits.AreaScale;
		context.ProjectileSpeedScale = traits.ProjectileSpeedScale;
		context.CritChance = traits.CritChance;
		context.CritMultiplier = traits.CritMultiplier;
		context.LifeSteal = traits.LifeSteal;
		context.Cards = GetCards(controller->PlayerId);
		context.Departure = origin;
		if (m_Settings.LagCompensation)
			context.Rewind = float(std::clamp(double(m_Tick) - input.GetViewTime(), 0.0, double(MaxRewindTicks)));
		for (uint32_t slot = 0; slot < AbilitySlots && erupts; slot++)
		{
			if (!actions.HasRecast(slot))
				continue;
			const SkillTraits& skill = traits.Skills[slot];
			AbilityContext eruption = context;
			eruption.DamageScale = skill.DamageScale * CastScale(controller->PlayerId, healthFraction, controller->State.Mana, traits.MaxMana, false, float(controller->State.Weave)) * NovaEruptionScale(actions.RecastAge);
			eruption.PushScale = NovaEruptionPush(actions.RecastAge) * skill.PushScale;
			eruption.AreaScale = traits.AreaScale * skill.AreaScale;
			eruption.PvpScale = skill.PvpScale;
			if (IsShardfall())
				eruption.Runes = SlotRunes(m_Run.GetLoadout(controller->PlayerId), slot);
			EruptFrostNova(*this, actions.RecastPoint, eruption, IsNovaBrittle(actions.RecastAge));
		}
		for (uint32_t slot = 0; slot < AbilitySlots && barrage; slot++)
		{
			if (!actions.HasBarraged(slot))
				continue;
			const SkillTraits& skill = traits.Skills[slot];
			const size_t index = std::min<size_t>(size_t(std::max(int32_t(skill.Recasts) - int32_t(actions.BarrageCharges), 0)), std::size(BarrageShares) - 1);
			AbilityContext burst = context;
			burst.DamageScale = skill.DamageScale * CastScale(controller->PlayerId, healthFraction, controller->State.Mana, traits.MaxMana, false, float(controller->State.Weave)) * BarrageShares[index];
			burst.PushScale = skill.PushScale * BarrageShares[index];
			burst.AreaScale = traits.AreaScale * skill.AreaScale * BarrageAreas[index];
			burst.PvpScale = skill.PvpScale;
			burst.Cards = FollowUpCards(context.Cards);
			burst.Target = actions.BarragePoint;
			burst.Direction = actions.Direction;
			ExecuteAbility(*this, AbilityId::EarthSpike, burst);
		}
		const bool refraction = HasCard(context.Cards, CardId::Refraction);
		const bool arcana = HasCard(context.Cards, CardId::UnstableArcana);
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			const bool followUp = actions.HasFollowUp(slot);
			if (!actions.HasReleased(slot) && !followUp)
				continue;
			const SkillTraits& skill = traits.Skills[slot];
			AbilityId cast = followUp ? ComboStep(skill.Ability, actions.FollowUpCharges) : skill.Ability;
			if (cast == AbilityId::SwordCleave && HasCard(context.Cards, CardId::HurledEdge))
				cast = AbilityId::SwordThrow;
			const AbilityDef& ability = GetAbility(cast);
			if (skill.Ability == AbilityId::Chronobreak)
			{
				StartChrono(player, controller->PlayerId);
				continue;
			}
			context.DamageScale = skill.DamageScale * CastScale(controller->PlayerId, healthFraction, actions.ManaBefore, traits.MaxMana, (actions.Overloaded & (1u << slot)) != 0, float(actions.Weave));
			if (!followUp && (actions.Resolved & (1u << slot)))
				context.DamageScale *= 1.0f + MindOverMatterDamage * actions.Resolve;
			context.AreaScale = traits.AreaScale * skill.AreaScale;
			context.PushScale = skill.PushScale;
			context.ExtraProjectiles = uint8_t(traits.ExtraProjectiles + skill.ExtraProjectiles);
			context.ExtraPierce = uint8_t(traits.ExtraPierce + skill.ExtraPierce);
			context.ExtraChain = skill.ExtraChain;
			context.Direction = AimsFromPoint(skill.Ability) ? actions.CastAim : actions.Direction;
			context.Target = AimsFromPoint(skill.Ability) ? actions.CastPoint : GetGroundTarget(m_Level, context.Origin, context.Direction, actions.AimDistance, ability.Range);
			context.PvpScale = skill.PvpScale;
			context.RangeScale = skill.RangeScale;
			context.Charge = IsCharged(skill) ? actions.Charge : 0.0f;
			context.Overheat = skill.Ability == AbilityId::PurpleFireball ? actions.Overheat : 0.0f;
			if ((actions.Ambushed & (1u << slot)) != 0)
				context.DamageScale *= AmbushScale;
			if (cast == AbilityId::EmberFlare && HasCard(context.Cards, CardId::RapidFire))
				context.PushScale *= RapidFirePush;
			const bool guard = ability.Kind == AbilityKind::Shield;
			context.CritChance = traits.CritChance;
			ArcanaSurge surge = ArcanaSurge::None;
			if (arcana && !guard)
			{
				surge = ArcanaSurge(1u + m_Random.Below(4u));
				if (surge == ArcanaSurge::Copies && !Refracts(skill.Ability))
					surge = ArcanaSurge::Power;
				if (surge == ArcanaSurge::Area && !IsAreaSpell(skill.Ability))
					surge = ArcanaSurge::Refund;
				if (surge == ArcanaSurge::Power)
					context.DamageScale *= ArcanaDamage;
				if (surge == ArcanaSurge::Area)
					context.AreaScale = GrowArea(context.AreaScale, ArcanaArea);
				if (surge == ArcanaSurge::Refund)
					controller->State.Cooldowns[slot] = 0.0f;
				controller->State.Surge = uint8_t((uint8_t(controller->State.Surge + 0x10) & 0xF0) | uint8_t(surge));
			}
			if (IsShardfall())
				m_Run.ShapeCast(*this, *controller, slot, cast, context);
			ExecuteAbility(*this, cast, context);
			if (IsShardfall())
				m_Run.AfterCast(*this, player, *controller, slot, cast, context);
			if ((refraction && Refracts(skill.Ability)) || surge == ArcanaSurge::Copies)
				CastCopies(cast, context);
			if (slot > 0 && ability.Kind != AbilityKind::Dash && ability.Kind != AbilityKind::Ward && ability.Kind != AbilityKind::Summon && !IsShardfall() && m_Match.ConsumeEcho(controller->PlayerId))
				m_Echoes.push_back({ player, skill.Ability, context, EchoDelay });
			if (!guard && HasCard(context.Cards, CardId::Rewind) && m_Random.Float() < RewindChance)
			{
				controller->State.Cooldowns[slot] = 0.0f;
				controller->State.Surge = uint8_t((uint8_t(controller->State.Surge + 0x10) & 0xF0) | uint8_t(ArcanaSurge::Refund));
			}
		}
		return actions;
	}

	bool World::StartChrono(Entity caster, uint32_t playerId)
	{
		if (m_Chrono.Active() || !m_Entities.TryGet<Transform>(caster))
			return false;
		const CardMask cards = GetCards(playerId);
		uint8_t perks = 0;
		perks |= HasCard(cards, CardId::LongerSilence) ? uint8_t(ChronoLonger) : uint8_t(0);
		perks |= HasCard(cards, CardId::Unburdened) ? uint8_t(ChronoUnburdened) : uint8_t(0);
		perks |= HasCard(cards, CardId::GlassPrison) ? uint8_t(ChronoPrison) : uint8_t(0);
		perks |= HasCard(cards, CardId::Shatterpoint) ? uint8_t(ChronoShatter) : uint8_t(0);
		m_Chrono = { 0.0f, playerId, perks };
		return true;
	}

	void World::RefreshHorizons()
	{
		m_Horizons.clear();
		if (!IsPvp() || !m_Match.IsFighting())
			return;
		m_Entities.Each<PlayerController>([&](Entity player, PlayerController& controller)
		{
			const Transform* place = m_Entities.TryGet<Transform>(player);
			if (place && controller.State.Alive && !controller.State.IsFalling() && HasCard(controller.Traits.Cards, CardId::EventHorizon))
				m_Horizons.push_back({ place->Position, UnpackHorizon(PackHorizon(controller.State.Mana)), controller.PlayerId });
		});
	}

	float World::HorizonScale(Vec2 point, uint32_t subject) const
	{
		float scale = 1.0f;
		if (subject == NoPlayer)
			return scale;
		for (const HorizonField& field : m_Horizons)
			if (AreRivals(field.Holder, subject))
				scale = std::min(scale, HorizonTimeScale(Length(point - field.Center), field.Radius));
		return scale;
	}

	void World::CastCopies(AbilityId id, const AbilityContext& context)
	{
		const AbilityDef& ability = GetAbility(id);
		AbilityContext copy = context;
		copy.Tag = 0;
		copy.DamageScale *= RefractionShare;
		copy.PushScale *= RefractionShare;
		const float facing = AngleOf(context.Direction);
		for (const float side : { -1.0f, 1.0f })
		{
			AbilityContext cast = copy;
			if (ability.Kind == AbilityKind::Projectile || id == AbilityId::FrostRift)
				cast.Direction = FromAngle(facing + side * (id == AbilityId::FrostRift ? RiftFan : RefractionFan));
			else if (ability.Shape == StrikeShape::Line)
				cast.Target = context.Target + FromAngle(facing + side * (Pi * 0.5f)) * (ability.Width * context.AreaScale * 1.6f);
			else
			{
				const float reach = std::max(ability.ImpactRadius, ability.Reach) * context.AreaScale;
				cast.AreaScale *= RefractionArea;
				cast.Target = context.Target + FromAngle(facing + side * (2.0f * Pi / 3.0f)) * reach;
			}
			ExecuteAbility(*this, id, cast);
		}
	}

	void World::UpdateEchoes(float dt)
	{
		for (size_t i = 0; i < m_Echoes.size();)
		{
			m_Echoes[i].Remaining -= dt;
			if (m_Echoes[i].Remaining > 0.0f)
			{
				i++;
				continue;
			}
			const EchoCast echo = m_Echoes[i];
			m_Echoes.erase(m_Echoes.begin() + ptrdiff_t(i));
			const PlayerController* controller = m_Entities.TryGet<PlayerController>(echo.Caster);
			const Transform* transform = m_Entities.TryGet<Transform>(echo.Caster);
			if (!controller || !transform || !controller->State.Alive)
				continue;
			AbilityContext context = echo.Context;
			context.Origin = transform->Position;
			context.Departure = transform->Position;
			context.Rewind = 0.0f;
			context.Tag = 0;
			context.PushScale *= echo.Strength;
			context.DamageScale *= echo.Strength;
			ExecuteAbility(*this, echo.Ability, context);
		}
		std::vector<DelayedCast> ready;
		for (size_t i = 0; i < m_Casts.size();)
		{
			if ((m_Casts[i].Remaining -= dt) > 0.0f)
			{
				i++;
				continue;
			}
			ready.push_back(m_Casts[i]);
			m_Casts.erase(m_Casts.begin() + ptrdiff_t(i));
		}
		for (const DelayedCast& cast : ready)
		{
			AbilityContext context = cast.Context;
			if (const Enemy* enemy = m_Entities.TryGet<Enemy>(cast.Caster))
			{
				const Health* health = m_Entities.TryGet<Health>(cast.Caster);
				const Transform* transform = m_Entities.TryGet<Transform>(cast.Caster);
				if (!health || health->IsDead() || !transform || enemy->Stun > 0.0f || enemy->Stagger > 0.0f)
					continue;
				if (cast.Follow)
				{
					const Vec2 shift = transform->Position - context.Origin;
					context.Origin = transform->Position;
					if (!cast.Track)
						context.Target += shift;
				}
				if (const Transform* prey = cast.Track ? m_Entities.TryGet<Transform>(enemy->Target) : nullptr)
				{
					const Vec2 aim = prey->Position - context.Origin;
					if (LengthSquared(aim) > 1e-4f)
						context.Direction = Normalize(aim);
					context.Target = prey->Position;
				}
			}
			else if (const Transform* transform = m_Entities.Has<PlayerController>(cast.Caster) ? m_Entities.TryGet<Transform>(cast.Caster) : nullptr)
			{
				if (cast.Follow)
				{
					const Vec2 shift = transform->Position - context.Origin;
					context.Origin = transform->Position;
					context.Departure = transform->Position;
					context.Target += shift;
				}
			}
			else
				continue;
			ExecuteAbility(*this, cast.Ability, context);
		}
	}

	void World::SpawnBloom(const AbilityContext& context, float facing)
	{
		AbilityContext flank = context;
		flank.Cards = FollowUpCards(context.Cards);
		flank.DamageScale *= BloomScale;
		flank.PushScale *= BloomScale;
		flank.AreaScale *= BloomArea;
		flank.Runes = 0;
		const ArenaState arena = GetArena();
		for (uint32_t side = 0; side < 2; side++)
		{
			const Vec2 position = BloomBase(context.Target, facing, context.AreaScale, side);
			if (!IsSpellGround(m_Level, arena, position))
				continue;
			const Entity seed = m_Entities.Create();
			m_Entities.Add<Transform>(seed, position, facing);
			m_Entities.Add<Replicated>(seed, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Effect, .Owner = context.Owner, .Tag = context.Tag, .Variant = uint8_t(AbilityId::EarthSpike), .Scale = ScaleByte(flank.AreaScale) });
			m_Entities.Add<SpikeSeed>(seed, SpikeSeed{ BloomDelay });
			m_Blooms.push_back({ seed, context.Source, flank, position, facing, BloomDelay });
		}
	}

	void World::UpdateBlooms(float dt)
	{
		for (size_t i = 0; i < m_Blooms.size();)
		{
			BloomSeed& bloom = m_Blooms[i];
			const PlayerController* controller = m_Entities.TryGet<PlayerController>(bloom.Caster);
			const bool alive = controller && controller->State.Alive;
			if (alive && controller->PlayerId < MaxPlayers)
				bloom.Facing = AngleOf(SteerSpike(bloom.Position, FromAngle(bloom.Facing), m_Cursors[controller->PlayerId]));
			if (Transform* transform = m_Entities.TryGet<Transform>(bloom.Seed))
				transform->Facing = bloom.Facing;
			bloom.Remaining -= dt;
			if (alive && bloom.Remaining > 0.0f)
			{
				i++;
				continue;
			}
			const BloomSeed done = bloom;
			m_Blooms.erase(m_Blooms.begin() + ptrdiff_t(i));
			DestroyEntity(done.Seed);
			if (!alive)
				continue;
			AbilityContext flank = done.Context;
			flank.Target = done.Position;
			flank.Direction = FromAngle(done.Facing);
			ExecuteAbility(*this, AbilityId::EarthSpike, flank);
		}
	}

	void World::CollectBodies(Vec2 around, std::vector<BodyCircle>& bodies, uint32_t mover)
	{
		bodies.clear();
		m_Entities.Each<Enemy>([&](Entity entity, Enemy& enemy)
		{
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			const Collider* collider = m_Entities.TryGet<Collider>(entity);
			const Health* health = m_Entities.TryGet<Health>(entity);
			const Boss* boss = m_Entities.TryGet<Boss>(entity);
			if (!transform || !collider || !health || health->IsDead() || (boss && boss->Burrowed) || enemy.Sprout > 0.0f)
				return;
			if (LengthSquared(transform->Position - around) < BodyCollectRange * BodyCollectRange)
				bodies.push_back({ SnapToNetGrid(transform->Position), collider->Radius });
		});
		std::vector<BodyCircle> walls;
		CollectWalls(walls);
		if (mover != NoPlayer)
			CollectFences(walls, mover);
		for (const BodyCircle& wall : walls)
			if (LengthSquared(NearestOnBody(wall, around) - around) < BodyCollectRange * BodyCollectRange)
				bodies.push_back(wall);
	}

	void World::CollectFences(std::vector<BodyCircle>& walls, uint32_t mover)
	{
		const float prison = GetAbility(AbilityId::GlacialEruption).Reach;
		m_Entities.Each<Effect>([&](Entity entity, Effect&)
		{
			const Replicated* replicated = m_Entities.TryGet<Replicated>(entity);
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			if (!replicated || !transform || replicated->Owner == mover || !AreRivals(replicated->Owner, mover))
				return;
			if (replicated->Variant == uint8_t(AbilityId::IcePrison))
				PrisonRing(transform->Position, prison * float(replicated->Scale) / 16.0f, walls);
			else if (const RiftWave* wave = m_Entities.TryGet<RiftWave>(entity); wave && HasCard(GetCards(replicated->Owner), CardId::GlacialWall))
				RiftWall(wave->Shape, replicated->Charge, wave->Front, walls);
		});
	}

	void World::ApplyCardActions(Entity player, PlayerController& controller, Vec2 position, const PlayerActions& actions)
	{
		const uint32_t id = controller.PlayerId;
		const CardMask cards = GetCards(id);
		const PlayerTraits& traits = controller.Traits;
		const auto cast = [&](AbilityId spell, AbilityId ability, Vec2 origin, Vec2 direction)
		{
			AbilityContext context;
			context.Origin = origin;
			context.Direction = direction;
			context.Target = origin;
			context.Owner = id;
			context.Source = player;
			context.Cards = cards;
			context.Departure = origin;
			for (uint32_t slot = 0; slot < AbilitySlots; slot++)
				if (traits.Skills[slot].Ability == spell)
				{
					context.DamageScale = traits.Skills[slot].DamageScale;
					context.PushScale = traits.Skills[slot].PushScale;
					context.PvpScale = traits.Skills[slot].PvpScale;
				}
			ExecuteAbility(*this, ability, context);
		};
		if (actions.Reformed && HasCard(cards, CardId::UmbralBurst))
			cast(AbilityId::Warp, AbilityId::WarpWake, position, actions.Direction);
		if (actions.Recalled)
		{
			SpawnEffect(AbilityId::Warp, actions.RecallFrom, AngleOf(position - actions.RecallFrom), id, 0, 1.0f);
			SpawnEffect(AbilityId::Warp, position, AngleOf(actions.RecallFrom - position), id, 0, 1.0f);
		}
		if (actions.Bashed)
			cast(AbilityId::HexShield, AbilityId::HexBash, position, actions.Direction);
		if (actions.Recast != 0 && actions.RecastAbility == AbilityId::PurpleFireball)
			DetonateFireballs(*this, id);
		if (actions.Recast != 0 && actions.RecastAbility == AbilityId::ObsidianBlades)
			RecallBlades(*this, id);
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
			if (actions.HasReleased(slot) && traits.Skills[slot].Ability == AbilityId::DiamondWard && HasCard(cards, CardId::SharedFacets))
				m_Entities.Each<PlayerController>([&](Entity other, PlayerController& mate)
				{
					const Transform* place = m_Entities.TryGet<Transform>(other);
					if (other == player || !place || !mate.State.Alive || AreRivals(id, mate.PlayerId) || LengthSquared(place->Position - position) > SharedFacetsReach * SharedFacetsReach)
						return;
					mate.State.Ward = GetAbility(AbilityId::DiamondWard).Ward;
					mate.State.WardLeft = WardDurability(traits) * SharedFacetsShare;
					mate.State.WardShatter = 0.0f;
				});
		if (controller.State.IsShaded() && HasCard(cards, CardId::Nightfall))
			m_Entities.Each<PlayerController>([&](Entity other, PlayerController& rival)
			{
				const Transform* place = m_Entities.TryGet<Transform>(other);
				const float reach = NightfallReach + PlayerRadius;
				if (other != player && place && rival.State.Alive && AreRivals(id, rival.PlayerId) && LengthSquared(place->Position - position) <= reach * reach)
					rival.State.Hush = std::max(rival.State.Hush, NightfallSeconds);
			});
		if (id >= MaxPlayers)
			return;
		const bool warded = IsWarded(controller.State);
		if (m_Warded[id] && !warded && HasCard(cards, CardId::Shatterburst))
			cast(AbilityId::DiamondWard, AbilityId::WardBurst, position, actions.Direction);
		m_Warded[id] = warded;
	}

	void World::CollectWalls(std::vector<BodyCircle>& walls)
	{
		walls.clear();
		const float reach = GetAbility(AbilityId::EarthSpike).Reach;
		m_Entities.Each<Effect>([&](Entity entity, Effect&)
		{
			const Replicated* replicated = m_Entities.TryGet<Replicated>(entity);
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			if (replicated && transform && replicated->Variant == uint8_t(AbilityId::EarthSpike) && (replicated->Charge & SpikeWallFlag) != 0)
				walls.push_back(SpikeWall(transform->Position, transform->Facing, float(replicated->Scale) / 16.0f, reach));
		});
	}

	Entity World::SpawnPlayer(uint32_t playerId, const BrawlSpells& spells, PathMask path, AbilityId basic)
	{
		if (playerId < MaxPlayers)
		{
			m_Chosen[playerId] = spells;
			m_Basics[playerId] = IsBasic(basic) ? basic : DefaultBasic;
		}
		if (IsShardfall())
			m_Run.OnPlayerSpawned(playerId, spells, path, GetChosenBasic(playerId));
		const PlayerTraits traits = ComputeTraits(playerId);
		PlayerController controller{ .PlayerId = playerId, .Traits = traits };
		controller.State.Mana = traits.MaxMana;
		const Vec2 position = IsPvp() ? m_Match.FindSpawn(*this, playerId) : FindSpawnPosition(playerId);
		MarkTargetsMoved();
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, 0.0f);
		m_Entities.Add<Collider>(entity, PlayerRadius);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Player, .Owner = playerId });
		m_Entities.Add<Health>(entity, traits.MaxHealth, traits.MaxHealth, Team::Players);
		m_Entities.Add<PlayerController>(entity, controller);
		MotionHistory history;
		history.Positions.fill(position);
		history.FirstTick = m_Tick + 1;
		m_Entities.Add<MotionHistory>(entity, history);
		if (IsPvp())
			m_Match.OnPlayerSpawned(*this, entity, playerId);
		return entity;
	}

	void World::RespawnPlayer(Entity player)
	{
		Transform* transform = m_Entities.TryGet<Transform>(player);
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		Health* health = m_Entities.TryGet<Health>(player);
		if (!transform || !controller || !health)
			return;

		Vec2 position;
		if (IsPvp())
			position = m_Match.FindSpawn(*this, controller->PlayerId);
		else if (IsTutorial())
			position = FindSpawnPosition(controller->PlayerId);
		else
		{
			std::optional<Vec2> teammate;
			m_Entities.Each<PlayerController>([&](Entity entity, PlayerController& other)
			{
				if (entity != player && other.State.Alive && !teammate)
					if (const Transform* otherTransform = m_Entities.TryGet<Transform>(entity))
						teammate = otherTransform->Position;
			});
			position = teammate ? FindFreeSpotNear(*teammate, PlayerRadius) : FindSpawnPosition(controller->PlayerId);
		}
		MarkTargetsMoved();
		DismissAshlings(*this, controller->PlayerId);
		transform->Position = position;
		controller->State = PlayerState{};
		controller->State.Mana = controller->Traits.MaxMana;
		if (IsPvp())
			controller->State.Invulnerable = SpawnProtection;
		controller->RespawnTimer = 0.0f;
		controller->LastAttacker = NoPlayer;
		controller->KilledBy = NoPlayer;
		health->Max = controller->Traits.MaxHealth;
		health->Current = health->Max;
		if (MotionHistory* history = m_Entities.TryGet<MotionHistory>(player))
		{
			history->Positions.fill(position);
			history->FirstTick = m_Tick + 1;
		}
	}

	void World::KillPlayer(Entity player, uint32_t killer, uint8_t ability)
	{
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		if (!controller || !controller->State.Alive)
			return;
		const bool hazard = killer == NoPlayer;
		if (IsPvp())
		{
			uint8_t credited = ability;
			killer = m_Match.CreditKill(controller->PlayerId, credited);
			if (killer != NoPlayer)
				ability = credited;
		}
		else if (killer == NoPlayer && controller->LastAttacker != NoPlayer && controller->LastAttackAge <= KillCreditSeconds)
		{
			killer = controller->LastAttacker;
			ability = controller->LastAbility;
		}
		const uint32_t victim = controller->PlayerId;
		if (killer == victim || (IsPvp() && !m_Match.IsPresent(killer)))
			killer = NoPlayer;
		if (IsPvp())
			m_Match.NoteDeath(victim);
		DismissAshlings(*this, victim);
		controller->State.Alive = false;
		controller->State.DashDistance = 0.0f;
		controller->State.Shade = 0.0f;
		controller->State.ShadeGrace = 0.0f;
		controller->State.CastSlot = -1;
		controller->State.Stun = 0.0f;
		controller->State.Chill = 0.0f;
		controller->State.Rime = 0.0f;
		controller->State.Quake = 0.0f;
		controller->RespawnTimer = IsShardfall() ? 0.0f : IsTutorial() ? ShoreRespawnDelay : IsPvp() ? PvpRespawnDelay : RespawnDelay;
		controller->LastAttacker = NoPlayer;
		controller->KilledBy = killer;
		if (Health* health = m_Entities.TryGet<Health>(player))
			health->Current = 0;
		Emit({ WorldEventType::PlayerDied, victim, uint8_t(std::min<uint32_t>(killer, 255u)) });
		if (IsShardfall())
			m_Run.OnPlayerDowned(victim);
		if (IsTutorial())
			m_Tutorial.NoteDowned();
		if (!IsPvp())
			return;
		m_Match.NoteKnockout(*this, victim, killer, hazard);
		m_Kills.push_back({ killer, victim, ability });
		m_Match.OnPlayerKilled(*this, player, victim, killer);
	}

	void World::RemovePlayer(Entity player)
	{
		if (const PlayerController* controller = m_Entities.TryGet<PlayerController>(player); controller && IsPvp())
			m_Match.OnPlayerRemoved(*this, controller->PlayerId);
		if (const PlayerController* controller = m_Entities.TryGet<PlayerController>(player); controller && IsShardfall())
			m_Run.OnPlayerRemoved(controller->PlayerId);
		if (const PlayerController* controller = m_Entities.TryGet<PlayerController>(player))
		{
			LeaveChess(controller->PlayerId);
			DismissAshlings(*this, controller->PlayerId);
		}
		m_Entities.Destroy(player);
		MarkTargetsMoved();
	}

	Entity World::FindPlayer(uint32_t playerId) const
	{
		Entity found;
		const_cast<EntityRegistry&>(m_Entities).Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.PlayerId == playerId)
				found = entity;
		});
		return found;
	}

	void World::Spectate(Entity player, int32_t direction)
	{
		if (IsPvp())
			m_Match.Watch(*this, player, direction);
	}

	bool World::JoinMatch(Entity player)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && m_Settings.Mode == GameMode::Brawl && m_Match.JoinMatch(*this, player, controller->PlayerId);
	}

	bool World::PickBrawlSpell(Entity player, uint32_t slot, AbilityId spell)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		if (!controller)
			return false;
		if (IsHub())
		{
			if (controller->PlayerId >= MaxPlayers || !ChooseSpell(m_Basics[controller->PlayerId], m_Chosen[controller->PlayerId], slot, spell))
				return false;
			RefreshTraits(player);
			return true;
		}
		return m_Settings.Mode == GameMode::Brawl && m_Match.PickSpell(*this, player, controller->PlayerId, slot, spell);
	}

	PlayerTraits World::ComputeTraits(uint32_t playerId) const
	{
		const BrawlSpells& chosen = GetChosenSpells(playerId);
		if (m_Settings.Mode == GameMode::Brawl)
			return m_Match.GetBrawlTraits(playerId);
		if (IsShardfall())
			return MakeRunTraits(m_Run.GetLoadout(playerId));
		if (IsTutorial())
			return MakeShoreTraits(m_Tutorial.GetStatus().Step);
		return MakeBrawlTraits({ .Basic = GetChosenBasic(playerId), .Spells = chosen });
	}

	void World::SpawnDummy(uint32_t spot, DummyKind kind, int32_t health)
	{
		if (spot >= m_Level.Dummies.size())
			return;
		const DummySpot& place = m_Level.Dummies[spot];
		MarkTargetsMoved();
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, place.Position, -0.5f * Pi);
		m_Entities.Add<Collider>(entity, DummyRadius);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Dummy, .Variant = uint8_t(kind) });
		m_Entities.Add<Health>(entity, health, health, Team::Enemies);
		m_Entities.Add<Dummy>(entity, Dummy{ .Spot = spot, .Kind = kind, .Home = place.Position, .Patrol = place.Patrol });
		MotionHistory history;
		history.Positions.fill(place.Position);
		history.FirstTick = m_Tick + 1;
		m_Entities.Add<MotionHistory>(entity, history);
	}

	void World::OnDummyShoved(const Dummy& dummy, uint32_t attacker)
	{
		if (dummy.Kind != DummyKind::Duck || attacker >= MaxPlayers || (m_DuckFans & (1u << attacker)) != 0)
			return;
		m_DuckFans |= 1u << attacker;
		Notify(attacker, "Quack.", true);
	}

	void World::PopBalloon(Dummy& dummy, uint32_t attacker)
	{
		if (dummy.Fall > 0.0f)
			return;
		dummy.Fall = 1e-4f;
		dummy.LastAttacker = attacker;
		dummy.Push = Normalize(dummy.Patrol - dummy.Home) * BalloonSpeed;
		m_Entities.Each<PlayerController>([&](Entity, PlayerController& controller)
		{
			Notify(controller.PlayerId, controller.PlayerId == attacker ? "Pop! The balloon duck plummets into the clouds, quacking indignantly." : "Somebody popped the balloon duck. A long, fading quack echoes from below.", true);
		});
	}

	void World::LaunchBalloon(uint32_t lane)
	{
		if (m_Level.DriftLanes.empty())
			return;
		const uint32_t lanes = uint32_t(m_Level.DriftLanes.size());
		const DriftLane& drift = m_Level.DriftLanes[lane % lanes];
		MarkTargetsMoved();
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, drift.From, AngleOf(drift.To - drift.From));
		m_Entities.Add<Collider>(entity, DummyRadius);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Dummy, .Variant = uint8_t(DummyKind::Balloon) });
		m_Entities.Add<Health>(entity, DummyHealth, DummyHealth, Team::Enemies);
		m_Entities.Add<Dummy>(entity, Dummy{ .Spot = UINT32_MAX, .Kind = DummyKind::Balloon, .Home = drift.From, .Patrol = drift.To });
		MotionHistory history;
		history.Positions.fill(drift.From);
		history.FirstTick = m_Tick + 1;
		m_Entities.Add<MotionHistory>(entity, history);
		m_BalloonLane = lanes > 1 ? (lane % lanes + 1 + m_Random.Below(lanes - 1)) % lanes : 0u;
		m_BalloonTimer = BalloonInterval + float(m_Random.Below(BalloonJitter));
	}

	void World::UpdateBalloon(float dt)
	{
		if (m_Level.DriftLanes.empty())
			return;
		bool aloft = false;
		std::vector<Entity> gone;
		m_Entities.Each<Dummy>([&](Entity entity, Dummy& dummy)
		{
			Transform* transform = m_Entities.TryGet<Transform>(entity);
			if (dummy.Kind != DummyKind::Balloon || !transform)
				return;
			aloft = true;
			if (dummy.Fall > 0.0f)
			{
				dummy.Fall += dt;
				transform->Position += dummy.Push * dt;
				dummy.Push *= std::exp(-DummyFallDrag * dt);
				if (dummy.Fall >= BalloonFallSeconds)
					gone.push_back(entity);
				return;
			}
			const float length = std::max(Length(dummy.Patrol - dummy.Home), 1.0f);
			dummy.Phase += dt * BalloonSpeed / length;
			if (dummy.Phase >= 1.0f)
			{
				gone.push_back(entity);
				return;
			}
			const Vec2 heading = (dummy.Patrol - dummy.Home) / length;
			const Vec2 side = { -heading.y, heading.x };
			transform->Position = Lerp(dummy.Home, dummy.Patrol, dummy.Phase) + side * (0.6f * std::sin(dummy.Phase * length * 0.35f));
			transform->Facing = AngleOf(heading) + 0.35f * std::sin(dummy.Phase * length * 0.5f);
		});
		for (const Entity entity : gone)
			QueueDestroy(entity);
		if (aloft || (m_BalloonTimer -= dt) > 0.0f)
			return;
		LaunchBalloon(m_BalloonLane);
	}

	bool World::MakeWish(Entity player)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		if (!controller || controller->PlayerId >= MaxPlayers || !controller->State.Alive || controller->State.IsFalling() || !IsNearStation(player, StationKind::WishingVoid))
			return false;
		float& cooldown = m_WishCooldowns[controller->PlayerId];
		if (cooldown > 0.0f)
			return false;
		cooldown = WishCooldownSeconds;
		Notify(controller->PlayerId, Fortunes[m_Random.Below(uint32_t(std::size(Fortunes)))], true);
		return true;
	}

	bool World::PlayChess(Entity player, Chess::Command command, uint32_t argument, uint32_t revision)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		if (!IsHub() || !controller || controller->PlayerId >= MaxPlayers)
			return false;
		Chess::Match& match = m_Chess;
		const uint8_t id = uint8_t(controller->PlayerId);
		const bool near = IsNearStation(player, StationKind::Chess);
		const bool playing = match.Result == Chess::Verdict::Playing;
		const int32_t side = match.Seats[size_t(match.Board.ToMove)] == id ? int32_t(match.Board.ToMove) : match.Seats[0] == id ? 0 : match.Seats[1] == id ? 1 : -1;
		switch (command)
		{
		case Chess::Command::Sit:
			if (!near || match.Seats[argument & 1u] != Chess::NoSeat)
				return false;
			match.Seats[argument & 1u] = id;
			if (!playing)
				Chess::ResetBoard(match);
			break;
		case Chess::Command::Stand:
			return LeaveChess(controller->PlayerId);
		case Chess::Command::Move:
		{
			const size_t mover = size_t(match.Board.ToMove);
			if (!near || !playing || revision != match.Revision || match.Seats[mover] != id || match.Seats[1 - mover] == Chess::NoSeat)
				return false;
			if (!Chess::PlayMove(match, uint8_t(argument & 63u), uint8_t((argument >> 6) & 63u), Chess::Piece((argument >> 12) & 7u)))
				return false;
			break;
		}
		case Chess::Command::Resign:
			if (side < 0 || !playing)
				return false;
			match.Result = Chess::Verdict::Resigned;
			match.Winner = uint8_t(1 - side);
			match.DrawOffer = 0;
			break;
		case Chess::Command::Draw:
			if (side < 0 || !playing || match.Seats[size_t(1 - side)] == Chess::NoSeat || (match.DrawOffer & (1u << side)) != 0)
				return false;
			if ((match.DrawOffer & (1u << (1 - side))) != 0 && revision == match.Revision)
			{
				match.Result = Chess::Verdict::Agreed;
				match.DrawOffer = 0;
			}
			else
				match.DrawOffer = uint8_t(match.DrawOffer | (1u << side));
			break;
		case Chess::Command::Rematch:
			if (side < 0 || (playing && !match.Moves.empty() && match.Seats[0] != match.Seats[1]))
				return false;
			std::swap(match.Seats[0], match.Seats[1]);
			Chess::ResetBoard(match);
			break;
		default:
			return false;
		}
		match.Revision++;
		Emit({ WorldEventType::ChessChanged, controller->PlayerId });
		return true;
	}

	bool World::LeaveChess(uint32_t playerId)
	{
		Chess::Match& match = m_Chess;
		if (playerId >= MaxPlayers || !Chess::IsSeated(match, uint8_t(playerId)))
			return false;
		const uint8_t id = uint8_t(playerId);
		const bool alone = match.Seats[0] == id && match.Seats[1] == id;
		if (match.Result == Chess::Verdict::Playing && !match.Moves.empty() && !alone)
		{
			match.Result = Chess::Verdict::Abandoned;
			match.Winner = match.Seats[0] == id ? 1 : 0;
			match.DrawOffer = 0;
		}
		for (uint8_t& seat : match.Seats)
			if (seat == id)
				seat = Chess::NoSeat;
		if (match.Result == Chess::Verdict::Playing && match.Seats[0] == Chess::NoSeat && match.Seats[1] == Chess::NoSeat)
			Chess::ResetBoard(match);
		match.Revision++;
		Emit({ WorldEventType::ChessChanged, playerId });
		return true;
	}

	void World::StargazeAt(const PlayerController& controller, Vec2 origin, const PlayerActions& actions)
	{
		const Landmark* observatory = m_Level.FindLandmark(LandmarkKind::Observatory);
		if (!observatory || controller.PlayerId >= MaxPlayers || LengthSquared(origin - observatory->Position) > observatory->Radius * observatory->Radius)
			return;
		const Vec2 aim = origin + actions.Direction * actions.AimDistance;
		for (uint32_t slot = 0; slot < AbilitySlots; slot++)
		{
			if (!actions.HasReleased(slot))
				continue;
			const AbilityId spell = controller.Traits.Skills[slot].Ability;
			for (size_t i = 0; i < m_Level.Constellations.size() && i < 16; i++)
			{
				const Constellation& constellation = m_Level.Constellations[i];
				const uint16_t bit = uint16_t(1u << i);
				if (constellation.Spell != spell || (m_Starlit[controller.PlayerId] & bit) != 0 || LengthSquared(aim - constellation.Position) > constellation.Radius * constellation.Radius)
					continue;
				m_Starlit[controller.PlayerId] |= bit;
				Notify(controller.PlayerId, std::string("The ") + GetAbility(spell).Name + " constellation flares to life.", true);
			}
		}
	}

	void World::UpdateHub(float dt)
	{
		for (auto& [spot, timer] : m_DummyRespawns)
			if ((timer -= dt) <= 0.0f)
				SpawnDummy(spot, spot < m_Level.Dummies.size() && m_Level.Dummies[spot].Duck ? DummyKind::Duck : m_Random.Below(GoldenDummyOdds) == 0 ? DummyKind::Golden : DummyKind::Straw);
		std::erase_if(m_DummyRespawns, [](const auto& respawn) { return respawn.second <= 0.0f; });
		for (float& cooldown : m_WishCooldowns)
			cooldown = std::max(cooldown - dt, 0.0f);
		UpdateBalloon(dt);
		UpdateDummies(dt);

		const auto shrine = std::find_if(m_Level.Regions.begin(), m_Level.Regions.end(), [](const Region& region) { return region.Name == "Ember Shrine"; });
		if (shrine == m_Level.Regions.end())
			return;
		m_Entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			if (!transform || controller.PlayerId >= MaxPlayers || (m_ShrineVisitors & (1u << controller.PlayerId)) != 0 || !shrine->Contains(transform->Position) || controller.State.IsFalling() || controller.State.Airborne || !m_Level.Map.IsWalkable(int32_t(std::floor(transform->Position.x)), int32_t(std::floor(transform->Position.y))))
				return;
			m_ShrineVisitors |= 1u << controller.PlayerId;
			Notify(controller.PlayerId, "You found the Ember Shrine. The first champion of the Caldera watches over it, and very few mages ever find their way in.", true);
		});
	}

	void World::UpdateDummies(float dt)
	{
		struct Dunk
		{
			Entity Handle;
			uint32_t Spot = 0;
			uint32_t Attacker = NoPlayer;
			bool Golden = false;
			bool Void = false;
			bool Slain = false;
		};
		std::vector<Dunk> dunks;
		m_Entities.Each<Dummy>([&](Entity entity, Dummy& dummy)
		{
			Transform* transform = m_Entities.TryGet<Transform>(entity);
			Health* health = m_Entities.TryGet<Health>(entity);
			if (!transform || !health || dummy.Kind == DummyKind::Balloon)
				return;
			if (dummy.Fall > 0.0f)
			{
				dummy.Fall += dt;
				transform->Position = FallDrift(m_Level, transform->Position, dummy.Push, dt);
				dummy.Push *= std::exp(-DummyFallDrag * dt);
				if (dummy.Fall >= DummyFallSeconds)
					dunks.push_back({ entity, dummy.Spot, dummy.LastAttacker, dummy.Kind == DummyKind::Golden, true });
				return;
			}
			if (health->Current <= 0)
			{
				dunks.push_back({ entity, dummy.Spot, dummy.LastAttacker, dummy.Kind == DummyKind::Golden, false, !dummy.Burning });
				return;
			}
			dummy.SinceHurt += dt;
			if (LengthSquared(dummy.Push) > 0.0f)
			{
				const bool shoved = m_Level.Floating && LengthSquared(dummy.Push) > DummyShoveOverVoid * DummyShoveOverVoid;
				transform->Position = MoveCircle(m_Level, transform->Position, DummyRadius, dummy.Push * dt, {}, shoved);
				dummy.Push *= std::exp(-PushFriction * dt);
				if (LengthSquared(dummy.Push) < PushStop * PushStop)
					dummy.Push = {};
				dummy.Idle = 0.0f;
				if (IsOverVoid(m_Level, transform->Position))
				{
					dummy.Fall = dt;
					dummy.Burning = false;
					m_HubFalls++;
					return;
				}
			}
			else
				dummy.Idle += dt;
			const bool lava = IsLavaTerrain(m_Level, transform->Position);
			const bool patrols = LengthSquared(dummy.Patrol - dummy.Home) > 0.01f;
			if (dummy.Idle >= DummyRestSeconds && patrols && !lava)
				dummy.Phase += dt * DummyPatrolSpeed / Length(dummy.Patrol - dummy.Home);
			const Vec2 post = patrols ? Lerp(dummy.Home, dummy.Patrol, 0.5f - 0.5f * std::cos(dummy.Phase * Pi)) : dummy.Home;
			const Vec2 toPost = post - transform->Position;
			dummy.Away = LengthSquared(toPost) > 1.0f && dummy.Idle > 0.0f ? dummy.Away + dt : 0.0f;
			if (dummy.Away > DummyStraySeconds)
			{
				transform->Position = post;
				dummy.Away = 0.0f;
				if (MotionHistory* history = m_Entities.TryGet<MotionHistory>(entity))
				{
					history->Positions.fill(post);
					history->FirstTick = m_Tick + 1;
				}
			}
			else if (dummy.Idle >= (dummy.Kind == DummyKind::Duck ? 0.6f : DummyRestSeconds) && LengthSquared(toPost) > 0.0004f && (dummy.Kind == DummyKind::Duck || !lava))
			{
				const float speed = patrols && dummy.Idle >= DummyRestSeconds ? DummyPatrolSpeed : DummyWalkSpeed;
				transform->Position = MoveCircle(m_Level, transform->Position, DummyRadius, ClampLength(toPost, speed * dt));
				transform->Facing = AngleOf(toPost);
			}
			dummy.Burning = lava && dummy.Kind != DummyKind::Duck;
			if (!dummy.Burning)
			{
				dummy.LavaBank = 0.0f;
				if (dummy.SinceHurt < DummyMendDelay)
					return;
				dummy.MendBank += DummyRegenPerSecond * dt;
				const int32_t mend = int32_t(dummy.MendBank);
				dummy.MendBank -= float(mend);
				health->Current = std::min(health->Max, health->Current + mend);
				return;
			}
			dummy.LavaBank += DummyBurnPerSecond * dt;
			const int32_t burn = int32_t(dummy.LavaBank);
			dummy.LavaBank -= float(burn);
			health->Current -= burn;
			if (health->Current <= 0)
				dunks.push_back({ entity, dummy.Spot, dummy.LastAttacker, dummy.Kind == DummyKind::Golden });
		});
		for (const Dunk& dunk : dunks)
		{
			if (dunk.Golden)
				m_Entities.Each<PlayerController>([&](Entity, PlayerController& controller)
				{
					if (dunk.Void)
						Notify(controller.PlayerId, controller.PlayerId == dunk.Attacker ? "You knocked the golden dummy off the island! It only turns up now and then." : "Someone knocked the golden dummy off the island.", true);
					else if (dunk.Slain)
						Notify(controller.PlayerId, controller.PlayerId == dunk.Attacker ? "You brought down the golden dummy! It only turns up now and then." : "Someone brought down the golden dummy.", true);
					else
						Notify(controller.PlayerId, controller.PlayerId == dunk.Attacker ? "You dunked the golden dummy! It only turns up now and then." : "Someone dunked the golden dummy.", true);
				});
			if (IsTutorial())
				m_Tutorial.NoteSlain(*this);
			else
				m_DummyRespawns.emplace_back(dunk.Spot, DummyRespawnSeconds);
			QueueDestroy(dunk.Handle);
		}
	}

	bool World::ChooseCard(Entity player, uint32_t choice)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && m_Settings.Mode == GameMode::Brawl && m_Match.ChooseCard(*this, player, controller->PlayerId, choice);
	}

	bool World::GrantCard(Entity player, CardId card)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && m_Settings.Mode == GameMode::Brawl && m_Match.GrantCard(*this, player, controller->PlayerId, card);
	}

	bool World::PresentCards(Entity player, const CardOffer& offer)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && m_Settings.Mode == GameMode::Brawl && m_Match.PresentCards(controller->PlayerId, offer);
	}

	bool World::SetBrawlReady(Entity player, bool ready)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && m_Settings.Mode == GameMode::Brawl && m_Match.SetReady(controller->PlayerId, ready);
	}

	void World::RefreshTraits(Entity player)
	{
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		Health* health = m_Entities.TryGet<Health>(player);
		if (!controller || !health)
			return;
		const int32_t previousMax = controller->Traits.MaxHealth;
		const AbilityId basic = controller->Traits.Skills[0].Ability;
		controller->Traits = ComputeTraits(controller->PlayerId);
		if (controller->Traits.Skills[0].Ability != basic && controller->State.ComboSlot == 0)
			EndCombo(controller->State);
		controller->State.Mana = std::min(controller->State.Mana, controller->Traits.MaxMana);
		health->Max = controller->Traits.MaxHealth;
		if (controller->State.Alive)
			health->Current = std::clamp(health->Current + std::max(health->Max - previousMax, 0), 1, health->Max);
	}

	void World::RefreshAllTraits()
	{
		std::vector<Entity> players;
		m_Entities.Each<PlayerController>([&](Entity entity, PlayerController&) { players.push_back(entity); });
		for (const Entity player : players)
			RefreshTraits(player);
	}

	Entity World::SpawnEnemy(EntityKind kind, Vec2 position, const EnemyScaling& scaling)
	{
		const EnemyDef* def = FindEnemyDef(kind);
		if (!def)
			return {};
		const int32_t health = std::max(1, int32_t(std::lround(float(def->Health) * scaling.Health)));
		const float size = scaling.Elite ? EliteSize : 1.0f;
		MarkTargetsMoved();
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, 0.0f);
		m_Entities.Add<Collider>(entity, def->Radius * size);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = kind, .Scale = ScaleByte(size) });
		m_Entities.Add<Health>(entity, health, health, Team::Enemies);
		m_Entities.Add<Enemy>(entity, Enemy{ .Type = kind, .AttackCooldown = 1.0f, .DamageScale = scaling.Damage, .SpeedScale = scaling.Speed, .CooldownScale = scaling.Cooldown, .Elite = scaling.Elite, .Level = scaling.Level, .ExtraProjectiles = scaling.ExtraProjectiles });
		MotionHistory history;
		history.Positions.fill(position);
		history.FirstTick = m_Tick + 1;
		m_Entities.Add<MotionHistory>(entity, history);
		return entity;
	}

	Entity World::SpawnBoss(EntityKind kind, Vec2 position, uint32_t level)
	{
		const uint32_t players = std::max(CountPlayers(), 1u);
		EnemyScaling scaling = GetMonsterScaling(kind, level, players, false);
		scaling.Health = LevelScale(scaling.Level) * MonsterToughness(scaling.Level) * (1.0f + BossHealthPerPlayer * float(players - 1));
		const Entity entity = SpawnEnemy(kind, position, scaling);
		if (!entity.IsValid())
			return entity;
		Boss boss;
		boss.Arena = m_Level.BossArenaRadius > 0.0f ? m_Level.BossArena : position;
		boss.ArenaRadius = m_Level.BossArenaRadius > 0.0f ? m_Level.BossArenaRadius : 10.0f;
		boss.Level = scaling.Level;
		boss.Goal = position;
		m_Entities.Add<Boss>(entity, boss);
		if (Enemy* enemy = m_Entities.TryGet<Enemy>(entity))
			enemy->AttackCooldown = 0.0f;
		return entity;
	}

	Entity World::SpawnProjectile(const AbilityDef& ability, const ProjectilePattern& pattern, Vec2 position, Vec2 direction, int32_t damage, const AbilityContext& context)
	{
		uint32_t perks = SpellPerks(ability.Id, context);
		if (CreditOf(ability.Id) == AbilityId::EmberBolt && HasCard(context.Cards, CardId::SplittingEmber))
			perks |= PerkSplit;
		if (ability.Id == AbilityId::ArcLightning && HasCard(context.Cards, CardId::Pinball))
			perks |= PerkPinball;
		if (ability.Id == AbilityId::FrostSpear && HasCard(context.Cards, CardId::BlackIce))
			perks |= PerkSlick;
		if (ability.Id == AbilityId::FrostSpear && context.Charge >= 0.999f)
			perks |= PerkBurst;
		if (ability.Id == AbilityId::SwordThrow && HasCard(context.Cards, CardId::ShatteringFinale))
			perks |= PerkShatter;
		const bool seeking = ability.Id == AbilityId::ObsidianBlades && HasCard(context.Cards, CardId::SeekerBlades);
		if (seeking)
			perks |= PerkSeek;
		if (HasRune(context.Runes, RuneId::Homing))
			perks |= PerkSeek;
		if (context.Side == Team::Players && IsShardfall() && m_LiveShots >= RunProjectileCap)
			return {};
		const bool overcharged = ability.Id == AbilityId::ArcLightning && HasCard(context.Cards, CardId::Overcharge);
		if (overcharged)
			perks |= PerkReach;
		const bool razor = ability.Id == AbilityId::ObsidianBlades && HasCard(context.Cards, CardId::RazorGlass);
		const bool frozen = (perks & PerkSlick) != 0;
		const float boost = overcharged ? OverchargeScale : razor ? RazorGlassScale : 1.0f;
		const bool charged = IsChargedShot(ability.Id);
		ChargedShot shot = ChargedShotOf(ability, context.Charge);
		if (ability.Id == AbilityId::FrostSpear && context.Side != Team::Players)
			shot.DamageScale = SpearDamageScale(context.Charge, ability.BrawlDamage);
		const float push = shot.Push * boost;
		if (boost != 1.0f)
			damage = ScaleDamage(damage, boost);
		const bool ball = (perks & PerkBall) != 0;
		const float heat = ability.Id == AbilityId::PurpleFireball ? std::clamp(context.Overheat, 0.0f, 1.0f) : 0.0f;
		if (heat > 0.0f)
		{
			damage = ScaleDamage(damage, 1.0f + (OverheatDamage - 1.0f) * heat);
			shot.Blast *= 1.0f + (OverheatBlast - 1.0f) * heat;
			shot.Size *= 1.0f + (OverheatBlast - 1.0f) * heat;
		}
		const float speed = ball ? BallSpeed : ability.Id == AbilityId::DarkBolt && HasCard(context.Cards, CardId::LingeringVoid) ? pattern.Speed * LingeringVoidSpeed : pattern.Speed;
		const float lifetime = (speed > 0.0f ? ChargedRange(ability, context.Charge) / speed : 0.0f) * context.RangeScale;
		const uint8_t power = charged ? uint8_t(std::lround(std::clamp(context.Charge, 0.0f, 1.0f) * 255.0f)) : uint8_t(0);
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, AngleOf(direction));
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Projectile, .Owner = context.Owner, .Tag = context.Tag, .Variant = uint8_t(ability.Id), .Scale = ScaleByte(ball ? BallSize : shot.Size), .Charge = ball ? uint8_t(BallMark) : power });
		m_Entities.Add<Projectile>(entity, Projectile{
			.Velocity = direction * speed,
			.Lifetime = lifetime,
			.Span = lifetime,
			.Radius = shot.Radius,
			.Damage = charged || seeking ? ScaleDamage(damage, shot.DamageScale * (seeking ? SeekerDamage : 1.0f)) : damage,
			.Side = context.Side,
			.Pierce = uint8_t(pattern.Pierce + CardPierce(ability.Id, context.Cards)),
			.Chain = ball ? uint8_t(0) : uint8_t(ability.Chain + (overcharged ? 1 : 0) + context.ExtraChain),
			.Rewind = context.Rewind,
			.CritChance = context.CritChance,
			.CritMultiplier = context.CritMultiplier,
			.LifeSteal = context.LifeSteal,
			.ImpactRadius = shot.Blast * context.AreaScale,
			.Field = ball ? BallField * context.AreaScale : ability.Id == AbilityId::DarkBolt ? GetAbility(AbilityId::DarkField).ImpactRadius * context.AreaScale : 0.0f,
			.FieldTimer = ball ? BallStep * 0.5f : DarkFieldFirst,
			.FieldDamage = ball ? std::max(1, ScaleDamage(damage, BallZapDamage / float(std::max(ability.BrawlDamage, 1)))) : ability.Id == AbilityId::DarkBolt ? std::max(1, ScaleDamage(damage, float(GetAbility(AbilityId::DarkField).BrawlDamage) / float(ability.BrawlDamage * std::max<uint32_t>(pattern.Count, 1u)))) : 0,
			.Chill = shot.Chill + (frozen ? BlackIceChill : 0.0f),
			.Stun = frozen ? BlackIceFreeze / PvpStunScale : ability.Stun,
			.PvpScale = context.PvpScale,
			.Push = push * context.PushScale * (seeking ? SeekerPush : 1.0f),
			.Damages = ability.Damages,
			.Ability = uint8_t(ability.Id),
			.Source = context.Source,
			.Floor = LaunchFloor(m_Level, context.Origin),
			.Perks = perks,
			.Runes = context.Runes,
			.Depth = context.Depth,
			.Bounces = uint8_t(HasRune(context.Runes, RuneId::Bounce) ? RuneBounces : 0),
			.Charge = power,
		});
		if (context.Side == Team::Players)
		{
			m_LiveShots++;
			m_Stats.PlayerProjectiles++;
			m_Stats.RewindTicks += context.Rewind;
		}
		return entity;
	}

	Entity World::SpawnProjectileCopy(const Projectile& projectile, Vec2 position, uint32_t owner, float scale, uint16_t tag)
	{
		if (projectile.Side == Team::Players && IsShardfall() && m_LiveShots++ >= RunProjectileCap)
			return {};
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, AngleOf(projectile.Velocity));
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Projectile, .Owner = owner, .Tag = tag, .Variant = projectile.Ability, .Scale = ScaleByte(scale), .Charge = projectile.Charge });
		Projectile copy = projectile;
		copy.Floor = FloorAt(m_Level.Map, position, projectile.Floor);
		m_Entities.Add<Projectile>(entity, copy);
		return entity;
	}

	Entity World::SpawnEffect(const AbilityDef& ability, const AbilityContext& context, Vec2 position, uint16_t tag)
	{
		return SpawnEffect(ability.Id, position, AngleOf(context.Direction), context.Owner, tag, context.AreaScale);
	}

	Entity World::SpawnEffect(AbilityId ability, Vec2 position, float facing, uint32_t owner, uint16_t tag, float scale, uint8_t charge)
	{
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, facing);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Effect, .Owner = owner, .Tag = tag, .Variant = uint8_t(ability), .Scale = ScaleByte(scale), .Charge = charge });
		m_Entities.Add<Effect>(entity, GetAbility(ability).EffectDuration);
		return entity;
	}

	uint32_t World::SpellPerks(AbilityId id, const AbilityContext& context) const
	{
		const CardMask cards = context.Cards;
		uint32_t perks = 0;
		const auto add = [&](AbilityId spell, CardId card, uint32_t perk)
		{
			if (id == spell && HasCard(cards, card))
				perks |= perk;
		};
		add(AbilityId::ArcLightning, CardId::FinalJolt, PerkJolt);
		add(AbilityId::ArcLightning, CardId::GroundedArc, PerkGrounded);
		add(AbilityId::ArcLightning, CardId::BallLightning, PerkBall);
		add(AbilityId::FrostSpear, CardId::Impaler, PerkImpale);
		add(AbilityId::ObsidianBlades, CardId::BladeRecall, PerkRecall);
		add(AbilityId::PurpleFireball, CardId::VioletTrail, PerkTrail);
		add(AbilityId::DarkBolt, CardId::GraviticCore, PerkGravitic);
		add(AbilityId::DarkBolt, CardId::VoidSiphon, PerkSiphon);
		add(AbilityId::DarkBolt, CardId::Collapse, PerkCollapse);
		if (id == AbilityId::PurpleFireball && HasCard(cards, CardId::ClusterCharge) && context.Charge >= 0.999f)
			perks |= PerkCluster;
		return perks;
	}

	uint8_t World::StrikePerks(AbilityId id, const AbilityContext& context) const
	{
		const CardMask cards = context.Cards;
		uint8_t perks = 0;
		const auto add = [&](AbilityId spell, CardId card, uint8_t perk)
		{
			if (id == spell && HasCard(cards, card))
				perks |= perk;
		};
		add(AbilityId::StormStrike, CardId::StaticCharge, PerkStatic);
		add(AbilityId::StormStrike, CardId::QuickStrike, PerkNoJump);
		add(AbilityId::StormStrike, CardId::RideTheBolt, PerkRide);
		add(AbilityId::Comet, CardId::SteeredDescent, PerkSteer);
		add(AbilityId::GravityWell, CardId::WanderingEye, PerkSteer);
		add(AbilityId::GravityWell, CardId::SilencingGaze, PerkHush);
		return perks;
	}

	Entity World::SpawnPendingStrike(const AbilityDef& ability, Vec2 position, int32_t damage, const AbilityContext& context)
	{
		const float landing = ability.ImpactDelay * StrikePace(ability.Id, context.Cards);
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, AngleOf(context.Direction));
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Effect, .Owner = context.Owner, .Tag = context.Tag, .Variant = uint8_t(ability.Id), .Scale = ScaleByte(context.AreaScale) });
		m_Entities.Add<PendingStrike>(entity, PendingStrike{
			.Remaining = landing,
			.Radius = ability.ImpactRadius * context.AreaScale,
			.Shape = ability.Shape,
			.Length = ability.Reach * context.AreaScale,
			.Width = ability.Width * context.AreaScale,
			.Inner = ability.InnerRadius * context.AreaScale,
			.HalfArc = ability.HalfArc,
			.Damage = damage,
			.Side = context.Side,
			.Owner = context.Owner,
			.Source = context.Source,
			.Damages = ability.Damages,
			.CritChance = context.CritChance,
			.CritMultiplier = context.CritMultiplier,
			.LifeSteal = context.LifeSteal,
			.Chill = ability.Chill,
			.Stun = ability.Stun,
			.PvpScale = context.PvpScale,
			.Push = ability.Push * context.PushScale,
			.Ability = uint8_t(ability.Id),
			.Perks = StrikePerks(ability.Id, context),
			.Lead = landing - ability.ImpactDelay,
			.Runes = context.Runes,
			.Depth = context.Depth,
			.Anchor = position,
		});
		return entity;
	}

	Entity World::SpawnCardStrike(AbilityId visual, Vec2 position, float facing, float delay, float radius, float push, uint8_t perks, bool visible, const AbilityContext& context)
	{
		const AbilityDef& ability = GetAbility(visual);
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, facing);
		if (visible)
		{
			const float base = ability.ImpactRadius > 0.0f ? ability.ImpactRadius : std::max(ability.Reach, 0.1f);
			m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Effect, .Owner = context.Owner, .Variant = uint8_t(visual), .Scale = ScaleByte(radius / base) });
		}
		const float share = std::abs(ability.Push) > 1e-3f ? std::abs(push) / std::abs(ability.Push) : context.PushScale;
		m_Entities.Add<PendingStrike>(entity, PendingStrike{
			.Remaining = delay,
			.Radius = radius,
			.Shape = StrikeShape::Circle,
			.Damage = int32_t(std::lround(float(ability.BrawlDamage) * share * context.DamageScale)),
			.Side = context.Side,
			.Owner = context.Owner,
			.Source = context.Source,
			.Damages = ability.Damages,
			.PvpScale = context.PvpScale,
			.Push = push,
			.Ability = uint8_t(visual),
			.Perks = perks,
			.Lead = visible ? delay - ability.ImpactDelay : 0.0f,
			.Runes = context.Runes & TriggerRunes,
			.Depth = context.Depth,
		});
		return entity;
	}

	void World::SpawnLinger(Vec2 position, float delay, float radius, int32_t damage, Element element, uint32_t owner, Entity source, Team side, uint32_t runes, uint8_t depth, float share)
	{
		const bool settled = IsShardfall() && m_Run.HasNode(owner, PathNode::Settled);
		const bool grows = IsShardfall() && m_Run.HasNode(owner, PathNode::Overgrowth);
		const uint32_t pulses = LingerPulses * (settled ? 2u : 1u);
		const int32_t pulse = std::max(1, int32_t(std::lround(float(damage) * share)));
		const auto spread = [&](uint32_t i) { return grows ? std::min(1.0f + PathOvergrowth * float(i), PathOvergrowthCap) : 1.0f; };
		for (uint32_t i = 0; i <= pulses; i++)
		{
			const Entity entity = m_Entities.Create();
			m_Entities.Add<Transform>(entity, position, 0.0f);
			m_Entities.Add<PendingStrike>(entity, PendingStrike{
				.Remaining = delay + LingerInterval * float(i),
				.Radius = radius * spread(i),
				.Shape = StrikeShape::Circle,
				.Length = i == 0 ? LingerInterval * float(pulses) + 0.25f : 0.0f,
				.Inner = i == 0 ? radius * spread(pulses) : 0.0f,
				.Damage = i == 0 ? 0 : pulse,
				.Side = side,
				.Owner = owner,
				.Source = source,
				.Damages = element,
				.Ability = uint8_t(AbilityId::RuneZone),
				.Perks = uint8_t(i == 0 ? PerkZone : 0),
				.Runes = runes & TriggerRunes,
				.Depth = depth,
			});
		}
	}

	void World::AfterRunDamage(Entity target, const DamageEvent& damage, int32_t dealt, bool killed)
	{
		if (IsShardfall())
			m_Run.AfterDealt(*this, target, damage.Attacker, damage.Ability, dealt, damage.Runes, damage.Depth, killed);
	}

	bool World::RunSocket(Entity player, uint32_t rune, uint32_t slot, uint32_t socket)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Socket(*this, controller->PlayerId, RuneId(rune), slot, socket);
	}

	bool World::RunUnsocket(Entity player, uint32_t rune)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Unsocket(*this, controller->PlayerId, RuneId(rune));
	}

	Entity World::SpawnAshling(const Ashling& ashling, Vec2 position, float facing, int32_t health, float size)
	{
		MarkTargetsMoved();
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, facing);
		m_Entities.Add<Collider>(entity, AshlingRadius);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Ashling, .Owner = ashling.Owner, .Tag = ashling.Index, .Variant = uint8_t(ashling.Mode), .Scale = ScaleByte(size), .Charge = 255 });
		m_Entities.Add<Health>(entity, health, health, ashling.Side);
		m_Entities.Add<Ashling>(entity, ashling);
		MotionHistory history;
		history.Positions.fill(position);
		history.FirstTick = m_Tick + 1;
		m_Entities.Add<MotionHistory>(entity, history);
		return entity;
	}

	Entity World::SpawnLoot(LootKind kind, Vec2 position)
	{
		const Entity entity = m_Entities.Create();
		m_Entities.Add<Transform>(entity, position, m_Random.Float() * 2.0f * Pi);
		m_Entities.Add<Replicated>(entity, Replicated{ .NetId = AllocateNetId(), .Kind = EntityKind::Loot, .Variant = uint8_t(kind) });
		m_Entities.Add<Loot>(entity, Loot{ .Kind = kind, .Lifetime = LootLifetime });
		return entity;
	}

	bool World::ApplyLoot(Entity player, const Loot& loot)
	{
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		Health* health = m_Entities.TryGet<Health>(player);
		if (!controller || !health || !controller->State.Alive)
			return false;
		switch (loot.Kind)
		{
		case LootKind::Health:
			if (health->Current >= health->Max)
				return false;
			health->Current = std::min(health->Max, health->Current + (IsPvp() ? std::max(HealthOrbHeal, health->Max / 4) : HealthOrbHeal));
			break;
		case LootKind::Mana:
			if (controller->State.Mana >= controller->Traits.MaxMana - 0.5f)
				return false;
			controller->State.Mana = std::min(controller->Traits.MaxMana, controller->State.Mana + ManaOrbRestore);
			break;
		case LootKind::Magnet:
		case LootKind::Bomb:
		case LootKind::Frost:
		case LootKind::Chest:
			if (const Transform* transform = m_Entities.TryGet<Transform>(player); !IsShardfall() || !transform || !m_Run.ApplyPickup(*this, controller->PlayerId, transform->Position, loot.Kind))
				return false;
			break;
		default:
			return false;
		}
		Emit({ WorldEventType::LootPicked, controller->PlayerId, uint8_t(loot.Kind) });
		return true;
	}

	bool World::IsNearStation(Entity player, StationKind kind) const
	{
		const Station* station = m_Level.FindStation(kind);
		const Transform* transform = m_Entities.TryGet<Transform>(player);
		return IsHub() && station && transform && Length(transform->Position - station->Position) <= station->Radius + StationSlack;
	}

	void World::WakePack(uint16_t pack)
	{
		if (pack == 0)
			return;
		m_Entities.Each<Enemy>([&](Entity, Enemy& enemy)
		{
			if (enemy.Pack == pack)
				enemy.Awake = true;
		});
	}

	void World::OnEnemyKilled(Entity entity, const Enemy& enemy, Vec2 position, uint32_t attacker)
	{
		const EnemyDef* def = FindEnemyDef(enemy.Type);
		if (def && def->Behavior == EnemyBehavior::Volatile && !(IsShardfall() && m_Run.IsCrumbling()))
		{
			AbilityContext context;
			context.Side = Team::Enemies;
			context.Origin = position;
			const Entity burst = SpawnPendingStrike(GetAbility(AbilityId::RubyBurst), position, ScaleDamage(GetAbility(AbilityId::RubyShard).Damage, enemy.DamageScale), context);
			if (Transform* transform = m_Entities.TryGet<Transform>(burst))
				transform->Facing = m_Random.Float() * 2.0f * Pi;
		}
		if (def && IsShardfall())
		{
			const Replicated* replicated = m_Entities.TryGet<Replicated>(entity);
			m_Run.OnKilled(*this, *def, entity, enemy, position, (uint64_t(replicated ? replicated->NetId : 0) << 20) ^ m_Tick, attacker);
		}
		if (def && IsTutorial())
			m_Tutorial.NoteSlain(*this);
	}

	bool World::ConsumeRevive(uint32_t playerId)
	{
		return !IsShardfall() && (!IsPvp() || m_Match.CanRespawn(playerId));
	}

	void World::RevivePlayer(Entity player, float healthFraction)
	{
		Transform* transform = m_Entities.TryGet<Transform>(player);
		PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		Health* health = m_Entities.TryGet<Health>(player);
		if (!transform || !controller || !health || controller->State.Alive)
			return;
		MarkTargetsMoved();
		const float mana = controller->State.Mana;
		controller->State = PlayerState{};
		controller->State.Mana = std::min(mana, controller->Traits.MaxMana);
		controller->State.Invulnerable = ReviveProtection;
		controller->RespawnTimer = 0.0f;
		controller->LastAttacker = NoPlayer;
		controller->KilledBy = NoPlayer;
		health->Max = controller->Traits.MaxHealth;
		health->Current = std::clamp(int32_t(std::lround(float(health->Max) * healthFraction)), 1, health->Max);
		transform->Position = FindFreeSpotNear(transform->Position, PlayerRadius);
		if (MotionHistory* history = m_Entities.TryGet<MotionHistory>(player))
		{
			history->Positions.fill(transform->Position);
			history->FirstTick = m_Tick + 1;
		}
	}

	bool World::RunPick(Entity player, uint32_t choice)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Pick(*this, controller->PlayerId, choice);
	}

	bool World::RunBuild(Entity player, const RunLoadout& loadout)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Build(*this, controller->PlayerId, loadout);
	}

	bool World::RunReroll(Entity player)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Reroll(*this, controller->PlayerId);
	}

	bool World::RunBanish(Entity player, uint32_t choice)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Banish(*this, controller->PlayerId, choice);
	}

	bool World::RunSkip(Entity player)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Skip(*this, controller->PlayerId);
	}

	bool World::RunPause(Entity player, bool paused)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.SetPaused(*this, controller->PlayerId, paused);
	}

	bool World::RunBuy(Entity player, uint32_t slot)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.Buy(*this, controller->PlayerId, slot);
	}

	bool World::RunSellBoon(Entity player, uint32_t boon)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && boon < BoonCount && m_Run.SellBoon(*this, controller->PlayerId, BoonId(boon));
	}

	bool World::RunSwapSpells(Entity player, uint32_t from, uint32_t to)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.SwapSpells(*this, controller->PlayerId, from, to);
	}

	bool World::RunShrine(Entity player, uint32_t choice)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.UseShrine(*this, controller->PlayerId, choice);
	}

	bool World::RunDoor(Entity player, uint32_t slot)
	{
		const PlayerController* controller = m_Entities.TryGet<PlayerController>(player);
		return controller && IsShardfall() && m_Run.VoteDoor(*this, controller->PlayerId, slot);
	}

	float World::CastScale(uint32_t playerId, float healthFraction, float manaBefore, float maxMana, bool overloaded, float weave) const
	{
		if (IsShardfall())
			return m_Run.CastScale(playerId, healthFraction, manaBefore, maxMana);
		return m_Match.CastDamageScale(playerId, healthFraction, manaBefore, maxMana, overloaded, weave);
	}

	uint32_t World::CountPlayers() const
	{
		uint32_t players = 0;
		const_cast<EntityRegistry&>(m_Entities).Each<PlayerController>([&](Entity, PlayerController&) { players++; });
		return players;
	}

	void World::DestroyEntity(Entity entity)
	{
		m_Entities.Destroy(entity);
		MarkTargetsMoved();
	}

	bool World::GetPastPosition(Entity entity, double tick, Vec2& position) const
	{
		const MotionHistory* history = m_Entities.TryGet<MotionHistory>(entity);
		if (!history)
		{
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			if (!transform)
				return false;
			position = transform->Position;
			return true;
		}
		if (tick < double(history->FirstTick) - 0.5)
			return false;
		const uint32_t oldest = std::max(history->FirstTick, m_Tick >= HistoryLength - 1 ? m_Tick - (HistoryLength - 1) : 0u);
		tick = std::clamp(tick, double(oldest), double(m_Tick));
		const uint32_t base = uint32_t(std::floor(tick));
		const Vec2 from = history->Positions[base % HistoryLength];
		const Vec2 to = base < m_Tick ? history->Positions[(base + 1) % HistoryLength] : from;
		position = Lerp(from, to, float(tick - double(base)));
		return true;
	}

	Vec2 World::FindSpawnPosition(uint32_t playerId) const
	{
		const Vec2 offsets[4] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f } };
		const Vec2 origin = IsTutorial() ? m_Tutorial.GetRespawn() : m_Level.PlayerSpawn;
		return FindFreeSpotNear(origin + offsets[playerId % 4], PlayerRadius);
	}

	Vec2 World::FindFreeSpotNear(Vec2 origin, float radius) const
	{
		std::optional<Vec2> fallback;
		for (int32_t ring = 0; ring <= SpotSearchRings; ring++)
			for (int32_t dy = -ring; dy <= ring; dy++)
				for (int32_t dx = -ring; dx <= ring; dx++)
				{
					if (std::max(std::abs(dx), std::abs(dy)) != ring)
						continue;
					const Vec2 candidate = origin + Vec2(float(dx), float(dy)) * SpotSearchStep;
					if (!IsFree(m_Level, candidate, radius + 0.02f))
						continue;
					if (CastSegment(m_Level, origin, candidate, Block::Movement) >= 1.0f)
						return candidate;
					if (!fallback)
						fallback = candidate;
				}
		return fallback ? *fallback : m_Level.PlayerSpawn;
	}

	Vec2 World::PlaceDrop(Vec2 origin, Vec2 desired) const
	{
		return IsFree(m_Level, desired, 0.2f) && CastSegment(m_Level, origin, desired, Block::Movement) >= 1.0f ? desired : origin;
	}

	std::optional<Vec2> World::FindEnemySpawn(float minDistance, float bodyRadius)
	{
		float totalArea = 0.0f;
		for (const Region& region : m_Level.Regions)
			if (region.EnemySpawns)
				totalArea += region.GetArea();
		if (totalArea <= 0.0f)
			return std::nullopt;

		const FlowField* fields[] = { &GetNavigation(bodyRadius), &m_Navigation };
		for (const FlowField* navigation : fields)
		{
			std::optional<Vec2> farthest;
			float farthestDistance = -1.0f;
			for (int32_t attempt = 0; attempt < 96; attempt++)
			{
				float pick = m_Random.Float() * totalArea;
				const Region* chosen = nullptr;
				for (const Region& region : m_Level.Regions)
				{
					if (!region.EnemySpawns)
						continue;
					chosen = &region;
					pick -= region.GetArea();
					if (pick <= 0.0f)
						break;
				}
				const Vec2 position = { chosen->Min.x + m_Random.Float() * (chosen->Max.x - chosen->Min.x), chosen->Min.y + m_Random.Float() * (chosen->Max.y - chosen->Min.y) };
				if (!IsFree(m_Level, position, bodyRadius + 0.05f))
					continue;
				const float distance = navigation->GetTravelDistance(position);
				if (!std::isfinite(distance))
					continue;
				if (distance >= minDistance)
					return position;
				if (distance > farthestDistance)
				{
					farthestDistance = distance;
					farthest = position;
				}
			}
			if (farthest || fields[0] == fields[1])
				return farthest;
		}
		return std::nullopt;
	}

	void World::UpdateNavigation(float dt)
	{
		m_NavigationTimer -= dt;
		m_WideNavigationTimer -= dt;
		const bool narrow = m_NavigationTimer <= 0.0f;
		const bool wide = m_WideNavigationTimer <= 0.0f;
		if (!narrow && !wide)
			return;
		if (IsPvp())
		{
			bool hunting = false;
			m_Entities.Each<Enemy>([&](Entity, Enemy& enemy) { hunting = hunting || enemy.Awake; });
			if (!hunting)
				return;
		}
		std::vector<Vec2> targets;
		m_Entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			if (controller.State.Alive)
				if (const Transform* transform = m_Entities.TryGet<Transform>(entity))
					targets.push_back(transform->Position);
		});
		if (narrow)
		{
			m_NavigationTimer = NavigationInterval;
			m_Navigation.Build(m_Level, m_NavGrid, NarrowBodyRadius, targets);
		}
		if (wide)
		{
			m_WideNavigationTimer = NavigationInterval * (IsShardfall() && narrow ? 1.5f : 1.0f);
			m_WideNavigation.Build(m_Level, m_NavGrid, WideBodyRadius, targets);
		}
	}

	void World::GetTargetBounds(Entity entity, Vec2 position, float radius, Vec2& low, Vec2& high) const
	{
		low = position;
		high = position;
		if (const MotionHistory* history = m_Entities.TryGet<MotionHistory>(entity))
			for (const Vec2 past : history->Positions)
			{
				low = { std::min(low.x, past.x), std::min(low.y, past.y) };
				high = { std::max(high.x, past.x), std::max(high.y, past.y) };
			}
		low -= Vec2(radius, radius);
		high += Vec2(radius, radius);
	}

	void World::GatherTargets(Vec2 low, Vec2 high, std::vector<Entity>& found)
	{
		if (m_TargetsMoved)
			RebuildTargets();
		m_TargetGrid.Gather(low, high, m_TargetFound);
		found.clear();
		for (const uint32_t entry : m_TargetFound)
			found.push_back(m_TargetEntities[entry]);
	}

	void World::RebuildTargets()
	{
		m_TargetsMoved = false;
		m_TargetEntities.clear();
		m_TargetGrid.Begin(m_Level.Map.GetWidth(), m_Level.Map.GetHeight());
		m_Entities.Each<Health>([&](Entity entity, Health&)
		{
			const Transform* transform = m_Entities.TryGet<Transform>(entity);
			const Collider* collider = m_Entities.TryGet<Collider>(entity);
			if (!transform || !collider)
				return;
			Vec2 low;
			Vec2 high;
			GetTargetBounds(entity, transform->Position, collider->Radius, low, high);
			m_TargetGrid.Add(low, high);
			m_TargetEntities.push_back(entity);
		});
		m_TargetGrid.Finish();
	}

	void World::RecordHistory()
	{
		m_Entities.Each<MotionHistory>([&](Entity entity, MotionHistory& history)
		{
			if (const Transform* transform = m_Entities.TryGet<Transform>(entity))
				history.Positions[m_Tick % HistoryLength] = transform->Position;
		});
	}

	void World::ChangeArena(MapKind map, uint32_t seed)
	{
		m_Settings.Map = map;
		m_Settings.Seed = seed;
		m_Level = BuildLevel(map, seed);
		m_NavGrid.Build(m_Level);
		m_Navigation = {};
		m_WideNavigation = {};
		m_NavigationTimer = 0.0f;
		m_WideNavigationTimer = 0.0f;
		m_Echoes.clear();
		m_Blooms.clear();
		m_Casts.clear();
		m_Chrono = {};
		m_Entities.Each<Replicated>([&](Entity entity, Replicated&)
		{
			if (!m_Entities.Has<PlayerController>(entity))
				QueueDestroy(entity);
		});
		FlushDestroyed();
		m_Entities.Each<PlayerController>([&](Entity entity, PlayerController& controller)
		{
			PlayerState& state = controller.State;
			state.DashDistance = 0.0f;
			state.Shade = 0.0f;
			state.ShadeGrace = 0.0f;
			state.Push = {};
			state.Fall = 0.0f;
			state.Airborne = false;
			if (Transform* transform = m_Entities.TryGet<Transform>(entity))
			{
				transform->Position = FindSpawnPosition(controller.PlayerId);
				state.Ledge = transform->Position;
				if (MotionHistory* history = m_Entities.TryGet<MotionHistory>(entity))
				{
					history->Positions.fill(transform->Position);
					history->FirstTick = m_Tick + 1;
				}
			}
		});
		MarkTargetsMoved();
		m_Run.OnArenaChanged(*this);
	}

	void World::FlushDestroyed()
	{
		for (Entity entity : m_Destroyed)
			m_Entities.Destroy(entity);
		if (!m_Destroyed.empty())
			MarkTargetsMoved();
		m_Destroyed.clear();
	}
}
