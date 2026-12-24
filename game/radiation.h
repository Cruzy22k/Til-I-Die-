#pragma once

#include <array>
#include <cstddef>
#include <string_view>

enum class RadiationGear {
    Bare,
    Mask,
    Suit
};

class RadiationDose {
public:
    static constexpr float BASE_RATE = 16.7f;
    static constexpr float MASK_LIFETIME_SECONDS = 60.0f;
    static constexpr float MAX_DOSE = 100.0f;
    static constexpr float MAX_FILTER = 100.0f;
    static constexpr float MASK_DRAIN_RATE = MAX_FILTER / MASK_LIFETIME_SECONDS;

    bool update(float radiation, float deltaTime);
    void cycleGear();
    bool acquireSuit();
    bool refillFilter();

    float dose() const { return currentDose; }
    float filter() const { return maskFilter; }
    bool dead() const { return currentDose >= MAX_DOSE; }
    RadiationGear gear() const { return ownedGear[gearIndex]; }
    bool hasSuit() const { return suitOwned; }

    static float protection(RadiationGear gear);
    static std::string_view gearName(RadiationGear gear);

private:
    static constexpr std::array<RadiationGear, 3> ownedGear{
        RadiationGear::Bare, RadiationGear::Mask, RadiationGear::Suit
    };

    float currentDose = 0.0f;
    float maskFilter = MAX_FILTER;
    std::size_t gearIndex = 0;
    std::size_t ownedGearCount = 2;
    bool suitOwned = false;
};
