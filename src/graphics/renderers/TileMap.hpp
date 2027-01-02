#pragma once

#include "scene/Component.hpp"
#include "core/utils/UUID.hpp"
#include <raylib.h>
#include <vector>
#include <string>
#include <nlohmann/json.hpp>

// Represents a single layer of tiles in the TileMap
struct TileLayer {
    std::string name;
    std::vector<int> data; // 1D array of gridWidth * gridHeight tile IDs. -1 means empty tile.
    bool isVisible;
    bool isSolid;

    TileLayer(const std::string& n, int width, int height)
        : name(n), isVisible(true), isSolid(false)
    {
        // Initialize the grid with -1 (empty)
        data.resize(width * height, -1);
    }
};

// Represents a single texture atlas (Tileset) mapped to a specific range of global IDs.
// If its texture cannot be loaded, the tileset keeps its range, so the IDs of the next ones do not shift.
struct Tileset {
    std::string name;
    UUID uuid = 0;
    Texture2D texture = {0};

    int firstTileID = 0; // The starting global ID for this specific tileset
    int tileCount = 0;   // Total number of tiles in this texture
    int columns = 0;     // Cached for fast math during rendering

    bool IsMissing() const { return texture.id == 0; }
};

// World space box of a solid tile, for the physics.
// A face is covered when the tile on its other side is solid too: nothing can touch it.
struct SolidTile {
    Rectangle rect;
    bool isLeftCovered;
    bool isRightCovered;
    bool isTopCovered;
    bool isBottomCovered;
};

// Tile layers and tilesets. Solid layers give collision rectangles to the physics.
class TileMap : public Component {
    public:
        Vector2 tileSize; // Size of a single tile in pixels (e.g., 16x16, 32x32)
        int tileSpacing; // Spacing in pixels between tiles
        int gridWidth; // Number of columns in the map
        int gridHeight; // Number of rows in the map

        bool showGrid = true; // Toggle for the TileMap's specific grid

        TileMap();
        ~TileMap();

        std::string GetName() const override;

#ifndef STANDALONE_MODE
        void OnInspector() override;
#endif

        nlohmann::json Serialize() const override;
        void Deserialize(const nlohmann::json& j) override;

        // The core rendering loop for the game view
        void Render() override;

        // TileMap Operations

        // Appends a new tileset to the map and calculates its ID range.
        // If its texture cannot be loaded, logs an error and leaves the map unchanged.
        void AddTileset(UUID uuid);

        // Adds a new tileset using a file path (Used by Python bindings)
        void AddTileset(const std::string& path);

        // Returns a read-only list of all tilesets, including the missing ones (Used by the Palette Panel)
        const std::vector<Tileset>& GetTilesets() const { return m_tilesets; }
        
        // Clears all tilesets and unloads textures
        void ClearTilesets();

        // Safely resizes the map without losing existing tile data
        void ResizeMap(int newWidth, int newHeight);

        // Adds a new empty layer on top
        void AddLayer(const std::string& name);

        // Gets a tile ID from a specific layer (-1 if out of bounds)
        int GetTile(int layerIndex, int x, int y) const;

        // Sets a tile ID on a specific layer
        void SetTile(int layerIndex, int x, int y, int tileID);

        // Fills an enclosed area of identical tiles with a new tile ID
        void FloodFill(int layerIndex, int startX, int startY, int newTileID);

        // Allows commands to save and restore full layer states.
        // SetLayerData ignores data that does not match the size of the grid.
        std::vector<int> GetLayerData(int layerIndex) const;
        void SetLayerData(int layerIndex, const std::vector<int>& data);

        // Generates a list of bounding boxes for all solid tiles in world space
        std::vector<Rectangle> GetCollisionRects() const;

        // Returns the solid tiles around a world space box, with a margin of one tile.
        // The cost depends on the size of the box, not on the size of the map.
        std::vector<SolidTile> GetSolidTilesNear(Vector2 min, Vector2 max) const;

        // Returns a read-only reference to the layers list for the UI
        const std::vector<TileLayer>& GetLayers() const { return m_layers; }

        // Draw the grid in the editor
        void RenderGrid() const;

        // Retrieves a mutable pointer to a layer by its index or name
        TileLayer* GetLayer(int index);
        TileLayer* GetLayer(const std::string& name);

    private:
        std::vector<Tileset> m_tilesets;
        std::vector<TileLayer> m_layers;

        // Helper to safely access 1D vector as 2D
        bool IsInBounds(int x, int y) const;

        // Loads the texture of a tileset if it has none, then updates its tile count and columns.
        // Returns false, without changing the tileset, if the texture cannot be loaded or the tile size is invalid.
        bool LoadTilesetTexture(Tileset& tileset) const;

        // Adds a tileset at the end of the list, right after the ID range of the previous one
        void AppendTileset(Tileset tileset);

        // Returns true if at least one solid layer has a tile in this cell. False out of bounds.
        bool IsSolidCell(int x, int y) const;
};
