#include <string.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/sim/appjudge/tests/appjudge_toy.h"
#include "lib/sim/testfit/testfit.h"

enum {
    TOY_DRIVER_ID = 11,
    TOY_DRIVER_SLOT = 7,
    TOY_SOCKET_SLOT = 8,
    TOY_DRIVERS = 9,
    TOY_MODE = 0600,
    TOY_ARRIVE_MS = 10,
    TOY_SOON_MS = 400,
    TOY_QUIET_POLL_MS = 1000,
    TOY_UNSEEN = 2
};

typedef struct toy_text {
    char bytes[JUDGETOY_SCREEN_BYTES];
    size_t len;
} toy_text;

static const char SOCKET_PATH[] = "/run/sim/toy.sock";

hostsim judgetoy_sim;
hostsim_unix judgetoy_unix;
appjudge judgetoy_judge;

static uistream stream;
static root_config root;
static root_driver_spec table[TOY_DRIVERS];
static toy_text shown;
static toy_text before;
static toy_text drawn;
static toy_text visited;
static toy_text asked;
static toy_text heard;
static uint64_t sent[UI_MAX_CONN];
static uint64_t version;
static uint32_t person;
static uint32_t person_lines;
static bool person_here;
static bool someone_acts;

static const root_binding bindings[] = {
    {.system = 0, .kind = JUDGETOY_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = JUDGETOY_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = 0, .kind = JUDGETOY_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = JUDGETOY_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = 0, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK}};

static const appjudge_unseen unseen[TOY_UNSEEN] = {{"toy.guests", "nobody is shown who is here"},
                                                   {"toy.served", "nobody is shown how many asked"}};

static const void *part(const char *name, uint32_t bytes) {
    uint32_t held = 0;
    const void *state = hostsim_state(&judgetoy_sim, 0, name, &held);
    return held == bytes ? state : NULL;
}

static void text_draw(toy_text *text, const judgetoy_view *view) {
    const judgetoy_shown seen = {.view = view, .guests = part("toy.guests", sizeof(judgetoy_guests)),
                                 .served = part("toy.served", sizeof(uint64_t))};
    core_buf_t buffer;
    text->len = 0;
    if (seen.guests == NULL || seen.served == NULL) return;
    if (!core_buf_init(&buffer, text->bytes, sizeof text->bytes)) return;
    if (judgetoy_draw(&seen, &buffer)) text->len = core_buf_len(&buffer);
}

static core_str_t text_of(const toy_text *text) {
    return (core_str_t){text->bytes, text->len};
}

static void refresh(const uistream_ask *ask) {
    judgetoy_view view;
    if (ask->state == NULL || ask->bytes != sizeof view) return;
    memcpy(&view, ask->state, sizeof view);
    before = shown;
    text_draw(&shown, &view);
    if (!core_str_eq(text_of(&before), text_of(&shown))) version++;
}

static void next_unit(uistream_ask *ask) {
    ask->said = UISTREAM_NONE;
    if (sent[ask->slot] == version) return;
    ask->said = UISTREAM_ROOM;
    if (shown.len > ask->room || shown.len > ask->unit_cap) return;
    memcpy(ask->unit, shown.bytes, shown.len);
    ask->unit_len = shown.len & UINT32_MAX;
    ask->said = UISTREAM_UNIT;
    sent[ask->slot] = version;
}

static void screens_ask(void *context, uistream_ask *ask) {
    (void)context;
    if (ask->verb == UISTREAM_REFRESH) refresh(ask);
    if (ask->verb == UISTREAM_NEXT) next_unit(ask);
    if (ask->verb == UISTREAM_RESET) sent[ask->slot] = 0;
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = 0;
}

static const uistream_screens_ops screen_ops = {.ask = screens_ask};

static uint32_t stream_idle(const void *self) {
    (void)self;
    if (judgetoy_given.spins) return 0;
    return someone_acts ? UISTREAM_POLL_MS : TOY_QUIET_POLL_MS;
}

static uistream_who named(void *context, uint32_t slot) {
    (void)context;
    (void)slot;
    return (uistream_who){.person = 1, .how = UI_HOW_SETTINGS};
}

static bool row_start(const root_crew *crew) {
    uistream_config config = {
        .host = &crew->memory->host, .mono = crew->world->mono, .sys = hostsim_unix_table(),
        .sys_ctx = &judgetoy_unix, .path = SOCKET_PATH, .mode = TOY_MODE, .selector = "toy.view",
        .screens = {.ops = &screen_ops},
        .kinds = {.system = 0, .opened = JUDGETOY_UI_OPENED, .action = JUDGETOY_UI_ACTION,
                  .closed = JUDGETOY_UI_CLOSED, .viewer = JUDGETOY_UI_VIEWER}};
    if (judgetoy_given.names_person) config.viewer.person = named;
    return uistream_init(&stream, &config);
}

static const drv_ops *row_saved_ops;

static bool row_take(void *self, const evhost_delivery *delivery) {
    return row_saved_ops->take(self, delivery);
}

static void row_turn(void *self, const drv_turn *turn) {
    row_saved_ops->turn(self, turn);
}

static bool row_busy(const void *self) {
    return row_saved_ops->busy(self);
}

static const drv_ops row_ops = {.take = row_take, .idle_ms = stream_idle, .turn = row_turn, .busy = row_busy};

static drv row_port(const root_crew *crew) {
    drv port = uistream_driver(&stream);
    (void)crew;
    row_saved_ops = port.ops;
    port.ops = &row_ops;
    return port;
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
    if (base == NULL || count + 1u != TOY_DRIVERS) return false;
    memcpy(table, base, count * sizeof base[0]);
    for (uint8_t index = 0; index < count; index++) {
        if (table[index].driver_id == ROOT_DRIVER_SOCKET) table[index].slot = TOY_SOCKET_SLOT;
    }
    table[count] = (root_driver_spec){.driver_id = TOY_DRIVER_ID, .slot = TOY_DRIVER_SLOT,
                                      .failure = "toy: the socket did not open", .start = row_start,
                                      .port = row_port, .wire = row_wire, .inlet = row_inlet};
    return true;
}

static bool world_open(void) {
    hostsim_config config = {.root = &root};
    if (!table_build()) return false;
    judgetoy_app_reset();
    root = (root_config){.host = judgetoy_hosting(), .program = "judgetoy", .bindings = bindings,
                         .binding_count = sizeof bindings / sizeof bindings[0], .drivers = table,
                         .driver_count = TOY_DRIVERS, .front = 0, .issuer_kind = JUDGETOY_ISSUER,
                         .keys_selector = "toy.keys", .endpoints_selector = "toy.table"};
    if (!hostsim_init(&judgetoy_sim, &config)) return false;
    hostsim_unix_init_clock(&judgetoy_unix, &judgetoy_sim.clock);
    return true;
}

bool judgetoy_open(const judgetoy_plan *plan, const appjudge_limit *limits, uint32_t limit_count) {
    appjudge_config config = {.application = judgetoy_application(), .limits = limits, .limit_count = limit_count};
    judgetoy_given = *plan;
    if (!plan->hides_nothing && !plan->counts_visits && !plan->shows_guests) {
        config.unseen = unseen;
        config.unseen_count = TOY_UNSEEN;
    }
    return world_open() && appjudge_init(&judgetoy_judge, &config) && judgetoy_start();
}

static void soon(void) {
    int32_t code;
    someone_acts = true;
    code = hostsim_run_for(&judgetoy_sim, TOY_SOON_MS);
    someone_acts = false;
    testfit_sure(code == HOSTSIM_RUNNING || code == HOSTSIM_CRASHED || code == HOSTSIM_STUCK);
}

static void hear(uint32_t client, toy_text *into) {
    const hostsim_unix_client *line = hostsim_unix_client_of(&judgetoy_unix, client);
    into->len = 0;
    if (line == NULL || line->answer_len > sizeof into->bytes) return;
    memcpy(into->bytes, line->answer, line->answer_len);
    into->len = line->answer_len;
    testfit_sure(hostsim_unix_client_drain(&judgetoy_unix, client, line->answer_len) == into->len);
}

static uint32_t come(void) {
    uint64_t arrive_ms = hostsim_now(&judgetoy_sim) + TOY_ARRIVE_MS;
    uint32_t client = hostsim_unix_client_at(&judgetoy_unix, arrive_ms, NULL, 0);
    soon();
    return client;
}

static void leave(uint32_t client) {
    testfit_sure(hostsim_unix_client_end(&judgetoy_unix, client, hostsim_now(&judgetoy_sim) + TOY_ARRIVE_MS));
    soon();
}

static void person_comes(void) {
    if (person_here && person_lines < HOSTSIM_UNIX_CHUNKS - 1) return;
    if (person_here) leave(person);
    person = come();
    person_here = true;
    person_lines = 0;
    hear(person, &heard);
}

const judgetoy_view *judgetoy_view_of(void) {
    return part("toy.view", sizeof(judgetoy_view));
}

void judgetoy_send(const char *lines) {
    hostsim_unix_span span = {.ptr = lines};
    span.len = testfit_u32(strlen(lines));
    testfit_sure(hostsim_unix_client_more(&judgetoy_unix, person, hostsim_now(&judgetoy_sim) + TOY_ARRIVE_MS, span));
    person_lines++;
}

static void press(const char *lines) {
    person_comes();
    judgetoy_send(lines);
    soon();
    hear(person, &heard);
}

core_str_t judgetoy_press(const char *lines) {
    press(lines);
    return text_of(&heard);
}

core_str_t judgetoy_drawn(void) {
    const judgetoy_view *view = judgetoy_view_of();
    drawn.len = 0;
    if (view != NULL) text_draw(&drawn, view);
    return text_of(&drawn);
}

core_str_t judgetoy_visit(void) {
    uint32_t client = come();
    hear(client, &visited);
    leave(client);
    return text_of(&visited);
}

core_str_t judgetoy_ask(void) {
    const hostsim_request request = {.body = core_str_from_cstr("{}")};
    uint32_t client = hostsim_post(&judgetoy_sim, hostsim_now(&judgetoy_sim) + TOY_ARRIVE_MS, &request);
    core_str_t body;
    soon();
    body = hostsim_body_of(&judgetoy_sim, client);
    asked.len = 0;
    if (body.len == 0 || body.len > sizeof asked.bytes) return text_of(&asked);
    memcpy(asked.bytes, body.ptr, body.len);
    asked.len = body.len;
    return text_of(&asked);
}

uint32_t judgetoy_guest_comes(void) {
    return come();
}

void judgetoy_guest_leaves(uint32_t guest) {
    leave(guest);
}

bool judgetoy_back(core_str_t (*visit)(void)) {
    if (!appjudge_visit(&judgetoy_judge, &judgetoy_sim)) return false;
    return appjudge_back(&judgetoy_judge, &judgetoy_sim, visit());
}

bool judgetoy_note(void) {
    if (!appjudge_visit(&judgetoy_judge, &judgetoy_sim)) return false;
    return appjudge_screen(&judgetoy_judge, &judgetoy_sim, judgetoy_visit());
}

int32_t judgetoy_step(const char *line) {
    if (!appjudge_begin(&judgetoy_judge, &judgetoy_sim)) return ROOT_EXIT_FAILED;
    press(line);
    return appjudge_end(&judgetoy_judge, &judgetoy_sim);
}

static bool step_is_judged(int32_t end) { return end == HOSTSIM_RUNNING || end == HOSTSIM_NOT_QUIET; }

bool judgetoy_step_answered(const char *line) {
    const appjudge_press *press;
    if (!step_is_judged(judgetoy_step(line))) return false;
    press = appjudge_press_at(&judgetoy_judge, 0);
    return appjudge_press_count(&judgetoy_judge) == 1 && appjudge_pressed(&judgetoy_judge, press, text_of(&heard));
}

bool judgetoy_start(void) {
    person_here = false;
    version = 1;
    memset(sent, 0, sizeof sent);
    memset(&shown, 0, sizeof shown);
    judgetoy_process_began();
    if (hostsim_start(&judgetoy_sim) != HOSTSIM_RUNNING) return false;
    person_comes();
    return hostsim_settle_calm(&judgetoy_sim) == HOSTSIM_RUNNING;
}

bool judgetoy_crash(void) {
    hostsim_crash(&judgetoy_sim);
    hostsim_unix_crash(&judgetoy_unix);
    return !hostsim_running(&judgetoy_sim);
}

bool judgetoy_stop(void) {
    int32_t code = appjudge_stop(&judgetoy_judge, &judgetoy_sim);
    hostsim_unix_crash(&judgetoy_unix);
    return code == ROOT_EXIT_OK;
}

bool judgetoy_restart(bool crash) {
    if (!judgetoy_note()) return false;
    if (crash ? !judgetoy_crash() : !judgetoy_stop() || !appjudge_replay(&judgetoy_judge, &judgetoy_sim)) return false;
    return judgetoy_start() && judgetoy_back(judgetoy_visit);
}

const appjudge_row *judgetoy_row(appjudge_rule rule) {
    return appjudge_row_of(&judgetoy_judge, rule);
}

bool judgetoy_rounds(uint32_t rounds) {
    appjudge_rounds(&judgetoy_judge, judgetoy_drawn());
    for (uint32_t index = 0; index < rounds; index++) {
        press("away\nback\n");
        if (!appjudge_round(&judgetoy_judge, judgetoy_drawn())) return false;
    }
    return true;
}

bool judgetoy_session(const judgetoy_plan *plan) {
    uint32_t rounds;
    if (!judgetoy_open(plan, NULL, 0)) return false;
    rounds = judgetoy_row(APPJUDGE_GROWS)->limit;
    if (!judgetoy_step_answered("add\n") || !judgetoy_step_answered("other\n")) return false;
    if (!judgetoy_step_answered("call\n")) return false;
    if (appjudge_rest(&judgetoy_judge, &judgetoy_sim) != HOSTSIM_RUNNING) return false;
    return judgetoy_rounds(rounds) && judgetoy_restart(false) && judgetoy_restart(true);
}
