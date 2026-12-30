#pragma once

#include "scene/GameObject.hpp"
#include <raylib.h>
#include "physics/colliders/Collision2D.hpp"
#include "physics/colliders/ColliderData.hpp"

class Scene;
class RectCollider;
class Transform2d;
struct SolidTile;

// Custom SAT solver, run by the Scene at a fixed rate. Exposed to Python as Physics.
class PhysicsEngine {
    public:
        // Advances the simulation by one fixed step. Called by Scene, zero or more times per frame.
        static void Step(Scene& scene, float fixedDeltaTime);

        // Casts a ray against the RectColliders and tilemaps in the scene.
        // Returns the closest hit, if any. A RectCollider that contains the origin is ignored,
        // so that an object can cast a ray from its own position.
        static RaycastHit Raycast(Scene& scene, Vector2 origin, Vector2 direction, float maxDistance);

        // Draws the collision boxes for debugging purposes
        static void RenderDebug(Scene& scene, bool showPersistent = true);

    private:
        // Inactive objects and objects waiting for destruction do not take part in the physics
        static bool IsSimulated(const GameObject& obj);
    
        // Helper function to calculate AABB overlap and push objects apart
        static bool ResolveCollision(GameObject* objA, GameObject* objB, Vector2& outNormalA, Vector2& outNormalB);

        // Pushes an object out of the solid tiles of a TileMap, the shallowest contact first.
        // Returns the normal of each contact. A trigger is not pushed: it gets one null normal per touched tile.
        static std::vector<Vector2> ResolveTileCollisions(GameObject* obj, const std::vector<SolidTile>& tiles);

        // Helper to check line vs AABB intersection
        static bool CheckLineBoxIntersection(Vector2 p1, Vector2 p2, Rectangle box, Vector2& hitPoint, Vector2& hitNormal);

        // Transforms a RectCollider into 4 rotated vertices in global space
        static std::vector<Vector2> GetColliderVertices(RectCollider* col, Transform2d* t);

        // Generic method that returns the global vertices of ANY collider attached to the object
        static bool GetObjectColliderData(GameObject* obj, ColliderData& outData);

        // Finds the mathematical center of a polygon
        static Vector2 GetPolygonCenter(const std::vector<Vector2>& vertices);
        
        // Projects a polygon onto a given axis to get the min and max points of the "shadow"
        static void ProjectPolygon(const std::vector<Vector2>& vertices, Vector2 axis, float& min, float& max);
        
        static Vector2 ClosestPointOnLineSegment(Vector2 p, Vector2 a, Vector2 b);
        
        // The pure SAT Algorithm: returns true if there is a collision, and populates outMTV with the push vector
        static bool SATCollision(const std::vector<Vector2>& polyA, const std::vector<Vector2>& polyB, Vector2& outMTV);

        // Handles collisions between two perfect circles
        static bool CircleCircleCollision(const ColliderData& circleA, const ColliderData& circleB, Vector2& outMTV);
        
        // Handles collisions between a polygon and a perfect circle using modified SAT
        static bool SATPolygonCircleCollision(const ColliderData& poly, const ColliderData& circle, Vector2& outMTV);

        static bool CapsuleCircleCollision(const ColliderData& cap, const ColliderData& circ, Vector2& outMTV);
        static bool SATPolygonCapsuleCollision(const ColliderData& poly, const ColliderData& cap, Vector2& outMTV);
        static bool CapsuleCapsuleCollision(const ColliderData& capA, const ColliderData& capB, Vector2& outMTV);
};
