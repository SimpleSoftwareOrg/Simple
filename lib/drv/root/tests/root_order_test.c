#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"

static const char *const EXPECTED_ORDER[] = {
    "clock", "console", "blobs", "https", "drop", "media", "exports", "socket",
};

static const char *driver_name(const drv *slot) {
    if (slot->self == NULL) return "idle";
    if (slot->self == &fx_memory.clock) return "clock";
    if (slot->self == &fx_memory.console) return "console";
    if (slot->self == &fx_memory.stores) return "blobs";
    if (slot->self == &fx_memory.calls) return "https";
    if (slot->self == &fx_memory.dropped) return "drop";
    if (slot->self == &fx_memory.media.server) return "media";
    if (slot->self == &fx_memory.media.maker) return "exports";
    if (slot->self == &fx_memory.sockets) return "socket";
    return "unknown";
}

static const char *expected_name(uint32_t slot) {
    uint32_t expected_count = (uint32_t)(sizeof EXPECTED_ORDER / sizeof EXPECTED_ORDER[0]);
    return slot < expected_count ? EXPECTED_ORDER[slot] : "none";
}

static const char *found_name(const drv *drivers, uint32_t found_count, uint32_t slot) {
    return slot < found_count ? driver_name(&drivers[slot]) : "none";
}

static void report_mismatch(const drv *drivers, uint32_t found_count, uint32_t limit, uint32_t idle_slot) {
    for (uint32_t slot = 0; slot < limit; slot++) {
        (void)fprintf(stderr, "slot %u: expected %s, found %s\n", (unsigned)slot, expected_name(slot),
                      found_name(drivers, found_count, slot));
    }
    if (idle_slot < limit) {
        (void)fprintf(stderr,
                      "slot %u is idle: this test's setup no longer enables every driver; fix the setup, not the list\n",
                      (unsigned)idle_slot);
    } else {
        (void)fprintf(stderr,
                      "the order of the root's drivers changed; if that is intended, change the list in this test "
                      "in the same pull request and say why in its description\n");
    }
}

static bool check_order(const drv *drivers, uint32_t found_count) {
    uint32_t expected_count = (uint32_t)(sizeof EXPECTED_ORDER / sizeof EXPECTED_ORDER[0]);
    uint32_t limit = expected_count > found_count ? expected_count : found_count;
    bool matched = expected_count == found_count;
    uint32_t idle_slot = limit;
    for (uint32_t slot = 0; slot < limit; slot++) {
        const char *found = found_name(drivers, found_count, slot);
        if (idle_slot == limit && strcmp(found, "idle") == 0) idle_slot = slot;
        if (strcmp(expected_name(slot), found) != 0) matched = false;
    }
    if (matched) return true;
    report_mismatch(drivers, found_count, limit, idle_slot);
    return false;
}

static void t_the_root_registers_its_drivers_in_order(ctest_t *test) {
    root_crew crew = {.world = &fx_world, .memory = &fx_memory, .program = "demo"};
    root_fx_reset();
    fx_memory.wiring.store_count = 1;
    fx_memory.wiring.call_count = 1;
    fx_memory.media.server.config.host = &fx_memory.host;
    fx_memory.wiring.exports.write_kind = 1;
    CHECK(test, root_loop_init(&crew));
    CHECK(test, check_order(fx_memory.loop.drivers, fx_memory.loop.config.driver_count));
}

CTEST_SUITE("root_order", {"the_root_registers_its_drivers_in_order", t_the_root_registers_its_drivers_in_order})
