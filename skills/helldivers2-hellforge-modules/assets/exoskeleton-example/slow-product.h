/* Pure formula extracted from the current build-25480438 approach.
 * Not an installable hook. Resolve the real wearer and channel records first.
 * Historical exoskeleton.h mutates accumulators; prefer this read-only model. */
#pragma once
#include <math.h>

static float exo_reviewed_speed_product(float native, const float channels[5])
{
    float baseline=1.0f,slow=1.0f;
    for (unsigned i=0;i<5;++i) {
        const float value=channels[i];
        if (!isfinite(value) || value<0 || value>16) return native;
        if (i==3 || value>=1) baseline*=value;
        else slow*=value;
    }
    return baseline*(1.0f-(1.0f-slow)*0.30f);
}
