#include "lib/rt/evlink/tests/forward_body.h"

#include <stdbool.h>
#include <string.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum {
    BODY_CAP = RAWFILE_MAX_BODY_BYTES,
    NEWER = 0,
    OLDER = 1,
    START_AT = 8,
    HEAD_BYTES = 16,
    FLIP_BYTES = 3,
    IN_FILE = 1u << 1,
    TAIL_KNOWN = 1u << 2,
    TAIL_GAMMA = 1u << 3,
    TAIL_EXTRA = 1u << 4
};

typedef struct open_body {
    const unsigned char *bytes;
    uint32_t size;
    uint64_t offset;
} open_body;

static kit_host g_host;
static evlink g_links;
static evlink g_again;
static _Alignas(8) unsigned char g_windows[EV_MAX_SYSTEMS * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_body[BODY_CAP];
static unsigned char g_written[BODY_CAP];
static unsigned char g_rewritten[BODY_CAP];
static const evplan *g_plans[2];

static uint64_t start_of(const unsigned char *body) {
    uint64_t start = 0;
    for (uint32_t index = 0; index < 8; index++) start |= (uint64_t)body[START_AT + index] << (8 * index);
    return start;
}

static bool open_newer(void) {
    return evlink_kit_open(&g_host, g_plans[NEWER]) == EVLINK_OK;
}

static bool newer_file(void) {
    if (!link_kit_start()) return false;
    g_plans[NEWER] = kit_plan(NEWER, &evlink_after_application);
    g_plans[OLDER] = kit_plan(OLDER, &evlink_pair_application);
    if (g_plans[NEWER] == NULL || g_plans[OLDER] == NULL || !open_newer()) return false;
    if (kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2) != RAWFILE_OK) return false;
    if (kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) != RAWFILE_OK) return false;
    return evlink_kit_drain(&g_host) == RAWFILE_OK && open_newer();
}

static bool write_open(uint8_t choice, uint32_t bytes) {
    kit_group_begin(&g_host);
    if (!kit_group_body(&g_host, RAWFILE_OPEN, g_body, bytes)) return false;
    if (kit_group_commit(&g_host) != RAWFILE_OK) return false;
    if ((choice & TAIL_KNOWN) != 0 && kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1u + choice % 3u) != RAWFILE_OK) return false;
    if ((choice & TAIL_GAMMA) != 0 && kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) != RAWFILE_OK) return false;
    return (choice & TAIL_EXTRA) == 0 || kit_emit(&g_host, ALPHA, ALPHA_EXTRA, 1) == RAWFILE_OK;
}

static bool flip_body(const uint8_t *data, size_t size, uint32_t bytes) {
    for (size_t index = 0; index + FLIP_BYTES <= size; index += FLIP_BYTES) {
        uint32_t place = (uint32_t)data[index] | ((uint32_t)data[index + 1] << 8);
        g_body[place % bytes] ^= data[index + 2];
    }
    return size >= FLIP_BYTES;
}

static rawfile_record record_of(const open_body *body) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_OPEN;
    record.size = 16u + ((body->size + 7u) & ~7u);
    record.offset = body->offset;
    record.group = body->offset;
    record.body = body->bytes;
    record.body_bytes = body->size;
    return record;
}

static evlink_rc apply_fresh(evlink *links, uint16_t build, const open_body *body) {
    evlink_args args = {g_plans[build], &g_host.file, g_windows, KIT_WINDOW_BYTES, false, NULL, 0};
    rawfile_record record = record_of(body);
    uint64_t start = start_of(body->bytes);
    if (!evlink_init(links, &args)) return EVLINK_ARG;
    if (start > 0) links->starts = start - 1u;
    return evlink_apply(links, &record);
}

static bool is_defined(evlink_rc result) {
    return result <= EVLINK_ROUTES_FULL && result != EVLINK_END && result != EVLINK_ARG;
}

static bool in_bounds(const evlink *links) {
    uint16_t total = evplan_system_count(g_plans[OLDER]);
    if (links->route_count > EV_MAX_ROUTES || links->ahead_count > EVLINK_AHEAD_MAX) return false;
    if (links->future.bytes > EVLINK_FUTURE_BYTES || total + links->future.count > EV_MAX_SYSTEMS) return false;
    return evlink_future_systems(links) == links->future.count;
}

static evlink_rc apply_older(evlink *links, const open_body *body) {
    evlink_rc result = apply_fresh(links, OLDER, body);
    if (result != EVLINK_OK) return is_defined(result) ? result : EVLINK_ARG;
    if (!in_bounds(links)) return EVLINK_ARG;
    result = evlink_begin(links);
    return is_defined(result) ? result : EVLINK_ARG;
}

static bool reads_back(const open_body *written) {
    if (written->size == 0 || start_of(written->bytes) != start_of(g_body) + 1u) return false;
    if (apply_older(&g_again, written) != EVLINK_OK) return false;
    if (evlink_body(&g_again, g_rewritten, BODY_CAP) != written->size) return false;
    return memcmp(g_written + HEAD_BYTES, g_rewritten + HEAD_BYTES, written->size - HEAD_BYTES) == 0;
}

static bool newer_reads(const open_body *written) {
    return apply_fresh(&g_again, NEWER, written) == EVLINK_OK && evlink_begin(&g_again) == EVLINK_OK;
}

static bool keeps_all(uint32_t size, uint32_t written) {
    if (written != size || memcmp(g_written, g_body, START_AT) != 0) return false;
    return memcmp(g_written + HEAD_BYTES, g_body + HEAD_BYTES, size - HEAD_BYTES) == 0;
}

static evlink_rc expected_of(uint8_t choice) {
    bool pending = (choice & IN_FILE) != 0 && (choice & (TAIL_GAMMA | TAIL_EXTRA)) != 0;
    return pending ? EVLINK_DROPPED : EVLINK_OK;
}

static forward_end rewrite(uint32_t size, bool flipped) {
    open_body written = {g_written, 0, rawfile_synced_end(&g_host.file) + 8u};
    written.size = evlink_body(&g_links, g_written, BODY_CAP);
    if (!reads_back(&written)) return FORWARD_BROKEN;
    if (flipped) return FORWARD_READ_BACK;
    return keeps_all(size, written.size) && newer_reads(&written) ? FORWARD_READ_BY_NEWER : FORWARD_BROKEN;
}

static forward_end run_older(const open_body *body, uint8_t choice, bool flipped) {
    evlink_rc result = apply_older(&g_links, body);
    if (result == EVLINK_ARG || (!flipped && result != expected_of(choice))) return FORWARD_BROKEN;
    if (result == EVLINK_OK) return rewrite(body->size, flipped);
    return result == EVLINK_DROPPED ? FORWARD_DROPPED : FORWARD_REFUSED;
}

forward_end forward_body_run(const uint8_t *data, size_t size) {
    open_body body = {g_body, 0, 0};
    bool flipped;
    if (size < 1 || !newer_file()) return FORWARD_BROKEN;
    body.size = evlink_body(&g_host.links, g_body, BODY_CAP);
    body.offset = rawfile_synced_end(&g_host.file);
    if (body.size == 0) return FORWARD_BROKEN;
    flipped = flip_body(data + 1, size - 1, body.size);
    if ((data[0] & IN_FILE) != 0 && !write_open(data[0], body.size)) return FORWARD_BROKEN;
    return run_older(&body, data[0], flipped);
}
