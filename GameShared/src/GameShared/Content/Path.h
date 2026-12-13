#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iterator>

namespace Game
{
	enum class PathNode : uint8_t
	{
		StormFront,
		Recoil,
		Gemcutter,
		EmberWake,
		Overcharge,
		EndlessEcho,
		Kindled,
		VolatileDead,
		Demolitionist,
		ScorchedEarth,
		BlastRadius,
		PyreLord,
		Bedrock,
		Overgrowth,
		Quarry,
		HeavyHand,
		Settled,
		Rooted,
		CloseQuarters,
		Riposte,
		QuickStudy,
		Flow,
		KnifesEdge,
		GlassEdge,
		SecondLook,
		Haggler,
		Collector,
		CleanHands,
		Gambler,
		OpenHand,
		Count,
	};

	enum class PathKind : uint8_t
	{
		Bias,
		Rule,
		Pact,
		Keystone,
	};

	inline constexpr const char* PathKindNames[] = { "Bias", "Rule", "Pact", "Keystone" };

	struct PathBranchDef
	{
		const char* Name;
		const char* Engines;
	};

	struct PathNodeDef
	{
		PathNode Id;
		PathKind Kind;
		const char* Name;
		const char* Text;
	};

	using PathMask = uint32_t;

	inline constexpr uint32_t PathBranches = 5;
	inline constexpr uint32_t PathDepth = 6;
	inline constexpr uint32_t PathCrossDepth = 2;
	inline constexpr uint32_t PathRingDepth = 4;
	inline constexpr uint32_t PathHold = 10;
	inline constexpr uint32_t PathPresets = 3;

	inline constexpr PathBranchDef PathBranchDefs[] = {
		{ "Tempest", "Barrage and Echo" },
		{ "Cinder", "Detonation and Brood" },
		{ "Stone", "Terrain and Charge" },
		{ "Edge", "Blade and movement" },
		{ "Fate", "Offers and economy" },
	};
	static_assert(std::size(PathBranchDefs) == PathBranches);

	inline constexpr PathNodeDef PathNodes[] = {
		{ PathNode::StormFront, PathKind::Bias, "Storm Front", "Volley and Spellslinger boons are offered twice as often. Every 4th projectile spell you cast fires one more shot at 60% strength." },
		{ PathNode::Recoil, PathKind::Rule, "Recoil", "Dodging fires 3 of your basic bolts at 80% strength at the nearest enemies, at most once every 2 seconds." },
		{ PathNode::Gemcutter, PathKind::Bias, "Gemcutter", "Rune offers come twice as often, with trigger gems three times as likely among them. Gem spells deal 10% more damage." },
		{ PathNode::EmberWake, PathKind::Rule, "Ember Wake", "When a projectile kills an enemy, one of your basic bolts at 80% strength fires from the body at the nearest enemy." },
		{ PathNode::Overcharge, PathKind::Pact, "Overcharge", "Trigger gems recharge 50% faster and their spells deal 10% more damage, but you can't socket modifier runes." },
		{ PathNode::EndlessEcho, PathKind::Keystone, "Endless Echo", "Spells cast by your gems are cast again at 40% strength. They can set off your gems 2 more times, and Cascade chains 2 more times." },
		{ PathNode::Kindled, PathKind::Bias, "Kindled", "Pyromancer boons and fire spells are offered twice as often, and your fire spells deal 15% more damage." },
		{ PathNode::VolatileDead, PathKind::Rule, "Volatile Dead", "Enemies you kill explode, hitting everything nearby for 15% of their health." },
		{ PathNode::Demolitionist, PathKind::Bias, "Demolitionist", "Ground spells are offered twice as often, and Linger, Enlarge, Encore, Starfall and Combustion three times as often. Ground spells cover 15% more ground." },
		{ PathNode::ScorchedEarth, PathKind::Rule, "Scorched Earth", "Comet and Purple Fireball leave burning ground for 2 seconds that hits for 10% of the spell every half second." },
		{ PathNode::BlastRadius, PathKind::Pact, "Blast Radius", "Your explosions deal 40% more damage, but standing in one costs you 4 health, at most twice a second. They never take your last point." },
		{ PathNode::PyreLord, PathKind::Keystone, "Pyre Lord", "You have no mana. Your basic spell is free, other spells cost 1 health for every 4 mana and deal 20% more damage. The damage you deal heals you, up to 2.5 health a second. Mana boons give health instead." },
		{ PathNode::Bedrock, PathKind::Bias, "Bedrock", "Ice Spear, Purple Fireball, Earth Spike, Frost Nova and Void Gaze deal 15% more damage. They and their ranks are offered twice as often." },
		{ PathNode::Overgrowth, PathKind::Rule, "Overgrowth", "Your Linger zones grow 25% wider with every pulse." },
		{ PathNode::Quarry, PathKind::Bias, "Quarry", "You start the run with a spell rank to pick. Spell ranks are offered twice as often, and area runes (Linger, Enlarge, Encore, Starfall, Multicast) three times as often." },
		{ PathNode::HeavyHand, PathKind::Rule, "Heavy Hand", "Charged spells, ground spells and Dark Orb deal 15% more damage and fill enemy stagger bars twice as fast." },
		{ PathNode::Settled, PathKind::Pact, "Settled", "Your area spells are 25% bigger and deal 10% more damage, and your Linger zones last twice as long, but you can't socket trigger gems." },
		{ PathNode::Rooted, PathKind::Keystone, "Rooted", "Stand still for half a second to take root: you take 50% less damage and everything you cast deals 40% more. It lasts until 1.5 seconds after you move." },
		{ PathNode::CloseQuarters, PathKind::Bias, "Close Quarters", "Crystal Sword, Obsidian Blades, Frost Nova and Arc Lightning deal 15% more damage. They, Warp and Arcanist boons are offered twice as often." },
		{ PathNode::Riposte, PathKind::Rule, "Riposte", "Every dodge resets the cooldowns of all your spells." },
		{ PathNode::QuickStudy, PathKind::Bias, "Quick Study", "Your spells cast and recharge 10% faster. Quick Hands, Efficiency, Mana Leech and the Quickcast rune are offered three times as often." },
		{ PathNode::Flow, PathKind::Rule, "Flow", "The first spell you cast within 2 seconds of a dodge costs no mana and deals 20% more damage, at most once every 3 seconds." },
		{ PathNode::KnifesEdge, PathKind::Pact, "Knife's Edge", "Your dodge recharges twice as fast, but you take 25% more damage." },
		{ PathNode::GlassEdge, PathKind::Keystone, "Glass Edge", "You deal 50% more damage, but every enemy hit takes a quarter of your health, whatever its size. Clearing a room gives a quarter back." },
		{ PathNode::SecondLook, PathKind::Bias, "Second Look", "Two more rerolls and one more banish every run." },
		{ PathNode::Haggler, PathKind::Rule, "Haggler", "Shop prices are 30% lower, and selling a boon refunds its full price." },
		{ PathNode::Collector, PathKind::Bias, "Collector", "Boons you already hold are offered three times as often. You deal 4% more damage for every boon you hold at two stacks or more." },
		{ PathNode::CleanHands, PathKind::Rule, "Clean Hands", "Clearing a room without taking damage makes your next offer one rarity higher." },
		{ PathNode::Gambler, PathKind::Pact, "Gambler", "You have 25 less max health, but your first two boon rewards or Insight cards are legendary boons." },
		{ PathNode::OpenHand, PathKind::Keystone, "Open Hand", "Every other reward gives you a second pick, but enemies have 20% more health. In a party, the extra health is shared between players." },
	};
	static_assert(std::size(PathNodes) == size_t(PathNode::Count));
	static_assert(size_t(PathNode::Count) == PathBranches * PathDepth);

	inline constexpr PathMask AllPathNodes = (PathMask(1) << uint32_t(PathNode::Count)) - 1;
	inline constexpr uint32_t PathEmberShots = 3;
	inline constexpr float PathEmberShare = 0.8f;
	inline constexpr float PathEmberWakeReach = 9.0f;
	inline constexpr float PathRecoilReach = 12.0f;
	inline constexpr float PathRecoilCooldown = 2.0f;
	inline constexpr uint32_t PathStormEvery = 4;
	inline constexpr float PathStormShare = 0.6f;
	inline constexpr float PathStormDelay = 0.08f;
	inline constexpr float PathGemDamage = 1.1f;
	inline constexpr float PathOverchargeRecharge = 1.0f / 1.5f;
	inline constexpr float PathOverchargeDamage = 1.1f;
	inline constexpr uint8_t PathEchoDepth = 2;
	inline constexpr float PathEchoShare = 0.4f;
	inline constexpr float PathEchoDelay = 0.25f;
	inline constexpr float PathVolatileShare = 0.15f;
	inline constexpr int32_t PathVolatileFloor = 6;
	inline constexpr float PathScorchShare = 0.1f;
	inline constexpr float PathBlastDamage = 1.4f;
	inline constexpr int32_t PathBlastSelf = 4;
	inline constexpr float PathBlastSpacing = 0.5f;
	inline constexpr float PathPyreBlood = 0.25f;
	inline constexpr float PathPyreDamage = 1.2f;
	inline constexpr float PathPyreShare = 1.0f / 40.0f;
	inline constexpr float PathPyreRate = 2.5f;
	inline constexpr float PathPyreLeechRate = 0.5f;
	inline constexpr float PathPyreBank = 3.0f;
	inline constexpr int32_t PathPyreWell = 20;
	inline constexpr float PathOvergrowth = 0.25f;
	inline constexpr float PathOvergrowthCap = 2.0f;
	inline constexpr float PathHeavyPoise = 2.0f;
	inline constexpr float PathSettledBlast = 1.1f;
	inline constexpr float PathSettledArea = 1.25f;
	inline constexpr float PathRootedDelay = 0.5f;
	inline constexpr float PathRootedHold = 1.5f;
	inline constexpr float PathRootedTaken = 0.5f;
	inline constexpr float PathRootedDealt = 1.4f;
	inline constexpr float PathRootedDrift = 0.08f;
	inline constexpr float PathFlowSeconds = 2.0f;
	inline constexpr float PathFlowDamage = 1.2f;
	inline constexpr float PathFlowCooldown = 3.0f;
	inline constexpr float PathKnifeTaken = 1.25f;
	inline constexpr float PathGlassShare = 0.25f;
	inline constexpr float PathGlassDealt = 1.5f;
	inline constexpr float PathHagglerPrice = 0.7f;
	inline constexpr uint8_t PathGambles = 2;
	inline constexpr int32_t PathGambleHealth = 25;
	inline constexpr float PathOpenHealth = 0.2f;
	inline constexpr float PathBias = 2.0f;
	inline constexpr float PathBiasDamage = 0.15f;
	inline constexpr float PathBiasArea = 1.15f;
	inline constexpr float PathStudyHaste = 0.9f;
	inline constexpr float PathCollectorDamage = 0.04f;
	inline constexpr uint8_t PathLookRerolls = 2;
	inline constexpr float PathStrongBias = 3.0f;

	inline constexpr const PathNodeDef& GetPathNode(PathNode id)
	{
		return PathNodes[size_t(id) < std::size(PathNodes) ? size_t(id) : 0];
	}

	inline constexpr PathMask PathBit(PathNode id)
	{
		return id < PathNode::Count ? PathMask(1) << uint32_t(id) : 0;
	}

	inline constexpr bool HasPath(PathMask mask, PathNode id)
	{
		return (mask & PathBit(id)) != 0;
	}

	inline constexpr uint32_t PathBranchOf(PathNode id)
	{
		return uint32_t(id) / PathDepth;
	}

	inline constexpr uint32_t PathDepthOf(PathNode id)
	{
		return uint32_t(id) % PathDepth;
	}

	inline constexpr PathNode PathAt(uint32_t branch, uint32_t depth)
	{
		return PathNode((branch % PathBranches) * PathDepth + depth);
	}

	inline constexpr PathMask PathNeighbours(PathNode id)
	{
		const uint32_t branch = PathBranchOf(id);
		const uint32_t depth = PathDepthOf(id);
		PathMask near = 0;
		if (depth > 0)
			near |= PathBit(PathAt(branch, depth - 1));
		if (depth + 1 < PathDepth)
			near |= PathBit(PathAt(branch, depth + 1));
		if (depth == PathCrossDepth || depth == PathCrossDepth + 1)
		{
			const uint32_t other = depth == PathCrossDepth ? PathCrossDepth + 1 : PathCrossDepth;
			near |= PathBit(PathAt(branch + 1, other)) | PathBit(PathAt(branch + PathBranches - 1, other));
		}
		if (depth == PathRingDepth)
			near |= PathBit(PathAt(branch + 1, depth)) | PathBit(PathAt(branch + PathBranches - 1, depth));
		return near;
	}

	inline constexpr bool PathRooted(PathNode id)
	{
		return PathDepthOf(id) == 0;
	}

	inline constexpr bool PathConnected(PathMask mask)
	{
		mask &= AllPathNodes;
		PathMask reached = 0;
		for (uint32_t branch = 0; branch < PathBranches; branch++)
			reached |= mask & PathBit(PathAt(branch, 0));
		for (bool grew = true; grew;)
		{
			grew = false;
			for (uint32_t i = 0; i < uint32_t(PathNode::Count); i++)
			{
				const PathNode node = PathNode(i);
				if (HasPath(mask, node) && !HasPath(reached, node) && (PathNeighbours(node) & reached) != 0)
				{
					reached |= PathBit(node);
					grew = true;
				}
			}
		}
		return reached == mask;
	}

	inline constexpr bool PathValid(PathMask mask, uint32_t points = PathHold)
	{
		return (mask & ~AllPathNodes) == 0 && uint32_t(std::popcount(mask)) <= std::min(points, PathHold) && PathConnected(mask);
	}

	inline constexpr bool PathCanTake(PathMask mask, PathNode id, uint32_t points)
	{
		return !HasPath(mask, id) && id < PathNode::Count && uint32_t(std::popcount(mask)) < std::min(points, PathHold) && (PathRooted(id) || (PathNeighbours(id) & mask) != 0);
	}

	inline constexpr bool PathCanDrop(PathMask mask, PathNode id)
	{
		return HasPath(mask, id) && PathConnected(mask & ~PathBit(id));
	}

	inline constexpr PathMask SanitizePath(PathMask mask)
	{
		return PathValid(mask) ? mask : 0;
	}

	inline constexpr uint32_t PathPoints(uint32_t)
	{
		return PathHold;
	}
}
