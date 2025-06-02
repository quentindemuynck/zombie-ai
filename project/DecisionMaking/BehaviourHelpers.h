
#include <map>

#include "IExamInterface.h"
#include "../inc/EliteAi/EliteData/EBlackboard.h"
#include "../project/ExplorationHelper.h"
#undef min

void InventoryRemoveItem(int slot, std::array<ItemInfo, 5>* pInventory)
{
	pInventory->at(slot) = ItemInfo{}; // Clear the item at the specified slot
}

void InventoryAddItem(const ItemInfo& item, int slot, std::array<ItemInfo, 5>* pInventory)
{
	if (slot >= 0 && slot < static_cast<int>(pInventory->size()))
	{
		pInventory->at(slot) = item; // Add the item to the specified slot
	}
}

bool ShouldPickUp(const ItemInfo& newItem, IExamInterface* pInterface, std::array<ItemInfo, 5>* pInventory)
{

	if (newItem.Type == eItemType::GARBAGE)
		return false;

	if (newItem.Type == eItemType::FOOD || newItem.Type == eItemType::MEDKIT)
		return true; // Always pick up food and medkits

	const UINT cap = pInterface->Inventory_GetCapacity();

	for (UINT i = 0; i < cap; ++i) {
		ItemInfo tmp = ItemInfo{};
		if (pInventory->at(i).ItemHash == tmp.ItemHash)
			return true;
	}

	std::vector<ItemInfo> sameType;
	sameType.reserve(cap);
	for (UINT i = 0; i < cap; ++i) {
		ItemInfo tmp = pInventory->at(i);
		if (tmp.Type == newItem.Type)
			sameType.push_back(tmp);
	}

	if (!sameType.empty()) {
		auto worstIt = std::min_element(
			sameType.begin(), sameType.end(),
			[](auto& a, auto& b) { return a.Value < b.Value; });
		return (newItem.Value >= worstIt->Value);
	}

	return true;
}


// Would be stupid to throw away items if they could still be used
void HandleDropOrUse(IExamInterface* pInterface, UINT slot, eItemType type, std::array<ItemInfo, 5>* ownInv)
{
	switch (type)
	{
	case eItemType::PISTOL:
	case eItemType::SHOTGUN:
		pInterface->Inventory_RemoveItem(slot);
		InventoryRemoveItem(slot, ownInv);
		break;

	case eItemType::MEDKIT:
	case eItemType::FOOD:
		pInterface->Inventory_UseItem(slot);
		pInterface->Inventory_RemoveItem(slot);
		InventoryRemoveItem(slot, ownInv);
		break;

	default:
		// garbage or any other
		pInterface->Inventory_RemoveItem(slot);
		InventoryRemoveItem(slot, ownInv);
		break;
	}
}

//Helper function to select which item in the inventory to consume
bool IsLessWaste(int candVal, int otherVal, int current, int maximum) {
	int useCand = std::min(candVal, maximum - current);
	int useOther = std::min(otherVal, maximum - current);
	int wasteCand = candVal - useCand;
	int wasteOther = otherVal - useOther;
	return wasteCand <= wasteOther;
}


// Also returns the slot of the lowest value
bool InventoryHasItem(UINT& slot, eItemType type, IExamInterface* pInterface, Elite::Blackboard* const pBlackboard)
{
	std::array<ItemInfo, 5>* pInventory{ nullptr };

	pBlackboard->GetData("Inventory", pInventory);
	assert(pInventory && "Inventory not set in blackboard");

	const UINT cap = pInterface->Inventory_GetCapacity();
	bool found = false;
	int lowestValue = INT_MAX;
	slot = -1; // Initialize slot to an invalid value
	for (UINT i = 0; i < cap; ++i)
	{
		ItemInfo tmp = pInventory->at(i);
			if (tmp.Type != type || tmp.ItemHash == 0) continue; // Skip if not the requested type

			found = true;
			if (tmp.Value < lowestValue)
			{
				slot = i; // Update the slot to the one with the lowest value
				lowestValue = tmp.Value; // Update the lowest value
			}
	}
	return found;
}

bool GetNodeAtPosition(const Elite::Vector2& pos, const std::vector<GridNode>* pGridNodes, GridNode& output, int& idx)
{
	int indx = 0;
	for (auto& node : *pGridNodes)
	{
	
		Elite::Vector2 half = node.size * 0.5f;
		if (pos.x >= node.center.x - half.x && pos.x <= node.center.x + half.x &&
			pos.y >= node.center.y - half.y && pos.y <= node.center.y + half.y)
		{
			output = node; // Found the node at the given position
			idx = indx; // Set the index of the found node
			return true;
		}
		++indx; // Increment index for the next node
	}
	idx = -1; // Set index to -1 if no node is found
	return false; // No node found at the given position
}

bool GetClosestUnvisitedNode(const Elite::Vector2& fromPos
	, const std::vector<GridNode>* pGridNodes
	, GridNode& output
	, int& targetIdx)
{
	std::unordered_map<uint64_t, int> coordToIndex;
	coordToIndex.reserve(pGridNodes->size());
	for (int i = 0; i < (int)pGridNodes->size(); ++i)
	{
		const auto& n = (*pGridNodes)[i];
		coordToIndex[EncodeCoords(n.row, n.column)] = i;
	}

	bool foundAny = false;
	int  bestBad = INT_MAX;
	float bestDist2 = FLT_MAX;
	GridNode bestNode;
	int bestIdx = -1;

	for (int i = 0; i < (int)pGridNodes->size(); ++i)
	{
		const auto& node = (*pGridNodes)[i];
		if (node.visited) continue;

		float dx = node.center.x - fromPos.x;
		float dy = node.center.y - fromPos.y;
		float d2 = dx * dx + dy * dy;

		int bad = CountBadNeighbors(node, *pGridNodes, coordToIndex);

		
		if (bad < bestBad || (bad == bestBad && d2 < bestDist2))
		{
			bestBad = bad;
			bestDist2 = d2;
			bestNode = node;
			bestIdx = i;
			foundAny = true;
		}
	}

	if (foundAny)
	{
		output = bestNode;
		targetIdx = bestIdx;
	}
	return foundAny;
}


bool SelectBestFitWeapon(
	UINT& invSlotOutput,
	const std::vector<std::pair<int, ItemInfo>>& usableItemsAtIdx,
	int numEnemiesInFov)
{
	// nothing to pick
	if (usableItemsAtIdx.empty())
		return false;

	// only one weapon in inventory → take it
	if (usableItemsAtIdx.size() == 1)
	{
		invSlotOutput = usableItemsAtIdx[0].first;
		return true;
	}

	// split into shotguns and pistols
	std::vector<std::pair<int, ItemInfo>> shotguns, pistols;
	shotguns.reserve(usableItemsAtIdx.size());
	pistols.reserve(usableItemsAtIdx.size());

	for (auto const& slotAndItem : usableItemsAtIdx)
	{
		const auto& item = slotAndItem.second;
		if (item.Type == eItemType::SHOTGUN) shotguns.push_back(slotAndItem);
		else if (item.Type == eItemType::PISTOL) pistols.push_back(slotAndItem);
	}

	// if only one type present, pick the one with lowest .Value
	auto pickLowestValue = [&](auto& list) {
		auto it = std::min_element(
			list.begin(), list.end(),
			[](auto const& a, auto const& b) {
				return a.second.Value < b.second.Value;
			});
		invSlotOutput = it->first;
		};

	if (shotguns.empty() || pistols.empty())
	{
		pickLowestValue(shotguns.empty() ? pistols : shotguns);
		return true;
	}

	// both types present: use shotgun if >1 enemy, else pistol
	if (numEnemiesInFov > 1)
		pickLowestValue(shotguns);
	else
		pickLowestValue(pistols);

	return true;
}

void ResetOldestLootedHouses(
	std::vector<std::pair<float, HouseInfo>>* pLootedHousesTimers,
	int amountToReset = 3)
{
	if (pLootedHousesTimers->empty())
		return;  // nothing to reset

	std::sort(
		pLootedHousesTimers->begin(),
		pLootedHousesTimers->end(),
		[](auto const& a, auto const& b) {
			return a.first > b.first;
		}
	);
	int count = std::min<int>(amountToReset, pLootedHousesTimers->size());

	for (int i = 0; i < count; ++i)
	{
		(*pLootedHousesTimers)[i].first = FLT_MAX;
	}
}

