#include "game/world.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>

namespace {
using Json = nlohmann::json;

struct RoomData {
    std::string name;
    float x;
    float z;
    float width;
    float depth;
    float height;
    float radiation;
    bool exterior;
};

struct DoorData {
    std::string roomA;
    std::string roomB;
    float width;
    std::optional<float> offset;
};

struct InteractableData {
    InteractableType type;
    float x;
    float z;
};

enum class FoliageType {
    Pine,
    Bush
};

struct FoliageData {
    FoliageType type;
    float x;
    float z;
    float scale;
};

struct WarmthSourceData {
    float x;
    float z;
    float radius;
};

enum class Side {
    North,
    South,
    East,
    West
};

struct SharedEdge {
    bool vertical;
    float coordinate;
    float start;
    float length;
    Side sideA;
    Side sideB;
};

bool near(float a, float b) {
    return std::abs(a - b) < 0.001f;
}

bool shareEdge(const RoomData& a, const RoomData& b, SharedEdge& edge) {
    if (near(a.x + a.width, b.x)) {
        const float start = std::max(a.z, b.z);
        const float end = std::min(a.z + a.depth, b.z + b.depth);
        if (end - start > 0.001f) {
            edge = {true, b.x, start, end - start, Side::East, Side::West};
            return true;
        }
    }
    if (near(b.x + b.width, a.x)) {
        const float start = std::max(a.z, b.z);
        const float end = std::min(a.z + a.depth, b.z + b.depth);
        if (end - start > 0.001f) {
            edge = {true, a.x, start, end - start, Side::West, Side::East};
            return true;
        }
    }
    if (near(a.z + a.depth, b.z)) {
        const float start = std::max(a.x, b.x);
        const float end = std::min(a.x + a.width, b.x + b.width);
        if (end - start > 0.001f) {
            edge = {false, b.z, start, end - start, Side::North, Side::South};
            return true;
        }
    }
    if (near(b.z + b.depth, a.z)) {
        const float start = std::max(a.x, b.x);
        const float end = std::min(a.x + a.width, b.x + b.width);
        if (end - start > 0.001f) {
            edge = {false, a.z, start, end - start, Side::South, Side::North};
            return true;
        }
    }
    return false;
}

float sideStart(const RoomData& room, Side side) {
    return side == Side::East || side == Side::West ? room.z : room.x;
}

float sideLength(const RoomData& room, Side side) {
    return side == Side::East || side == Side::West ? room.depth : room.width;
}

float roomSideCoordinate(const RoomData& room, Side side) {
    switch (side) {
    case Side::North: return room.z + room.depth;
    case Side::South: return room.z;
    case Side::East: return room.x + room.width;
    case Side::West: return room.x;
    }
    return 0.0f;
}

bool verticalSide(Side side) {
    return side == Side::East || side == Side::West;
}

}

bool World::load(std::istream& input, std::string& error) {
    Json document;
    try {
        document = Json::parse(input);
    } catch (const Json::exception& exception) {
        error = exception.what();
        return false;
    }

    if (!document.is_object() || !document.contains("rooms") || !document["rooms"].is_array() ||
        document["rooms"].empty()) {
        error = "Map must contain a non-empty rooms array";
        return false;
    }

    std::vector<RoomData> parsedRooms;
    std::unordered_map<std::string, std::size_t> roomIndices;
    try {
        for (const Json& room : document["rooms"]) {
            const float radiation = room.value("radiation", 0.0f);
            const bool exterior = room.value("exterior", false);
            RoomData value{
                room.at("name").get<std::string>(),
                room.at("x").get<float>(),
                room.at("z").get<float>(),
                room.at("width").get<float>(),
                room.at("depth").get<float>(),
                room.at("height").get<float>(),
                radiation,
                exterior
            };
            if (value.name.empty() || !std::isfinite(value.x) || !std::isfinite(value.z) ||
                !std::isfinite(value.width) || !std::isfinite(value.depth) ||
                !std::isfinite(value.height) || !std::isfinite(value.radiation) ||
                value.radiation < 0.0f || value.radiation > 1.0f || value.width <= 0.0f ||
                value.depth <= 0.0f || value.height <= 0.0f ||
                roomIndices.contains(value.name)) {
                error = "Room has invalid dimensions or a duplicate name";
                return false;
            }
            roomIndices.emplace(value.name, parsedRooms.size());
            parsedRooms.push_back(std::move(value));
        }
    } catch (const Json::exception& exception) {
        error = exception.what();
        return false;
    }

    std::vector<InteractableData> parsedInteractables;
    if (document.contains("interactables")) {
        if (!document["interactables"].is_array()) {
            error = "Map interactables must be an array";
            return false;
        }
        try {
            for (const Json& item : document["interactables"]) {
                const std::string typeName = item.at("type").get<std::string>();
                InteractableType type;
                if (typeName == "battery")
                    type = InteractableType::Battery;
                else if (typeName == "filter_station")
                    type = InteractableType::FilterStation;
                else if (typeName == "suit")
                    type = InteractableType::Suit;
                else {
                    error = "Interactable has an unsupported type";
                    return false;
                }

                const float x = item.at("x").get<float>();
                const float z = item.at("z").get<float>();
                const bool insideRoom = std::any_of(
                    parsedRooms.begin(), parsedRooms.end(), [x, z](const RoomData& room) {
                        return x >= room.x && x <= room.x + room.width &&
                               z >= room.z && z <= room.z + room.depth;
                    });
                if (!std::isfinite(x) || !std::isfinite(z) || !insideRoom) {
                    error = "Interactable position must be finite and inside a room";
                    return false;
                }
                parsedInteractables.push_back({type, x, z});
            }
        } catch (const Json::exception& exception) {
            error = exception.what();
            return false;
        }
    }

    std::vector<FoliageData> parsedFoliage;
    if (document.contains("foliage")) {
        if (!document["foliage"].is_array()) {
            error = "Map foliage must be an array";
            return false;
        }
        try {
            for (const Json& item : document["foliage"]) {
                const std::string typeName = item.at("type").get<std::string>();
                FoliageType type;
                if (typeName == "pine")
                    type = FoliageType::Pine;
                else if (typeName == "bush")
                    type = FoliageType::Bush;
                else {
                    error = "Foliage has an unsupported type";
                    return false;
                }

                const float x = item.at("x").get<float>();
                const float z = item.at("z").get<float>();
                const float scale = item.value("scale", 1.0f);
                const bool insideExterior = std::any_of(
                    parsedRooms.begin(), parsedRooms.end(), [x, z](const RoomData& room) {
                        return room.exterior && x >= room.x && x <= room.x + room.width &&
                               z >= room.z && z <= room.z + room.depth;
                    });
                if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(scale) ||
                    scale < 0.5f || scale > 2.0f || !insideExterior) {
                    error = "Foliage must have a valid scale and be inside an exterior room";
                    return false;
                }
                parsedFoliage.push_back({type, x, z, scale});
            }
        } catch (const Json::exception& exception) {
            error = exception.what();
            return false;
        }
    }

    std::vector<WarmthSourceData> parsedWarmthSources;
    if (document.contains("warmth_sources")) {
        if (!document["warmth_sources"].is_array()) {
            error = "Map warmth_sources must be an array";
            return false;
        }
        try {
            for (const Json& source : document["warmth_sources"]) {
                if (source.at("type").get<std::string>() != "fireplace") {
                    error = "Warmth source has an unsupported type";
                    return false;
                }
                const float x = source.at("x").get<float>();
                const float z = source.at("z").get<float>();
                const float radius = source.at("radius").get<float>();
                const bool insideShelter = std::any_of(
                    parsedRooms.begin(), parsedRooms.end(), [x, z](const RoomData& room) {
                        return !room.exterior && x >= room.x && x <= room.x + room.width &&
                               z >= room.z && z <= room.z + room.depth;
                    });
                if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(radius) ||
                    radius <= 0.0f || radius > 20.0f || !insideShelter) {
                    error = "Fireplace must have a valid radius and be inside a shelter";
                    return false;
                }
                parsedWarmthSources.push_back({x, z, radius});
            }
        } catch (const Json::exception& exception) {
            error = exception.what();
            return false;
        }
    }

    std::vector<DoorData> doors;
    if (document.contains("doors")) {
        if (!document["doors"].is_array()) {
            error = "Map doors must be an array";
            return false;
        }
        try {
            for (const Json& door : document["doors"]) {
                DoorData value{
                    door.at("roomA").get<std::string>(),
                    door.at("roomB").get<std::string>(),
                    door.at("width").get<float>(),
                    std::nullopt
                };
                if (door.contains("offset"))
                    value.offset = door.at("offset").get<float>();
                if (!std::isfinite(value.width) || value.width <= 0.0f ||
                    (value.offset && !std::isfinite(*value.offset)) ||
                    (value.offset && *value.offset < 0.0f) ||
                    !roomIndices.contains(value.roomA) || !roomIndices.contains(value.roomB) ||
                    value.roomA == value.roomB) {
                    error = "Door has invalid room names or width";
                    return false;
                }
                doors.push_back(std::move(value));
            }
        } catch (const Json::exception& exception) {
            error = exception.what();
            return false;
        }
    }

    if (!document.contains("spawn") || !document["spawn"].is_object()) {
        error = "Map must contain a spawn position";
        return false;
    }

    float spawnX = 0.0f;
    float spawnZ = 0.0f;
    try {
        spawnX = document["spawn"].at("x").get<float>();
        spawnZ = document["spawn"].at("z").get<float>();
    } catch (const Json::exception& exception) {
        error = exception.what();
        return false;
    }
    if (!std::isfinite(spawnX) || !std::isfinite(spawnZ)) {
        error = "Spawn position must be finite";
        return false;
    }

    std::vector<std::array<std::vector<std::array<float, 2>>, 4>> sharedIntervals(parsedRooms.size());
    std::vector<SharedEdge> sharedEdges;
    std::vector<std::array<std::size_t, 2>> edgeRooms;
    for (std::size_t i = 0; i < parsedRooms.size(); ++i) {
        for (std::size_t j = i + 1; j < parsedRooms.size(); ++j) {
            const RoomData& a = parsedRooms[i];
            const RoomData& b = parsedRooms[j];
            SharedEdge edge{};
            const bool sharesEdge = shareEdge(a, b, edge);
            const float overlapX = std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x);
            const float overlapZ = std::min(a.z + a.depth, b.z + b.depth) - std::max(a.z, b.z);
            if (overlapX > 0.001f && overlapZ > 0.001f) {
                error = "Rooms must not overlap";
                return false;
            }
            if (!sharesEdge)
                continue;
            const float startA = edge.start - sideStart(a, edge.sideA);
            const float startB = edge.start - sideStart(b, edge.sideB);
            sharedIntervals[i][static_cast<std::size_t>(edge.sideA)].push_back(
                {startA, startA + edge.length});
            sharedIntervals[j][static_cast<std::size_t>(edge.sideB)].push_back(
                {startB, startB + edge.length});
            sharedEdges.push_back(edge);
            edgeRooms.push_back({i, j});
        }
    }

    for (std::size_t i = 0; i < doors.size(); ++i) {
        const auto roomA = roomIndices.at(doors[i].roomA);
        const auto roomB = roomIndices.at(doors[i].roomB);
        bool connected = false;
        for (const auto& pair : edgeRooms) {
            if ((pair[0] == roomA && pair[1] == roomB) ||
                (pair[0] == roomB && pair[1] == roomA)) {
                connected = true;
                break;
            }
        }
        if (!connected) {
            error = "Door rooms must share an edge";
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if ((doors[j].roomA == doors[i].roomA && doors[j].roomB == doors[i].roomB) ||
                (doors[j].roomA == doors[i].roomB && doors[j].roomB == doors[i].roomA)) {
                error = "Only one door per room connection is supported";
                return false;
            }
        }
    }

    std::vector<Room> loadedRooms;
    std::vector<RenderObject> loadedObjects;
    std::vector<Collider> loadedColliders;
    std::vector<Interactable> loadedInteractables;
    std::vector<WarmthSource> loadedWarmthSources;
    const auto addBox = [&](float x, float y, float z, float sx, float sy, float sz,
                            std::array<float, 4> color, bool solid) {
        loadedObjects.push_back({{x, y, z}, {sx, sy, sz}, color});
        if (solid)
            loadedColliders.push_back({x - sx * 0.5f, z - sz * 0.5f,
                                       x + sx * 0.5f, z + sz * 0.5f});
    };
    const std::array<float, 4> wallColor{0.38f, 0.41f, 0.43f, 1.0f};
    const float thickness = 0.2f;
    const auto addBoundarySegment = [&](const RoomData& room, Side side, float offset, float length) {
        if (length <= 0.001f)
            return;
        const float height = room.height;
        const float coordinate = roomSideCoordinate(room, side);
        if (verticalSide(side))
            addBox(coordinate, height * 0.5f, sideStart(room, side) + offset + length * 0.5f,
                   thickness, height, length, wallColor, true);
        else
            addBox(sideStart(room, side) + offset + length * 0.5f, height * 0.5f, coordinate,
                   length, height, thickness, wallColor, true);
    };

    for (std::size_t i = 0; i < parsedRooms.size(); ++i) {
        const RoomData& room = parsedRooms[i];
        loadedRooms.push_back({room.name, room.x, room.z, room.width, room.depth,
                               room.height, room.radiation, room.exterior});
        addBox(room.x + room.width * 0.5f, -0.1f, room.z + room.depth * 0.5f,
               room.width, 0.2f, room.depth, {0.23f, 0.25f, 0.27f, 1.0f}, false);

        for (size_t sideIndex = 0; sideIndex < 4; ++sideIndex) {
            const Side side = static_cast<Side>(sideIndex);
            if (room.exterior)
                continue;
            auto intervals = sharedIntervals[i][sideIndex];
            std::sort(intervals.begin(), intervals.end(),
                      [](const auto& a, const auto& b) { return a[0] < b[0]; });
            float coveredUntil = 0.0f;
            for (const auto& interval : intervals) {
                const float start = std::clamp(interval[0], 0.0f, sideLength(room, side));
                const float end = std::clamp(interval[1], 0.0f, sideLength(room, side));
                if (start > coveredUntil)
                    addBoundarySegment(room, side, coveredUntil, start - coveredUntil);
                coveredUntil = std::max(coveredUntil, end);
            }
            if (coveredUntil < sideLength(room, side))
                addBoundarySegment(room, side, coveredUntil, sideLength(room, side) - coveredUntil);
        }
    }

    for (std::size_t i = 0; i < sharedEdges.size(); ++i) {
        const SharedEdge& edge = sharedEdges[i];
        const auto roomsForEdge = edgeRooms[i];
        const RoomData& roomA = parsedRooms[roomsForEdge[0]];
        const RoomData& roomB = parsedRooms[roomsForEdge[1]];
        const float wallHeight = std::min(roomA.height, roomB.height);
        const DoorData* edgeDoor = nullptr;
        for (const DoorData& door : doors) {
            const auto doorA = roomIndices.at(door.roomA);
            const auto doorB = roomIndices.at(door.roomB);
            if ((doorA == roomsForEdge[0] && doorB == roomsForEdge[1]) ||
                (doorA == roomsForEdge[1] && doorB == roomsForEdge[0])) {
                edgeDoor = &door;
                break;
            }
        }
        const float openingWidth = edgeDoor ? edgeDoor->width : 0.0f;
        const float openingStart = edgeDoor
            ? edgeDoor->offset.value_or((edge.length - openingWidth) * 0.5f)
            : 0.0f;
        if (edgeDoor && (openingStart < 0.2f ||
                         openingStart + openingWidth > edge.length - 0.2f)) {
            error = "Door opening must fit inside the shared wall";
            return false;
        }

        const auto addSegment = [&](float offset, float length) {
            if (length <= 0.001f)
                return;
            if (edge.vertical)
                addBox(edge.coordinate, wallHeight * 0.5f, edge.start + offset + length * 0.5f,
                       thickness, wallHeight, length, wallColor, true);
            else
                addBox(edge.start + offset + length * 0.5f, wallHeight * 0.5f, edge.coordinate,
                       length, wallHeight, thickness, wallColor, true);
        };
        addSegment(0.0f, openingStart);
        addSegment(openingStart + openingWidth,
                   edge.length - openingStart - openingWidth);
    }

    const std::array<float, 4> trunkColor{0.25f, 0.16f, 0.1f, 1.0f};
    const std::array<float, 4> pineColor{0.1f, 0.3f, 0.19f, 1.0f};
    const std::array<float, 4> pineLightColor{0.16f, 0.39f, 0.23f, 1.0f};
    const std::array<float, 4> bushColor{0.18f, 0.35f, 0.19f, 1.0f};
    for (const FoliageData& item : parsedFoliage) {
        const float scale = item.scale;
        if (item.type == FoliageType::Pine) {
            addBox(item.x, 1.15f * scale, item.z, 0.24f * scale, 2.3f * scale,
                   0.24f * scale, trunkColor, true);
            addBox(item.x, 2.2f * scale, item.z, 2.1f * scale, 1.5f * scale,
                   2.1f * scale, pineColor, false);
            addBox(item.x, 3.1f * scale, item.z, 1.65f * scale, 1.3f * scale,
                   1.65f * scale, pineLightColor, false);
            addBox(item.x, 3.85f * scale, item.z, 1.15f * scale, 1.2f * scale,
                   1.15f * scale, pineColor, false);
        } else {
            addBox(item.x, 0.3f * scale, item.z, 0.95f * scale, 0.6f * scale,
                   0.95f * scale, bushColor, true);
            addBox(item.x, 0.58f * scale, item.z, 0.62f * scale, 0.48f * scale,
                   0.62f * scale, pineLightColor, false);
        }
    }

    const std::array<float, 4> fireplaceStone{0.25f, 0.25f, 0.24f, 1.0f};
    const std::array<float, 4> fireplaceEmber{0.95f, 0.27f, 0.06f, 1.0f};
    const std::array<float, 4> fireplaceFlame{1.0f, 0.62f, 0.13f, 1.0f};
    for (const WarmthSourceData& source : parsedWarmthSources) {
        addBox(source.x, 0.22f, source.z, 0.9f, 0.44f, 0.65f,
               fireplaceStone, true);
        addBox(source.x, 0.48f, source.z, 0.28f, 0.42f, 0.3f,
               fireplaceEmber, false);
        addBox(source.x + 0.12f, 0.59f, source.z, 0.14f, 0.32f, 0.18f,
               fireplaceFlame, false);
    }

    loadedInteractables.reserve(parsedInteractables.size());
    for (const InteractableData& item : parsedInteractables)
        loadedInteractables.push_back({item.type, item.x, item.z, true});
    loadedWarmthSources.reserve(parsedWarmthSources.size());
    for (const WarmthSourceData& source : parsedWarmthSources)
        loadedWarmthSources.push_back({source.x, source.z, source.radius});

    bool spawnInRoom = false;
    for (const RoomData& room : parsedRooms) {
        if (spawnX >= room.x && spawnX <= room.x + room.width &&
            spawnZ >= room.z && spawnZ <= room.z + room.depth) {
            spawnInRoom = true;
            break;
        }
    }
    if (!spawnInRoom) {
        error = "Spawn position must be inside a room";
        return false;
    }
    for (const Collider& collider : loadedColliders) {
        const float nearestX = std::clamp(spawnX, collider.minX, collider.maxX);
        const float nearestZ = std::clamp(spawnZ, collider.minZ, collider.maxZ);
        const float offsetX = spawnX - nearestX;
        const float offsetZ = spawnZ - nearestZ;
        if (offsetX * offsetX + offsetZ * offsetZ < 0.3f * 0.3f) {
            error = "Spawn position overlaps a wall";
            return false;
        }
    }

    rooms.swap(loadedRooms);
    staticObjects.swap(loadedObjects);
    colliders.swap(loadedColliders);
    interactables.swap(loadedInteractables);
    warmthSources.swap(loadedWarmthSources);
    playerSpawnX = spawnX;
    playerSpawnZ = spawnZ;
    error.clear();
    return true;
}

void World::appendRenderObjects(std::vector<RenderObject>& objects) const {
    objects.insert(objects.end(), staticObjects.begin(), staticObjects.end());
    for (const Interactable& item : interactables) {
        if (!item.active)
            continue;
        switch (item.type) {
        case InteractableType::Battery:
            objects.push_back({{item.x, 0.22f, item.z}, {0.35f, 0.35f, 0.35f},
                               {0.9f, 0.68f, 0.18f, 1.0f}});
            break;
        case InteractableType::FilterStation:
            objects.push_back({{item.x, 0.45f, item.z}, {0.65f, 0.8f, 0.65f},
                               {0.2f, 0.72f, 0.55f, 1.0f}});
            break;
        case InteractableType::Suit:
            objects.push_back({{item.x, 0.3f, item.z}, {0.4f, 0.6f, 0.4f},
                               {0.35f, 0.56f, 0.76f, 1.0f}});
            break;
        }
    }
}

std::optional<WorldInteraction> World::findInteraction(float x, float z, float yaw) const {
    constexpr float interactionDistance = 2.5f;
    constexpr float facingThreshold = 0.35f;
    const float forwardX = std::sin(yaw);
    const float forwardZ = -std::cos(yaw);
    const float maxDistanceSquared = interactionDistance * interactionDistance;
    float closestDistanceSquared = maxDistanceSquared;
    std::optional<WorldInteraction> closest;

    for (std::size_t i = 0; i < interactables.size(); ++i) {
        const Interactable& item = interactables[i];
        if (!item.active)
            continue;
        const float dx = item.x - x;
        const float dz = item.z - z;
        const float distanceSquared = dx * dx + dz * dz;
        if (distanceSquared > closestDistanceSquared)
            continue;
        const float distance = std::sqrt(distanceSquared);
        const float facing = distance > 0.001f
            ? (dx * forwardX + dz * forwardZ) / distance
            : 1.0f;
        if (facing < facingThreshold)
            continue;
        closestDistanceSquared = distanceSquared;
        closest = WorldInteraction{static_cast<uint32_t>(i), item.type};
    }
    return closest;
}

bool World::consumeInteraction(uint32_t id) {
    if (id >= interactables.size())
        return false;
    Interactable& item = interactables[id];
    if (!item.active || item.type == InteractableType::FilterStation)
        return false;
    item.active = false;
    return true;
}

void World::resetInteractables() {
    for (Interactable& item : interactables)
        item.active = true;
}

bool World::addObstacle(float x, float z, float width, float depth) {
    if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(width) ||
        !std::isfinite(depth) || width <= 0.0f || depth <= 0.0f)
        return false;
    colliders.push_back({x - width * 0.5f, z - depth * 0.5f,
                         x + width * 0.5f, z + depth * 0.5f});
    return true;
}

bool World::movePlayer(float& x, float& z, float dx, float dz, float radius) const {
    bool moved = false;
    const auto clear = [&](float candidateX, float candidateZ) {
        const bool insideMap = std::any_of(rooms.begin(), rooms.end(),
            [candidateX, candidateZ](const Room& room) {
                return candidateX >= room.x && candidateX <= room.x + room.width &&
                       candidateZ >= room.z && candidateZ <= room.z + room.depth;
            });
        if (!insideMap)
            return false;
        for (const Collider& collider : colliders) {
            const float nearestX = std::clamp(candidateX, collider.minX, collider.maxX);
            const float nearestZ = std::clamp(candidateZ, collider.minZ, collider.maxZ);
            const float offsetX = candidateX - nearestX;
            const float offsetZ = candidateZ - nearestZ;
            if (offsetX * offsetX + offsetZ * offsetZ < radius * radius)
                return false;
        }

        return true;
    };

    const float stepSize = std::max(radius * 0.5f, 0.05f);
    const int xSteps = std::max(1, static_cast<int>(std::ceil(std::abs(dx) / stepSize)));
    const float xStep = dx / static_cast<float>(xSteps);
    for (int i = 0; i < xSteps; ++i) {
        if (!clear(x + xStep, z))
            break;
        x += xStep;
        moved = true;
    }
    const int zSteps = std::max(1, static_cast<int>(std::ceil(std::abs(dz) / stepSize)));
    const float zStep = dz / static_cast<float>(zSteps);
    for (int i = 0; i < zSteps; ++i) {
        if (!clear(x, z + zStep))
            break;
        z += zStep;
        moved = true;
    }
    return moved;
}

float World::radiationAt(float x, float z) const {
    for (const Room& room : rooms) {
        if (x >= room.x && x <= room.x + room.width &&
            z >= room.z && z <= room.z + room.depth)
            return room.radiation;
    }
    return 0.0f;
}

bool World::isExteriorAt(float x, float z) const {
    for (const Room& room : rooms) {
        if (room.exterior && x >= room.x && x <= room.x + room.width &&
            z >= room.z && z <= room.z + room.depth)
            return true;
    }
    return false;
}

bool World::nearFireplaceAt(float x, float z) const {
    for (const WarmthSource& source : warmthSources) {
        const float dx = source.x - x;
        const float dz = source.z - z;
        if (dx * dx + dz * dz <= source.radius * source.radius)
            return true;
    }
    return false;
}
