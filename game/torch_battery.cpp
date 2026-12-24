#include "game/torch_battery.h"

#include <algorithm>
#include <cmath>

bool TorchBattery::update(bool& torchOn, float deltaTime) {
    if (!std::isfinite(deltaTime) || deltaTime < 0.0f)
        return false;
    if (!torchOn || deltaTime == 0.0f)
        return true;

    currentCharge = std::max(0.0f, currentCharge - DRAIN_PER_SECOND * deltaTime);
    if (currentCharge == 0.0f)
        torchOn = false;
    return true;
}

bool TorchBattery::replace() {
    if (spareBatteries == 0 || currentCharge >= CAPACITY)
        return false;
    --spareBatteries;
    currentCharge = CAPACITY;
    return true;
}

bool TorchBattery::addSpare() {
    if (spareBatteries >= MAX_SPARES)
        return false;
    ++spareBatteries;
    return true;
}
