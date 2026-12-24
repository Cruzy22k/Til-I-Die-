#include "game/world.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

namespace {
constexpr char MAP[] = R"({
  "rooms": [
    { "name": "a", "x": 0, "z": 0, "width": 4, "depth": 4, "height": 3, "radiation": 0.0 },
    { "name": "b", "x": 4, "z": 1, "width": 4, "depth": 2, "height": 3, "radiation": 0.3 }
  ],
  "doors": [{ "roomA": "a", "roomB": "b", "width": 1, "offset": 0.5 }],
  "spawn": { "x": 1, "z": 2 }
})";

constexpr char INTERACTION_MAP[] = R"({
  "rooms": [
    { "name": "room", "x": 0, "z": 0, "width": 8, "depth": 8, "height": 3 }
  ],
  "interactables": [
    { "type": "battery", "x": 3, "z": 4 },
    { "type": "filter_station", "x": 4, "z": 4 },
    { "type": "suit", "x": 6, "z": 4 }
  ],
  "warmth_sources": [
    { "type": "fireplace", "x": 1, "z": 1, "radius": 2 }
  ],
  "spawn": { "x": 1, "z": 4 }
})";

bool check(bool condition, const char* message) {
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}
}

int main() {
    World world;
    std::string error;
    std::ifstream starterMapFile("assets/maps/starting_area.json");
    if (!check(starterMapFile.is_open(), "starter map was not copied into the test runtime"))
        return 1;
    World starterWorld;
    if (!check(starterWorld.load(starterMapFile, error) && starterWorld.roomCount() == 3 &&
               starterWorld.isExteriorAt(60.0f, 16.0f) &&
               starterWorld.nearFireplaceAt(2.5f, 2.0f),
               "expanded starter map did not load its outdoor region and fireplace"))
        return 1;

    std::istringstream input(MAP);
    if (!check(world.load(input, error), "valid map failed to load"))
        return 1;
    if (!check(world.roomCount() == 2, "map room count is incorrect"))
        return 1;
    if (!check(world.radiationAt(2.0f, 2.0f) == 0.0f &&
               world.radiationAt(6.0f, 2.0f) == 0.3f &&
               world.radiationAt(20.0f, 2.0f) == 0.0f,
               "radiation lookup did not return the room field or default to zero"))
        return 1;

    std::vector<RenderObject> objects;
    world.appendRenderObjects(objects);
    if (!check(objects.size() == 12, "partial shared walls and border segments were not generated"))
        return 1;

    float x = 3.5f;
    float z = 2.0f;
    world.movePlayer(x, z, 1.0f, 0.0f, 0.3f);
    if (!check(x > 4.0f, "player could not pass through the doorway"))
        return 1;

    x = 3.5f;
    z = 1.0f;
    world.movePlayer(x, z, 1.0f, 0.0f, 0.3f);
    if (!check(x < 3.7f, "player crossed the shared wall outside its door offset"))
        return 1;

    x = 3.0f;
    z = 0.5f;
    world.movePlayer(x, z, 0.0f, -10.0f, 0.3f);
    if (!check(z >= 0.39f, "player crossed a border wall"))
        return 1;

    if (!check(world.addObstacle(2.0f, 2.0f, 1.0f, 1.0f),
               "valid crate obstacle was rejected"))
        return 1;
    x = 1.0f;
    z = 2.0f;
    world.movePlayer(x, z, 2.0f, 0.0f, 0.3f);
    if (!check(x < 1.3f, "player passed through the crate collider"))
        return 1;

    std::istringstream invalid(R"({
      "rooms": [{ "name": "alone", "x": 0, "z": 0, "width": 4, "depth": 4, "height": 3 }],
      "doors": [{ "roomA": "alone", "roomB": "missing", "width": 1 }],
      "spawn": { "x": 1, "z": 1 }
    })");
    if (!check(!world.load(invalid, error), "map with an invalid doorway was accepted"))
        return 1;
    if (!check(world.roomCount() == 2, "failed map load modified the active world"))
        return 1;
    std::istringstream invalidRadiation(R"({
      "rooms": [{ "name": "bad", "x": 0, "z": 0, "width": 4, "depth": 4,
                  "height": 3, "radiation": 1.1 }],
      "spawn": { "x": 1, "z": 1 }
    })");
    if (!check(!world.load(invalidRadiation, error) && world.roomCount() == 2,
               "out-of-range radiation was accepted or modified the active world"))
        return 1;
    std::istringstream legacyMap(R"({
      "rooms": [{ "name": "legacy", "x": 0, "z": 0, "width": 4, "depth": 4,
                  "height": 3 }],
      "spawn": { "x": 1, "z": 1 }
    })");
    if (!check(world.load(legacyMap, error) && world.radiationAt(2.0f, 2.0f) == 0.0f,
               "map without a radiation field did not default to zero"))
        return 1;

    World interactionWorld;
    std::istringstream interactionInput(INTERACTION_MAP);
    if (!check(interactionWorld.load(interactionInput, error),
               "map with interactables failed to load"))
        return 1;
    if (!check(interactionWorld.nearFireplaceAt(1.0f, 1.0f) &&
               !interactionWorld.nearFireplaceAt(7.0f, 7.0f) &&
               !interactionWorld.isExteriorAt(1.0f, 1.0f),
               "fireplace warmth query returned an incorrect result"))
        return 1;
    if (!check(!interactionWorld.findInteraction(1.0f, 4.0f, 0.0f),
               "interaction outside the player's facing direction was selected"))
        return 1;
    const auto battery = interactionWorld.findInteraction(1.0f, 4.0f, 1.5707963f);
    if (!check(battery && battery->type == InteractableType::Battery && battery->id == 0,
               "nearest in-range battery was not selected"))
        return 1;
    std::vector<RenderObject> interactionObjects;
    interactionWorld.appendRenderObjects(interactionObjects);
    const std::size_t objectsWithItems = interactionObjects.size();
    if (!check(interactionWorld.consumeInteraction(battery->id),
               "battery pickup could not be consumed"))
        return 1;
    interactionObjects.clear();
    interactionWorld.appendRenderObjects(interactionObjects);
    if (!check(interactionObjects.size() + 1 == objectsWithItems,
               "consumed pickup remained visible"))
        return 1;
    interactionWorld.resetInteractables();
    const auto restoredBattery = interactionWorld.findInteraction(1.0f, 4.0f, 1.5707963f);
    if (!check(restoredBattery.has_value(),
               "retry reset did not reactivate consumed pickups"))
        return 1;
    if (!check(interactionWorld.consumeInteraction(restoredBattery->id),
               "restored battery pickup could not be consumed again"))
        return 1;
    const auto station = interactionWorld.findInteraction(3.0f, 4.0f, 1.5707963f);
    if (!check(station && station->type == InteractableType::FilterStation &&
               !interactionWorld.consumeInteraction(station->id) &&
               interactionWorld.findInteraction(3.0f, 4.0f, 1.5707963f),
               "filter station was not reusable"))
        return 1;
    const auto suit = interactionWorld.findInteraction(5.0f, 4.0f, 1.5707963f);
    if (!check(suit && suit->type == InteractableType::Suit &&
               interactionWorld.consumeInteraction(suit->id) &&
               !interactionWorld.findInteraction(5.0f, 4.0f, 1.5707963f),
               "suit pickup did not disappear after collection"))
        return 1;

    std::istringstream invalidInteractable(R"({
      "rooms": [{ "name": "room", "x": 0, "z": 0, "width": 4, "depth": 4, "height": 3 }],
      "interactables": [{ "type": "battery", "x": 10, "z": 10 }],
      "spawn": { "x": 1, "z": 1 }
    })");
    if (!check(!interactionWorld.load(invalidInteractable, error) &&
               interactionWorld.findInteraction(3.0f, 4.0f, 1.5707963f),
               "invalid interactable position was accepted or replaced the active world"))
        return 1;

    World exteriorWorld;
    std::istringstream exteriorInput(R"({
      "rooms": [{ "name": "forest", "x": 0, "z": 0, "width": 20, "depth": 20,
                  "height": 10, "exterior": true }],
      "foliage": [
        { "type": "pine", "x": 5, "z": 5 },
        { "type": "bush", "x": 8, "z": 8 }
      ],
      "spawn": { "x": 1, "z": 1 }
    })");
    if (!check(exteriorWorld.load(exteriorInput, error),
               "exterior map with foliage failed to load"))
        return 1;
    if (!check(exteriorWorld.isExteriorAt(5.0f, 5.0f) &&
               !exteriorWorld.isExteriorAt(-1.0f, 5.0f),
               "exterior room query did not match authored bounds"))
        return 1;
    std::vector<RenderObject> exteriorObjects;
    exteriorWorld.appendRenderObjects(exteriorObjects);
    if (!check(exteriorObjects.size() == 7,
               "exterior boundary walls or foliage blockout geometry are incorrect"))
        return 1;
    float exteriorX = 1.0f;
    float exteriorZ = 1.0f;
    exteriorWorld.movePlayer(exteriorX, exteriorZ, -3.0f, 0.0f, 0.3f);
    if (!check(exteriorX > 0.0f,
               "player escaped the authored map boundary"))
        return 1;
    return 0;
}
