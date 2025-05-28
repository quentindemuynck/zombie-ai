
#include <map>

#include "IExamInterface.h"
#include "../inc/EliteAi/EliteData/EBlackboard.h"
#include "../project/ExplorationHelper.h"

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

//Helper function to cerrectly pickup items
void SmartPickup(const ItemInfo& newItem, IExamInterface* pInterface, std::array<ItemInfo, 5>* ownInv)
{
	const UINT cap = pInterface->Inventory_GetCapacity();

	// If there is a free slot always take it (Why not)
	for (UINT i = 0; i < cap; ++i)
	{
		ItemInfo tmp = ItemInfo{};
		if (tmp.ItemHash == ownInv->at(i).ItemHash)  // slot i is empty
		{
			pInterface->Inventory_AddItem(i, newItem);
			ownInv->at(i) = newItem; // Add the item to the inventory
			std::cout << "Added item: " << newItem.ItemHash << " to slot: " << i << std::endl;
			return;
		}
	}

	//Inventory is full, we need to evict something
	struct SlotInfo { UINT slot; ItemInfo info; }; // Makes life easier for me ugh

	std::vector<SlotInfo> allSlots;
	allSlots.reserve(cap);

	for (UINT i = 0; i < cap; ++i)
	{
		ItemInfo tmp = ownInv->at(i);
		allSlots.push_back({ i, tmp });
	}

	// Look if there are items of the same type to replace
	std::vector<SlotInfo> sameType;
	for (auto& s : allSlots)
		if (s.info.Type == newItem.Type)
			sameType.push_back(s);

	if (!sameType.empty())
	{
		// lambda function to find the lowest value
		auto worstIt = std::min_element(
			sameType.begin(), sameType.end(),
			[](auto& a, auto& b) { return a.info.Value < b.info.Value; });

		UINT victimSlot = worstIt->slot;
		int  victimValue = worstIt->info.Value;
		eItemType victimType = worstIt->info.Type;

		//Is the new item better than the worst of the same type?
		if (newItem.Value >= victimValue)
		{
			HandleDropOrUse(pInterface, victimSlot, victimType, ownInv);
			pInterface->Inventory_AddItem(victimSlot, newItem);
			ownInv->at(victimSlot) = newItem; // Add the item to the inventory
		}
		return;
	}

	// Get rid of the most used item

	std::map<eItemType, std::vector<SlotInfo>> groups;
	for (auto& s : allSlots)
		groups[s.info.Type].push_back(s);

	//Lambda that goes over the most common inv item
	auto bigIt = std::max_element(
		groups.begin(), groups.end(),
		[](auto& a, auto& b) { return a.second.size() < b.second.size(); });

	auto& victims = bigIt->second;

	auto victimIt = std::min_element(
		victims.begin(), victims.end(),
		[](auto& a, auto& b) { return a.info.Value < b.info.Value; });

	UINT victimSlot = victimIt->slot;
	eItemType victimType = victimIt->info.Type;


	HandleDropOrUse(pInterface, victimSlot, victimType, ownInv);
	pInterface->Inventory_AddItem(victimSlot, newItem);
	ownInv->at(victimSlot) = newItem; // Add the item to the inventory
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

#include <limits>

bool GetClosestUnvisitedNode(const Elite::Vector2& fromPos, const std::vector<GridNode>* pGridNodes, GridNode& output, int& targetIdx)
{
	float bestDist2 = FLT_MAX;
	GridNode best;
	bool toReturn = false;
	targetIdx = -1; // Initialize target index to -1
	int idx = 0; // Initialize index for the closest node
	for (auto& node : *pGridNodes)
	{
		if (node.visited) continue;

		float dx = node.center.x - fromPos.x;
		float dy = node.center.y - fromPos.y;
		float d2 = dx * dx + dy * dy;

		if (d2 < bestDist2)
		{
			bestDist2 = d2;
			best = node;
			targetIdx = idx; // Update the target index to the closest unvisited node
			toReturn = true; // Found at least one unvisited node
		}
		++idx; // Increment index for the next node
	}
	output = best; // Set the output to the closest unvisited node found
	return toReturn; // nullptr if all nodes are visited
}

bool SelectBestFitWeapon(
	UINT& invSlotOutput,
	const std::vector<std::pair<int, ItemInfo>>& usableItemsAtIdx,
	int numEnemiesInFov)
{
	// nothing to pick
	if (usableItemsAtIdx.empty())
		return false;

	// only one weapon in inventory ? take it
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

