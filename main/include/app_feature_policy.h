#pragma once

#include <stdbool.h>

typedef struct {
    bool brightness;
    bool colour;
} sl_ota_features_t;

/* Returns the RainMaker control schema for one supported OTA demo version. */
bool sl_ota_features_for_version(const char *version, sl_ota_features_t *out);
