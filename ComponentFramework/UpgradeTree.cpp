#include "UpgradeTree.h"

UpgradeTree::UpgradeTree()
{
    nodes[toIndex(Upgrade::MAX_HP)] = { "Max Health",  0, 5, 5, std::nullopt };
    nodes[toIndex(Upgrade::SPEED)] = { "Movement Speed",  0, 5, 5, std::nullopt };
    nodes[toIndex(Upgrade::HP_REGEN)] = { "Health Regeneration", 0, 5, 5, std::nullopt};
    nodes[toIndex(Upgrade::HEAT_RECOVERY)] = { "Heat Recovery Rate", 0, 5, 5, std::nullopt};
    nodes[toIndex(Upgrade::COUNT)] = { "Counting Sentry", 0, 0, 0, std::nullopt };
}

bool UpgradeTree::canUnlock(Upgrade id) // unused at the moment
{
    const UpgradeNode& node = getNode(id);

    if (node.currentLevel >= node.maxLevel) return false;

    if (node.prerequisite.has_value())
    {
        const UpgradeNode& parent = getNode(node.prerequisite.value());

        if (parent.currentLevel == 0) return false;
    }

    return true;
}

bool UpgradeTree::purchaseUpgrade(Upgrade id, int& playerGold)
{
    if (!canUnlock(id)) return false;

    UpgradeNode& node = nodes[toIndex(id)];

    if (playerGold < node.baseCost) return false;

    playerGold -= node.baseCost;
    node.currentLevel++;

    return true;
}