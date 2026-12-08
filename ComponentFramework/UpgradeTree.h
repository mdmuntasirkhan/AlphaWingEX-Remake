#pragma once
#ifndef UPGRADETREE_H
#define UPGRADETREE_H

#include "Player.h"
#include <array>
#include <string>
#include <optional>
#include <cmath>

class UpgradeTree
{
public:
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

	struct UpgradeNode {
		std::string name;
		int currentLevel;
		int maxLevel;
		int baseCost;
		float costMultiplier;
		std::optional<Upgrade> prerequisite = std::nullopt;
	};

	UpgradeTree();

	const UpgradeNode& getNode(Upgrade id) const { return nodes[toIndex(id)]; }

	int getCurrentCost(Upgrade id) const
	{
		const UpgradeNode& node = getNode(id);
		double scaledCost = node.baseCost * std::pow(node.costMultiplier, node.currentLevel);
		return static_cast<int>(std::round(scaledCost));
	}

	bool canUnlock(Upgrade id);

	bool purchaseUpgrade(Upgrade id, int& playerCurrency, Player& player);

	void upgradeStat(Upgrade id, Player& player);


private:

	static constexpr std::size_t kUpgradesCount = static_cast<std::size_t>(Upgrade::COUNT);

	static constexpr std::size_t toIndex(Upgrade id) noexcept
	{
		return static_cast<std::size_t>(id);
	}

	std::array<UpgradeNode, kUpgradesCount+1> nodes{};


};

















#endif