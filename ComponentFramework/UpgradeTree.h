#pragma once
#ifndef UPGRADETREE_H
#define UPGRADETREE_H

#include "Player.h"
#include <array>
#include <string>
#include <optional>
#include <cmath>

// Tracks individual upgrade levels, calculates scaling costs, validates
// prerequisites, and applies stat modifications upon purchase

class UpgradeTree
{
public:

	 // Identifiers for all available upgrades in the tree.
	 // COUNT is used to track the total number of upgrade types.
	enum class Upgrade : std::size_t {
		MAX_HP,
		SPEED,
		HP_REGEN,
		MAX_HEAT_CAPACITY,
		HEAT_RECOVERY,
		MAX_SHIELD,
		SHIELD_RECOVERY,
		COUNT
	};

	// Struct for each upgrade's data
	struct UpgradeNode {
		std::string name;
		int currentLevel;
		int maxLevel;
		int baseCost;
		float costMultiplier;
		std::optional<Upgrade> prerequisite = std::nullopt; // acts as a wrapper for prerequisites that might exist or not (currently not implemented)
	};

	UpgradeTree();

	// Read-only reference to specific upgrade node
	const UpgradeNode& getNode(Upgrade id) const { return nodes[toIndex(id)]; }

	// calculates the scaling upgrade costs
	int getCurrentCost(Upgrade id) const
	{
		const UpgradeNode& node = getNode(id);
		double scaledCost = node.baseCost * std::pow(node.costMultiplier, node.currentLevel);
		return static_cast<int>(std::round(scaledCost));
	}

	bool canUnlock(Upgrade id) const;

	bool purchaseUpgrade(Upgrade id, int& playerCurrency, Player& player);

	void upgradeStat(Upgrade id, Player& player);

	void grantFreeLevels(Upgrade id, int levels, Player& player);

private:

	static constexpr std::size_t kUpgradesCount = static_cast<std::size_t>(Upgrade::COUNT);

	static constexpr std::size_t toIndex(Upgrade id) noexcept
	{
		return static_cast<std::size_t>(id);
	}

	std::array<UpgradeNode, kUpgradesCount> nodes{};


};

















#endif