#include "game/radiation.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float TEST_CORRIDOR_RADIATION = 0.3f;
constexpr float SAFE_ROOM_RECOVERY_RATE =
    RadiationDose::BASE_RATE * TEST_CORRIDOR_RADIATION *
    TEST_CORRIDOR_RADIATION / 3.0f;
}

bool RadiationDose::update(float radiation, float deltaTime) {
    if (!std::isfinite(radiation) || radiation < 0.0f || radiation > 1.0f ||
        !std::isfinite(deltaTime) || deltaTime < 0.0f)
        return false;
    if (dead() || deltaTime == 0.0f)
        return true;

    if (radiation == 0.0f) {
        currentDose = std::max(0.0f, currentDose - SAFE_ROOM_RECOVERY_RATE * deltaTime);
        return true;
    }

    const float unprotectedRate = radiation * radiation * BASE_RATE;
    if (gear() != RadiationGear::Mask || maskFilter <= 0.0f) {
        currentDose = std::min(MAX_DOSE, currentDose + unprotectedRate * deltaTime);
        return true;
    }

    const float filterDrainRate = radiation * MASK_DRAIN_RATE;
    const float protectedTime = std::min(deltaTime, maskFilter / filterDrainRate);
    currentDose = std::min(
        MAX_DOSE,
        currentDose + unprotectedRate *
            (protection(RadiationGear::Mask) * protectedTime + deltaTime - protectedTime));
    maskFilter = std::max(0.0f, maskFilter - filterDrainRate * deltaTime);
    return true;
}

void RadiationDose::cycleGear() {
    gearIndex = (gearIndex + 1) % ownedGearCount;
}

bool RadiationDose::acquireSuit() {
    if (suitOwned)
        return false;
    suitOwned = true;
    ownedGearCount = ownedGear.size();
    return true;
}

bool RadiationDose::refillFilter() {
    if (maskFilter >= MAX_FILTER)
        return false;
    maskFilter = MAX_FILTER;
    return true;
}

float RadiationDose::protection(RadiationGear gear) {
    switch (gear) {
    case RadiationGear::Bare: return 1.0f;
    case RadiationGear::Mask: return 0.10f;
    case RadiationGear::Suit: return 0.02f;
    }
    return 1.0f;
}

std::string_view RadiationDose::gearName(RadiationGear gear) {
    switch (gear) {
    case RadiationGear::Bare: return "BARE";
    case RadiationGear::Mask: return "MASK";
    case RadiationGear::Suit: return "SUIT";
    }
    return "UNKNOWN";
}
