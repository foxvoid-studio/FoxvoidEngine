#include "PhysicsEngine.hpp"
#include "math/Transform2d.hpp"
#include "physics/RigidBody2d.hpp"
#include "physics/colliders/RectCollider.hpp"
#include "graphics/Graphics.hpp"
#include "graphics/renderers/TileMap.hpp"
#include "scene/Scene.hpp"
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include "physics/colliders/PolygonCollider.hpp"
#include "physics/colliders/CircleCollider.hpp"
#include "physics/colliders/CapsuleCollider.hpp"
#include "physics/SpatialHashGrid.hpp"
#include "core/utils/ProjectSettings.hpp"

namespace {
    // Contacts solved per object, TileMap and step. A corner needs two.
    constexpr int MAX_TILE_CONTACTS = 8;

    // Result of a test between a collider and a solid tile
    struct TileContact {
        bool isTouching = false;
        Vector2 normal = { 0.0f, 0.0f }; // Direction that pushes the collider out of the tile
        float depth = std::numeric_limits<float>::infinity(); // Infinite if every way out is covered
    };

    // Position, along a direction, of the point of the collider that is the furthest behind
    float GetBackOfCollider(const ColliderData& data, Vector2 direction) {
        if (data.shapeType == ColliderShape::Circle) {
            return Vector2DotProduct(data.center, direction) - data.radius;
        }
        if (data.shapeType == ColliderShape::Capsule) {
            return std::min(Vector2DotProduct(data.p1, direction), Vector2DotProduct(data.p2, direction)) - data.radius;
        }

        float back = std::numeric_limits<float>::infinity();
        for (Vector2 vertex : data.vertices) back = std::min(back, Vector2DotProduct(vertex, direction));
        return back;
    }

    // Tests a push direction. Returns false if it separates the collider from the tile: they do not touch.
    // Otherwise, keeps the direction in the contact if it is the shortest way out so far.
    bool TestPushDirection(const ColliderData& data, const SolidTile& tile, Vector2 direction, TileContact& contact) {
        const Rectangle& rect = tile.rect;
        Vector2 frontCorner = {
            direction.x > 0.0f ? rect.x + rect.width : rect.x,
            direction.y > 0.0f ? rect.y + rect.height : rect.y
        };

        float depth = Vector2DotProduct(frontCorner, direction) - GetBackOfCollider(data, direction);
        if (depth <= 0.0f) return false;

        // Never push through a covered face: the object would enter the next tile.
        // The tolerance ignores the rounding errors of a rotated collider.
        constexpr float TOLERANCE = 0.0001f;
        bool isBlocked = (direction.x < -TOLERANCE && tile.isLeftCovered)
            || (direction.x > TOLERANCE && tile.isRightCovered)
            || (direction.y < -TOLERANCE && tile.isTopCovered)
            || (direction.y > TOLERANCE && tile.isBottomCovered);

        if (!isBlocked && depth < contact.depth) {
            contact.depth = depth;
            contact.normal = direction;
        }
        return true;
    }

    // Same as above, for both directions of an axis of any length
    bool TestPushAxis(const ColliderData& data, const SolidTile& tile, Vector2 axis, TileContact& contact) {
        if (Vector2LengthSqr(axis) < 0.000001f) return true;

        Vector2 direction = Vector2Normalize(axis);
        return TestPushDirection(data, tile, direction, contact)
            && TestPushDirection(data, tile, Vector2Negate(direction), contact);
    }

    // SAT test between a collider and a solid tile, limited to the faces that are not covered
    TileContact GetTileContact(const ColliderData& data, const SolidTile& tile) {
        TileContact contact;

        // 1. The faces of the tile. They come first: they rule out most of the tiles.
        for (Vector2 direction : { Vector2{ -1.0f, 0.0f }, Vector2{ 1.0f, 0.0f }, Vector2{ 0.0f, -1.0f }, Vector2{ 0.0f, 1.0f } }) {
            if (!TestPushDirection(data, tile, direction, contact)) return {};
        }

        // 2. The edges of the collider
        if (data.shapeType == ColliderShape::Polygon) {
            for (size_t i = 0; i < data.vertices.size(); ++i) {
                Vector2 edge = Vector2Subtract(data.vertices[(i + 1) % data.vertices.size()], data.vertices[i]);
                if (!TestPushAxis(data, tile, { -edge.y, edge.x }, contact)) return {};
            }
        }
        else if (data.shapeType == ColliderShape::Capsule) {
            Vector2 segment = Vector2Subtract(data.p2, data.p1);
            if (!TestPushAxis(data, tile, { -segment.y, segment.x }, contact)) return {};
        }

        // 3. The round parts of the collider, against the closest corner of the tile
        if (data.shapeType != ColliderShape::Polygon) {
            bool isCircle = data.shapeType == ColliderShape::Circle;
            const Rectangle& rect = tile.rect;

            for (Vector2 center : { isCircle ? data.center : data.p1, isCircle ? data.center : data.p2 }) {
                Vector2 corner = {
                    center.x > rect.x + rect.width / 2.0f ? rect.x + rect.width : rect.x,
                    center.y > rect.y + rect.height / 2.0f ? rect.y + rect.height : rect.y
                };
                if (!TestPushAxis(data, tile, Vector2Subtract(center, corner), contact)) return {};
            }
        }

        contact.isTouching = true;
        return contact;
    }
}

bool PhysicsEngine::IsSimulated(const GameObject& obj) {
    return !obj.IsPendingDestroy() && obj.IsActiveInHierarchy();
}

void PhysicsEngine::Step(Scene& scene, float fixedDeltaTime) {
    const auto& gameObjects = scene.GetGameObjects();
    const Vector2 gravity = ProjectSettings::GetGravity();

    // Step 1: Integration (Apply Gravity and Velocity)
    for (const auto& go : gameObjects) {
        if (!IsSimulated(*go)) continue;

        auto rb = go->GetComponent<RigidBody2d>();
        auto transform = go->GetComponent<Transform2d>();

        if (rb && transform && !rb->isKinematic) {
            rb->isGrounded = false;
            rb->velocity.x += gravity.x * rb->gravityScale * fixedDeltaTime;
            rb->velocity.y += gravity.y * rb->gravityScale * fixedDeltaTime;

            Vector2 globalPos = transform->GetGlobalPosition();
            globalPos.x += rb->velocity.x * fixedDeltaTime;
            globalPos.y += rb->velocity.y * fixedDeltaTime;
            transform->SetGlobalPosition(globalPos);
        }
    }

    // Step 2: Build the Spatial Hash Grid for this step
    SpatialHashGrid grid(ProjectSettings::GetPhysicsCellSize());
    
    // We store the data we extract so we don't have to extract it twice
    std::vector<std::pair<GameObject*, ColliderData>> physicsObjects;

    // TileMaps are already grids: their tiles are looked up directly, without the Spatial Hash Grid
    std::vector<std::pair<GameObject*, TileMap*>> tileMaps;

    for (const auto& go : gameObjects) {
        if (!IsSimulated(*go)) continue;

        ColliderData data;
        if (GetObjectColliderData(go.get(), data)) {
            grid.Insert(go.get(), data);
            physicsObjects.push_back({go.get(), data});
        }

        if (auto tileMap = go->GetComponent<TileMap>()) {
            tileMaps.push_back({ go.get(), tileMap });
        }
    }

    std::vector<std::pair<GameObject*, Collision2D>> collisionEvents;

    // Step 3: Collision resolution using the Broadphase
    // Notice how we ONLY loop through physicsObjects now!
    for (size_t i = 0; i < physicsObjects.size(); ++i) {
        GameObject* objA = physicsObjects[i].first;
        ColliderData& dataA = physicsObjects[i].second;

        // BROADPHASE MAGIC: Get only objects in the same or adjacent cells!
        std::vector<GameObject*> nearbyObjects = grid.GetNearby(dataA);

        for (GameObject* objB : nearbyObjects) {
            // To prevent testing A vs B, then B vs A later, we enforce a strict memory address order.
            // It also prevents self-collision.
            if (objA >= objB) continue;

            Vector2 normalA = { 0.0f, 0.0f };
            Vector2 normalB = { 0.0f, 0.0f };

            if (ResolveCollision(objA, objB, normalA, normalB)) {
                collisionEvents.push_back({ objA, Collision2D{ objB, normalA } });
                collisionEvents.push_back({ objB, Collision2D{ objA, normalB } });
            }
        }

        // The solid tiles come last, so that another object cannot leave A inside a wall
        for (const auto& [tileMapObject, tileMap] : tileMaps) {
            if (tileMapObject == objA) continue;

            // Read the collider again: the collisions above may have moved the object
            ColliderData currentData;
            if (!GetObjectColliderData(objA, currentData)) break;

            Vector2 min, max;
            SpatialHashGrid::GetAABB(currentData, min, max);

            for (Vector2 normal : ResolveTileCollisions(objA, tileMap->GetSolidTilesNear(min, max))) {
                collisionEvents.push_back({ objA, Collision2D{ nullptr, normal } });
            }
        }
    }

    // Step 4: Record the result of the step for the interpolation.
    // It must happen before the events: a script that moves an object in on_collision teleports it.
    for (const auto& go : gameObjects) {
        auto rb = go->GetComponent<RigidBody2d>();
        auto transform = go->GetComponent<Transform2d>();
        if (rb && transform) rb->EndStep(transform->position);
    }

    // Step 5: Dispatch events to scripts
    for (const auto& event : collisionEvents) {
        event.first->OnCollision(event.second);
    }
}

bool PhysicsEngine::ResolveCollision(GameObject* objA, GameObject* objB, Vector2& outNormalA, Vector2& outNormalB) {
    ColliderData dataA, dataB;

    if (!GetObjectColliderData(objA, dataA)) return false;
    if (!GetObjectColliderData(objB, dataB)) return false;

    Vector2 mtv;
    bool hasCollision = false;

    // Collision Dispatcher
    if (dataA.shapeType == ColliderShape::Polygon && dataB.shapeType == ColliderShape::Polygon) {
        hasCollision = SATCollision(dataA.vertices, dataB.vertices, mtv);
    } 
    else if (dataA.shapeType == ColliderShape::Circle && dataB.shapeType == ColliderShape::Circle) {
        hasCollision = CircleCircleCollision(dataA, dataB, mtv);
    } 
    else if (dataA.shapeType == ColliderShape::Capsule && dataB.shapeType == ColliderShape::Capsule) {
        hasCollision = CapsuleCapsuleCollision(dataA, dataB, mtv);
    }
    else if (dataA.shapeType == ColliderShape::Polygon && dataB.shapeType == ColliderShape::Circle) {
        hasCollision = SATPolygonCircleCollision(dataA, dataB, mtv);
    } 
    else if (dataA.shapeType == ColliderShape::Circle && dataB.shapeType == ColliderShape::Polygon) {
        hasCollision = SATPolygonCircleCollision(dataB, dataA, mtv);
        if (hasCollision) mtv = {-mtv.x, -mtv.y}; 
    }
    else if (dataA.shapeType == ColliderShape::Polygon && dataB.shapeType == ColliderShape::Capsule) {
        hasCollision = SATPolygonCapsuleCollision(dataA, dataB, mtv);
    } 
    else if (dataA.shapeType == ColliderShape::Capsule && dataB.shapeType == ColliderShape::Polygon) {
        hasCollision = SATPolygonCapsuleCollision(dataB, dataA, mtv);
        if (hasCollision) mtv = {-mtv.x, -mtv.y}; 
    }
    else if (dataA.shapeType == ColliderShape::Capsule && dataB.shapeType == ColliderShape::Circle) {
        hasCollision = CapsuleCircleCollision(dataA, dataB, mtv);
    }
    else if (dataA.shapeType == ColliderShape::Circle && dataB.shapeType == ColliderShape::Capsule) {
        hasCollision = CapsuleCircleCollision(dataB, dataA, mtv);
        if (hasCollision) mtv = {-mtv.x, -mtv.y}; 
    }
    
    if (hasCollision) {
        if (dataA.isTrigger || dataB.isTrigger) {
            outNormalA = { 0.0f, 0.0f };
            outNormalB = { 0.0f, 0.0f };
            return true;
        }

        auto tA = objA->GetComponent<Transform2d>();
        auto tB = objB->GetComponent<Transform2d>();
        auto rbA = objA->GetComponent<RigidBody2d>();
        auto rbB = objB->GetComponent<RigidBody2d>();

        bool isKinematicA = !rbA || rbA->isKinematic;
        bool isKinematicB = !rbB || rbB->isKinematic;

        if (isKinematicA && isKinematicB) return true;

        // The collision normal is simply the direction of the MTV
        Vector2 normal = Vector2Normalize(mtv);
        outNormalA = {-normal.x, -normal.y};
        outNormalB = normal;

        // Check the push direction (outNormal) instead of the raw MTV direction
        // In Raylib, negative Y is upwards. If outNormal pushes the object UP, it's grounded.
        if (outNormalA.y < -0.5f && rbA) rbA->isGrounded = true;
        if (outNormalB.y < -0.5f && rbB) rbB->isGrounded = true;

        Vector2 posA = tA->GetGlobalPosition();
        Vector2 posB = tB->GetGlobalPosition();

        if (!isKinematicA && isKinematicB) {
            tA->SetGlobalPosition(Vector2Subtract(posA, mtv));
            
            // Axis-dependent velocity cancellation to avoid sticking to walls
            if (rbA) { 
                if (std::abs(outNormalA.x) > 0.5f) rbA->velocity.x = 0;
                if (std::abs(outNormalA.y) > 0.5f) rbA->velocity.y = 0;
            }
        } 
        else if (isKinematicA && !isKinematicB) {
            tB->SetGlobalPosition(Vector2Add(posB, mtv));
            
            if (rbB) { 
                if (std::abs(outNormalB.x) > 0.5f) rbB->velocity.x = 0;
                if (std::abs(outNormalB.y) > 0.5f) rbB->velocity.y = 0;
            }
        } 
        else {
            // Split mass: push both objects away from each other equally
            tA->SetGlobalPosition(Vector2Subtract(posA, {mtv.x * 0.5f, mtv.y * 0.5f}));
            tB->SetGlobalPosition(Vector2Add(posB, {mtv.x * 0.5f, mtv.y * 0.5f}));
            
            if (rbA) { 
                if (std::abs(outNormalA.x) > 0.5f) rbA->velocity.x = 0;
                if (std::abs(outNormalA.y) > 0.5f) rbA->velocity.y = 0;
            }
            if (rbB) { 
                if (std::abs(outNormalB.x) > 0.5f) rbB->velocity.x = 0;
                if (std::abs(outNormalB.y) > 0.5f) rbB->velocity.y = 0;
            }
        }

        return true;
    }
    return false;
}

std::vector<Vector2> PhysicsEngine::ResolveTileCollisions(GameObject* obj, const std::vector<SolidTile>& tiles) {
    std::vector<Vector2> normals;

    ColliderData data;
    if (!GetObjectColliderData(obj, data)) return normals;

    if (data.isTrigger) {
        for (const SolidTile& tile : tiles) {
            if (GetTileContact(data, tile).isTouching) normals.push_back({ 0.0f, 0.0f });
        }
        return normals;
    }

    auto transform = obj->GetComponent<Transform2d>();
    auto rb = obj->GetComponent<RigidBody2d>();
    if (!rb || rb->isKinematic) return normals;

    // The shallowest contact is the surface that the object has just crossed. Solving it first often
    // solves the others: in a corner, the deepest contact could push the object through the wall.
    for (int i = 0; i < MAX_TILE_CONTACTS; ++i) {
        TileContact contact;
        for (const SolidTile& tile : tiles) {
            TileContact candidate = GetTileContact(data, tile);
            if (candidate.isTouching && candidate.depth < contact.depth) contact = candidate;
        }

        // No contact left, or the object is buried under tiles whose faces are all covered
        if (!contact.isTouching) break;

        Vector2 normal = contact.normal;
        transform->SetGlobalPosition(Vector2Add(transform->GetGlobalPosition(), Vector2Scale(normal, contact.depth)));
        normals.push_back(normal);

        // Only cancel the velocity that goes into the surface: an object that
        // jumps past the top of a wall touches its corner while moving away from it
        if (normal.y < -0.5f && rb->velocity.y >= 0.0f) rb->isGrounded = true;
        if (std::abs(normal.x) > 0.5f && rb->velocity.x * normal.x < 0.0f) rb->velocity.x = 0.0f;
        if (std::abs(normal.y) > 0.5f && rb->velocity.y * normal.y < 0.0f) rb->velocity.y = 0.0f;

        // The object has moved
        if (!GetObjectColliderData(obj, data)) break;
    }

    return normals;
}

void PhysicsEngine::RenderDebug(Scene& scene, bool showPersistent) {
    const auto& gameObjects = scene.GetGameObjects();

    const Rectangle view = Graphics::GetVisibleWorldArea();
    const Vector2 viewMin = { view.x, view.y };
    const Vector2 viewMax = { view.x + view.width, view.y + view.height };

    for (const auto& go : gameObjects) {
        if (!IsSimulated(*go)) continue;
        if (!showPersistent && go->IsPersistentInHierarchy()) continue;

        ColliderData data;
        if (GetObjectColliderData(go.get(), data)) {
            Color debugColor = data.isTrigger ? YELLOW : GREEN;
            
            if (data.shapeType == ColliderShape::Polygon) {
                for (size_t i = 0; i < data.vertices.size(); i++) {
                    DrawLineEx(data.vertices[i], data.vertices[(i + 1) % data.vertices.size()], 2.0f, debugColor);
                }
            } 
            else if (data.shapeType == ColliderShape::Circle) {
                // Draw a perfect circle outline
                DrawCircleLines(data.center.x, data.center.y, data.radius, debugColor);
                
                // Draw a line indicating the rotation of the circle
                if (auto t = go->GetComponent<Transform2d>()) {
                    float rot = t->GetGlobalRotation() * DEG2RAD;
                    Vector2 rotLineEnd = {
                        data.center.x + std::cos(rot) * data.radius,
                        data.center.y + std::sin(rot) * data.radius
                    };
                    DrawLineEx(data.center, rotLineEnd, 2.0f, debugColor);
                }
            }
            else if (data.shapeType == ColliderShape::Capsule) {
                // Draw the two end circles
                DrawCircleLines(data.p1.x, data.p1.y, data.radius, debugColor);
                DrawCircleLines(data.p2.x, data.p2.y, data.radius, debugColor);
                
                // Draw the two side lines connecting the circles
                Vector2 edge = Vector2Subtract(data.p2, data.p1);
                Vector2 normal = Vector2Normalize({-edge.y, edge.x});
                Vector2 offsetLeft = Vector2Scale(normal, data.radius);
                Vector2 offsetRight = Vector2Scale(normal, -data.radius);
                
                DrawLineEx(Vector2Add(data.p1, offsetLeft), Vector2Add(data.p2, offsetLeft), 2.0f, debugColor);
                DrawLineEx(Vector2Add(data.p1, offsetRight), Vector2Add(data.p2, offsetRight), 2.0f, debugColor);
            }

            if (auto t = go->GetComponent<Transform2d>()) {
                Vector2 pos = t->GetGlobalPosition();
                DrawLine(pos.x - 5, pos.y, pos.x + 5, pos.y, RED);
                DrawLine(pos.x, pos.y - 5, pos.x, pos.y + 5, RED);
            }
        }

        // Draw TileMap Solid Layers Geometry, only where the camera can see it
        if (auto tileMap = go->GetComponent<TileMap>()) {
            for (const SolidTile& tile : tileMap->GetSolidTilesNear(viewMin, viewMax)) {
                DrawRectangleLinesEx(tile.rect, 1.5f, SKYBLUE);
            }
        }
    }
}

// A simple implementation of Line-vs-AABB using Raylib maths
bool PhysicsEngine::CheckLineBoxIntersection(Vector2 p1, Vector2 p2, Rectangle box, Vector2& hitPoint, Vector2& hitNormal) {
    // We use Raylib's internal CheckCollisionLines to test the ray against the 4 edges of the box.
    // We keep the intersection that is closest to p1.
    
    Vector2 boxCorners[4] = {
        { box.x, box.y },                           // Top-Left
        { box.x + box.width, box.y },               // Top-Right
        { box.x + box.width, box.y + box.height },  // Bottom-Right
        { box.x, box.y + box.height }               // Bottom-Left
    };
    
    Vector2 boxNormals[4] = {
        { 0, -1 }, // Top edge normal
        { 1, 0 },  // Right edge normal
        { 0, 1 },  // Bottom edge normal
        { -1, 0 }  // Left edge normal
    };

    bool hitSomething = false;
    float closestDist = std::numeric_limits<float>::infinity();

    for (int i = 0; i < 4; i++) {
        Vector2 edgeStart = boxCorners[i];
        Vector2 edgeEnd = boxCorners[(i + 1) % 4];
        Vector2 currentHitPoint;

        // CheckCollisionLines returns true if the two line segments cross
        if (CheckCollisionLines(p1, p2, edgeStart, edgeEnd, &currentHitPoint)) {
            float dist = Vector2Distance(p1, currentHitPoint);
            if (dist < closestDist) {
                closestDist = dist;
                hitPoint = currentHitPoint;
                hitNormal = boxNormals[i];
                hitSomething = true;
            }
        }
    }
    return hitSomething;
}

RaycastHit PhysicsEngine::Raycast(Scene& scene, Vector2 origin, Vector2 direction, float maxDistance) {
    RaycastHit result = { false, nullptr, {0,0}, {0,0}, maxDistance };
    
    // Normalize direction to be safe
    direction = Vector2Normalize(direction);
    Vector2 destination = { origin.x + direction.x * maxDistance, origin.y + direction.y * maxDistance };

    float closestHitDist = maxDistance;

    // Check GameObjects (RectColliders)
    for (const auto& go : scene.GetGameObjects()) {
        if (!IsSimulated(*go)) continue;

        auto col = go->GetComponent<RectCollider>();
        auto t = go->GetComponent<Transform2d>();
        
        // Skip triggers if you want, or add a parameter to the function to include them!
        if (!col || !t || col->isTrigger) continue;

        Vector2 pos = t->GetGlobalPosition();
        Vector2 scale = t->GetGlobalScale();

        float scaledWidth = col->size.x * std::abs(scale.x);
        float scaledHeight = col->size.y * std::abs(scale.y);
        Rectangle rec = {
            (pos.x + col->offset.x) - (scaledWidth / 2.0f),
            (pos.y + col->offset.y) - (scaledHeight / 2.0f),
            scaledWidth,
            scaledHeight
        };

        // The ray starts inside this collider, most often the one of the object that casts it.
        // CheckCollisionPointRec is not used here: it excludes the right and bottom edges.
        if (origin.x >= rec.x && origin.x <= rec.x + rec.width
            && origin.y >= rec.y && origin.y <= rec.y + rec.height) continue;

        Vector2 hitPoint, hitNormal;
        if (CheckLineBoxIntersection(origin, destination, rec, hitPoint, hitNormal)) {
            float dist = Vector2Distance(origin, hitPoint);
            if (dist < closestHitDist) {
                closestHitDist = dist;
                result.hit = true;
                result.collider = go.get();
                result.point = hitPoint;
                result.normal = hitNormal;
                result.distance = dist;
            }
        }
    }

    // Check TileMaps
    for (const auto& go : scene.GetGameObjects()) {
        if (!IsSimulated(*go)) continue;

        if (auto tileMap = go->GetComponent<TileMap>()) {
            
            // Get all solid blocks from this specific TileMap
            std::vector<Rectangle> solidTiles = tileMap->GetCollisionRects();
            
            for (const Rectangle& tileRect : solidTiles) {
                Vector2 hitPoint, hitNormal;
                
                // Test the ray against this specific tile
                if (CheckLineBoxIntersection(origin, destination, tileRect, hitPoint, hitNormal)) {
                    float dist = Vector2Distance(origin, hitPoint);
                    
                    // Same logic: keep it if it's the closest thing hit so far
                    if (dist < closestHitDist) {
                        closestHitDist = dist;
                        result.hit = true;
                        
                        // We associate the hit with the GameObject that owns the TileMap
                        result.collider = go.get(); 
                        result.point = hitPoint;
                        result.normal = hitNormal;
                        result.distance = dist;
                    }
                }
            }
        }
    }

    return result;
}

std::vector<Vector2> PhysicsEngine::GetColliderVertices(RectCollider* col, Transform2d* t) {
    std::vector<Vector2> vertices(4);
    
    Vector2 pos = t->GetGlobalPosition();
    Vector2 scale = t->GetGlobalScale();
    float rot = t->GetGlobalRotation() * DEG2RAD; // Raylib DEG2RAD macro converts degrees to radians
    
    float cosR = std::cos(rot);
    float sinR = std::sin(rot);
    
    float sw = col->size.x * std::abs(scale.x);
    float sh = col->size.y * std::abs(scale.y);
    float ox = col->offset.x * std::abs(scale.x);
    float oy = col->offset.y * std::abs(scale.y);

    // The 4 local corners centered around the origin (0,0)
    Vector2 localPoints[4] = {
        {-sw / 2.0f + ox, -sh / 2.0f + oy}, // Top-Left
        { sw / 2.0f + ox, -sh / 2.0f + oy}, // Top-Right
        { sw / 2.0f + ox,  sh / 2.0f + oy}, // Bottom-Right
        {-sw / 2.0f + ox,  sh / 2.0f + oy}  // Bottom-Left
    };

    // Apply the rotation matrix and translate to the global position
    for(int i = 0; i < 4; i++) {
        vertices[i].x = pos.x + (localPoints[i].x * cosR - localPoints[i].y * sinR);
        vertices[i].y = pos.y + (localPoints[i].x * sinR + localPoints[i].y * cosR);
    }
    return vertices;
}

bool PhysicsEngine::GetObjectColliderData(GameObject* obj, ColliderData& outData) {
    auto t = obj->GetComponent<Transform2d>();
    if (!t) return false;

    // 1. Standard RectCollider
    if (auto rectCol = obj->GetComponent<RectCollider>()) {
        outData.shapeType = ColliderShape::Polygon;
        outData.vertices = GetColliderVertices(rectCol, t);
        outData.isTrigger = rectCol->isTrigger;
        return true;
    }

    // 2. Custom PolygonCollider
    if (auto polyCol = obj->GetComponent<PolygonCollider>()) {
        outData.shapeType = ColliderShape::Polygon;
        outData.vertices.clear();
        outData.vertices.reserve(polyCol->localVertices.size());
        
        Vector2 pos = t->GetGlobalPosition();
        Vector2 scale = t->GetGlobalScale();
        float rot = t->GetGlobalRotation() * DEG2RAD;
        float cosR = std::cos(rot);
        float sinR = std::sin(rot);
        
        for (const auto& localV : polyCol->localVertices) {
            float sx = (localV.x + polyCol->offset.x) * std::abs(scale.x);
            float sy = (localV.y + polyCol->offset.y) * std::abs(scale.y);
            float gx = pos.x + (sx * cosR - sy * sinR);
            float gy = pos.y + (sx * sinR + sy * cosR);
            outData.vertices.push_back({gx, gy});
        }
        
        outData.isTrigger = polyCol->isTrigger;
        return true;
    }

    // 3. Perfect CircleCollider
    if (auto circleCol = obj->GetComponent<CircleCollider>()) {
        outData.shapeType = ColliderShape::Circle;
        outData.isTrigger = circleCol->isTrigger;
        
        Vector2 pos = t->GetGlobalPosition();
        Vector2 scale = t->GetGlobalScale();
        
        // The circle's global center must account for scale, rotation, and offset
        float rot = t->GetGlobalRotation() * DEG2RAD;
        float scaledOffsetX = circleCol->offset.x * std::abs(scale.x);
        float scaledOffsetY = circleCol->offset.y * std::abs(scale.y);
        
        outData.center.x = pos.x + (scaledOffsetX * std::cos(rot) - scaledOffsetY * std::sin(rot));
        outData.center.y = pos.y + (scaledOffsetX * std::sin(rot) + scaledOffsetY * std::cos(rot));
        
        // Circles can't have non-uniform scale easily. We take the largest scale axis.
        float maxScale = std::max(std::abs(scale.x), std::abs(scale.y));
        outData.radius = circleCol->radius * maxScale;
        
        return true;
    }

    // 4. CapsuleCollider
    if (auto capCol = obj->GetComponent<CapsuleCollider>()) {
        outData.shapeType = ColliderShape::Capsule;
        outData.isTrigger = capCol->isTrigger;
        
        Vector2 pos = t->GetGlobalPosition();
        Vector2 scale = t->GetGlobalScale();
        float rot = t->GetGlobalRotation() * DEG2RAD;
        
        float maxScale = std::max(std::abs(scale.x), std::abs(scale.y));
        outData.radius = capCol->radius * maxScale;
        
        // The core line segment length is the total height minus the two circles at the ends
        float segmentLen = std::max(0.0f, capCol->height - 2.0f * capCol->radius) * std::abs(scale.y);
        float halfLen = segmentLen / 2.0f;
        
        float ox = capCol->offset.x * std::abs(scale.x);
        float oy = capCol->offset.y * std::abs(scale.y);
        float cx = pos.x + (ox * std::cos(rot) - oy * std::sin(rot));
        float cy = pos.y + (ox * std::sin(rot) + oy * std::cos(rot));
        
        // Apply rotation to the top and bottom points of the inner segment
        outData.p1 = { cx + halfLen * std::sin(rot), cy - halfLen * std::cos(rot) }; // Top point
        outData.p2 = { cx - halfLen * std::sin(rot), cy + halfLen * std::cos(rot) }; // Bottom point
        
        return true;
    }

    return false;
}

Vector2 PhysicsEngine::GetPolygonCenter(const std::vector<Vector2>& vertices) {
    Vector2 center = {0, 0};
    for (const auto& v : vertices) {
        center.x += v.x;
        center.y += v.y;
    }
    center.x /= vertices.size();
    center.y /= vertices.size();
    return center;
}

void PhysicsEngine::ProjectPolygon(const std::vector<Vector2>& vertices, Vector2 axis, float& min, float& max) {
    min = Vector2DotProduct(vertices[0], axis);
    max = min;
    for (size_t i = 1; i < vertices.size(); i++) {
        float projection = Vector2DotProduct(vertices[i], axis);
        if (projection < min) min = projection;
        if (projection > max) max = projection;
    }
}

bool PhysicsEngine::SATCollision(const std::vector<Vector2>& polyA, const std::vector<Vector2>& polyB, Vector2& outMTV) {
    float minOverlap = std::numeric_limits<float>::infinity();
    Vector2 smallestAxis = {0, 0};

    std::vector<std::vector<Vector2>> polygons = {polyA, polyB};

    // For each polygon...
    for (int p = 0; p < 2; p++) {
        const auto& poly = polygons[p];
        
        // ... test the normal of each edge
        for (size_t i = 0; i < poly.size(); i++) {
            Vector2 p1 = poly[i];
            Vector2 p2 = poly[(i + 1) % poly.size()];
            
            // Edge vector
            Vector2 edge = Vector2Subtract(p2, p1);
            // The normal is the perpendicular vector to the edge (flipped x and y)
            Vector2 normal = Vector2Normalize({-edge.y, edge.x});

            float minA, maxA, minB, maxB;
            ProjectPolygon(polyA, normal, minA, maxA);
            ProjectPolygon(polyB, normal, minB, maxB);

            // If there is a gap on this axis, THEN THERE IS NO COLLISION AT ALL!
            if (minA >= maxB || minB >= maxA) {
                return false;
            }

            // Calculate the actual overlap depth
            float overlap = std::min(maxA, maxB) - std::max(minA, minB);
            
            // Keep track of the axis with the smallest overlap (Minimum Translation Vector)
            if (overlap < minOverlap) {
                minOverlap = overlap;
                smallestAxis = normal;
            }
        }
    }

    // Ensure the push vector always points from A to B
    Vector2 centerA = GetPolygonCenter(polyA);
    Vector2 centerB = GetPolygonCenter(polyB);
    Vector2 dir = Vector2Subtract(centerB, centerA);
    
    if (Vector2DotProduct(smallestAxis, dir) < 0) {
        smallestAxis = {-smallestAxis.x, -smallestAxis.y};
    }

    outMTV = {smallestAxis.x * minOverlap, smallestAxis.y * minOverlap};
    return true;
}

// Very cheap and perfect math for two circles
bool PhysicsEngine::CircleCircleCollision(const ColliderData& circleA, const ColliderData& circleB, Vector2& outMTV) {
    Vector2 dir = Vector2Subtract(circleB.center, circleA.center);
    float distSq = Vector2LengthSqr(dir);
    float radiusSum = circleA.radius + circleB.radius;

    if (distSq < radiusSum * radiusSum) {
        float dist = std::sqrt(distSq);
        float overlap = radiusSum - dist;
        
        // Prevent division by zero if they are in the exact same spot
        if (dist == 0.0f) {
            outMTV = {0.0f, -overlap};
        } else {
            Vector2 normal = {dir.x / dist, dir.y / dist};
            outMTV = {normal.x * overlap, normal.y * overlap};
        }
        return true;
    }
    return false;
}

// Mixed SAT Algorithm for Polygon vs Circle
bool PhysicsEngine::SATPolygonCircleCollision(const ColliderData& poly, const ColliderData& circle, Vector2& outMTV) {
    float minOverlap = std::numeric_limits<float>::infinity();
    Vector2 smallestAxis = {0, 0};

    // 1. Test all standard edge normals of the polygon
    for (size_t i = 0; i < poly.vertices.size(); i++) {
        Vector2 p1 = poly.vertices[i];
        Vector2 p2 = poly.vertices[(i + 1) % poly.vertices.size()];
        Vector2 edge = Vector2Subtract(p2, p1);
        Vector2 normal = Vector2Normalize({-edge.y, edge.x});

        float minA, maxA;
        ProjectPolygon(poly.vertices, normal, minA, maxA);
        
        // Projecting a circle is just the center projected onto the axis +/- the radius
        float centerProj = Vector2DotProduct(circle.center, normal);
        float minB = centerProj - circle.radius;
        float maxB = centerProj + circle.radius;

        // Gap found
        if (minA >= maxB || minB >= maxA) return false;

        float overlap = std::min(maxA, maxB) - std::max(minA, minB);
        if (overlap < minOverlap) {
            minOverlap = overlap;
            smallestAxis = normal;
        }
    }

    // 2. We MUST test one extra axis: The vector from the circle's center to the closest polygon vertex
    Vector2 closestVertex = poly.vertices[0];
    float minDistSq = Vector2DistanceSqr(circle.center, closestVertex);
    for (size_t i = 1; i < poly.vertices.size(); i++) {
        float distSq = Vector2DistanceSqr(circle.center, poly.vertices[i]);
        if (distSq < minDistSq) {
            minDistSq = distSq;
            closestVertex = poly.vertices[i];
        }
    }

    Vector2 specialAxis = Vector2Normalize(Vector2Subtract(circle.center, closestVertex));
    
    // Safety check if the center is exactly ON the vertex
    if (std::isnan(specialAxis.x) || std::isnan(specialAxis.y)) specialAxis = {1, 0};

    float minA, maxA;
    ProjectPolygon(poly.vertices, specialAxis, minA, maxA);
    float centerProj = Vector2DotProduct(circle.center, specialAxis);
    float minB = centerProj - circle.radius;
    float maxB = centerProj + circle.radius;

    if (minA >= maxB || minB >= maxA) return false;

    float overlap = std::min(maxA, maxB) - std::max(minA, minB);
    if (overlap < minOverlap) {
        minOverlap = overlap;
        smallestAxis = specialAxis;
    }

    // Ensure the MTV pushes from Polygon (A) to Circle (B)
    Vector2 centerA = GetPolygonCenter(poly.vertices);
    Vector2 dir = Vector2Subtract(circle.center, centerA);
    if (Vector2DotProduct(smallestAxis, dir) < 0) {
        smallestAxis = {-smallestAxis.x, -smallestAxis.y};
    }

    outMTV = {smallestAxis.x * minOverlap, smallestAxis.y * minOverlap};
    return true;
}

// Finds the closest point on a line segment (a to b) to a specific point (p)
Vector2 PhysicsEngine::ClosestPointOnLineSegment(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = Vector2Subtract(b, a);
    float t = Vector2DotProduct(Vector2Subtract(p, a), ab) / (Vector2LengthSqr(ab) + 0.0001f);
    t = std::clamp(t, 0.0f, 1.0f);
    return Vector2Add(a, Vector2Scale(ab, t));
}

bool PhysicsEngine::CapsuleCircleCollision(const ColliderData& cap, const ColliderData& circ, Vector2& outMTV) {
    Vector2 closest = ClosestPointOnLineSegment(circ.center, cap.p1, cap.p2);
    Vector2 dir = Vector2Subtract(circ.center, closest);
    float distSq = Vector2LengthSqr(dir);
    float radiusSum = cap.radius + circ.radius;
    
    if (distSq < radiusSum * radiusSum) {
        float dist = std::sqrt(distSq);
        float overlap = radiusSum - dist;
        if (dist == 0.0f) outMTV = {0.0f, -overlap};
        else outMTV = { (dir.x/dist)*overlap, (dir.y/dist)*overlap };
        return true;
    }
    return false;
}

bool PhysicsEngine::SATPolygonCapsuleCollision(const ColliderData& poly, const ColliderData& cap, Vector2& outMTV) {
    float minOverlap = std::numeric_limits<float>::infinity();
    Vector2 smallestAxis = {0, 0};
    std::vector<Vector2> axes;
    
    // 1. Polygon edge normals
    for (size_t i = 0; i < poly.vertices.size(); i++) {
        Vector2 p1 = poly.vertices[i];
        Vector2 p2 = poly.vertices[(i + 1) % poly.vertices.size()];
        Vector2 edge = Vector2Subtract(p2, p1);
        axes.push_back(Vector2Normalize({-edge.y, edge.x}));
    }

    // 2. Capsule segment normal
    Vector2 capEdge = Vector2Subtract(cap.p2, cap.p1);
    if (Vector2LengthSqr(capEdge) > 0.0001f) {
        axes.push_back(Vector2Normalize({-capEdge.y, capEdge.x}));
    }

    // 3. Vectors from Capsule endpoints to the closest polygon vertices
    for (Vector2 capPoint : {cap.p1, cap.p2}) {
        Vector2 closestVertex = poly.vertices[0];
        float minDistSq = Vector2DistanceSqr(capPoint, closestVertex);
        for (size_t i = 1; i < poly.vertices.size(); i++) {
            float distSq = Vector2DistanceSqr(capPoint, poly.vertices[i]);
            if (distSq < minDistSq) {
                minDistSq = distSq;
                closestVertex = poly.vertices[i];
            }
        }
        Vector2 axis = Vector2Normalize(Vector2Subtract(capPoint, closestVertex));
        if (!std::isnan(axis.x)) axes.push_back(axis);
    }

    // Test all collected axes
    for (Vector2 axis : axes) {
        float minA, maxA;
        ProjectPolygon(poly.vertices, axis, minA, maxA);
        
        float proj1 = Vector2DotProduct(cap.p1, axis);
        float proj2 = Vector2DotProduct(cap.p2, axis);
        float minB = std::min(proj1, proj2) - cap.radius;
        float maxB = std::max(proj1, proj2) + cap.radius;

        if (minA >= maxB || minB >= maxA) return false;

        float overlap = std::min(maxA, maxB) - std::max(minA, minB);
        if (overlap < minOverlap) {
            minOverlap = overlap;
            smallestAxis = axis;
        }
    }

    Vector2 centerA = GetPolygonCenter(poly.vertices);
    Vector2 centerB = { (cap.p1.x + cap.p2.x)/2.0f, (cap.p1.y + cap.p2.y)/2.0f };
    Vector2 dir = Vector2Subtract(centerB, centerA);
    if (Vector2DotProduct(smallestAxis, dir) < 0) smallestAxis = {-smallestAxis.x, -smallestAxis.y};

    outMTV = {smallestAxis.x * minOverlap, smallestAxis.y * minOverlap};
    return true;
}

// A beautiful optimization: We can resolve Capsule vs Capsule purely through SAT
// without complex segment-to-segment distance algorithms.
bool PhysicsEngine::CapsuleCapsuleCollision(const ColliderData& capA, const ColliderData& capB, Vector2& outMTV) {
    float minOverlap = std::numeric_limits<float>::infinity();
    Vector2 smallestAxis = {0, 0};
    std::vector<Vector2> axes;
    
    // 1. Both segment normals
    Vector2 edgeA = Vector2Subtract(capA.p2, capA.p1);
    if (Vector2LengthSqr(edgeA) > 0.0001f) axes.push_back(Vector2Normalize({-edgeA.y, edgeA.x}));
    
    Vector2 edgeB = Vector2Subtract(capB.p2, capB.p1);
    if (Vector2LengthSqr(edgeB) > 0.0001f) axes.push_back(Vector2Normalize({-edgeB.y, edgeB.x}));

    // 2. Point-to-Point vectors between all 4 endpoints
    Vector2 pointsA[] = {capA.p1, capA.p2};
    Vector2 pointsB[] = {capB.p1, capB.p2};
    for (auto pa : pointsA) {
        for (auto pb : pointsB) {
            Vector2 axis = Vector2Normalize(Vector2Subtract(pa, pb));
            if (!std::isnan(axis.x)) axes.push_back(axis);
        }
    }

    // Test axes
    for (Vector2 axis : axes) {
        float projA1 = Vector2DotProduct(capA.p1, axis);
        float projA2 = Vector2DotProduct(capA.p2, axis);
        float minA = std::min(projA1, projA2) - capA.radius;
        float maxA = std::max(projA1, projA2) + capA.radius;

        float projB1 = Vector2DotProduct(capB.p1, axis);
        float projB2 = Vector2DotProduct(capB.p2, axis);
        float minB = std::min(projB1, projB2) - capB.radius;
        float maxB = std::max(projB1, projB2) + capB.radius;

        if (minA >= maxB || minB >= maxA) return false;

        float overlap = std::min(maxA, maxB) - std::max(minA, minB);
        if (overlap < minOverlap) {
            minOverlap = overlap;
            smallestAxis = axis;
        }
    }

    Vector2 centerA = { (capA.p1.x + capA.p2.x)/2.0f, (capA.p1.y + capA.p2.y)/2.0f };
    Vector2 centerB = { (capB.p1.x + capB.p2.x)/2.0f, (capB.p1.y + capB.p2.y)/2.0f };
    Vector2 dir = Vector2Subtract(centerB, centerA);
    if (Vector2DotProduct(smallestAxis, dir) < 0) smallestAxis = {-smallestAxis.x, -smallestAxis.y};

    outMTV = {smallestAxis.x * minOverlap, smallestAxis.y * minOverlap};
    return true;
}
