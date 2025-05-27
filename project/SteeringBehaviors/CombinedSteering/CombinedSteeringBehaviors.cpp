#include "../project/stdafx.h"
#include "CombinedSteeringBehaviors.h"
#include <algorithm>

BlendedSteering::BlendedSteering(const std::vector<WeightedBehavior>& weightedBehaviors)
	:m_WeightedBehaviors(weightedBehaviors)
{
};

//****************
//BLENDED STEERING
SteeringPlugin_Output BlendedSteering::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output blendedSteering = {};

	float totalWeight = 0.f;


	for (const BlendedSteering::WeightedBehavior& behavior : m_WeightedBehaviors)
	{
		const SteeringPlugin_Output steering = behavior.pBehavior->CalculateSteering(deltaT, blackboard);
		blendedSteering.LinearVelocity += steering.LinearVelocity * behavior.weight;
		blendedSteering.AngularVelocity += steering.AngularVelocity * behavior.weight;
		totalWeight += behavior.weight;
	}

	if (totalWeight > 0.f)
	{
		blendedSteering.LinearVelocity /= totalWeight;
		blendedSteering.AngularVelocity /= totalWeight;
	}


	return blendedSteering;
}

//*****************
//PRIORITY STEERING
SteeringPlugin_Output PrioritySteering::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	for (ISteeringBehavior* const pBehavior : m_PriorityBehaviors)
	{
		steering = pBehavior->CalculateSteering(deltaT, blackboard);

		//if (steering.IsValid)
		//	break;
	}

	//If non of the behavior return a valid output, last behavior is returned
	return steering;
}