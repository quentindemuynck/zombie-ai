//Precompiled Header [ALWAYS ON TOP IN CPP]
#include "../project/stdafx.h"

//Includes
#include "SteeringBehaviors.h"
#include "../inc/EliteMath/EMath.h"
#include <limits>

#include "IExamInterface.h"

//SEEK
//****
SteeringPlugin_Output Seek::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");


	steering.LinearVelocity = m_Target.Position - interface->Agent_GetInfo().Position;
	steering.LinearVelocity.Normalize();
	steering.LinearVelocity *= interface->Agent_GetInfo().MaxLinearSpeed;

	return steering;
}

//ARRIVE
//****
SteeringPlugin_Output Arrive::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");

	steering.LinearVelocity = m_Target.Position - interface->Agent_GetInfo().Position;
	const float distance = steering.LinearVelocity.Normalize() - m_TargetRadius;

	if (distance < m_SlowRadius)
	{
		steering.LinearVelocity *= interface->Agent_GetInfo().MaxLinearSpeed * (distance / (m_SlowRadius + m_TargetRadius));
	}
	else
	{
		steering.LinearVelocity *= interface->Agent_GetInfo().MaxLinearSpeed;
	}

	return steering;
}


SteeringPlugin_Output Flee::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};


	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");

	steering.LinearVelocity = m_Target.Position - interface->Agent_GetInfo().Position;
	steering.LinearVelocity.Normalize();
	steering.LinearVelocity *= interface->Agent_GetInfo().MaxLinearSpeed;
	steering.LinearVelocity *= -1;


	return steering;
}

SteeringPlugin_Output Face::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};


	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");

	steering.AutoOrient = false;
	Elite::Vector2 goalRotationVector = m_Target.Position - interface->Agent_GetInfo().Position;
	goalRotationVector.Normalize();
	float angle = atan2f(goalRotationVector.y, goalRotationVector.x);
	steering.AngularVelocity = angle - interface->Agent_GetInfo().Orientation;
	return steering;
}

SteeringPlugin_Output Pursuit::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");

	Elite::Vector2 direction = m_Target.Position - interface->Agent_GetInfo().Position;
	float distance = direction.Magnitude();

	Elite::Vector2 relativeVelocity = m_Target.LinearVelocity - interface->Agent_GetInfo().LinearVelocity;
	float relativeSpeed = relativeVelocity.Magnitude();

	float predictionTime = (relativeSpeed > 0) ? (distance / relativeSpeed) : 0;

	Elite::Vector2 predictedPosition = m_Target.Position + (m_Target.LinearVelocity * predictionTime);

	steering.LinearVelocity = predictedPosition - interface->Agent_GetInfo().Position;
	if (steering.LinearVelocity.Magnitude() > 0)
	{
		steering.LinearVelocity.Normalize();
		steering.LinearVelocity *= interface->Agent_GetInfo().MaxLinearSpeed;
	}

	return steering;
}

SteeringPlugin_Output Evade::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");


	Elite::Vector2 direction = m_Target.Position - interface->Agent_GetInfo().Position;
	float distance = direction.Magnitude();

	// I dont think this is necessary, but it was in the original code
	// The behaviour tree should take care of this

	//if (distance > m_EvadeRadius)
	//{
	//	steering.IsValid = false;
	//	return steering;
	//}

	Elite::Vector2 relativeVelocity = m_Target.LinearVelocity - interface->Agent_GetInfo().LinearVelocity;
	float relativeSpeed = relativeVelocity.Magnitude();

	float predictionTime = (relativeSpeed > 0) ? (distance / relativeSpeed) : 0;

	Elite::Vector2 predictedPosition = m_Target.Position + (m_Target.LinearVelocity * predictionTime);

	steering.LinearVelocity = predictedPosition - interface->Agent_GetInfo().Position;
	if (steering.LinearVelocity.Magnitude() > 0)
	{
		steering.LinearVelocity.Normalize();
		steering.LinearVelocity *= -interface->Agent_GetInfo().MaxLinearSpeed;
	}

	// Debug rendering

	return steering;
}

SteeringPlugin_Output Wander::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering = {};

	IExamInterface* interface{ nullptr };
	blackboard->GetData("Interface", interface);

	assert(interface && "Interface not found in blackboard.");

	const float maxSpeed = interface->Agent_GetInfo().MaxLinearSpeed;
	const float wanderDistance = 2.f;
	const float wanderJitter = 0.2f;

	// Calculate the circle center
	Elite::Vector2 circleCenter = interface->Agent_GetInfo().LinearVelocity.GetNormalized() * wanderDistance;

	// Calculate the displacement force
	Elite::Vector2 displacement = { 1, -1 };
	displacement *= m_WanderRadius;

	// Randomly change the vector direction
	float randomAngle = (Elite::randomFloat() - 0.5f) / wanderJitter;
	m_WanderAngle += randomAngle;

	// Create the wander force
	displacement.x = cos(m_WanderAngle) * m_WanderRadius;
	displacement.y = sin(m_WanderAngle) * m_WanderRadius;

	// Combine the circle center and displacement to get the wander force
	Elite::Vector2 wanderForce = circleCenter + displacement;

	// Set the linear velocity towards the wander force
	steering.LinearVelocity = wanderForce.GetNormalized() * maxSpeed;

	return steering;
}