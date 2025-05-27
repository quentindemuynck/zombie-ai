/*=============================================================================*/
// Copyright 2020-2021 Elite Engine
/*=============================================================================*/
// Behaviors.h: Implementation of certain reusable behaviors for the BT version of the Agario Game
/*=============================================================================*/
#ifndef ELITE_APPLICATION_BEHAVIOR_TREE_BEHAVIORS
#define ELITE_APPLICATION_BEHAVIOR_TREE_BEHAVIORS

//-----------------------------------------------------------------
// Includes & Forward Declarations
//-----------------------------------------------------------------


#include <map>

#include "IExamInterface.h"
#include "../inc/EliteMath/EMath.h"
#include "EBehaviorTree.h"
#include "../project/SteeringBehaviors/Steering/SteeringBehaviors.h"

//-----------------------------------------------------------------
// Behaviors
//-----------------------------------------------------------------
// BT TODO:

bool ShouldPickUp(const ItemInfo& newItem, IExamInterface* pInterface)
{

	if (newItem.Type == eItemType::GARBAGE)
		return false;

	const UINT cap = pInterface->Inventory_GetCapacity();

	for (UINT i = 0; i < cap; ++i) {
		ItemInfo tmp;
		if (!pInterface->Inventory_GetItem(i, tmp))
			return true;
	}

	std::vector<ItemInfo> sameType;
	sameType.reserve(cap);
	for (UINT i = 0; i < cap; ++i) {
		ItemInfo tmp;
		pInterface->Inventory_GetItem(i, tmp);
		if (tmp.Type == newItem.Type)
			sameType.push_back(tmp);
	}

	if (!sameType.empty()) {
		auto worstIt = std::min_element(
			sameType.begin(), sameType.end(),
			[](auto& a, auto& b) { return a.Value < b.Value; });
		return (newItem.Value > worstIt->Value);
	}

	return true;
}


// Would be stupid to throw away items if they could still be used
void HandleDropOrUse(IExamInterface* pInterface, UINT slot, eItemType type)
{
	switch (type)
	{
	case eItemType::PISTOL:
	case eItemType::SHOTGUN:
		pInterface->Inventory_RemoveItem(slot);
		break;

	case eItemType::MEDKIT:
	case eItemType::FOOD:
		pInterface->Inventory_UseItem(slot);
		break;

	default:
		// garbage or any other
		pInterface->Inventory_RemoveItem(slot);
		break;
	}
}

//Helper function to cerrectly pickup items
void SmartPickup(const ItemInfo& newItem, IExamInterface* pInterface)
{
	const UINT cap = pInterface->Inventory_GetCapacity();

	// If there is a free slot always take it (Why not)
	for (UINT i = 0; i < cap; ++i)
	{
		ItemInfo tmp;
		if (!pInterface->Inventory_GetItem(i, tmp))  // slot i is empty
		{
			pInterface->Inventory_AddItem(i, newItem);
			return;
		}
	}

	//Inventory is full, we need to evict something
	struct SlotInfo { UINT slot; ItemInfo info; }; // Makes life easier for me ugh

	std::vector<SlotInfo> allSlots;
	allSlots.reserve(cap);

	for (UINT i = 0; i < cap; ++i)
	{
		ItemInfo tmp;
		pInterface->Inventory_GetItem(i, tmp);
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
		if (newItem.Value > victimValue)
		{
			HandleDropOrUse(pInterface, victimSlot, victimType);
			pInterface->Inventory_AddItem(victimSlot, newItem);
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


	HandleDropOrUse(pInterface, victimSlot, victimType);
	pInterface->Inventory_AddItem(victimSlot, newItem);
}

namespace BT_Actions 
{
	Elite::BehaviorState UpdateFovData(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::vector<HouseInfo>* pFoundHouses{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("FoundHouses", pFoundHouses);

		assert(pInterface && "Interface not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");

		// Update the items in FOV
		FOVStats fovStats = pInterface->FOV_GetStats();
		if (fovStats.NumHouses > 0)
		{
			auto housesInFov = pInterface->GetHousesInFOV();
			for (const auto& houseInFov : housesInFov)
			{
				bool shouldAdd = true;
				for (const auto house : *pFoundHouses)
				{
					if (house.Center == houseInFov.Center)
					{
						shouldAdd = false; // House already exists in found houses
					}
				}
				if (shouldAdd)
				{
					pFoundHouses->push_back(houseInFov);
				}
			}
		}

		return Elite::BehaviorState::Success; 
	}

	Elite::BehaviorState Explore(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);

		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");

		//Only for the debug version
		for (auto item : pInterface->GetItemsInFOV())
		{
			ItemInfo iteminf;
			if (pInterface->GrabNearestItem(iteminf))
			{
				SmartPickup(iteminf, pInterface);
			}
		}


		Wander* pWander = new Wander();
		*pSteeringOutput = pWander->CalculateSteering(*pDeltaTime, pBlackboard);
		SAFE_DELETE(pWander);
		return Elite::BehaviorState::Success; // Always succes
	}

	static float timeScanning = 0.0f;
	Elite::BehaviorState ScanAround(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		float* pScanTimer{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("ScanTimer", pScanTimer);


		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pScanTimer && "ScanTimer not set in blackboard");


		timeScanning += *pDeltaTime;

		pSteeringOutput->AutoOrient = false;
		pSteeringOutput->AngularVelocity = pInterface->Agent_GetInfo().MaxAngularSpeed;

		if (timeScanning >= 2.f) // If scan time is over
		{
			timeScanning = 0.0f; // Reset scan timer
			*pScanTimer = 0.0f; // Reset scan timer in blackboard
			std::cout << "StopScanning..." << std::endl;
		}
		return Elite::BehaviorState::Success; // Always succes

	}

	// Find the nearest house in FOV and add it to the found houses list if not already present
	Elite::BehaviorState FindNearestHouse(Elite::Blackboard* const pBlackboard)
	{
		// Retrieve blackboard data
		IExamInterface* pInterface{ nullptr };
		std::vector<std::pair<float, HouseInfo>>* pLootedHousesTimers{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };
		std::vector<HouseInfo>* pFoundHouses{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("LootedHousesTimers", pLootedHousesTimers);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("FoundHouses", pFoundHouses);

		assert(pInterface && "Interface not set in blackboard");
		assert(pLootedHousesTimers && "LootedHousesTimers not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");

		const float timeUntilReloot{ 200.f };

		// If already have a target, no need to search
		if (pNearestHouse->Center != Elite::ZeroVector2)
			return Elite::BehaviorState::Success;

		// Get FOV stats to avoid expensive calls
		const auto stats = pInterface->FOV_GetStats();
		const bool fovEmpty = (stats.NumHouses == 0);

		// Check if all found houses are in timers and still cooling down (vacuously true if none)
		bool allFoundInTimersAndCooldown = true;
		for (const auto& found : *pFoundHouses)
		{
			auto it = std::find_if(
				pLootedHousesTimers->begin(),
				pLootedHousesTimers->end(),
				[&found](const std::pair<float, HouseInfo>& entry) { return entry.second.Center == found.Center; }
			);
			if (it == pLootedHousesTimers->end() || it->first >= timeUntilReloot)
			{
				allFoundInTimersAndCooldown = false;
				break;
			}
		}

		// Check if all timers are still on cooldown (vacuously false if none)
		bool allTimersOnCooldown = !pLootedHousesTimers->empty();
		for (const auto& entry : *pLootedHousesTimers)
		{
			if (entry.first >= timeUntilReloot)
			{
				allTimersOnCooldown = false;
				break;
			}
		}

		// Initial failure if no FOV houses AND all found are in timers & cooling AND all timers on cooldown
		if (fovEmpty && allFoundInTimersAndCooldown && allTimersOnCooldown)
			return Elite::BehaviorState::Failure;

		// Only fetch FOV houses if there are any
		std::vector<HouseInfo> housesInFOV;
		if (!fovEmpty)
			housesInFOV = pInterface->GetHousesInFOV();

		// Helper to check cooldown status
		auto isOnCooldown = [&](const HouseInfo& house)
			{
				auto it = std::find_if(
					pLootedHousesTimers->begin(),
					pLootedHousesTimers->end(),
					[&house](const std::pair<float, HouseInfo>& entry) { return entry.second.Center == house.Center; }
				);
				return it != pLootedHousesTimers->end() && it->first < timeUntilReloot;
			};

		// Build list of candidates: any FOV or found house not on cooldown (including those not in timers)
		std::vector<HouseInfo> candidates;
		for (const auto& house : housesInFOV)
		{
			if (!isOnCooldown(house))
				candidates.push_back(house);
		}
		for (const auto& house : *pFoundHouses)
		{
			if (!isOnCooldown(house))
				candidates.push_back(house);
		}

		// If still no candidates, failure
		if (candidates.empty())
			return Elite::BehaviorState::Failure;

		// Choose nearest candidate
		HouseInfo nearest{};
		float bestDistSq = FLT_MAX;
		const auto agentPos = pInterface->Agent_GetInfo().Position;
		for (const auto& house : candidates)
		{
			float distSq = Elite::DistanceSquared(agentPos, house.Center);
			if (distSq < bestDistSq)
			{
				bestDistSq = distSq;
				nearest = house;
			}
		}

		// Update blackboard
		pNearestHouse->Center = nearest.Center;
		pNearestHouse->Size = nearest.Size;
		std::cout << "Nearest house found at: " << nearest.Center.x << ", " << nearest.Center.y << std::endl;

		// Record discovery if new
		if (std::none_of(
			pFoundHouses->begin(),
			pFoundHouses->end(),
			[&nearest](const HouseInfo& h) { return h.Center == nearest.Center; })
			)
		{
			pFoundHouses->push_back(nearest);
		}

		return Elite::BehaviorState::Success;
	}


	static bool isRegenningStamina = false;
	Elite::BehaviorState MoveToNearestHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };
		bool* pIsLooting{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("IsLooting", pIsLooting);

		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pIsLooting && "IsLooting not set in blackboard");

		if (*pIsLooting)
		{
			return Elite::BehaviorState::Success; // Already looting, no need to move
		}
		if (pNearestHouse->Center == Elite::ZeroVector2)
		{
			return Elite::BehaviorState::Failure; // No nearest house found
		}

		if (Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, pNearestHouse->Center) < 1.f || *pIsLooting)
		{
			std::cout << "Reached nearest house at: " << pNearestHouse->Center.x << ", " << pNearestHouse->Center.y << std::endl;
			return Elite::BehaviorState::Success; // Already at the nearest house
		}


		// go to house center
		Seek seek;
		seek.SetTarget(pInterface->NavMesh_GetClosestPathPoint(pNearestHouse->Center));
		*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);

		// Run to the house will recover stamina once inside
		if (pInterface->Agent_GetInfo().Stamina >= 4.f && !isRegenningStamina)
		{
			pSteeringOutput->RunMode = true;
			pSteeringOutput->LinearVelocity.Normalize();
			pSteeringOutput->LinearVelocity *= pInterface->Agent_GetInfo().MaxLinearSpeed;
		}
		else if (pInterface->Agent_GetInfo().Stamina >= 10.0f)
		{
			isRegenningStamina = false; // Reset regen state when stamina is full
		}
		else
		{
			isRegenningStamina = true;
		}

		return Elite::BehaviorState::Running; 
	}


	static std::queue<Elite::Vector2> GenerateSearchWaypoints(const HouseInfo& house, float spacing = 12.f)
	{
		std::queue<Elite::Vector2> waypoints;
		const Elite::Vector2& c = house.Center;
		float halfX = house.Size.x * 0.5f;
		float halfY = house.Size.y * 0.5f;

		float minX = c.x - halfX + spacing * 0.5f;
		float maxX = c.x + halfX - spacing * 0.5f;
		float minY = c.y - halfY + spacing * 0.5f;
		float maxY = c.y + halfY - spacing * 0.5f;

		bool narrowX = (house.Size.x <= spacing);
		bool narrowY = (house.Size.y <= spacing);

		std::vector<float> xs;
		if (narrowX)
			xs.push_back(c.x);
		else
			for (float x = minX; x <= maxX; x += spacing)
				xs.push_back(x);

		std::vector<float> ys;
		if (narrowY)
			ys.push_back(c.y);
		else
			for (float y = minY; y <= maxY; y += spacing)
				ys.push_back(y);

		for (size_t ix = 0; ix < xs.size(); ++ix)
		{
			bool reverse = (ix % 2) == 1;
			if (!reverse)
			{
				for (float y : ys)
					waypoints.push({ xs[ix], y });
			}
			else
			{
				for (auto it = ys.rbegin(); it != ys.rend(); ++it)
					waypoints.push({ xs[ix], *it });
			}
		}

		return waypoints;
	}




	

	Elite::BehaviorState SearchHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };
		bool* pIsLooting{ nullptr };
		std::queue<Elite::Vector2>* pSearchPoints{ nullptr };
		std::vector<ItemInfo>* itemsInHouse;
		std::vector<std::pair<float, HouseInfo>>* pLootedHousesTimers{ nullptr };

		pBlackboard->GetData("LootedHousesTimers", pLootedHousesTimers);
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("IsLooting", pIsLooting);
		pBlackboard->GetData("SearchWaypoints", pSearchPoints);
		pBlackboard->GetData("ItemsInFoundHouse", itemsInHouse);

		
		assert(pLootedHousesTimers && "LootedHousesTimers not set in blackboard");
		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pIsLooting && "IsLooting not set in blackboard");
		assert(pSearchPoints && "SearchWaypoints not set in blackboard");

		float fovAngle = pInterface->Agent_GetInfo().FOV_Angle;
		float fovRange = pInterface->Agent_GetInfo().FOV_Range;

		// Initialize search points when first entering house
		if (pSearchPoints->empty() && !*pIsLooting)
		{
			*pSearchPoints = GenerateSearchWaypoints(*pNearestHouse);
		}

		*pIsLooting = true; // Set looting state to true

		auto items = pInterface->GetItemsInFOV();

		for (const auto item : items)
		{
			// quick lambda to check if its already in the list
			bool alreadyInHouse = std::any_of(
				itemsInHouse->begin(),
				itemsInHouse->end(),
				[&](const ItemInfo& inHouse) 
				{
					return inHouse.Location.x == item.Location.x
						&& inHouse.Location.y == item.Location.y;
				}
			);

			//Add items
			if (!alreadyInHouse)
			{
				itemsInHouse->push_back(item); // Add item to the items in house vector
				std::cout << "Found item: " << static_cast<int>(item.Type) << " at: " << item.Location.x << ", " << item.Location.y << std::endl;
			}
		}

		if (!itemsInHouse->empty())
		{
			float bestDist = FLT_MAX;
			ItemInfo bestItem = itemsInHouse->at(0);

			for (const auto& item : *itemsInHouse)
			{
				float d = Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, item.Location);
				if (d < bestDist)
				{
					bestDist = d;
					bestItem = item;
				}
			}

			if (bestDist < pInterface->Agent_GetInfo().GrabRange)
			{
				ItemInfo grabbedItem;
				if (!ShouldPickUp(bestItem, pInterface))
				{
					std::cout << "Item not worth picking up: " << static_cast<int>(bestItem.Type) << " at: " << bestItem.Location.x << ", " << bestItem.Location.y << std::endl;
					pInterface->DestroyItem(bestItem);
				}
				else if (pInterface->GrabNearestItem(grabbedItem))
				{
					std::cout << "Grabbed item: " << static_cast<int>(bestItem.Type) << " at: " << bestItem.Location.x << ", " << bestItem.Location.y << std::endl;
					SmartPickup(grabbedItem, pInterface); // Smart pickup function to handle item management
				}

				itemsInHouse->erase(
					std::remove_if(itemsInHouse->begin(), itemsInHouse->end(),
						[&](const ItemInfo& inHouse)
						{
							return inHouse.Location.x == bestItem.Location.x
								&& inHouse.Location.y == bestItem.Location.y;
						}),
					itemsInHouse->end()
				); // Remove item from the items in house vector
			}
			else
			{
				Seek seek;
				TargetData target;
				target.Position = pInterface->NavMesh_GetClosestPathPoint(bestItem.Location);
				seek.SetTarget(target);
				*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
				return Elite::BehaviorState::Running; // Still searching for items
			}
		}

		while (!pSearchPoints->empty())
		{
			Elite::Vector2 target = pSearchPoints->front();
			float distSq = Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, target);
			if (distSq < 0.5f)
			{
				pSearchPoints->pop();
				continue;
			}
			// Seek to waypoint
			Seek seek;
			seek.SetTarget(pInterface->NavMesh_GetClosestPathPoint(target));
			*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
			// Run if enough stamina
			if (pInterface->Agent_GetInfo().Stamina >= 6.f && !isRegenningStamina)
			{
				pSteeringOutput->RunMode = true;
				pSteeringOutput->LinearVelocity.Normalize();
				pSteeringOutput->LinearVelocity *= pInterface->Agent_GetInfo().MaxLinearSpeed;
			}
			else if (pInterface->Agent_GetInfo().Stamina >= 10.f)
			{
				isRegenningStamina = false;
			}
			else
			{
				isRegenningStamina = true;
			}
			return Elite::BehaviorState::Running;
		}

		//Exit house if all points are cleared
		if (pInterface->Agent_GetInfo().IsInHouse)
		{
			// This is so I make sure that the states only get reset after we exit
			return Elite::BehaviorState::Success;
		}

		// Completed search: clear points, reset state, mark house done
		bool found = false;
		for (auto& lt : *pLootedHousesTimers)
		{
			if (lt.second.Center == pNearestHouse->Center)
			{
				lt.first = 0.0f;
				found = true;
				break;
			}
		}
		if (!found)
		{
			pLootedHousesTimers->push_back({ 0.0f, *pNearestHouse });
		}
		*pSearchPoints = std::queue<Elite::Vector2>();
		*pIsLooting = false;
		pNearestHouse->Center = Elite::ZeroVector2;
		std::cout << "Finished searching house." << std::endl;
		return Elite::BehaviorState::Success;
	}

	Elite::BehaviorState ExitHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };


		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("NearestHouse", pNearestHouse);


		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");

		if (pInterface->Agent_GetInfo().IsInHouse)
		{
			Seek seek;
			TargetData target;
			Elite::Vector2 targetPosition = pNearestHouse->Center;
			targetPosition.x += pNearestHouse->Size.x * 0.5f + 5;
			target.Position = pInterface->NavMesh_GetClosestPathPoint(targetPosition);
			seek.SetTarget(target);
			*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
			return Elite::BehaviorState::Running;
		}

		return Elite::BehaviorState::Success; // Always success, as we are exiting the house
	}
}


namespace BT_Conditions
{
	//bool IsTargetVisible(Elite::Blackboard* const pBlackboard)
	//{
	//	SmartAgent* pAgent{ nullptr };
	//	SteeringAgent* pPlayer{ nullptr };
	//	float detectionRadius;
	//
	//	pBlackboard->GetData("Agent", pAgent);
	//	pBlackboard->GetData("TargetAgent", pPlayer);
	//	pBlackboard->GetData("DetectionRadius", detectionRadius);
	//
	//	assert(pAgent && "Agent not set in blackboard");
	//	assert(pPlayer && "Player not set in blackboard");
	//	assert(!isnan(detectionRadius) && "Detection radius not set in blackboard");
	//
	//	const bool isInDetectionRadius = Elite::DistanceSquared(pAgent->GetPosition(), pPlayer->GetPosition()) 
	//									<= detectionRadius * detectionRadius;
	//	const bool isInLineOfSight = pAgent->HasLineOfSight(pPlayer->GetPosition());
	//
	//	return isInDetectionRadius && isInLineOfSight;
	//}

	bool IsHealthLow(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");

		return pInterface->Agent_GetInfo().Health <= 3.0f;
	}

	bool ScanTimerOver(Elite::Blackboard* const pBlackboard)
	{
		float* pScanTimer{ nullptr };
		pBlackboard->GetData("ScanTimer", pScanTimer);
		assert(pScanTimer && "ScanTimer not set in blackboard");
		const float scanTime = 5.0f; // 1 second
		if (*pScanTimer >= scanTime)
		{
			return true;
		}
		return false;
	}

}

#endif