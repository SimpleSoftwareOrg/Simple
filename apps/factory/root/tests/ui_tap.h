#ifndef APPS_FACTORY_ROOT_TESTS_UI_TAP_H
#define APPS_FACTORY_ROOT_TESTS_UI_TAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { UI_TAP_BYTES = 131072, UI_TAP_STEP_MS = 10 };

typedef struct ui_tap {
    uint32_t client;
    uint32_t len;
    char bytes[UI_TAP_BYTES];
} ui_tap;

typedef struct ui_tap_world {
    hostsim *host;
    hostsim_unix *twin;
} ui_tap_world;

void ui_tap_open(ui_tap *tap, uint32_t client);
__attribute__((warn_unused_result)) bool ui_tap_run(const ui_tap_world *world, ui_tap *taps, uint32_t count, uint64_t millis);
__attribute__((warn_unused_result)) core_str_t ui_tap_text(const ui_tap *tap);
__attribute__((warn_unused_result)) bool ui_tap_follows(const ui_tap *tap, const char *const *parts, uint32_t count);

#endif
