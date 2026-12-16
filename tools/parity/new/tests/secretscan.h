#ifndef TOOLS_PARITY_NEW_TESTS_SECRETSCAN_H
#define TOOLS_PARITY_NEW_TESTS_SECRETSCAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

typedef enum {
    SECRETSCAN_EVENTS = 0,
    SECRETSCAN_LAKE,
    SECRETSCAN_BLOBS,
    SECRETSCAN_LOGS,
    SECRETSCAN_REPLIES,
    SECRETSCAN_PLACES
} secretscan_place;

bool secretscan_readable(secretscan_place place);
bool secretscan_holds(secretscan_place place, core_str_t needle);
const char *secretscan_place_name(secretscan_place place);
uint32_t secretscan_secrets(void);
core_str_t secretscan_secret(uint32_t index);
const char *secretscan_secret_name(uint32_t index);

#endif
