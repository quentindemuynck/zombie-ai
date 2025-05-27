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


#include "IExamInterface.h"
#include "../inc/EliteMath/EMath.h"
#include "EBehaviorTree.h"
#include "../project/SteeringBehaviors/Steering/SteeringBehaviors.h"

//-----------------------------------------------------------------
// Behaviors
//-----------------------------------------------------------------
// BT TODO:

namespace BT_Actions 
{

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


		auto houses = pInterface->GetHousesInFOV();

		if (houses.empty())
		{
			std::cout << "No houses found in FOV." << std::endl;
			return Elite::BehaviorState::Failure; // No houses found
		}

		HouseInfo nearestHouse;
		float distance = FLT_MAX;
		for (const auto& house : houses)
		{
			float lootedHouseTimer = FLT_MAX;
			for (const auto& lootedHouse : *pLootedHousesTimers)
			{
				if (lootedHouse.second.Center == house.Center)
				{
					lootedHouseTimer = lootedHouse.first; // Get the timer for the looted house
					break;
				}
			}
			float currentDistance = Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, house.Center);
			if (currentDistance < distance && lootedHouseTimer >= 30.f)
			{
				distance = currentDistance;
				nearestHouse = house;
			}
		}
		std::cout << "Nearest house found at: " << nearestHouse.Center.x << ", " << nearestHouse.Center.y << std::endl;
		pNearestHouse->Center = nearestHouse.Center;
		pNearestHouse->Size = nearestHouse.Size;
		
		for (const auto house : *pFoundHouses)
		{
			if (house.Center == nearestHouse.Center)
			{
				std::cout << "House already found." << std::endl;
				return Elite::BehaviorState::Success; //No need to add it
			}
		}
		pFoundHouses->push_back(nearestHouse); 
		return Elite::BehaviorState::Success; // Always success, as we found a house
	}

	static bool isRegenningStamina = false;
	Elite::BehaviorState MoveToNearestHouse(Elite::Blackboard* const pBlackboard)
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

		if (pNearestHouse->Center == Elite::ZeroVector2)
		{
			std::cout << "No nearest house found." << std::endl;
			return Elite::BehaviorState::Failure; // No nearest house found
		}

		if (Elite::DistanceSquared(pInterface->Agent_GetInfo().Position, pNearestHouse->Center) < 1.f)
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

		return Elite::BehaviorState::Running; // Always success, as we are moving to the nearest house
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