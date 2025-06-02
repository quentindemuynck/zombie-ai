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
#include "../project/SteeringBehaviors/CombinedSteering/CombinedSteeringBehaviors.h"
#include "../project/DecisionMaking/BehaviourHelpers.h"
#undef max
#include <algorithm>  // for std::max
#include <cmath> 
#define NOMINMAX

//-----------------------------------------------------------------
// Behaviors
//-----------------------------------------------------------------
// BT TODO:



namespace BT_Actions 
{
	static bool isRegenningStamina = false;

	Elite::BehaviorState UpdateFovData(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::vector<HouseInfo>* pFoundHouses{ nullptr };
		std::vector<GridNode>* pGridNodes{ nullptr };
		Elite::Vector2* pGridSize{ nullptr };
		

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("FoundHouses", pFoundHouses);
		pBlackboard->GetData("GridNodes", pGridNodes);
		pBlackboard->GetData("GridSize", pGridSize);


		assert(pInterface && "Interface not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");
		assert(pGridNodes && "GridNodes not set in blackboard");
		assert(pGridSize && "GridSize not set in blackboard");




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

					GridNode houseCell;
					int       houseIdx = -1;
					if (GetNodeAtPosition(houseInFov.Center, pGridNodes, houseCell, houseIdx))
					{
						const int numCols = static_cast<int>(pGridSize->x);
						const int numRows = static_cast<int>(pGridSize->y);

						for (int dRow = -1; dRow <= 1; ++dRow)
						{
							for (int dCol = -1; dCol <= 1; ++dCol)
							{
								// skip self and diagonals: only allow |dRow| + |dCol| == 1
								if (abs(dRow) + abs(dCol) != 1)
									continue;

								int nRow = houseCell.row + dRow;
								int nCol = houseCell.column + dCol;

								if (nRow < 0 || nRow >= numRows ||
									nCol < 0 || nCol >= numCols)
									continue;

								int neighborIdx = nRow * numCols + nCol;
								(*pGridNodes)[neighborIdx].isNextToHouse = true;
							}
						}
					}
				}
			}
		}

		Elite::Vector2 pos = pInterface->Agent_GetInfo().Position;
		GridNode node;
		int idx = 0;
		if (GetNodeAtPosition(pos, pGridNodes, node, idx))
		{
			if (!pGridNodes->at(idx).visited) // If the node has not been visited
			{
				pGridNodes->at(idx).visited = true;
				std::cout << "Node at position (" << pos.x << ", " << pos.y << ") marked as visited." << std::endl;
			}
		}

		return Elite::BehaviorState::Success; 
	}

	Elite::BehaviorState CheckIfUnlootHouses(Elite::Blackboard* const pBlackboard)
	{
		int* pCurrentTarget{ nullptr };
		std::array<bool, 4>* pLootHouseMilestones{ nullptr };
		std::vector<std::pair<float, HouseInfo>>* pLootedHousesTimers;
		std::vector<GridNode>* pGridNodes{ nullptr };

		pBlackboard->GetData("CurrentTarget", pCurrentTarget);
		pBlackboard->GetData("LootHouseMilestones", pLootHouseMilestones);
		pBlackboard->GetData("LootedHousesTimers", pLootedHousesTimers);
		pBlackboard->GetData("GridNodes", pGridNodes);

		assert(pCurrentTarget && "CurrentTarget not set in blackboard");
		assert(pLootHouseMilestones && "LootHouseMilestones not set in blackboard");
		assert(pLootedHousesTimers && "LootedHousesTimers not set in blackboard");
		assert(pGridNodes && "GridNodes not set in blackboard");

		// After each milestone reset visited houses loot states
		std::array<int, 4>milesetones{
			7, 
			12, 
			16, 
			20  
		};


		for (int i = 0; i < pLootHouseMilestones->size() - 1; ++i)
		{
			if (pLootedHousesTimers->size() >= milesetones.at(i) && !pLootHouseMilestones->at(i) && pGridNodes->at(*pCurrentTarget).isNextToHouse)
			{
				pLootHouseMilestones->at(i) = true;
				ResetOldestLootedHouses(pLootedHousesTimers, milesetones.at(i) / 2);
				std::cout << "Milestone " << milesetones.at(i) << " reached. Resetting visited states." << std::endl;
			}
		}

		if (pLootedHousesTimers->size() >= milesetones.at(3))
		{
			pLootHouseMilestones->at(3) = true;
			ResetOldestLootedHouses(pLootedHousesTimers, 6);
		}
		//Always succeed
		return Elite::BehaviorState::Success;
	}

	Elite::BehaviorState Explore(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		std::array<ItemInfo, 5 > *pInventory{ nullptr };
		std::vector<GridNode>* pGridNodes{ nullptr };
		int* pCurrentTarget{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GridNodes", pGridNodes);
		pBlackboard->GetData("CurrentTarget", pCurrentTarget);


		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");
		assert(pGridNodes && "GridNodes not set in blackboard");
		assert(pCurrentTarget && "CurrentTarget not set in blackboard");

		const auto& agentPos = pInterface->Agent_GetInfo().Position;
		int     bestIdx = -1;
		float   bestDistSqr = FLT_MAX;
		bool alreadyChosen = false;
		//Prioritize nodes next to houses
		for (int i = 0; i < (int)pGridNodes->size(); ++i)
		{
			const auto& node = (*pGridNodes)[i];
			if (node.isNextToHouse && !node.visited)
			{
				float d2 = Elite::DistanceSquared(agentPos, node.center);
				if (d2 < bestDistSqr)
				{
					bestDistSqr = d2;
					bestIdx = i;
				}
			}
		}

		if ((*pGridNodes)[*pCurrentTarget].isNextToHouse && !(*pGridNodes)[*pCurrentTarget].visited)
		{
			bestIdx = *pCurrentTarget; // If the current target is next to a house, prioritize it
			alreadyChosen = true;
		}

		if (bestIdx != -1)
		{
			Seek seek;
			alreadyChosen = true; // We have a target to seek
			TargetData td;
			td.Position = pInterface->NavMesh_GetClosestPathPoint((*pGridNodes)[bestIdx].center);
			seek.SetTarget(td);
			*pCurrentTarget = bestIdx; // Update the current target to the best node found
			*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
		}

		Wander wander;
		if (!alreadyChosen)
			pSteeringOutput->LinearVelocity = wander.CalculateSteering(*pDeltaTime, pBlackboard).LinearVelocity;

		Elite::Vector2 pos = pInterface->Agent_GetInfo().Position;
		GridNode node;
		const float maxDistance = 30.f; // Maximum distance to search for unvisited nodes
		const float maxDistanceSquared = maxDistance * maxDistance;

		const float seekWeight = 0.7f; // Weight for the seek behavior
		const float wanderWeight = 0.3f; // Weight for the wander behavior

		float dstSquared = Elite::DistanceSquared(pGridNodes->at(*pCurrentTarget).center, pInterface->Agent_GetInfo().Position);
		int tagetIdx;
		if (!pGridNodes->at(*pCurrentTarget).visited && dstSquared < maxDistanceSquared && !alreadyChosen)
		{
			TargetData targetData;
			targetData.Position = pInterface->NavMesh_GetClosestPathPoint(pGridNodes->at(*pCurrentTarget).center); // Set the target position to the center of the node
			Seek seek;
			seek.SetTarget(targetData);

			WeightedBehavior* weightedSeek = new WeightedBehavior(&seek, seekWeight);
			WeightedBehavior* weightedWander = new WeightedBehavior(&wander, wanderWeight);
			BlendedSteering blendedSteering({ *weightedSeek, *weightedWander });
			*pSteeringOutput = blendedSteering.CalculateSteering(*pDeltaTime, pBlackboard);
		}
		else if (GetClosestUnvisitedNode(pos, pGridNodes, node, tagetIdx) && !alreadyChosen)
		{
			*pCurrentTarget = tagetIdx; // Update the current target to the closest unvisited node
			TargetData targetData;
			targetData.Position = pInterface->NavMesh_GetClosestPathPoint(node.center); // Set the target position to the center of the node
			Seek seek;
			seek.SetTarget(targetData);

			WeightedBehavior* weightedSeek = new WeightedBehavior(&seek, seekWeight);
			WeightedBehavior* weightedWander = new WeightedBehavior(&wander, wanderWeight);
			BlendedSteering blendedSteering({ *weightedSeek, *weightedWander });
			*pSteeringOutput = blendedSteering.CalculateSteering(*pDeltaTime ,pBlackboard);
		}

		if (pInterface->Agent_GetInfo().Stamina >= 2.f && !isRegenningStamina)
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

		const float timeUntilReloot{ 800.f };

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

	
	static std::queue<Elite::Vector2> GenerateSearchWaypoints(
		const HouseInfo& house,
		float spacing = 25.f,
		float wallThickness = 10.f)
	{
		std::queue<Elite::Vector2> waypoints;
		const auto& c = house.Center;
		const float halfX = house.Size.x * 0.5f;
		const float halfY = house.Size.y * 0.5f;

		// 1) inset by wall thickness
		const float innerHalfX = std::max(0.f, halfX - wallThickness);
		const float innerHalfY = std::max(0.f, halfY - wallThickness);
		const float innerW = innerHalfX * 2.f;
		const float innerH = innerHalfY * 2.f;

		// 2) how many points at exactly `spacing` apart?
		int cols = static_cast<int>(std::floor(innerW / spacing)) + 1;
		int rows = static_cast<int>(std::floor(innerH / spacing)) + 1;
		cols = std::max(1, cols);
		rows = std::max(1, rows);

		// 3) build the x/y arrays, centered on c
		std::vector<float> xs(cols), ys(rows);
		// if cols==1, startX = c.x
		float startX = c.x - spacing * float(cols - 1) * 0.5f;
		float startY = c.y - spacing * float(rows - 1) * 0.5f;

		for (int i = 0; i < cols; ++i)
			xs[i] = startX + spacing * float(i);
		for (int j = 0; j < rows; ++j)
			ys[j] = startY + spacing * float(j);

		// 4) snake through in an S-pattern
		for (int i = 0; i < cols; ++i)
		{
			bool reverse = (i & 1) != 0;
			if (!reverse)
			{
				for (float y : ys)
					waypoints.push({ xs[i], y });
			}
			else
			{
				for (auto it = ys.rbegin(); it != ys.rend(); ++it)
					waypoints.push({ xs[i], *it });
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
		std::array<ItemInfo, 5>* pInventory{ nullptr };

		pBlackboard->GetData("LootedHousesTimers", pLootedHousesTimers);
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("IsLooting", pIsLooting);
		pBlackboard->GetData("SearchWaypoints", pSearchPoints);
		pBlackboard->GetData("ItemsInFoundHouse", itemsInHouse);
		pBlackboard->GetData("Inventory", pInventory);

		
		assert(pLootedHousesTimers && "LootedHousesTimers not set in blackboard");
		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pIsLooting && "IsLooting not set in blackboard");
		assert(pSearchPoints && "SearchWaypoints not set in blackboard");
		assert(itemsInHouse && "ItemsInFoundHouse not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");

		float fovAngle = pInterface->Agent_GetInfo().FOV_Angle;
		float fovRange = pInterface->Agent_GetInfo().FOV_Range;

		// Initialize search points when first entering house
		if (pSearchPoints->empty() && !*pIsLooting)
		{
			*pSearchPoints = GenerateSearchWaypoints(*pNearestHouse);
		}

		*pIsLooting = true; // Set looting state to true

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

	Elite::BehaviorState FindItems(Elite::Blackboard* pBlackboard)
	{
		// Grab everything we need from the BB
		IExamInterface* pInterface = nullptr;
		std::vector<ItemInfo>* pFoundItems = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("ItemsInFoundHouse", pFoundItems);

		assert(pInterface && "Interface not set");
		assert(pFoundItems && "FoundItems not set");

		// 1) collect current FOV items
		if (pInterface->FOV_GetStats().NumItems != 0)
		{
			auto itemsInFOV = pInterface->GetItemsInFOV();
			for (auto& item : itemsInFOV)
			{
				bool already = std::any_of(
					pFoundItems->begin(), pFoundItems->end(),
					[&](const ItemInfo& i) {
						return i.Location == item.Location;
					});

				if (!already)
					pFoundItems->push_back(item);
			}
		}

		// 2) if we have *any* items in our list, signal Success
		return pFoundItems->empty()
			? Elite::BehaviorState::Failure
			: Elite::BehaviorState::Success;
	}

	Elite::BehaviorState GoToItem(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		SteeringPlugin_Output* pSteeringOutput = nullptr;
		float* pDeltaTime = nullptr;
		std::vector<ItemInfo>* pFoundItems = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("ItemsInFoundHouse", pFoundItems);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pSteeringOutput && "SteeringOutput missing");
		assert(pDeltaTime && "DeltaTime missing");
		assert(pFoundItems && "FoundItems missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");

		*pGrabbedItem = ItemInfo{};
		// if no items queued, we fail
		if (pFoundItems->empty())
			return Elite::BehaviorState::Failure;

		// pick closest
		auto& agentPos = pInterface->Agent_GetInfo().Position;
		float bestDist = FLT_MAX;
		int   bestIdx = 0;
		for (int i = 0; i < (int)pFoundItems->size(); ++i)
		{
			float d = DistanceSquared(agentPos, (*pFoundItems)[i].Location);
			if (d < bestDist)
			{
				bestDist = d;
				bestIdx = i;
			}
		}
		ItemInfo targetItem = (*pFoundItems)[bestIdx];

		// inside grab range?
		if (bestDist < pInterface->Agent_GetInfo().GrabRange * pInterface->Agent_GetInfo().GrabRange)
		{
			// either destroy or pick up
			ItemInfo grabbed;
			if (!ShouldPickUp(targetItem, pInterface, pInventory))
			{
				pInterface->DestroyItem(targetItem);
				pFoundItems->erase(pFoundItems->begin() + bestIdx);
				return Elite::BehaviorState::Failure;
			}
			else if (pInterface->GrabNearestItem(grabbed))
			{
				*pGrabbedItem = grabbed;
				pFoundItems->erase(pFoundItems->begin() + bestIdx);
				return  Elite::BehaviorState::Success;
			}
			else
			{
				std::cout << "Failed to grab item: " << static_cast<int>(targetItem.Type) << std::endl;
				return Elite::BehaviorState::Failure; // Failed to grab item
			}

		}

		// steer toward it
		Seek   seek;
		TargetData td;
		td.Position = pInterface->NavMesh_GetClosestPathPoint(targetItem.Location);
		seek.SetTarget(td);
		*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
		return Elite::BehaviorState::Running;

	}

	Elite::BehaviorState AddItemToEmptySlot(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");

		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).ItemHash == ItemInfo{}.ItemHash) {
				pInterface->Inventory_AddItem(i, *pGrabbedItem);
				pInventory->at(i) = *pGrabbedItem;
				*pGrabbedItem = ItemInfo{};
				return Elite::BehaviorState::Success;
			}
		}

		return Elite::BehaviorState::Failure;
	}


	Elite::BehaviorState PickupBetterGunOfSameType(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");

		int  worstSlot = -1;
		int  lowestAmmo = INT_MAX;
		for (UINT i = 0; i < 5; ++i) {
			auto& it = pInventory->at(i);
			// remove same gun of lowest ammo
			if (it.Type == pGrabbedItem->Type && it.Value < lowestAmmo) {
				lowestAmmo = it.Value;
				worstSlot = i;
			}
		}
		if (worstSlot >= 0) {
			HandleDropOrUse(pInterface, worstSlot, pGrabbedItem->Type, pInventory);
			pInterface->Inventory_AddItem(worstSlot, *pGrabbedItem);
			pInventory->at(worstSlot) = *pGrabbedItem;
			return Elite::BehaviorState::Success;
		}

		return Elite::BehaviorState::Failure;
	}

	Elite::BehaviorState SwitchGuns(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");


		eItemType oppositeType{ eItemType::PISTOL };
		if (oppositeType == pGrabbedItem->Type)
		{
			oppositeType = eItemType::SHOTGUN;
		}
		int worstOppositeIndex{-1};
		int worstAmmoAmount{ INT_MAX };
		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).Type == oppositeType && pInventory->at(i).Value < worstAmmoAmount)
			{
				worstAmmoAmount = pInventory->at(i).Value;
				worstOppositeIndex = i;
			}
		}
		if (worstOppositeIndex > -1)
		{
			HandleDropOrUse(pInterface, worstAmmoAmount, pGrabbedItem->Type, pInventory);
			pInterface->Inventory_AddItem(worstAmmoAmount, *pGrabbedItem);
			pInventory->at(worstAmmoAmount) = *pGrabbedItem;
			return Elite::BehaviorState::Success;
		}

		return Elite::BehaviorState::Failure;
	}


	Elite::BehaviorState PickupAndUseLowestValueConsumable(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");


		int  dropSlot = -1;
		ItemInfo dropInfo{};
		for (UINT i = 0; i < 5; ++i) {
			auto& it = pInventory->at(i);
			if (it.Type == eItemType::MEDKIT || it.Type == eItemType::FOOD) {
				int current = (it.Type == eItemType::MEDKIT
					? pInterface->Agent_GetInfo().Health
					: pInterface->Agent_GetInfo().Energy);
				int maximum = (it.Type == eItemType::MEDKIT
					? 10.0f
					: 10.f);
				if (dropSlot < 0 ||
					IsLessWaste(it.Value, dropInfo.Value, current, maximum))
				{
					dropSlot = i;
					dropInfo = it;
				}
			}
		}
		if (dropSlot >= 0) {
			HandleDropOrUse(pInterface, dropSlot, dropInfo.Type, pInventory);
			pInterface->Inventory_AddItem(dropSlot, *pGrabbedItem);
			pInventory->at(dropSlot) = *pGrabbedItem;
			return Elite::BehaviorState::Success;
		}
	}

	Elite::BehaviorState PickupAndDiscardDuplicateGun(Elite::Blackboard* pBlackboard)
	{
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");

		struct SlotInfo { UINT slot; ItemInfo info; };
		std::vector<SlotInfo> duplicates;
		std::map<eItemType, std::vector<SlotInfo>> gunGroups;

		for (UINT i = 0; i < 5; ++i) {
			auto& it = pInventory->at(i);
			if (it.Type == eItemType::PISTOL || it.Type == eItemType::SHOTGUN)
				gunGroups[it.Type].push_back({ i, it });
		}
		for (auto it = gunGroups.begin(); it != gunGroups.end(); ++it) {
			eItemType type = it->first;
			auto& vec = it->second;
			if (vec.size() > 1) {
				duplicates.insert(
					duplicates.end(),
					vec.begin(),
					vec.end()
				);
			}
		}


		if (!duplicates.empty()) {
			auto worstIt = std::min_element(
				duplicates.begin(), duplicates.end(),
				[](auto& a, auto& b) { return a.info.Value < b.info.Value; });
			UINT slot = worstIt->slot;
			HandleDropOrUse(pInterface, slot, worstIt->info.Type, pInventory);
			pInterface->Inventory_AddItem(slot, *pGrabbedItem);
			pInventory->at(slot) = *pGrabbedItem;
			return Elite::BehaviorState::Success;
		}

		return  Elite::BehaviorState::Failure;
	}

	
	

	Elite::BehaviorState ExitHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };
		std::vector<HouseInfo>* pFoundHouses{ nullptr };
		std::vector<std::pair<float, HouseInfo>>* pLootedHousesTimers{ nullptr };
		bool* pIsLooting = nullptr;

		// grab everything we need
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("FoundHouses", pFoundHouses);
		pBlackboard->GetData("LootedHousesTimers", pLootedHousesTimers);
		pBlackboard->GetData("IsLooting", pIsLooting);


		assert(pInterface && "Interface not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");
		assert(pLootedHousesTimers && "LootedHousesTimers not set in blackboard");
		assert(pIsLooting, "IsLooting not set on blackboard");

		const auto agentPos = pInterface->Agent_GetInfo().Position;
		const bool isInside = pInterface->Agent_GetInfo().IsInHouse;

		// 1) If still inside, first detect which house it is (once)
		if (isInside)
		{
			if (pNearestHouse->Center == Elite::ZeroVector2)
			{
				for (auto& h : *pFoundHouses)
				{
					float halfW = h.Size.x * 0.5f;
					float halfH = h.Size.y * 0.5f;
					if (agentPos.x >= h.Center.x - halfW && agentPos.x <= h.Center.x + halfW &&
						agentPos.y >= h.Center.y - halfH && agentPos.y <= h.Center.y + halfH)
					{
						// “lock in” this house as the one we’ll exit from
						pNearestHouse->Center = h.Center;
						pNearestHouse->Size = h.Size;
						std::cout << "[ExitHouse] Entered house at ("
							<< h.Center.x << ", " << h.Center.y << ")\n";
						break;
					}
				}
			}
			// keep running until we leave
			return Elite::BehaviorState::Failure;
		}

		// 2) Now that we're out, add to timers (if we had detected one)
		if (pNearestHouse->Center != Elite::ZeroVector2)
		{
			auto it = std::find_if(
				pLootedHousesTimers->begin(),
				pLootedHousesTimers->end(),
				[&](auto& entry) { return entry.second.Center == pNearestHouse->Center; }
			);
			if (it == pLootedHousesTimers->end())
			{
				pLootedHousesTimers->push_back({ 0.f, *pNearestHouse });
				std::cout << "[ExitHouse] Exited & added house at ("
					<< pNearestHouse->Center.x << ", "
					<< pNearestHouse->Center.y << ") to cooldown\n";
			}
			// clear our “target” so we don’t instantly re-enter
			*pNearestHouse = HouseInfo{};
			*pIsLooting = false;
			return Elite::BehaviorState::Success;
		}

		return Elite::BehaviorState::Failure;
	}


	Elite::BehaviorState Heal(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");


		UINT tmp;
		InventoryHasItem(tmp, eItemType::MEDKIT, pInterface, pBlackboard);
		pInterface->Inventory_UseItem(tmp);

		return Elite::BehaviorState::Success; // Always success, as we are healing
	}

	Elite::BehaviorState Eat(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");


		UINT tmp;
		InventoryHasItem(tmp, eItemType::FOOD, pInterface, pBlackboard);
		pInterface->Inventory_UseItem(tmp);

		return Elite::BehaviorState::Success; // Always success, as we are eating
	}

	Elite::BehaviorState RemoveEmptyItmes(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::array<ItemInfo, 5>* pInventory{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		assert(pInterface && "Interface not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");

		for (UINT i = 0; i < pInterface->Inventory_GetCapacity(); ++i)
		{
			if (pInventory->at(i).ItemHash != 0)
			{
				ItemInfo itemInfo;
				pInterface->Inventory_GetItem(i, itemInfo);
				if (itemInfo.Value <= 0) // If the item is empty
				{
					std::cout << "Removing empty item: " << static_cast<int>(itemInfo.Type) << " from slot: " << i << std::endl;
				}
				else
				{
					continue; // Item is not empty, skip it
				}
				pInterface->Inventory_RemoveItem(i);
				InventoryRemoveItem(i, pInventory); // Reset the item info
			}
		}
		return Elite::BehaviorState::Success; // Always success, as we are removing empty items
	}

	//Combat
	Elite::BehaviorState FleeToNearestHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		HouseInfo* pNearestHouse{ nullptr };
		bool* pIsFleeing{ nullptr };
		std::vector<HouseInfo>* pFoundHouses{ nullptr };


		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("NearestHouse", pNearestHouse);
		pBlackboard->GetData("IsFleeingToHouse", pIsFleeing);
		pBlackboard->GetData("FoundHouses", pFoundHouses);


		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pNearestHouse && "NearestHouse not set in blackboard");
		assert(pIsFleeing && "IsFleeing not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");




		if (!*pIsFleeing)
		{
			// Set fleeing state to true
			// Find the nearest house to flee to
			float bestDistSqr = FLT_MAX;
			float secondBestDistSqr = FLT_MAX;
			HouseInfo nearestHouse = {};
			HouseInfo secondHouse = {};

			if (pInterface->FOV_GetStats().NumEnemies ==0)
			{
				return Elite::BehaviorState::Failure; // No enemies in FOV, no need to flee
			}

			// Iterate once:
			const auto& agentPos = pInterface->Agent_GetInfo().Position;
			for (const auto& house : *pFoundHouses)
			{
				float d2 = Elite::DistanceSquared(agentPos, house.Center);

				if (d2 < bestDistSqr)
				{
					secondBestDistSqr = bestDistSqr;
					secondHouse = nearestHouse;

					bestDistSqr = d2;
					nearestHouse = house;
				}
				else if (d2 < secondBestDistSqr)
				{
					secondBestDistSqr = d2;
					secondHouse = house;
				}
			}

			*pNearestHouse = nearestHouse;
			if (pInterface->Agent_GetInfo().IsInHouse)
			{
				*pNearestHouse = secondHouse; // If in house, flee to the second nearest house
			}

			*pIsFleeing = (pNearestHouse->Center != Elite::ZeroVector2) && pInterface->FOV_GetStats().NumEnemies > 0;
		}

		if (!*pIsFleeing)
		{
			return Elite::BehaviorState::Failure; // No nearest house to flee to
		}

		Seek seek;
		TargetData target;
		target.Position = pInterface->NavMesh_GetClosestPathPoint(pNearestHouse->Center);
		seek.SetTarget(target);

		if (pInterface->FOV_GetStats().NumEnemies > 0)
		{
			std::vector<Evade> evades;
			float totalEvadeWeights = 0.5f;
			float actualWeight = 0.0f;
			for (const auto& enemy : pInterface->GetEnemiesInFOV())
			{
				Evade evade;
				TargetData evadeTarget;
				evadeTarget.Position = enemy.Location;
				evadeTarget.LinearVelocity = enemy.LinearVelocity;
				evade.SetTarget(evadeTarget);
				evades.push_back(evade);
			}
			actualWeight = 0.5f / evades.size();
			std::vector<WeightedBehavior> weightedEvadesAndSeek;
			weightedEvadesAndSeek.push_back(WeightedBehavior{ &seek, 0.5f });

			for (auto& evade : evades)
			{
				weightedEvadesAndSeek.push_back(WeightedBehavior{ &evade, actualWeight });
			}

			BlendedSteering blendedSteering(weightedEvadesAndSeek);
			pSteeringOutput->AutoOrient = false;
			*pSteeringOutput = blendedSteering.CalculateSteering(*pDeltaTime, pBlackboard);
		}
		else
		{
			*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);
		}

		if (pInterface->Agent_GetInfo().Stamina >= 1.5f && !isRegenningStamina)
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


		if (Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, pNearestHouse->Center) < 5.f)
		{
			*pIsFleeing = false; // Reset fleeing state when reached the house
			*pNearestHouse = HouseInfo{}; // Reset nearest house info
			std::cout << "Reached nearest house to flee to at: " << pNearestHouse->Center.x << ", " << pNearestHouse->Center.y << std::endl;
			return Elite::BehaviorState::Success; // Successfully fled to the nearest house
		}
		return Elite::BehaviorState::Running; // Still fleeing to the nearest house
	}

	Elite::BehaviorState Attack(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		std::array<ItemInfo, 5 >* pInventory{ nullptr };
		bool* pIsFleeing{ nullptr };

		float* pDeltaTime{ nullptr };
		float* pEvadeRadius{ nullptr };


		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("IsFleeingToHouse", pIsFleeing);
		pBlackboard->GetData("EvadeRadius", pEvadeRadius);




		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");
		assert(pIsFleeing && "IsFleeing not set in blackboard");
		assert(pEvadeRadius && "Evaderadius nopt set in bb");

		*pEvadeRadius = 0.0f;
		if (!(pInterface->FOV_GetStats().NumEnemies > 0))
			return Elite::BehaviorState::Failure; // Attack behavior is not implemented yet

		// Get al weapons 
		std::vector<std::pair<int, ItemInfo>> usableItemsAtIdx;
		for (UINT i = 0; i < pInterface->Inventory_GetCapacity(); ++i)
		{
			if (pInventory->at(i).ItemHash != 0)
			{
				ItemInfo itemInfo = pInventory->at(i);
				
				if (itemInfo.Type == eItemType::SHOTGUN || itemInfo.Type == eItemType::PISTOL)
				{
					if (pInterface->FOV_GetStats().NumEnemies > 0)
					{
						usableItemsAtIdx.push_back({ i, itemInfo});
					}
				}
			}
		}
		if (usableItemsAtIdx.empty())
		{
			return Elite::BehaviorState::Failure; // No usable items for attack
		}

		UINT idxToUse;
		ItemInfo itemToUse;
		if (SelectBestFitWeapon(idxToUse, usableItemsAtIdx, pInterface->FOV_GetStats().NumEnemies))
		{
			auto& enemies = pInterface->GetEnemiesInFOV();
			if (!enemies.empty() && pInterface->Inventory_GetItem(idxToUse, itemToUse))
			{
				
				Elite::Vector2   aimPos{};
				Elite::Vector2   aimVel{};
				if (itemToUse.Type == eItemType::SHOTGUN)
				{
					// average position and velocity
					Elite::Vector2 sumPos{ 0,0 }, sumVel{ 0,0 };
					for (auto const& e : enemies)
					{
						sumPos += e.Location;
						sumVel += e.LinearVelocity;
					}
					float invN = 1.0f / static_cast<float>(enemies.size());
					aimPos = sumPos * invN;
					aimVel = sumVel * invN;
				}
				else  // pistol
				{
					// find nearest enemy
					const auto& agentPos = pInterface->Agent_GetInfo().Position;
					float   bestDistSqr = FLT_MAX;
					int     bestIdx = 0;
					for (int i = 0; i < (int)enemies.size(); ++i)
					{
						float d = DistanceSquared(agentPos, enemies[i].Location);
						if (d < bestDistSqr)
						{
							bestDistSqr = d;
							bestIdx = i;
						}
					}
					aimPos = enemies[bestIdx].Location;
					aimVel = enemies[bestIdx].LinearVelocity;
				}

				//  Ranges per weapon
				float minRange, maxRange;
				float maxAngleDiff = Elite::ToRadians(5.0f);
				if (itemToUse.Type == eItemType::PISTOL)
				{
					minRange = 0.0f; maxRange = pInterface->Agent_GetInfo().FOV_Range *0.75;
				}
				else  // shotgun
				{
					minRange = 0.0f; maxRange = pInterface->Agent_GetInfo().FOV_Range * 0.50f;
					maxAngleDiff = Elite::ToRadians(15.0f); // wider angle for shotgun
				}

				//  Compute distance & facing
				const auto& agentInfo = pInterface->Agent_GetInfo();
				Elite::Vector2 toAim = aimPos - agentInfo.Position;
				float dist = toAim.Magnitude();
				Elite::Vector2  dir = toAim.GetNormalized();

			
				float angleToTarget = std::atan2f(dir.y, dir.x);
				// Wrap the delta into 
				float delta = angleToTarget - agentInfo.Orientation;
				delta = std::atan2f(std::sinf(delta), std::cosf(delta));

				bool inRange = dist >= minRange && dist <= maxRange;
				bool facingOkay = std::fabs(delta) < maxAngleDiff;

				// Ready to fire
				if (inRange && facingOkay)
				{
					pInterface->Inventory_UseItem(idxToUse);
					return Elite::BehaviorState::Running;
				}


				std::vector<WeightedBehavior> weightedBehaviours;
				std::vector<ISteeringBehavior*> allBehaviorsToDelete;
				std::vector<PrioritySteering*> allPrioritiesToDelete;

				for (auto enemy : enemies)
				{
					// 1) allocate behaviors
					Evade* evade = new Evade();
					Pursuit* pursuit = new Pursuit();

					// Remember to delete these later:
					allBehaviorsToDelete.push_back(evade);
					allBehaviorsToDelete.push_back(pursuit);

					TargetData td{};
					td.Position = enemy.Location;
					td.LinearVelocity = enemy.LinearVelocity;

					evade->SetTarget(td);
					evade->SetEvadeRadius(maxRange * 0.9f);
					pursuit->SetTarget(td);

					std::vector<ISteeringBehavior*> behaviours;
					behaviours.push_back(evade);
					behaviours.push_back(pursuit);

					PrioritySteering* pPriority = new PrioritySteering(behaviours);
					allPrioritiesToDelete.push_back(pPriority);

					WeightedBehavior weightedBehaviour(pPriority, 1.0f);
					weightedBehaviours.push_back(weightedBehaviour);
				}

				*pEvadeRadius = maxRange * 0.9;


				TargetData td{};
				td.Position = aimPos - dir * maxRange * 0.90;
				td.Position = aimPos;
				td.LinearVelocity = aimVel;
				BlendedSteering blendedStreeing = BlendedSteering(weightedBehaviours);

				Face face;
		
				face.SetTarget(td);
				pSteeringOutput->AutoOrient = false;

				pSteeringOutput->AngularVelocity = face.CalculateSteering(*pDeltaTime, pBlackboard).AngularVelocity;

				pSteeringOutput->LinearVelocity = blendedStreeing.CalculateSteering(*pDeltaTime, pBlackboard).LinearVelocity;
				pSteeringOutput->AutoOrient = false;


				for (PrioritySteering* p : allPrioritiesToDelete)
					SAFE_DELETE(p);

				for (ISteeringBehavior* b : allBehaviorsToDelete)
					SAFE_DELETE(b);


				// Run if enough stamina
				if (pInterface->Agent_GetInfo().Stamina >= 6.f && !isRegenningStamina)
				{
					pSteeringOutput->RunMode = true;
					pSteeringOutput->LinearVelocity.Normalize();
					pSteeringOutput->LinearVelocity *= pInterface->Agent_GetInfo().MaxLinearSpeed;
				}
				else if (pInterface->Agent_GetInfo().Stamina >= 10.0f)
				{
					isRegenningStamina = false;
				}
				else
				{
					isRegenningStamina = true;
				}

				return Elite::BehaviorState::Running;
			}
		}

		return Elite::BehaviorState::Failure;
	}

	Elite::BehaviorState EscapePurgeZone(Elite::Blackboard* pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		SteeringPlugin_Output* pSteeringOutput{ nullptr };
		float* pDeltaTime{ nullptr };
		bool* pStillRunningAway{ nullptr };
		Elite::Vector2* pEscapePoint{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("SteeringOutput", pSteeringOutput);
		pBlackboard->GetData("DeltaTime", pDeltaTime);
		pBlackboard->GetData("StillRunningAwayFromPurge", pStillRunningAway);
		pBlackboard->GetData("EscapePoint", pEscapePoint);

		assert(pInterface && "Interface not set in blackboard");
		assert(pSteeringOutput && "SteeringOutput not set in blackboard");
		assert(pDeltaTime && "DeltaTime not set in blackboard");
		assert(pStillRunningAway && "StillRunningAway not set in blackboard");
		assert(pEscapePoint && "EscapePoint not set in blackboard");


		auto purgeZones = pInterface->GetPurgeZonesInFOV();

		if (!*pStillRunningAway)
		{
			if (purgeZones.empty())
				return Elite::BehaviorState::Failure;  // no need to run

			

			// Pick the zone you're deepest inside
			const auto& agentPos = pInterface->Agent_GetInfo().Position;
			int  bestIdx = 0;
			float maxPen = FLT_MIN;
			for (int i = 0; i < (int)purgeZones.size(); ++i)
			{
				float d = Elite::Distance(agentPos, purgeZones[i].Center);
				float pen = purgeZones[i].Radius - d;
				if (pen > maxPen)
				{
					maxPen = pen;
					bestIdx = i;
				}
			}
			const auto& zone = purgeZones[bestIdx];
			float distToCenter = Elite::Distance(agentPos, zone.Center);

			constexpr float kSafety = 20.f;

			if (distToCenter -kSafety -1.0f > zone.Radius)
			{
				return Elite::BehaviorState::Failure; // Not inside any purge zone, no need to run
			}

			// Compute raw escape point just outside + margin
			Elite::Vector2 dir = agentPos - zone.Center;
			dir.Normalize();

			float safeDist = zone.Radius + kSafety;
			Elite::Vector2 rawTarget = zone.Center + (dir * safeDist);

			// Project to navmesh and store
			*pEscapePoint = pInterface->NavMesh_GetClosestPathPoint(rawTarget);
			*pStillRunningAway = true;
		}

		{
			Seek seek;
			TargetData td;
			td.Position = *pEscapePoint;
			seek.SetTarget(td);
			*pSteeringOutput = seek.CalculateSteering(*pDeltaTime, pBlackboard);

			
			if (pInterface->Agent_GetInfo().Stamina >= 2.f && !isRegenningStamina)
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

			float distSq = DistanceSquared(pInterface->Agent_GetInfo().Position, *pEscapePoint);
			if (distSq < 5.0f) 
			{
				*pStillRunningAway = false;  
				return Elite::BehaviorState::Success;
			}
			return Elite::BehaviorState::Running;
		}
	}

	Elite::BehaviorState ScanForEnemy(Elite::Blackboard* bb)
	{
		IExamInterface* iface{ nullptr };
		SteeringPlugin_Output* out{ nullptr };
		float* dt{ nullptr };
		float* scanTimer = nullptr;
		bool* wasBitten = nullptr;

		bb->GetData("Interface", iface);
		bb->GetData("SteeringOutput", out);
		bb->GetData("DeltaTime", dt);
		bb->GetData("ScanTimer", scanTimer);
		bb->GetData("WasBitten", wasBitten);

		assert(scanTimer && "ScanTimer not set in blackboard");
		assert(wasBitten && "WasBitten not set in blackboard");
		assert(iface && "Interface not set in blackboard");
		assert(out && "SteeringOutput not set in blackboard");
		assert(dt && "DeltaTime not set in blackboard");


		if (iface->Agent_GetInfo().Bitten)
		{
			*wasBitten = true; // Set bitten state to true
			*scanTimer = 0.f; // Reset scan timer
		}

		// If an enemy is now in FOV, we’re done
		if (iface->FOV_GetStats().NumEnemies > 0)
		{
			*scanTimer = 0.f; // Reset scan timer
			*wasBitten = false; // Reset bitten state
			return Elite::BehaviorState::Success;
		}

		if (*scanTimer >= 2.0f)
		{
			*scanTimer = 0.f; // Reset scan timer
			*wasBitten = false; // Reset bitten state
			return Elite::BehaviorState::Failure; // Scan timer exceeded, no enemies found
		}


		// Otherwise spin full speed
		out->AutoOrient = false;
		out->AngularVelocity = iface->Agent_GetInfo().MaxAngularSpeed;
		return Elite::BehaviorState::Running;
	}
}


namespace BT_Conditions
{
	bool IsInHouse(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set");
		return pInterface->Agent_GetInfo().IsInHouse;
	}

	bool ScanTimerOver(Elite::Blackboard* const pBlackboard)
	{
		float* pScanTimer{ nullptr };
		pBlackboard->GetData("ScanTimer", pScanTimer);
		assert(pScanTimer && "ScanTimer not set in blackboard");
		const float scanTime = 3.5f; 
		if (*pScanTimer >= scanTime)
		{
			return true;
		}
		return false;
	}

	bool HealthBelowLowestHealthItem(Elite::Blackboard* const pBlackboard)
	{

		IExamInterface* pInterface{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");

		UINT tmp;
		if (!InventoryHasItem(tmp, eItemType::MEDKIT, pInterface, pBlackboard))
		{
			return false; // No health item in inventory
		}

		ItemInfo itemInfo;
		if (pInterface->Inventory_GetItem(tmp,itemInfo ))
		{
			if (float(itemInfo.Value) +0.01 <= (10.f - pInterface->Agent_GetInfo().Health))
			{
				return true; // Health is below the lowest health item
			}
		}

		return  false;
	}

	bool EnergyBelowLowestEnergyItem(Elite::Blackboard* const pBlackboard)
	{

		IExamInterface* pInterface{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");

		UINT tmp;
		if (!InventoryHasItem(tmp, eItemType::FOOD, pInterface, pBlackboard))
		{
			return false; // No food item in inventory
		}

		ItemInfo itemInfo;
		if (pInterface->Inventory_GetItem(tmp, itemInfo))
		{
			if (float(itemInfo.Value) +0.01f <= (10.f - pInterface->Agent_GetInfo().Energy))
			{
				return true; // Health is below the lowest health item
			}
		}

		return  false;
	}

	bool AreEnemiesInFov(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");
		FOVStats fovStats = pInterface->FOV_GetStats();
		if (fovStats.NumEnemies > 0)
		{
			return true; // Enemies are in FOV
		}
		return false; // No enemies in FOV
	}

	//Also checks for medkits
	const float threshold = 3.0f;
	bool IsAvailableHealthBelowThreshold(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::array<ItemInfo, 5>* pInventory{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		assert(pInterface && "Interface not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");
		UINT tmp;
		float availableHealth = pInterface->Agent_GetInfo().Health;
		for (UINT i = 0; i < pInterface->Inventory_GetCapacity(); ++i)
		{
			if (pInventory->at(i).ItemHash != 0)
			{
				ItemInfo itemInfo;
				pInterface->Inventory_GetItem(i, itemInfo);
				if (itemInfo.Type == eItemType::MEDKIT)
				{
					availableHealth += itemInfo.Value;
				}
			}
		}
		bool returnValue = (availableHealth < threshold);
		if (returnValue)
		{
			std::cout << "Available health is below threshold: " << availableHealth << std::endl;
		}
		return returnValue; // Returns true if available health is below the threshold
	}

	bool IsAvailableEnergyBelowThreshold(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::array<ItemInfo, 5>* pInventory{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		assert(pInterface && "Interface not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");
		UINT tmp;
		float availableHealth = pInterface->Agent_GetInfo().Energy;
		for (UINT i = 0; i < pInterface->Inventory_GetCapacity(); ++i)
		{
			if (pInventory->at(i).ItemHash != 0)
			{
				ItemInfo itemInfo;
				pInterface->Inventory_GetItem(i, itemInfo);
				if (itemInfo.Type == eItemType::FOOD)
				{
					availableHealth += itemInfo.Value;
				}
			}
		}
		bool returnValue = (availableHealth < threshold);
		if (returnValue)
		{
			std::cout << "Available health is below threshold: " << availableHealth << std::endl;
		}
		return returnValue; // Returns true if available health is below the threshold
	}

	bool EnemiesInFov(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		assert(pInterface && "Interface not set in blackboard");
		FOVStats fovStats = pInterface->FOV_GetStats();
		if (fovStats.NumEnemies > 0)
		{
			return true; // Enemies are in FOV
		}
		return false; // No enemies in FOV
	}

	bool IsPurgeZoneInFov(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		bool* pStillRunningAwayFromPurge{ nullptr };
		pBlackboard->GetData("StillRunningAwayFromPurge", pStillRunningAwayFromPurge);
		pBlackboard->GetData("Interface", pInterface);

		assert(pInterface && "Interface not set in blackboard");
		assert(pStillRunningAwayFromPurge && "StillRunningAwayFromPurge not set in blackboard");
		FOVStats fovStats = pInterface->FOV_GetStats();
		if (fovStats.NumPurgeZones > 0)
		{
			return true; // Purge zone is in FOV
		}
		return *pStillRunningAwayFromPurge; // No purge zone in FOV
	}

	bool WasBitten(Elite::Blackboard* bb)
	{
		IExamInterface* iface = nullptr;
		bool* pWasBitten = nullptr;

		bb->GetData("Interface", iface);
		bb->GetData("WasBitten", pWasBitten);

		assert(pWasBitten && "WasBitten not set in blackboard");
		assert(iface && "Interface not set in blackboard");

		return iface->Agent_GetInfo().Bitten || *pWasBitten;
	}

	bool IsExploringVillage(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::vector<GridNode>* gridNodes;
		std::vector<HouseInfo>* pFoundHouses{ nullptr };

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("GridNodes", gridNodes);
		pBlackboard->GetData("FoundHouses", pFoundHouses);

		assert(pInterface && "Interface not set in blackboard");
		assert(gridNodes && "GridNodes not set in blackboard");
		assert(pFoundHouses && "FoundHouses not set in blackboard");

		if (pFoundHouses->size() >= 20)
		{
			return false;
		}

		for (const auto& node : *gridNodes)
		{
			if (!node.visited && node.isNextToHouse)
			{
				return true; // If any house node is found, we are exploring the village
			}
		}

		return false; // No house nodes found, not exploring the village
	}

	bool IsNotExploringVillage(Elite::Blackboard* const pBlackboard)
	{
		return !IsExploringVillage(pBlackboard); // Negate the result of IsExploringVillage
	}

	bool NeedWeapon(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface{ nullptr };
		std::array<ItemInfo, 5>* pInventory{ nullptr };
		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		assert(pInterface && "Interface not set in blackboard");
		assert(pInventory && "Inventory not set in blackboard");

		UINT tmp;
		return (!InventoryHasItem(tmp, eItemType::PISTOL, pInterface, pBlackboard) && !InventoryHasItem(tmp, eItemType::SHOTGUN, pInterface, pBlackboard)); // No weapon found
	}

	bool MoreThenMaxGuns(Elite::Blackboard* const pBlackboard)
	{
		const int MAX_GUNS = 2;
		// pull in what we need
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");
		int amountOfGuns{};
		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).Type == eItemType::PISTOL
				|| pInventory->at(i).Type == eItemType::SHOTGUN) 
			{
				amountOfGuns++;
			}
		}

		return amountOfGuns > MAX_GUNS;

	}

	bool GrabbedItemIsGun(Elite::Blackboard* const pBlackboard)
	{
		// pull in what we need
		ItemInfo* pGrabbedItem = nullptr;
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);
		assert(pGrabbedItem && "Grabbed item missing from bb");

		return pGrabbedItem->Type == eItemType::PISTOL || pGrabbedItem->Type == eItemType::SHOTGUN;
	}

	bool OppositeGunTypeHasMoreThenOne(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");


		eItemType oppositeType{ eItemType::PISTOL };
		if (oppositeType == pGrabbedItem->Type)
		{
			oppositeType = eItemType::SHOTGUN;
		}
		int amountOfOpposite{};
		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).Type == oppositeType)
			{
				amountOfOpposite++;
			}
		}
		return amountOfOpposite > 1;

	}

	bool HasEmptySlot(Elite::Blackboard* const pBlackboard)
	{
		IExamInterface* pInterface = nullptr;
		std::array<ItemInfo, 5>* pInventory = nullptr;
		ItemInfo* pGrabbedItem = nullptr;

		pBlackboard->GetData("Interface", pInterface);
		pBlackboard->GetData("Inventory", pInventory);
		pBlackboard->GetData("GrabbedItem", pGrabbedItem);


		assert(pInterface && "Interface missing");
		assert(pInventory && "Inventory missing");
		assert(pGrabbedItem && "Grabbed item missing from bb");

		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).ItemHash == ItemInfo{}.ItemHash) {
				return true;
			}
		}

		return false;
	}

	bool HasDuplicateGun(Elite::Blackboard* const pBlackboard)
	{
		std::array<ItemInfo, 5>* pInventory = nullptr;

		pBlackboard->GetData("Inventory", pInventory);

		assert(pInventory && "Inventory missing");


		int amountOfPistols{};
		int amountOfShotguns{};
		for (UINT i = 0; i < 5; ++i) {
			if (pInventory->at(i).Type == eItemType::PISTOL) 
			{
				amountOfPistols++;
			}
			else if (pInventory->at(i).Type == eItemType::SHOTGUN)
			{
				amountOfShotguns++;
			}
		}

		return amountOfPistols > 1 || amountOfShotguns > 1;
	}
}

#endif