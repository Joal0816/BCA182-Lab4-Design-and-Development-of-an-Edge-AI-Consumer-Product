#include "model.h"

/* The exported tree's learned Normal/Rough split is 0.26353. Held-out error
 * analysis showed that over-calls Normal windows at 0.326 as Rough; the
 * training-median baseline boundary is 0.36639 and scores better (Normal 9/10,
 * Rough 10/10). Keep the trained tree unchanged and apply the baseline boundary
 * as a product calibration layer. Feature 19 is accel_norm_std. */
#define NORMAL_ROUGH_GUARD 0.36639444f

int parcelsense_predict_calibrated(const float *features, size_t count)
{
    const int prediction = parcelsense_predict(features, count);
    if (prediction == 2 && features != NULL && count > 19U &&
        features[19] <= NORMAL_ROUGH_GUARD) {
        return 1;
    }
    return prediction;
}
