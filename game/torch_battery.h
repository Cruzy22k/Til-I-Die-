#pragma once

#include <cstdint>

class TorchBattery {
public:
    static constexpr float CAPACITY = 100.0f;
    static constexpr float DRAIN_PER_SECOND = 0.1f;
    static constexpr uint32_t STARTING_SPARES = 1;
    static constexpr uint32_t MAX_SPARES = 3;

    bool update(bool& torchOn, float deltaTime);
    bool replace();
    bool addSpare();

    float charge() const { return currentCharge; }
    uint32_t spareCount() const { return spareBatteries; }

private:
    float currentCharge = CAPACITY;
    uint32_t spareBatteries = STARTING_SPARES;
};
