#include <string.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/sim/hostsim/tests/stream.h"

static const char STREAM_PATH[] = "/run/sim/ui.sock";

hostsim uikit_sim;
hostsim_unix uikit_unix;
uistream uikit_driver;

typedef struct stream_seen {
    uint16_t kind;
    uint32_t count;
    uint32_t want;
    const char *const *lines;
    bool same;
} stream_seen;

static stream_setup setup_now;
static root_config root;
static hostsim_config sim_config;
static root_driver_spec table[STREAM_DRIVER_COUNT];

static bool row_start(const root_crew *crew) {
    uistream_config config = {
        .host = &crew->memory->host, .mono = crew->world->mono, .sys = hostsim_unix_table(), .sys_ctx = &uikit_unix,
        .path = STREAM_PATH, .mode = STREAM_MODE, .selector = "desk.view", .screens = setup_now.screens,
        .viewer = setup_now.viewer,
        .kinds = {.system = 0, .opened = STREAM_UI_OPENED, .action = STREAM_UI_ACTION, .closed = STREAM_UI_CLOSED,
                  .viewer = STREAM_UI_VIEWER}};
    return uistream_init(&uikit_driver, &config);
}

static drv row_port(const root_crew *crew) {
    (void)crew;
    return uistream_driver(&uikit_driver);
}

static bool row_wire(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static const drv_inlet *row_inlet(const root_memory *memory) {
    (void)memory;
    return uistream_inlet(&uikit_driver);
}

static uint8_t build_table(void) {
    uint8_t base_count = 0;
    const root_driver_spec *base = root_default_drivers(&base_count);
    memset(table, 0, sizeof table);
    if (base == NULL || base_count + 1u != STREAM_DRIVER_COUNT) return 0;
    memcpy(table, base, base_count * sizeof base[0]);
    for (uint8_t index = 0; index < base_count; index++) {
        if (table[index].driver_id == ROOT_DRIVER_SOCKET) table[index].slot = STREAM_SOCKET_SLOT;
    }
    table[base_count] = (root_driver_spec){.driver_id = STREAM_DRIVER_ID, .slot = STREAM_DRIVER_SLOT,
                                           .failure = "stream: the ui socket did not open", .start = row_start,
                                           .port = row_port, .wire = row_wire, .inlet = row_inlet};
    return STREAM_DRIVER_COUNT;
}

bool uikit_init(const stream_setup *setup) {
    if (setup == NULL) return false;
    setup_now = *setup;
    uikit_app_reset(setup->pad, setup->twice);
    root = (root_config){.host = uikit_app_hosting(), .program = "stream", .drivers = table,
                         .driver_count = build_table(), .front = 0, .issuer_kind = STREAM_ISSUER,
                         .keys_selector = "desk.keys", .endpoints_selector = "desk.table"};
    sim_config = (hostsim_config){.root = &root};
    if (root.driver_count == 0 || !hostsim_init(&uikit_sim, &sim_config)) return false;
    hostsim_unix_init_clock(&uikit_unix, &uikit_sim.clock);
    return true;
}

int32_t uikit_start(void) {
    return hostsim_start(&uikit_sim);
}

void uikit_crashed(void) {
    hostsim_unix_crash(&uikit_unix);
}

const stream_view *uikit_view_of(void) {
    uint32_t bytes = 0;
    const void *state = hostsim_state(&uikit_sim, 0, "desk.view", &bytes);
    return bytes == sizeof(stream_view) ? state : NULL;
}

static bool is_kind(const rawfile_record *record, uint16_t kind) {
    return (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) && record->head.kind == kind;
}

static bool tail_is(const rawfile_record *record, const char *line) {
    size_t len = strlen(line);
    if (record->head.len != UI_ACTION_BYTES + len) return false;
    return memcmp(record->payload + UI_ACTION_BYTES, line, len) == 0;
}

static bool count_kind(void *context, const rawfile_record *record) {
    stream_seen *seen = context;
    if (is_kind(record, seen->kind)) seen->count++;
    return true;
}

static bool count_line(void *context, const rawfile_record *record) {
    stream_seen *seen = context;
    if (is_kind(record, STREAM_UI_ACTION) && tail_is(record, seen->lines[0])) seen->count++;
    return true;
}

static bool match_lines(void *context, const rawfile_record *record) {
    stream_seen *seen = context;
    if (!is_kind(record, STREAM_UI_ACTION)) return true;
    if (seen->count >= seen->want || !tail_is(record, seen->lines[seen->count])) seen->same = false;
    seen->count++;
    return true;
}

uint32_t uikit_kinds_in_file(uint16_t kind) {
    stream_seen seen = {.kind = kind};
    if (hostsim_records(&uikit_sim, count_kind, &seen) != RAWFILE_OK) return UINT32_MAX;
    return seen.count;
}

uint32_t uikit_lines_in_file(const char *line) {
    const char *const lines[] = {line};
    stream_seen seen = {.lines = lines};
    if (hostsim_records(&uikit_sim, count_line, &seen) != RAWFILE_OK) return UINT32_MAX;
    return seen.count;
}

bool uikit_actions_are(const char *const *lines, uint32_t count) {
    stream_seen seen = {.want = count, .lines = lines, .same = true};
    if (hostsim_records(&uikit_sim, match_lines, &seen) != RAWFILE_OK) return false;
    return seen.same && seen.count == count;
}

bool uikit_replays_same(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&uikit_sim, &report) == EVREPLAY_SAME;
}
