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
}

#endif