struct GridNode
{
    int    row, column;
	bool   visited = false; // Flag to check if the node has been visited
	bool isNextToHouse = false;
    Elite::Vector2 center;
	Elite::Vector2 size = { 10.f, 10.f }; // Default size for the grid node
};