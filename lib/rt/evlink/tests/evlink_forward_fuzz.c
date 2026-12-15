#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { BODY_CAP = RAWFILE_MAX_BODY_BYTES, MAX_OPERATIONS = 16, OPERATIONS = 8, NEWER = 0, OLDER = 1, SYSTEMS = 3 };

static kit_host g_host;
static kit_host g_replay;
static evlink g_links;
static evlink g_again;
static _Alignas(8) unsigned char g_windows[EV_MAX_SYSTEMS * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_body[BODY_CAP];
static unsigned char g_written[BODY_CAP];
static unsigned char g_rewritten[BODY_CAP];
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

static uint32_t newer_body(void) {
    uint32_t bytes;
    require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2) == RAWFILE_OK);
    require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) == RAWFILE_OK);
    require(evlink_kit_drain(&g_host) == RAWFILE_OK);
    require(evlink_kit_open(&g_host, g_plans[NEWER]) == EVLINK_OK);
    bytes = evlink_body(&g_host.links, g_body, BODY_CAP);
    require(bytes > 0);
    return bytes;
}

static uint64_t write_open(uint8_t tail, uint32_t bytes) {
    uint64_t offset = rawfile_synced_end(&g_host.file);
    kit_group_begin(&g_host);
    require(kit_group_body(&g_host, RAWFILE_OPEN, g_body, bytes));
    require(kit_group_commit(&g_host) == RAWFILE_OK);
    if ((tail & 1u) != 0) require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1u + tail % 3u) == RAWFILE_OK);
    if ((tail & 2u) != 0) require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) == RAWFILE_OK);
    if ((tail & 4u) != 0) require(kit_emit(&g_host, ALPHA, ALPHA_EXTRA, 1) == RAWFILE_OK);
    return offset;
}

static bool flip_body(const uint8_t *data, size_t size, uint32_t bytes) {
    size_t index;
    for (index = 0; index + 3 <= size; index += 3) {
        uint32_t place = (uint32_t)data[index] | ((uint32_t)data[index + 1] << 8);
        g_body[place % bytes] ^= data[index + 2];
    }
    return size >= 3;
}

static rawfile_record record_at(const unsigned char *body, uint32_t bytes, uint64_t offset) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_OPEN;
    record.size = 16u + ((bytes + 7u) & ~7u);
    record.offset = offset;
    record.group = offset;
    record.body = body;
    record.body_bytes = bytes;
    return record;
}

static void check_bounds(const evlink *links) {
    uint16_t total = evplan_system_count(g_plans[OLDER]);
    require(links->route_count <= EV_MAX_ROUTES && links->ahead_count <= EVLINK_AHEAD_MAX);
    require(links->future.bytes <= EVLINK_FUTURE_BYTES && total + links->future.count <= EV_MAX_SYSTEMS);
    require(evlink_future_systems(links) == links->future.count);
}

static bool apply_older(evlink *links, const unsigned char *body, uint32_t bytes, uint64_t offset) {
    evlink_args args = {g_plans[OLDER], &g_host.file, g_windows, KIT_WINDOW_BYTES, false, NULL, 0};
    rawfile_record record = record_at(body, bytes, offset);
    evlink_rc result;
    require(evlink_init(links, &args));
    result = evlink_apply(links, &record);
    require(result <= EVLINK_ROUTES_FULL && result != EVLINK_END && result != EVLINK_ARG);
    if (result != EVLINK_OK) return false;
    check_bounds(links);
    result = evlink_begin(links);
    require(result <= EVLINK_ROUTES_FULL && result != EVLINK_END && result != EVLINK_ARG);
    return result == EVLINK_OK;
}

static void check_newer_reads(const unsigned char *body, uint32_t bytes, uint64_t offset) {
    evlink_args args = {g_plans[NEWER], &g_host.file, g_windows, KIT_WINDOW_BYTES, false, NULL, 0};
    rawfile_record record = record_at(body, bytes, offset);
    require(evlink_init(&g_again, &args));
    require(evlink_apply(&g_again, &record) == EVLINK_OK);
    require(evlink_begin(&g_again) == EVLINK_OK);
}

static void run_body(const uint8_t *data, size_t size) {
    uint32_t bytes = newer_body();
    uint64_t offset;
    uint32_t written;
    bool flipped = flip_body(data + 1, size - 1, bytes);
    if ((data[0] & 2u) != 0) {
        offset = write_open((uint8_t)(data[0] >> 2), bytes);
        (void)apply_older(&g_links, g_body, bytes, offset);
        return;
    }
    offset = rawfile_synced_end(&g_host.file);
    if (!apply_older(&g_links, g_body, bytes, offset)) return;
    written = evlink_body(&g_links, g_written, BODY_CAP);
    require(written > 0);
    require(apply_older(&g_again, g_written, written, offset + 8u));
    require(evlink_body(&g_again, g_rewritten, BODY_CAP) == written);
    require(memcmp(g_written + 16, g_rewritten + 16, written - 16u) == 0);
    if (!flipped) check_newer_reads(g_written, written, offset + 8u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) return 0;
    start();
    if ((data[0] & 1u) == 0) run_builds(data, size);
    if ((data[0] & 1u) != 0) run_body(data, size);
    return 0;
}
