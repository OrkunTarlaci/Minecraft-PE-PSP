#include "world/level/levelgen/gen_features.h"

const GenFeatureDef kGenFeatures[GEN_FEATURE_COUNT] = {

    { "Generate Caves", true },

    { "Extra Vegetation", true },
};

int genFeaturesDefaultMask() {
    int mask = 0;
    for (int i = 0; i < GEN_FEATURE_COUNT; i++)
        if (kGenFeatures[i].defaultOn) mask |= 1 << i;
    return mask;
}

bool genFeatureEnabled(int mask, int feature) {
    // caves and extra vegetation are always on (world types without them say
    // so via genFeatureAllowed / supportsGenFeatures); the mask is ignored
    (void)mask; (void)feature;
    return true;
}

int genFeatureToggled(int mask, int feature) {
    return mask | (1 << feature);   // nothing can be switched off
}
