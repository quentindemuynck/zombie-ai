/*=============================================================================*/
// Copyright 2023-2024 Elite Engine
// Authors: Matthieu Delaere, Thomas Goussaert
/*=============================================================================*/
// SteeringBehaviors.h: SteeringBehaviors interface and different implementations
/*=============================================================================*/
#pragma once

//-----------------------------------------------------------------
// Includes & Forward Declarations
//-----------------------------------------------------------------
#include <type_traits>

#include "Exam_HelperStructs.h"
#include "../SteeringHelpers.h"
#include "EliteAI/EliteData/EBlackboard.h"
class SteeringAgent;
class Obstacle;

#pragma region **ISTEERINGBEHAVIOR** (BASE)
class ISteeringBehavior
{
public:
	ISteeringBehavior() = default;
	virtual ~ISteeringBehavior() = default;

	virtual SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) = 0;

	//Seek Functions
	void SetTarget(const TargetData& target) { m_Target = target; }

	template<class T, typename std::enable_if<std::is_base_of<ISteeringBehavior, T>::value>::type* = nullptr>
	T* As()
	{ return static_cast<T*>(this); }

	bool IsValid()
	{
		return m_IsValid;
	}

protected:
	TargetData m_Target;
	bool m_IsValid = true;
};
#pragma endregion

///////////////////////////////////////
//SEEK
//****
class Seek : public ISteeringBehavior
{
public:
	Seek() = default;
	virtual ~Seek() = default;

	//Seek Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;
};


/////////////////////////////////////////
//ARRIVE
//******
class Arrive : public ISteeringBehavior
{
public:
	Arrive() = default;
	virtual ~Arrive() = default;

	//Arrive Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;

	//Arive functions

	void SetSlowRadius(float radius) { m_SlowRadius = radius; }
	void SetTargetRadius(float radius) { m_TargetRadius = radius; }

protected:
	float m_TargetRadius = 3.f;
	float m_SlowRadius = 15.f;
};

///////////////////////////////////////
//FLEE
//****
class Flee : public ISteeringBehavior
{
public:
	Flee() = default;
	virtual ~Flee() = default;

	//Arrive Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;

	//Arive functions

	void SetSlowRadius(float radius) { m_SlowRadius = radius; }
	void SetTargetRadius(float radius) { m_TargetRadius = radius; }

protected:
	float m_TargetRadius = 3.f;
	float m_SlowRadius = 15.f;
};

///////////////////////////////////////
//Face
//****
class Face : public ISteeringBehavior
{
public:
	Face() = default;
	virtual ~Face() = default;

	//Face Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;

protected:
};

///////////////////////////////////////
//Pursuit
//****
class Pursuit : public ISteeringBehavior
{
public:
	Pursuit() = default;
	virtual ~Pursuit() = default;

	//Face Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;

protected:
};

///////////////////////////////////////
//Evade
//****
class Evade : public ISteeringBehavior
{
public:
	Evade() = default;
	virtual ~Evade() = default;

	//Face Behaviour
	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;
	void SetEvadeRadius(float evadeRadius) { m_EvadeRadius = evadeRadius; }

protected:
	float m_EvadeRadius{ 10.f };
};

class Wander : public ISteeringBehavior
{
public:
	Wander();
	virtual ~Wander() = default;

	SteeringPlugin_Output CalculateSteering(float deltaT, Elite::Blackboard* blackboard) override;

protected:
	float m_WanderRadius;
	float m_WanderDistance;
	float m_WanderJitter;
	float m_WanderAngle;
};


