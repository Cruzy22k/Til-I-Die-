#include "game/torch_battery.h"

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
    TorchBattery battery;
    bool torchOn = true;
    if (!check(battery.update(torchOn, 10.0f) &&
               std::abs(battery.charge() - 99.0f) < 0.001f,
               "torch battery did not drain at its configured rate"))
        return 1;

    torchOn = false;
    const float chargeBeforePause = battery.charge();
    if (!check(battery.update(torchOn, 10.0f) &&
               battery.charge() == chargeBeforePause,
               "battery drained while the torch was off"))
        return 1;

    TorchBattery depleted;
    torchOn = true;
    if (!check(depleted.update(torchOn, TorchBattery::CAPACITY /
                                         TorchBattery::DRAIN_PER_SECOND) &&
               !torchOn && depleted.charge() == 0.0f,
               "empty battery did not switch the torch off"))
        return 1;
    if (!check(depleted.replace() && depleted.charge() == TorchBattery::CAPACITY &&
               depleted.spareCount() == 0,
               "spare battery did not restore charge"))
        return 1;
    if (!check(!depleted.replace(), "battery replacement succeeded without a spare"))
        return 1;
    if (!check(depleted.addSpare() && depleted.spareCount() == 1,
               "battery pickup did not add a spare"))
        return 1;
    while (depleted.spareCount() < TorchBattery::MAX_SPARES)
        if (!depleted.addSpare())
            return 1;
    if (!check(!depleted.addSpare(), "battery reserve exceeded its capacity"))
        return 1;

    const float priorCharge = depleted.charge();
    if (!check(!depleted.update(torchOn, -1.0f) &&
               depleted.charge() == priorCharge,
               "invalid delta time modified the battery"))
        return 1;
    return 0;
}
