#include "game/cold_exposure.h"

#include <cmath>
#include <iostream>

namespace {
bool check(bool condition, const char* message) {
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}
}

int main() {
    ColdExposure cold;
    if (!check(cold.update(true, false, ColdExposure::EFFECT_START_SECONDS) &&
               cold.effect() == 0.0f && cold.movementMultiplier() == 1.0f,
               "cold effect started before the long outdoor exposure threshold"))
        return 1;
    if (!check(cold.update(true, false, 60.0f) &&
               cold.effect() > 0.0f && cold.movementMultiplier() < 1.0f,
               "long outdoor exposure did not produce cold effects and slowdown"))
        return 1;

    const float shelteredEffect = cold.effect();
    if (!check(cold.update(false, false, 30.0f) && cold.effect() < shelteredEffect,
               "shelter did not gradually clear cold exposure"))
        return 1;
    if (!check(cold.update(false, true, 30.0f) && cold.effect() == 0.0f,
               "fireplace did not clear cold exposure faster than shelter"))
        return 1;

    if (!check(cold.update(true, false, 1000.0f) && cold.effect() == 1.0f &&
               cold.movementMultiplier() == 0.8f,
               "cold effects exceeded their non-lethal movement cap"))
        return 1;
    if (!check(!cold.update(false, false, -1.0f),
               "negative delta time was accepted"))
        return 1;
    cold.reset();
    if (!check(cold.effect() == 0.0f && cold.movementMultiplier() == 1.0f,
               "cold state did not reset for a new run"))
        return 1;
    return 0;
}
