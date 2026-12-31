#include <string.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/sim/uiline/tests/uiline_desk.h"
#include "lib/sim/testfit/testfit.h"

enum { DESK_DRIVER_ID = 11, DESK_DRIVER_SLOT = 7, DESK_SOCKET_SLOT = 8, DESK_DRIVERS = 9, DESK_MODE = 0600 };

hostsim uilinedesk_sim;
uiline uilinedesk_line;
const char uilinedesk_path[] = "/run/sim/desk.sock";

static uistream stream;
static root_config root;
static root_driver_spec table[DESK_DRIVERS];
static char screen[UILINEDESK_SCREEN_BYTES];
static uint32_t screen_len;
static uint32_t screen_pad;
static uint64_t version;
static uint64_t given[UI_MAX_CONN];

static void draw(const uistream_ask *ask) {
    uilinedesk_view view;
    core_buf_t text;
    if (ask->state == NULL || ask->bytes != sizeof view) return;
    memcpy(&view, ask->state, sizeof view);
    CORE_BUF_START(&text, screen);
    core_buf_put_u64(&text, view.count);
    for (uint32_t index = 0; index < screen_pad; index++) core_buf_put_char(&text, 'x');
    core_buf_put_char(&text, '\n');
    screen_len = testfit_u32(core_buf_len(&text));
    version = view.count + 1;
}

static void next_unit(uistream_ask *ask) {
    ask->said = UISTREAM_NONE;
    if (given[ask->slot] == version) return;
    ask->said = UISTREAM_ROOM;
    if (screen_len > ask->room) return;
    memcpy(ask->unit, screen, screen_len);
    ask->unit_len = screen_len;
    ask->said = UISTREAM_UNIT;
    given[ask->slot] = version;
}

static void screens_ask(void *context, uistream_ask *ask) {
    (void)context;
    if (ask->verb == UISTREAM_REFRESH) draw(ask);
    if (ask->verb == UISTREAM_NEXT) next_unit(ask);
    if (ask->verb == UISTREAM_RESET) given[ask->slot] = 0;
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = 0;
}

static const uistream_screens_ops screen_ops = {.ask = screens_ask};

static bool row_start(const root_crew *crew) {
    uistream_config config = {
        .host = &crew->memory->host, .mono = crew->world->mono, .sys = uiline_table(),
        .sys_ctx = &uilinedesk_line, .path = uilinedesk_path, .mode = DESK_MODE, .selector = "desk.view",
        .screens = {.ops = &screen_ops},
        .kinds = {.system = 0, .opened = UILINEDESK_UI_OPENED, .action = UILINEDESK_UI_ACTION,
                  .closed = UILINEDESK_UI_CLOSED}};
    return uistream_init(&stream, &config);
}

static drv row_port(const root_crew *crew) {
    (void)crew;
    return uistream_driver(&stream);
}

static bool row_wire(root_wiring *wiring, const ev_system *system, const root_wish *wish) {
    (void)wiring;
    (void)system;
    (void)wish;
    return false;
}

static const drv_inlet *row_inlet(const root_memory *memory) {
    (void)memory;
    return uistream_inlet(&stream);
}

static bool table_build(void) {
    uint8_t count = 0;
    const root_driver_spec *base = root_default_drivers(&count);
    if (base == NULL || count + 1u != DESK_DRIVERS) return false;
    memcpy(table, base, count * sizeof base[0]);
    for (uint8_t index = 0; index < count; index++) {
        if (table[index].driver_id == ROOT_DRIVER_SOCKET) table[index].slot = DESK_SOCKET_SLOT;
    }
    table[count] = (root_driver_spec){.driver_id = DESK_DRIVER_ID, .slot = DESK_DRIVER_SLOT,
                                      .failure = "desk: the socket did not open", .start = row_start,
                                      .port = row_port, .wire = row_wire, .inlet = row_inlet};
    return true;
}

static void process_ended(void *context) {
    uiline_crash(context);
}

int32_t uilinedesk_start(void) {
    version = 0;
    screen_len = 0;
    memset(given, 0, sizeof given);
    return hostsim_start(&uilinedesk_sim);
}

static const hostsim_process_ops process_ended_ops = {.ended = process_ended};

bool uilinedesk_open(uint32_t pad, uint64_t seed) {
    hostsim_config config = {.root = &root, .process_ended = &process_ended_ops, .process_context = &uilinedesk_line};
    screen_pad = pad;
    if (!table_build()) return false;
    root = (root_config){.host = uilinedesk_hosting(), .program = "linedesk", .drivers = table,
                         .driver_count = DESK_DRIVERS, .front = 0, .issuer_kind = UILINEDESK_ISSUER,
                         .keys_selector = "desk.keys", .endpoints_selector = "desk.table"};
    if (!hostsim_init(&uilinedesk_sim, &config)) return false;
    if (!uiline_init(&uilinedesk_line, &uilinedesk_sim.clock, seed)) return false;
    return uilinedesk_start() == HOSTSIM_RUNNING;
}

const uilinedesk_view *uilinedesk_view_of(void) {
    uint32_t bytes = 0;
    const void *state = hostsim_state(&uilinedesk_sim, 0, "desk.view", &bytes);
    return bytes == sizeof(uilinedesk_view) ? state : NULL;
}
