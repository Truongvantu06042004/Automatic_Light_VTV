#include "app_feature_policy.h"

#include <string.h>

bool sl_ota_features_for_version(const char *version, sl_ota_features_t *out)
{
    if (!version || !out)
        return false;

    if (!strcmp(version, "1.1.6")) {
        *out = (sl_ota_features_t){.brightness = true, .colour = true};
        return true;
    }
    if (!strcmp(version, "1.1.7")) {
        *out = (sl_ota_features_t){.brightness = false, .colour = true};
        return true;
    }
    if (!strcmp(version, "1.1.8")) {
        *out = (sl_ota_features_t){.brightness = true, .colour = false};
        return true;
    }
    return false;
}
