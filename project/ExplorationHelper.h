struct GridNode
{
    int    row, column;
	bool   visited = false; // Flag to check if the node has been visited
	bool isNextToHouse = false;
    Elite::Vector2 center;
	Elite::Vector2 size = { 10.f, 10.f }; // Default size for the grid node
};

static uint64_t EncodeCoords(int row, int col)
{
    return (uint64_t(row) << 32) | uint32_t(col);
}


int CountBadNeighbors(const GridNode& node
    , const std::vector<GridNode>& gridNodes
    , const std::unordered_map<uint64_t, int>& coordToIndex)
{
    static constexpr int dR[4] = { -1, +1,  0,  0 };
    static constexpr int dC[4] = { 0,  0, -1, +1 };
    int badCount = 0;

    for (int i = 0; i < 4; ++i)
    {
        int nr = node.row + dR[i];
        int nc = node.column + dC[i];
        auto it = coordToIndex.find(EncodeCoords(nr, nc));
        if (it != coordToIndex.end())
        {
            const auto& neigh = gridNodes[it->second];
            if (neigh.visited && !neigh.isNextToHouse)
                ++badCount;
        }
    }
    return badCount;
}