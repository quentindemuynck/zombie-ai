#include "stdafx.h"
#include "SurvivalAgentPlugin.h"
#include "IExamInterface.h"

using namespace std;


//Called only once, during initialization
void SurvivalAgentPlugin::Initialize(IBaseInterface* pInterface, PluginInfo& info)
{
	//Retrieving the interface
	//This interface gives you access to certain actions the AI_Framework can perform for you
	m_pInterface = static_cast<IExamInterface*>(pInterface);
	m_SteeringOutput = new SteeringPlugin_Output();
	m_pDeltaTime = new float(0.f); //Initialize the delta time pointer
	m_pScanTimer = new float(0.f); //Initialize the scan timer pointer
	m_pLootedHousesTimers = new std::vector<std::pair<float, HouseInfo>>();
	m_pNearestHouse = new HouseInfo();
	m_pFoundHouses = new std::vector<HouseInfo>();
	m_pIsLooting = new bool(false); // Initialize the looting state
	m_SearchWaypoints = new std::queue<Elite::Vector2>();
	m_pItemsInFoundHouse = new std::vector<ItemInfo>();

	CreateBlackboard();

	auto* explore = new Elite::BehaviorAction(BT_Actions::Explore);
	auto* scanSequence = new Elite::BehaviorSequence(
		{
	new Elite::BehaviorConditional(BT_Conditions::ScanTimerOver),
	new Elite::BehaviorAction(BT_Actions::ScanAround)
		});

	auto* scanAndExplore = new Elite::BehaviorSequence({
		explore,
		scanSequence
		});

	auto* houseSearch = new Elite::BehaviorSequence({
		new Elite::BehaviorAction(BT_Actions::FindNearestHouse),
		new Elite::BehaviorAction(BT_Actions::MoveToNearestHouse),
		new Elite::BehaviorAction(BT_Actions::SearchHouse),
		new Elite::BehaviorAction(BT_Actions::ExitHouse)
		});

	auto* survival = new Elite::BehaviorSelector({
	houseSearch,
	scanAndExplore
		});
	//ROOT
	auto* root = new Elite::BehaviorSequence({
		new Elite::BehaviorAction(BT_Actions::UpdateFovData),
		survival
		});


	m_pBehaviorTree = new Elite::BehaviorTree(m_Blackboard, root);

	//Information for the leaderboards!
	info.BotName = "Wanton";
	info.Student_Name = "Quentin_Demuynck"; //No special characters allowed. Highscores won't work with special characters.
	info.Student_Class = "2DAE11";
	info.LB_Password = "xzyba487!!56t";//Don't use a real password! This is only to prevent other students from overwriting your highscore!
}

//Called only once
void SurvivalAgentPlugin::DllInit()
{
	//Called when the plugin is loaded

}

//Called only once
void SurvivalAgentPlugin::DllShutdown()
{
	//Called when the plugin gets unloaded
	SAFE_DELETE(m_pBehaviorTree);
	SAFE_DELETE(m_Blackboard);
	SAFE_DELETE(m_SteeringOutput);
	SAFE_DELETE(m_pDeltaTime);
	SAFE_DELETE(m_pScanTimer);
	SAFE_DELETE(m_pLootedHousesTimers);
	SAFE_DELETE(m_pNearestHouse);
	SAFE_DELETE(m_pFoundHouses);
	SAFE_DELETE(m_pIsLooting);
	SAFE_DELETE(m_SearchWaypoints);
	SAFE_DELETE(m_pItemsInFoundHouse);
}

//Called only once, during initialization. Only works in DEBUG Mode
void SurvivalAgentPlugin::InitGameDebugParams(GameDebugParams& params)
{
	params.AutoFollowCam = true; //Automatically follow the AI? (Default = true)
	params.RenderUI = true; //Render the IMGUI Panel? (Default = true)
	params.SpawnEnemies = true; //Do you want to spawn enemies? (Default = true)
	params.EnemyCount = 20; //How many enemies? (Default = 20)
	params.GodMode = false; //GodMode > You can't die, can be useful to inspect certain behaviors (Default = false)
	params.LevelFile = "GameLevel.gppl";
	params.AutoGrabClosestItem = true; //A call to Item_Grab(...) returns the closest item that can be grabbed. (EntityInfo argument is ignored)
	params.StartingDifficultyStage = 1;
	params.InfiniteStamina = false;
	params.SpawnDebugPistol = true;
	params.SpawnDebugShotgun = true;
	params.SpawnPurgeZonesOnMiddleClick = true;
	params.PrintDebugMessages = true;
	params.ShowDebugItemNames = true;
	params.Seed = 0; //-1 = don't set seed. Any other number = fixed seed //TIP: use Seed = int(time(nullptr)) for pure randomness
}

//Only Active in DEBUG Mode
//(=Use only for Debug Purposes)
void SurvivalAgentPlugin::Update_Debug(float dt)
{
	//Demo Event Code
	//In the end your Agent should be able to walk around without external input
	if (m_pInterface->Input_IsMouseButtonUp(Elite::InputMouseButton::eLeft))
	{
		//Update_Debug target based on input
		Elite::MouseData mouseData = m_pInterface->Input_GetMouseData(Elite::InputType::eMouseButton, Elite::InputMouseButton::eLeft);
		const Elite::Vector2 pos = Elite::Vector2(static_cast<float>(mouseData.X), static_cast<float>(mouseData.Y));
		m_Target = m_pInterface->Debug_ConvertScreenToWorld(pos);
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_Space))
	{
		m_CanRun = true;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_Left))
	{
		m_AngSpeed -= Elite::ToRadians(10);
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_Right))
	{
		m_AngSpeed += Elite::ToRadians(10);
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_G))
	{
		m_GrabItem = true;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_U))
	{
		m_UseItem = true;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_R))
	{
		m_RemoveItem = true;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_X))
	{
		m_DestroyItemsInFOV = true;
	}
	else if (m_pInterface->Input_IsKeyboardKeyUp(Elite::eScancode_Space))
	{
		m_CanRun = false;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_Delete))
	{
		m_pInterface->RequestShutdown();
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_KP_Minus))
	{
		if (m_InventorySlot > 0)
			--m_InventorySlot;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_KP_Plus))
	{
		if (m_InventorySlot < 4)
			++m_InventorySlot;
	}
	else if (m_pInterface->Input_IsKeyboardKeyDown(Elite::eScancode_Q))
	{
		ItemInfo info = {};
		m_pInterface->Inventory_GetItem(m_InventorySlot, info);
		std::cout << (int)info.Type << std::endl;
	}
}

//This function calculates the new SteeringOutput, called once per frame
SteeringPlugin_Output SurvivalAgentPlugin::UpdateSteering(float dt)
{
	*m_SteeringOutput = SteeringPlugin_Output();
	*m_pDeltaTime = dt;
	*m_pScanTimer += dt; //Update the scan timer
	for (auto& houseTimer : *m_pLootedHousesTimers)
	{
		houseTimer.first += dt; //Update the looted house timers
	}

	//Use the Interface (IAssignmentInterface) to 'interface' with the AI_Framework
	auto agentInfo = m_pInterface->Agent_GetInfo();


	//Use the navmesh to calculate the next navmesh point
	//auto nextTargetPos = m_pInterface->NavMesh_GetClosestPathPoint(checkpointLocation);

	//OR, Use the mouse target
	auto nextTargetPos = m_pInterface->NavMesh_GetClosestPathPoint(m_Target);

	//FOV USAGE DEMO
	//===============

	//FOV stats = CHEAP! info about the FOV
	FOVStats stats = m_pInterface->FOV_GetStats();

	//FOV data (snapshot of the FOV of the current frame) = EXPENSIVE! returns a new vector for every call
	auto vHousesInFOV = m_pInterface->GetHousesInFOV();
	auto vEnemiesInFOV = m_pInterface->GetEnemiesInFOV();
	auto vItemsInFOV = m_pInterface->GetItemsInFOV();
	auto vPurgezonesInFOV = m_pInterface->GetPurgeZonesInFOV();

	//for (auto& zoneInfo : vPurgezonesInFOV)
	//{
	//	std::cout << "Purge Zone in FOV:" << zoneInfo.Center.x << ", "<< zoneInfo.Center.y << "---Radius: "<< zoneInfo.Radius << std::endl;
	//}

	//for (auto& enemyInfo : vEnemiesInFOV)
	//{
	//	std::cout << "Enemy in FOV:" << enemyInfo.Location.x << ", " << enemyInfo.Location.y << "---Health: " << enemyInfo.Health << std::endl;
	//}

	//for (auto& item : vItemsInFOV)
	//{
	//	std::cout << "Item in FOV:" << item.Location.x << ", " << item.Location.y << "---Value: " << item.Value << std::endl;	
	//}

	//INVENTORY USAGE DEMO
	//********************

	if (m_GrabItem)
	{
		ItemInfo item;
		//Item_Grab > When DebugParams.AutoGrabClosestItem is TRUE, the Item_Grab function returns the closest item in range
		//Keep in mind that DebugParams are only used for debugging purposes, by default this flag is FALSE
		//Otherwise, use GetEntitiesInFOV() to retrieve a vector of all entities in the FOV (EntityInfo)
		//Item_Grab gives you the ItemInfo back, based on the passed EntityHash (retrieved by GetEntitiesInFOV)
		if (m_pInterface->GrabNearestItem(item))
		{
			//Once grabbed, you can add it to a specific inventory slot
			//Slot must be empty
			m_pInterface->Inventory_AddItem(m_InventorySlot, item);
		}
	}

	if (m_UseItem)
	{
		//Use an item (make sure there is an item at the given inventory slot)
		m_pInterface->Inventory_UseItem(m_InventorySlot);
	}

	if (m_RemoveItem)
	{
		//Remove an item from a inventory slot
		m_pInterface->Inventory_RemoveItem(m_InventorySlot);
	}

	if (m_DestroyItemsInFOV)
	{
		for (auto& item : vItemsInFOV)
		{
			m_pInterface->DestroyItem(item);
		}
	}

	//Simple Seek Behaviour (towards Target)
	m_SteeringOutput->LinearVelocity = nextTargetPos - agentInfo.Position; //Desired Velocity
	m_SteeringOutput->LinearVelocity.Normalize(); //Normalize Desired Velocity
	m_SteeringOutput->LinearVelocity *= agentInfo.MaxLinearSpeed; //Rescale to Max Speed

	if (Distance(nextTargetPos, agentInfo.Position) < 2.f)
	{
		m_SteeringOutput->LinearVelocity = Elite::ZeroVector2;
	}

	//steering.AngularVelocity = m_AngSpeed; //Rotate your character to inspect the world while walking

	m_SteeringOutput->AutoOrient = true; //Setting AutoOrient to true overrides the AngularVelocity
	m_SteeringOutput->RunMode = m_CanRun; //If RunMode is True > MaxLinearSpeed is increased for a limited time (until your stamina runs out)

	//SteeringPlugin_Output is works the exact same way a SteeringBehaviour output

	//@End (Demo Purposes)

	m_GrabItem = false; //Reset State
	m_UseItem = false;
	m_RemoveItem = false;
	m_DestroyItemsInFOV = false;

	m_pBehaviorTree->Update(dt); //Update the Behavior Tree

	return *m_SteeringOutput;
}

//This function should only be used for rendering debug elements
void SurvivalAgentPlugin::Render(float dt) const
{
	//This Render function should only contain calls to Interface->Draw_... functions
	m_pInterface->Draw_SolidCircle(m_Target, .7f, { 0,0 }, { 1, 0, 0 });

	auto copy = *m_SearchWaypoints;
	while (!copy.empty())
	{
		const Elite::Vector2& waypoint = copy.front();
		m_pInterface->Draw_SolidCircle(waypoint, .2f, { 0,0 }, { 1,0,0 });
		copy.pop();
	}
}

void SurvivalAgentPlugin::CreateBlackboard()
{//Create a new Blackboard
	m_Blackboard = new Elite::Blackboard();
	m_Blackboard->AddData("Interface", m_pInterface);
	m_Blackboard->AddData("SteeringOutput", m_SteeringOutput);
	m_Blackboard->AddData("DeltaTime", m_pDeltaTime);
	m_Blackboard->AddData("ScanTimer", m_pScanTimer);
	m_Blackboard->AddData("LootedHousesTimers", m_pLootedHousesTimers);
	m_Blackboard->AddData("NearestHouse", m_pNearestHouse);
	m_Blackboard->AddData("FoundHouses", m_pFoundHouses);
	m_Blackboard->AddData("IsLooting", m_pIsLooting);
	m_Blackboard->AddData("SearchWaypoints", m_SearchWaypoints);
	m_Blackboard->AddData("ItemsInFoundHouse", m_pItemsInFoundHouse);
}


