#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/roottimes/src/roottimes_internal.h"

enum { LINE_BYTES = 256 };

static endpoints_state table;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void table_ready(void) {
    static const char TEXTS[] = "calendarupcoming";
    memcpy(table.texts.bytes, TEXTS, sizeof TEXTS - 1u);
    table.texts.used = sizeof TEXTS - 1u;
    table.menu.actions[0] = (endpoints_action){.family = {.start = 0, .bytes = 8}, .name = {.start = 8, .bytes = 8}};
    table.menu.action_count = 1;
}

static bool known(core_str_t name) {
    static const char *const NAMES[] = {"other",      "tools/call", "tools/list",      "initialize",
                                        "ping",       "calendar.upcoming", "server/discover", "notifications/initialized"};
    for (size_t index = 0; index < sizeof NAMES / sizeof NAMES[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(NAMES[index]))) return true;
    }
    return false;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t given = {(const char *)data, size};
    static root_times_asked asked;
    static char line[LINE_BYTES];
    core_buf_t name;
    table_ready();
    fuzz_require(core_buf_init(&name, line, sizeof line));
    root_times_read(given, &asked);
    root_times_name(&table, &asked, &name);
    fuzz_require(known(core_buf_str(&name)));
    fuzz_require(core_buf_init(&name, line, sizeof line));
    root_times_tap_name(&table, given, &name);
    fuzz_require(known(core_buf_str(&name)));
    return 0;
}
