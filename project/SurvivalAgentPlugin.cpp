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
	m_pScanTimer = new float(10.f); //Initialize the scan timer pointer
	m_pLootedHousesTimers = new std::vector<std::pair<float, HouseInfo>>();
	m_pNearestHouse = new HouseInfo();
	m_pFoundHouses = new std::vector<HouseInfo>();
	m_pIsLooting = new bool(false); // Initialize the looting state
	m_SearchWaypoints = new std::queue<Elite::Vector2>();
	m_pItemsInFoundHouse = new std::vector<ItemInfo>();
	m_pInventory = new std::array<ItemInfo, MAX_SLOTS>();
	m_pIsFleeingToHouse = new bool(false); // Initialize fleeing state
	m_pIsNewHouse = new bool(false); // Initialize new house state
	m_CellSize = new Elite::Vector2; // Set the cell size for the exploration grid
	m_GridSize = new Elite::Vector2(16.f, 16.f); 

	CreateExplorationGrid();
	m_pCurrentTarget = new int(0);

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


	auto* healSequence = new Elite::BehaviorSequence({
		new Elite::BehaviorConditional(BT_Conditions::HealthBelowLowestHealthItem),
		new Elite::BehaviorAction(BT_Actions::Heal)
		});

	auto* foodSequence = new Elite::BehaviorSequence({
		new Elite::BehaviorConditional(BT_Conditions::EnergyBelowLowestEnergyItem),
		new Elite::BehaviorAction(BT_Actions::Eat)
		});

	auto* itemUsageSelector = new Elite::BehaviorSelector({
		healSequence,
		foodSequence,
		});

	auto* itemPickupSequence = new Elite::BehaviorSequence({
		new Elite::BehaviorAction(BT_Actions::FindItems),
		new Elite::BehaviorAction(BT_Actions::PickupItems)
		});

	auto* fleeSequence = new Elite::BehaviorSequence({
		new Elite::BehaviorConditional(BT_Conditions::IsAvailableHealthBelowThreshold),
		new Elite::BehaviorAction(BT_Actions::FleeToNearestHouse),
		new Elite::BehaviorAction(BT_Actions::Attack)
		});

	auto* attackSequence = new Elite::BehaviorSequence
	(
{
		new Elite::BehaviorConditional(BT_Conditions::EnemiesInFov),
			new Elite::BehaviorSelector(
{
				new Elite::BehaviorAction(BT_Actions::Attack),
				new Elite::BehaviorAction(BT_Actions::FleeToNearestHouse)
			})
		});

	auto* escapePurgeZone = new Elite::BehaviorSequence({
		new Elite::BehaviorConditional(BT_Conditions::IsPurgeZoneInFov),
		new Elite::BehaviorAction(BT_Actions::EscapePurgeZone)
		});

	auto* survival = new Elite::BehaviorSelector({
		itemUsageSelector,
		itemPickupSequence, // Placed this before escaping the purge zone I like it risky :)
		escapePurgeZone,
		fleeSequence,
		attackSequence,
		houseSearch,
		scanAndExplore
		});

	//ROOT
	auto* root = new Elite::BehaviorSequence({
		new Elite::BehaviorAction(BT_Actions::UpdateFovData),
		new Elite::BehaviorAction(BT_Actions::RemoveEmptyItmes),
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
	SAFE_DELETE(m_pInventory);
	SAFE_DELETE(m_pGridNodes);
	SAFE_DELETE(m_pCurrentTarget);
	SAFE_DELETE(m_pIsFleeingToHouse);
	SAFE_DELETE(m_CellSize);
	SAFE_DELETE(m_pIsNewHouse);
	SAFE_DELETE(m_GridSize);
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
	params.Seed = int(time(nullptr)); //-1 = don't set seed. Any other number = fixed seed //TIP: use Seed = int(time(nullptr)) for pure randomness
	std::cout << "Seed: " << params.Seed << std::endl;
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

	for (const auto& node : *m_pGridNodes)
	{
		const Elite::Vector2& C = node.center;
		const float hx = m_CellSize->x * 0.5f;
		const float hy = m_CellSize->y * 0.5f;

		// 4 corners in (clockwise) order
		Elite::Vector2 pts[4];
		pts[0] = { C.x - hx, C.y - hy };  // bottom-left
		pts[1] = { C.x + hx, C.y - hy };  // bottom-right
		pts[2] = { C.x + hx, C.y + hy };  // top-right
		pts[3] = { C.x - hx, C.y + hy };  // top-left

		Elite::Vector3 color{ 1.0f, 0.0f, 0.0f }; // Red for unvisited nodes
		if (node.isNextToHouse)
		{
			color = { 0.0f, 0.0f, 1.0f }; // Blue for house nodes
		}
		if (node.visited)
		{
			color = { 0.0f, 1.0f, 0.0f }; // Green for visited nodes
		}
		

		// draw it (e.g. red quad at depth = 0.5f)
		m_pInterface->Draw_Polygon(pts,
			4,
			color,
			0.5f);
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
	m_Blackboard->AddData("Inventory", m_pInventory);
	m_Blackboard->AddData("GridNodes", m_pGridNodes);
	m_Blackboard->AddData("CurrentTarget", m_pCurrentTarget);
	m_Blackboard->AddData("IsFleeingToHouse", m_pIsFleeingToHouse);
	m_Blackboard->AddData("IsNewHouse", m_pIsNewHouse);
	m_Blackboard->AddData("CellSize", m_CellSize);
	m_Blackboard->AddData("GridSize", m_GridSize);
}

void SurvivalAgentPlugin::CreateExplorationGrid()
{
	// Create a grid of nodes for exploration (skipping a central "hole")
	m_pGridNodes = new std::vector<GridNode>();

	auto worldInfo = m_pInterface->World_GetInfo();

	// World dimensions (full extents)
	Elite::Vector2 worldSize = worldInfo.Dimensions;
	worldSize.x /= 1.6f;
	worldSize.y /= 1.6f; 

	constexpr int rows = 18;
	constexpr int columns = 18;
	m_GridSize->x = static_cast<float>(columns);
	m_GridSize->y = static_cast<float>(rows);

	// Clear & reserve
	m_pGridNodes->clear();
	m_pGridNodes->reserve(rows * columns);

	// Compute cell size
	Elite::Vector2 cellSize{
		worldSize.x / static_cast<float>(columns),
		worldSize.y / static_cast<float>(rows)
	};

	*m_CellSize = cellSize; // Store cell size for later use

	// Define size of the "hole" in the center (number of rows/columns to skip)
	constexpr int holeRows = 0;
	constexpr int holeColumns = 0;

	// Compute center indices
	int centerRow = rows / 2;
	int centerCol = columns / 2;

	// Compute hole bounds (inclusive)
	int rowMin = centerRow - holeRows / 2;
	int rowMax = centerRow + holeRows / 2 - 1;
	int colMin = centerCol - holeColumns / 2;
	int colMax = centerCol + holeColumns / 2 - 1;

	// Compute bottom-left corner of world
	Elite::Vector2 center = worldInfo.Center;
	//center.y -= 50.0f; // Adjust center to match the bottom-left corner of the world
	Elite::Vector2 bottomLeft = center  - (worldSize * 0.5f);

	for (int row = 0; row < rows; ++row)
	{
		for (int col = 0; col < columns; ++col)
		{
			// Skip cells inside the central hole
			if (row >= rowMin && row <= rowMax && col >= colMin && col <= colMax)
				continue;

			GridNode node;
			node.row = row;
			node.column = col;
			node.size = cellSize; // Set the size of the node

			// Compute world-space center for this cell
			node.center = {
				bottomLeft.x + (col + 0.5f) * cellSize.x,
				bottomLeft.y + (row + 0.5f) * cellSize.y
			};

			m_pGridNodes->push_back(node);
		}
	}


}


