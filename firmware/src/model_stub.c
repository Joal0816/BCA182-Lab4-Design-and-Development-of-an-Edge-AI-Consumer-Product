#include "model.h"

/* Weak fallback: no trained model linked yet. A generated model.c defining a
 * strong parcelsense_predict overrides this at link time. */
__attribute__((weak)) int parcelsense_predict(const float *features, size_t count)
{
    (void)features;
    (void)count;
    return -1;
}
