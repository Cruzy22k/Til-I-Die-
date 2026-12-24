#include "game/cold_exposure.h"

#include <algorithm>
#include <cmath>

bool ColdExposure::update(bool outdoors, bool nearFireplace, float deltaTime) {
    if (!std::isfinite(deltaTime) || deltaTime < 0.0f)
        return false;

    if (outdoors)
        exposureSeconds += deltaTime;
    else
        exposureSeconds -= deltaTime * (nearFireplace ? 4.0f : 1.0f);

    exposureSeconds = std::clamp(exposureSeconds, 0.0f, FULL_EFFECT_SECONDS);
    return true;
}

float ColdExposure::effect() const {
    return std::clamp(
        (exposureSeconds - EFFECT_START_SECONDS) /
            (FULL_EFFECT_SECONDS - EFFECT_START_SECONDS),
        0.0f, 1.0f);
}

float ColdExposure::movementMultiplier() const {
    return 1.0f - effect() * 0.2f;
}

void ColdExposure::reset() {
    exposureSeconds = 0.0f;
}
