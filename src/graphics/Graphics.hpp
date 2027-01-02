#pragma once

#include <raylib.h>
#include <string>

// Loads textures with the filter that matches the pixel art setting, and finds the visible part of the world.
class Graphics {
    public:
        // Global setting: True for crisp pixels (Nearest), False for smooth scaling (Bilinear)
        static bool pixelArtMode;

        // A smart wrapper around Raylib's LoadTexture that automatically applies the global filter
        static Texture2D LoadTextureFiltered(const std::string& path);

        // Returns the world space box seen by the active 2D camera. Call it while drawing, inside BeginMode2D.
        // With a rotated camera, the box is larger than the view. It is empty if the camera shows nothing (zoom of 0).
        static Rectangle GetVisibleWorldArea();
};
