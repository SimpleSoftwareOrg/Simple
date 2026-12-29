#ifndef LIB_DRV_UISTREAM_TESTS_UISTREAMKIT_H
#define LIB_DRV_UISTREAM_TESTS_UISTREAMKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/hostsim/tests/stream.h"

enum { UISTREAMKIT_LINES = 16, UISTREAMKIT_TEXT = 16, UISTREAMKIT_DRAWS = 512, UISTREAMKIT_VARY = 5 };

typedef struct uistreamkit_line {
    uint64_t conn;
    uint64_t number;
    bool held;
    char text[UISTREAMKIT_TEXT];
} uistreamkit_line;

typedef struct uistreamkit_run {
    uint32_t unit_len;
    bool endless;
    bool moving;
    bool moved_once;
    bool wrong;
    uint32_t moved_asks;
    uint32_t draws;
    uint32_t line_count;
    uint64_t gen;
    uint64_t given[UI_MAX_CONN];
    uint64_t made[UI_MAX_CONN];
    uint64_t draw_ms[UISTREAMKIT_DRAWS];
    uint64_t units_noted;
    uint64_t bytes_noted;
    uistreamkit_line lines[UISTREAMKIT_LINES];
} uistreamkit_run;

extern uistreamkit_run uistreamkit;

__attribute__((warn_unused_result)) bool uistreamkit_start(uint32_t unit_len);
void uistreamkit_watch(bool noted, bool moved);
__attribute__((warn_unused_result)) uint32_t uistreamkit_client(uint64_t offset, const char *text);
__attribute__((warn_unused_result)) bool uistreamkit_more(uint32_t client, uint64_t offset, const char *text);
__attribute__((warn_unused_result)) bool uistreamkit_go(uint64_t millis);
__attribute__((warn_unused_result)) uint32_t uistreamkit_unit_len(uint64_t number);
__attribute__((warn_unused_result)) uint64_t uistreamkit_delivered(uint32_t client);

#endif
