#ifndef PARCELSENSE_MODEL_H
#define PARCELSENSE_MODEL_H

#include <stddef.h>

/* Strong definition is supplied by the exported real-data model. The weak
 * firmware fallback returns -1 until that model is linked. */
int parcelsense_predict(const float *features, size_t count);

#endif
