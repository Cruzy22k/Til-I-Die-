#include "game/radiation.h"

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
    RadiationDose bare;
    for (int i = 0; i < 1200; ++i)
        if (!bare.update(0.3f, 1.0f / 60.0f))
            return 1;
    if (!check(std::abs(bare.dose() - 30.06f) < 0.1f,
               "bare corridor dose did not reach about 30 after 20 seconds"))
        return 1;

    RadiationDose mask;
    mask.cycleGear();
    if (!check(mask.gear() == RadiationGear::Mask, "gear cycle did not select mask"))
        return 1;
    for (int i = 0; i < 1200; ++i)
        if (!mask.update(0.3f, 1.0f / 60.0f))
            return 1;
    if (!check(mask.dose() < 4.0f && std::abs(mask.filter() - 90.0f) < 0.1f,
               "mask protection or radiation-scaled filter drain is incorrect"))
        return 1;
    if (!check(RadiationDose::protection(RadiationGear::Suit) == 0.02f,
               "future suit protection multiplier is missing"))
        return 1;
    mask.update(0.0f, 10.0f);
    if (!check(std::abs(mask.filter() - 90.0f) < 0.1f,
               "mask filter drained in a safe room"))
        return 1;
    if (!check(mask.dose() < 1.5f, "safe-room dose recovery is not active"))
        return 1;
    if (!check(mask.refillFilter() && mask.filter() == RadiationDose::MAX_FILTER &&
               !mask.refillFilter(),
               "filter station refill did not restore exactly one full filter"))
        return 1;

    RadiationDose suit;
    if (!check(!suit.hasSuit() && suit.acquireSuit() && suit.hasSuit() &&
               !suit.acquireSuit(),
               "suit pickup ownership was not tracked"))
        return 1;
    suit.cycleGear();
    suit.cycleGear();
    if (!check(suit.gear() == RadiationGear::Suit,
               "gear cycling did not include the collected suit"))
        return 1;

    RadiationDose emptyFilter;
    emptyFilter.cycleGear();
    for (int i = 0; i < 3600; ++i)
        emptyFilter.update(1.0f, 1.0f / 60.0f);
    if (!check(emptyFilter.filter() < 0.3f && emptyFilter.dead(),
               "empty mask filter did not remove protection"))
        return 1;

    const float priorDose = bare.dose();
    if (!check(!bare.update(1.1f, 1.0f) && bare.dose() == priorDose,
               "invalid radiation modified player dose"))
        return 1;
    return 0;
}
