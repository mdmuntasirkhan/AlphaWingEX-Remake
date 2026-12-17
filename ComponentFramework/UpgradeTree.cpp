#include "UpgradeTree.h"

UpgradeTree::UpgradeTree()
{
    nodes[toIndex(Upgrade::MAX_HP)] = { "Max Health",  0, 10, 5, 1.2f, std::nullopt };
    nodes[toIndex(Upgrade::SPEED)] = { "Movement Speed",  0, 10, 5, 1.2f, std::nullopt };
    nodes[toIndex(Upgrade::HP_REGEN)] = { "Health Regeneration", 0, 10, 5, 1.2f, std::nullopt};
    nodes[toIndex(Upgrade::MAX_HEAT_CAPACITY)] = { "Max Heat Capacity", 0, 10, 5, 1.2f, std::nullopt };
    nodes[toIndex(Upgrade::HEAT_RECOVERY)] = { "Heat Recovery Rate", 0, 10, 5, 1.2f, std::nullopt};
    nodes[toIndex(Upgrade::MAX_SHIELD)] = { "Max Shield Duration", 0, 10, 5, 1.2f, std::nullopt };
    nodes[toIndex(Upgrade::SHIELD_RECOVERY)] = { "Shield Recovery Rate", 0, 10, 5, 1.2f, std::nullopt };
}

bool UpgradeTree::canUnlock(Upgrade id) const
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

bool UpgradeTree::purchaseUpgrade(Upgrade id, int& playerCurrency, Player& player)
{
    if (!canUnlock(id)) return false;

    UpgradeNode& node = nodes[toIndex(id)];

    int cost = getCurrentCost(id);

    if (playerCurrency < cost) return false;

    playerCurrency -= cost;
    node.currentLevel++;

    upgradeStat(id, player);

    return true;
}

void UpgradeTree::upgradeStat(Upgrade id, Player& player)
{
    if (id == Upgrade::MAX_HP)
    {
        player.SetMaxHealth(player.GetMaxHealth() + 50);
        player.SetHealth(player.GetHealth() + 50);
    }

    else if (id == Upgrade::SPEED)
    {
        player.SetThrustPower(player.GetThrustPower() * 1.05f);
    }

    else if (id == Upgrade::HP_REGEN)
    {
        player.SetHealthRegen(player.GetHealthRegen() + 0.005f);
    }

    else if (id == Upgrade::HEAT_RECOVERY)
    {
        player.SetHeatRecovery(player.GetHeatRecovery() + 0.05f);
    }

    else if (id == Upgrade::MAX_SHIELD)
    {
        player.SetMaxShield(player.GetMaxShield() * 1.1f);
    }

    else if (id == Upgrade::SHIELD_RECOVERY)
    {
        player.SetShieldRechargeMult(player.GetShieldRechargeMult() * 1.1f);
    }

    else if (id == Upgrade::MAX_HEAT_CAPACITY)
    {
        player.SetMaxHeat(player.GetMaxHeat() + 20);
    }
}

void UpgradeTree::grantFreeLevels(Upgrade id, int levels, Player& player)
{
    UpgradeNode& node = nodes[toIndex(id)];
    for (int i = 0; i < levels && node.currentLevel < node.maxLevel; ++i)
    {
        node.currentLevel++;
        upgradeStat(id, player);
    }
}