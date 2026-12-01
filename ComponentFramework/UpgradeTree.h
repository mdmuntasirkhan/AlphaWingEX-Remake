#pragma once
#ifndef UPGRADETREE_H
#define UPGRADETREE_H

#include <array>
#include <string>
#include <optional>

class UpgradeTree
{
public:
	enum class Upgrade : std::size_t {
		HEALTH,
		SPEED,
		REGENERATION,
		HEAT_RECOVERY,
		COUNT
	};

	struct UpgradeNode {
		std::string name;
		int currentLevel;
		int maxLevel;
		int baseCost;
		std::optional<Upgrade> prerequisite = std::nullopt;
	};

	

	const UpgradeNode& getNode(Upgrade id) const { return nodes[toIndex(id)]; }

	

private:

	static constexpr std::size_t kUpgradesCount = static_cast<std::size_t>(Upgrade::COUNT);

	static constexpr std::size_t toIndex(Upgrade id) noexcept
	{
		return static_cast<std::size_t>(id);
	}

	std::array<UpgradeNode, kUpgradesCount> nodes{};


};

















#endif