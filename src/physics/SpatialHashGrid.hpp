#pragma once

#include <raylib.h>
#include <unordered_map>
#include <vector>
#include <utility>
#include <unordered_set>
#include "scene/GameObject.hpp"
#include "physics/PhysicsEngine.hpp"

// Custom Hasher so std::unordered_map can use a std::pair<int, int> as a Key
struct PairHash {
    std::size_t operator()(const std::pair<int, int>& p) const {
        // A simple but effective bitwise hash combining X and Y
        return std::hash<int>()(p.first) ^ (std::hash<int>()(p.second) << 1);
    }
};

// Broad phase: only objects in nearby cells are tested against each other.
class SpatialHashGrid {
    public:
        // The cell size comes from ProjectSettings::GetPhysicsCellSize().
        // Too small, an object covers many cells. Too large, a cell contains many objects.
        explicit SpatialHashGrid(float cellSize);

        // Clears the entire grid
        void Clear();

        // Calculates the Bounding Box of an object and inserts it into the overlapping cells
        void Insert(GameObject* obj, const ColliderData& data);

        // Returns all UNIQUE GameObjects in the same cells as the queried object
        std::vector<GameObject*> GetNearby(const ColliderData& data);

        // Calculates the Axis-Aligned Bounding Box (AABB) of any shape
        static void GetAABB(const ColliderData& data, Vector2& outMin, Vector2& outMax);

    private:
        float m_cellSize;
        
        // The Infinite Grid: Maps a Grid Coordinate (X, Y) to a list of GameObjects
        std::unordered_map<std::pair<int, int>, std::vector<GameObject*>, PairHash> m_cells;

        // Helper: Converts a World Position to Grid Coordinates
        std::pair<int, int> GetCellCoords(Vector2 pos) const;
};
