#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/forward_body.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { READ_BACK_WITHIN = 1000, MAX_OPERATIONS = 16, OPERATIONS = 8, NEWER = 0, OLDER = 1, SYSTEMS = 3 };

static kit_host g_host;
static kit_host g_replay;
static const evplan *g_plans[2];
static uint16_t g_build;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void start(void) {
    require(link_kit_start());
    g_plans[NEWER] = kit_plan(NEWER, &evlink_after_application);
    g_plans[OLDER] = kit_plan(OLDER, &evlink_pair_application);
    require(g_plans[NEWER] != NULL && g_plans[OLDER] != NULL);
    require(evlink_kit_open(&g_host, g_plans[NEWER]) == EVLINK_OK);
    g_build = NEWER;
}

static void emit_known(uint8_t operation) {
    require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1u + (uint32_t)((operation >> 3) % 3u)) == RAWFILE_OK);
}

static void emit_newer(uint8_t operation) {
    uint16_t kind = (operation & 8u) != 0 ? ALPHA_EXTRA : ALPHA_NOTE;
    if (g_build != NEWER) return;
    if ((operation & 16u) != 0) require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) == RAWFILE_OK);
    if ((operation & 16u) == 0) require(kit_emit(&g_host, ALPHA, kind, 1) == RAWFILE_OK);
}

static void deliver_known(uint8_t operation) {
    require(kit_deliver(&g_host, BETA, 1u + (uint32_t)((operation >> 3) % 3u)) == RAWFILE_OK);
}

static void deliver_newer(uint8_t operation) {
    if (g_build == NEWER) require(kit_deliver(&g_host, GAMMA, 1u + (uint32_t)((operation >> 3) % 3u)) == RAWFILE_OK);
}

static void open_newer(uint8_t operation) {
    (void)operation;
    require(evlink_kit_open(&g_host, g_plans[NEWER]) == EVLINK_OK);
    g_build = NEWER;
}

static void open_older(uint8_t operation) {
    evlink_rc result = evlink_kit_open(&g_host, g_plans[OLDER]);
    (void)operation;
    require(result == EVLINK_OK || result == EVLINK_DROPPED);
    g_build = OLDER;
    if (result != EVLINK_OK) open_newer(operation);
}

static void drain(uint8_t operation) {
    (void)operation;
    require(evlink_kit_drain(&g_host) == RAWFILE_OK);
}

typedef void (*operation_step)(uint8_t operation);

static const operation_step g_steps[OPERATIONS] = {emit_known, emit_newer, deliver_known, deliver_newer,
                                                   open_newer, open_older, open_older, drain};

static void run_builds(const uint8_t *data, size_t size) {
    uint16_t target;
    for (size_t index = 1; index < size && index < MAX_OPERATIONS; index++) g_steps[data[index] % OPERATIONS](data[index]);
    require(evlink_kit_open(&g_host, g_plans[NEWER]) == EVLINK_OK);
    require(evlink_kit_drain(&g_host) == RAWFILE_OK);
    require(link_kit_replay(&g_replay, g_plans[NEWER]) == EVLINK_OK);
    for (target = 0; target < SYSTEMS; target++) require(evlink_pending(&g_replay.links, target) == 0);
}

static void run_body(const uint8_t *data, size_t size) {
    static uint32_t bodies;
    static uint32_t read_back;
    forward_end end = forward_body_run(data, size);
    require(end != FORWARD_BROKEN);
    bodies++;
    if (end == FORWARD_READ_BACK || end == FORWARD_READ_BY_NEWER) read_back++;
    require(bodies < READ_BACK_WITHIN || read_back > 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return 0;
    if ((data[0] & 1u) != 0) {
        run_body(data, size);
        return 0;
    }
    start();
    run_builds(data, size);
    return 0;
}
