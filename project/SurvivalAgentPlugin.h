#pragma once
#include <array>
#include "IExamPlugin.h"
#include "Exam_HelperStructs.h"
#include "EliteAi/EliteData/EBlackboard.h"
#include "DecisionMaking/EBehaviorTree.h"
#include "DecisionMaking/Behaviors.h"

class IBaseInterface;
class IExamInterface;

class SurvivalAgentPlugin :public IExamPlugin
{
public:
	SurvivalAgentPlugin() {};
	virtual ~SurvivalAgentPlugin() {};

	void Initialize(IBaseInterface* pInterface, PluginInfo& info) override;
	void DllInit() override;
	void DllShutdown() override;

	void InitGameDebugParams(GameDebugParams& params) override;
	void Update_Debug(float dt) override;

	SteeringPlugin_Output UpdateSteering(float dt) override;
	void Render(float dt) const override;

private:
	static constexpr size_t MAX_SLOTS = 5;
	void CreateBlackboard();
	void CreateExplorationGrid();


	//Interface, used to request data from/perform actions with the AI Framework
	IExamInterface* m_pInterface = nullptr;

	Elite::Vector2 m_Target = {};
	bool m_CanRun = false; //Demo purpose
	bool m_GrabItem = false; //Demo purpose
	bool m_UseItem = false; //Demo purpose
	bool m_RemoveItem = false; //Demo purpose
	bool m_DestroyItemsInFOV = false;
	float m_AngSpeed = 0.f; //Demo purpose

	UINT m_InventorySlot = 0;

	Elite::Blackboard* m_Blackboard; 
	Elite::BehaviorTree* m_pBehaviorTree = nullptr;


	//Blackboard adds
	SteeringPlugin_Output* m_SteeringOutput = nullptr;
	float* m_pDeltaTime = nullptr; //Used to pass the delta time to the behavior tree
	float* m_pScanTimer = nullptr;
	std::vector<std::pair<float, HouseInfo>>* m_pLootedHousesTimers;
	HouseInfo* m_pNearestHouse;
	std::vector<HouseInfo>* m_pFoundHouses;
	std::vector<ItemInfo>* m_pItemsInFoundHouse; // Used to store items in FOV for demo purposes
	bool* m_pIsLooting = nullptr;
	std::queue<Elite::Vector2>* m_SearchWaypoints; // Used for searching houses
	std::array<ItemInfo, MAX_SLOTS>* m_pInventory;
	std::vector<GridNode>* m_pGridNodes; // Used for exploration
	int* m_pCurrentTarget;
	bool* m_pIsFleeingToHouse;
	bool* m_pIsNewHouse;
	std::array<bool, 4>* m_pLootHouseMilestones; // Used for searching houses
	bool* m_pWasBitten;
	float* m_pBittenTimeAgo;
	bool* m_pStillRunningAwayFromPurge;
	Elite::Vector2* m_pEscapePoint;
	float* m_pEvadeRadius;
	ItemInfo* m_pGrabbedItem;

	Elite::Vector2* m_CellSize;
	Elite::Vector2* m_GridSize;
};

//ENTRY
//This is the first function that is called by the host program
//The plugin returned by this function is also the plugin used by the host program
extern "C"
{
	__declspec (dllexport) IPluginBase* Register()
	{
		return new SurvivalAgentPlugin();
	}
}