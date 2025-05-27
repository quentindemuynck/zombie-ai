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


Wander::Wander()
	: m_WanderRadius{ 5.f }
	, m_WanderDistance{ 2.f }
	, m_WanderJitter{ 0.2f }
	// seed the initial offset so you don't always start pointing east
	, m_WanderAngle{ Elite::randomFloat() * 2.f * b2_pi }
{
}

SteeringPlugin_Output Wander::CalculateSteering(float deltaT, Elite::Blackboard* blackboard)
{
	SteeringPlugin_Output steering{};

	// 1) Grab the interface
	IExamInterface* interface = nullptr;
	blackboard->GetData("Interface", interface);
	assert(interface && "Interface not found in blackboard.");

	// 2) Get agent data
	const AgentInfo& info = interface->Agent_GetInfo();
	const float maxSpeed = info.MaxLinearSpeed;
	Elite::Vector2 velocity = info.LinearVelocity;

	// 3) Determine heading angle (fallback to wanderAngle if standing still)
	float headingAngle;
	if (velocity.MagnitudeSquared() > 1e-6f)
	{
		headingAngle = std::atan2(velocity.y, velocity.x);
	}
	else
	{
		headingAngle = m_WanderAngle;
	}

	// 4) Compute circle?center in front of agent (world space)
	Elite::Vector2 forward{ std::cos(headingAngle), std::sin(headingAngle) };
	Elite::Vector2 circleCenter = forward * m_WanderDistance;

	// 5) Jitter the wander angle by a small amount
	float randomDelta = (Elite::randomFloat() - 0.5f) * m_WanderJitter;
	m_WanderAngle += randomDelta;

	// 6) Pick a point on the circle (world space)
	float worldWanderAngle = headingAngle + m_WanderAngle;
	Elite::Vector2 displacement{
		std::cos(worldWanderAngle) * m_WanderRadius,
		std::sin(worldWanderAngle) * m_WanderRadius
	};

	// 7) Combine to get final wander force
	Elite::Vector2 wanderForce = circleCenter + displacement;

	// 8) Produce a desired velocity toward that force
	steering.LinearVelocity = wanderForce.GetNormalized() * maxSpeed;
	return steering;
}
