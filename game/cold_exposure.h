#pragma once

class ColdExposure {
public:
    static constexpr float EFFECT_START_SECONDS = 180.0f;
    static constexpr float FULL_EFFECT_SECONDS = 300.0f;

    bool update(bool outdoors, bool nearFireplace, float deltaTime);
    float effect() const;
    float movementMultiplier() const;
    void reset();

private:
    float exposureSeconds = 0.0f;
};
