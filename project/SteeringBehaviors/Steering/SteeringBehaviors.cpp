//Precompiled Header [ALWAYS ON TOP IN CPP]
#include "../project/stdafx.h"

//Includes
#include "SteeringBehaviors.h"
#include "../SteeringAgent.h"
#include "../inc/EliteMath/EMatrix2x3.h"
#include "../inc/EliteMath/EMathUtilities.h"
#include "../inc/EliteMath/EMath.h"
#include <limits>

//SEEK
//****
SteeringOutput Seek::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};
	steering.LinearVelocity = m_Target.Position - pAgent->GetPosition();
	steering.LinearVelocity.Normalize();
	steering.LinearVelocity *= pAgent->GetMaxLinearSpeed();

	if(pAgent->GetDebugRenderingEnabled())
	{
	//	DEBUGRENDERER2D->DrawDirection(pAgent->GetPosition(), steering.LinearVelocity, 5, { 0, 1, 1, 1.f }, 0.40f);
	}
	return steering;
}

//ARRIVE
//****
SteeringOutput Arrive::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};

	steering.LinearVelocity = m_Target.Position - pAgent->GetPosition();
	const float distance = steering.LinearVelocity.Normalize() - m_TargetRadius;

	if (distance < m_SlowRadius)
	{
		steering.LinearVelocity *= pAgent->GetMaxLinearSpeed() * (distance / (m_SlowRadius + m_TargetRadius));
	}
	else
	{
		steering.LinearVelocity *= pAgent->GetMaxLinearSpeed();
	}
	if (pAgent->GetDebugRenderingEnabled())
	{
	//	const Elite::Vector2 pos = pAgent->GetPosition();
	//	DEBUGRENDERER2D->DrawCircle(pos, m_SlowRadius, Elite::Color{0,1,1,1}, 0.7);
	//	DEBUGRENDERER2D->DrawCircle(pos, m_TargetRadius, Elite::Color{ 0,1,0,1 }, 0.7);
	//	DEBUGRENDERER2D->DrawDirection(pos, steering.LinearVelocity, steering.LinearVelocity.Magnitude(), {0, 1, 1, 1.f}, 0.40f);


	}

	return steering;
}


SteeringOutput Flee::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};
	steering.LinearVelocity = m_Target.Position - pAgent->GetPosition();
	steering.LinearVelocity.Normalize();
	steering.LinearVelocity *= pAgent->GetMaxLinearSpeed();
	steering.LinearVelocity *= -1;

	if (pAgent->GetDebugRenderingEnabled())
	{
	//	DEBUGRENDERER2D->DrawDirection(pAgent->GetPosition(), steering.LinearVelocity, 5, { 0, 1, 1, 1.f }, 0.40f);
	}
	return steering;
}

SteeringOutput Face::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};
	pAgent->SetAutoOrient(false);
	Elite::Vector2 goalRotationVector = m_Target.Position - pAgent->GetPosition();
	goalRotationVector.Normalize();
	float angle = atan2f(goalRotationVector.y, goalRotationVector.x);
	steering.AngularVelocity = angle - pAgent->GetRotation();
	return steering;
}

SteeringOutput Pursuit::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};

	Elite::Vector2 direction = m_Target.Position - pAgent->GetPosition();
	float distance = direction.Magnitude();

	Elite::Vector2 relativeVelocity = m_Target.LinearVelocity - pAgent->GetLinearVelocity();
	float relativeSpeed = relativeVelocity.Magnitude();

	float predictionTime = (relativeSpeed > 0) ? (distance / relativeSpeed) : 0;

	Elite::Vector2 predictedPosition = m_Target.Position + (m_Target.LinearVelocity * predictionTime);

	steering.LinearVelocity = predictedPosition - pAgent->GetPosition();
	if (steering.LinearVelocity.Magnitude() > 0)
	{
		steering.LinearVelocity.Normalize();
		steering.LinearVelocity *= pAgent->GetMaxLinearSpeed();
	}

	// Debug rendering
	if (pAgent->GetDebugRenderingEnabled())
	{
	//	DEBUGRENDERER2D->DrawDirection(pAgent->GetPosition(), steering.LinearVelocity, 5, { 0, 1, 1, 1.f }, 0.40f);
	//	DEBUGRENDERER2D->DrawPoint(predictedPosition, 5, { 1, 0, 0, 1.f }); // Red dot at predicted position
	}

	return steering;
}

SteeringOutput Evade::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};


	Elite::Vector2 direction = m_Target.Position - pAgent->GetPosition();
	float distance = direction.Magnitude();

	if (distance > m_EvadeRadius)
	{
		steering.IsValid = false;
		return steering;
	}

	Elite::Vector2 relativeVelocity = m_Target.LinearVelocity - pAgent->GetLinearVelocity();
	float relativeSpeed = relativeVelocity.Magnitude();

	float predictionTime = (relativeSpeed > 0) ? (distance / relativeSpeed) : 0;

	Elite::Vector2 predictedPosition = m_Target.Position + (m_Target.LinearVelocity * predictionTime);

	steering.LinearVelocity = predictedPosition - pAgent->GetPosition();
	if (steering.LinearVelocity.Magnitude() > 0)
	{
		steering.LinearVelocity.Normalize();
		steering.LinearVelocity *= -pAgent->GetMaxLinearSpeed();
	}

	// Debug rendering
	if (pAgent->GetDebugRenderingEnabled())
	{
	//	DEBUGRENDERER2D->DrawDirection(pAgent->GetPosition(), steering.LinearVelocity, 5, { 0, 1, 1, 1.f }, 0.40f);
	//	DEBUGRENDERER2D->DrawPoint(predictedPosition, 5, { 1, 0, 0, 1.f }); // Red dot at predicted position
	}

	return steering;
}

SteeringOutput Wander::CalculateSteering(float deltaT, SteeringAgent* const pAgent)
{
	SteeringOutput steering = {};

	const float maxSpeed = pAgent->GetMaxLinearSpeed();
	const float wanderDistance = 2.f;
	const float wanderJitter = 0.2f;

	// Calculate the circle center
	Elite::Vector2 circleCenter = pAgent->GetLinearVelocity().GetNormalized() * wanderDistance;

	// Calculate the displacement force
	Elite::Vector2 displacement = { 1, -1 };
	displacement *= m_WanderRadius;

	// Randomly change the vector direction
	float randomAngle = (Elite::RandomFloat() - 0.5f) / wanderJitter;
	m_WanderAngle += randomAngle;

	// Create the wander force
	displacement.x = cos(m_WanderAngle) * m_WanderRadius;
	displacement.y = sin(m_WanderAngle) * m_WanderRadius;

	// Combine the circle center and displacement to get the wander force
	Elite::Vector2 wanderForce = circleCenter + displacement;

	// Set the linear velocity towards the wander force
	steering.LinearVelocity = wanderForce.GetNormalized() * maxSpeed;

	if (pAgent->GetDebugRenderingEnabled())
	{
	//	DEBUGRENDERER2D->DrawCircle(pAgent->GetPosition() + circleCenter, m_WanderRadius, Elite::Color{ 0,0,1,0.5f }, 0.7f);
	//	DEBUGRENDERER2D->DrawDirection(pAgent->GetPosition(), steering.LinearVelocity, 5.f, Elite::Color{ 0,1,0,0.5f }, 0.4f);
	}

	return steering;
}