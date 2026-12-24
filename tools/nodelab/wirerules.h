#ifndef TOOLS_NODELAB_WIRERULES_H
#define TOOLS_NODELAB_WIRERULES_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum { WIRE_INTO = 0, WIRE_FROM = 1, WIRE_WAYS = 2, WIRE_NODES = 256 };

typedef enum wiremode { WIRE_NONE = 0, WIRE_HOLD, WIRE_LATE, WIRE_BREAK } wiremode;

typedef struct wirerule {
    wiremode mode;
    uint32_t amount;
} wirerule;

typedef struct wirerules {
    wirerule table[WIRE_NODES][WIRE_WAYS];
} wirerules;

extern const char *const wirerules_words[];
extern const char *const wirerules_ways[];

uint32_t wirerules_read(wirerules *rules, core_str_t text);

#endif
