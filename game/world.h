#pragma once

#include "engine/render/renderer.h"
#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <vector>

enum class InteractableType {
    Battery,
    FilterStation,
    Suit
};

struct WorldInteraction {
    uint32_t id;
    InteractableType type;
};

class World {
public:
    bool load(std::istream& input, std::string& error);
    bool addObstacle(float x, float z, float width, float depth);
    void appendRenderObjects(std::vector<RenderObject>& objects) const;
    std::optional<WorldInteraction> findInteraction(float x, float z, float yaw) const;
    bool consumeInteraction(uint32_t id);
    void resetInteractables();
    bool movePlayer(float& x, float& z, float dx, float dz, float radius) const;
    float radiationAt(float x, float z) const;
    bool isExteriorAt(float x, float z) const;
    bool nearFireplaceAt(float x, float z) const;
    float spawnX() const { return playerSpawnX; }
    float spawnZ() const { return playerSpawnZ; }
    std::size_t roomCount() const { return rooms.size(); }

private:
    struct Room {
        std::string name;
        float x;
        float z;
        float width;
        float depth;
        float height;
        float radiation;
        bool exterior;
    };

    struct Collider {
        float minX;
        float minZ;
        float maxX;
        float maxZ;
    };

    struct Interactable {
        InteractableType type;
        float x;
        float z;
        bool active;
    };

    struct WarmthSource {
        float x;
        float z;
        float radius;
    };

    std::vector<Room> rooms;
    std::vector<RenderObject> staticObjects;
    std::vector<Collider> colliders;
    std::vector<Interactable> interactables;
    std::vector<WarmthSource> warmthSources;
    float playerSpawnX = 0.0f;
    float playerSpawnZ = 0.0f;
};
