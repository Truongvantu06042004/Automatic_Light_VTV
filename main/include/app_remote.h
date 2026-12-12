#pragma once
#include "app_model.h"
typedef enum { SL_REMOTE_BOOL, SL_REMOTE_INT, SL_REMOTE_STRING } sl_remote_type_t;
bool sl_remote_decode(const char *name, sl_remote_type_t type, int number, const char *text,
                      sl_event_t *event);
