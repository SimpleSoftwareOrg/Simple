#include "lib/mod/landing/order/tests/order_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/catalog/landing_checks.h"

enum { KIT_AREA = 2097152, KIT_JOURNAL = 8388608, KIT_STEP = 1048576, KIT_START_S = 1798100000, KIT_MICROS = 1000000, KIT_INPUTS = ORDER_APP_KINDS };

typedef struct kit_scratch {
    intake_scratch intake;
    hands_scratch hands;
    order_scratch order;
} kit_scratch;

static evtest_kit kit;
static order_book saved;
static intake_book seen_by_order;
static kit_scratch scratch;
static _Alignas(8) unsigned char area[KIT_AREA];
static _Alignas(8) unsigned char journal[KIT_JOURNAL];
static ev_kind_ref inputs[KIT_INPUTS];
static uint32_t now_s;
static uint32_t process_s;
static bool clock_unknown;
static uint64_t stepped;
static order_kit_settings settings;

static int64_t now_us(void) {
    return clock_unknown ? INT64_MIN : (int64_t)now_s * KIT_MICROS;
}

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    uint32_t bytes = 0;
    order_seen seen = {.book = evtest_state(bench, "landing.order", &bytes), .intake = &seen_by_order,
                       .projects = evtest_state(bench, "landing.order.projects", &bytes),
                       .homes = evtest_state(bench, "landing.hands.projects", &bytes), .time_us = time_known ? now_us() : INT64_MIN};
    (void)context;
    clockwake_need need = order_need(&seen);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

typedef struct kit_project {
    const char *name;
    uint64_t memory;
    uint32_t project;
    uint32_t checks;
    uint32_t limit_ms;
    uint32_t hosted_checks;
    uint32_t without_hosted;
    uint8_t mark;
} kit_project;

static const kit_project kit_projects[] = {
    {"kite", 8000000000, 1, 3, 600000, ORDER_KIT_JOBS, 0, 0},
    {"rain", 6000000000, 2, 1, 500000, 0, 1, 20},
    {"snow", 5000000000, 4, 2, 400000, 2, 0, 40},
};

static void fill_project(hands_project *home, order_project *row, const kit_project *from) {
    home->project = from->project;
    home->memory_limit_bytes = from->memory;
    memcpy(home->build_name, from->name, sizeof "kite");
    memcpy(home->repository, "/homes/one", sizeof "/homes/one");
    *row = (order_project){.project = from->project, .checks = from->checks, .limit_ms = from->limit_ms,
                           .hosted_checks = from->hosted_checks, .without_hosted = from->without_hosted};
    memset(row->image, 5 + from->mark, sizeof row->image);
    memset(row->rules, 6 + from->mark, sizeof row->rules);
    memset(row->program, 7 + from->mark, sizeof row->program);
    memset(row->look, 8 + from->mark, sizeof row->look);
    memset(row->judge, 9 + from->mark, sizeof row->judge);
}

order_kit_settings *order_kit_fill(void) {
    memset(&settings, 0, sizeof settings);
    for (uint32_t index = 0; index < sizeof kit_projects / sizeof kit_projects[0]; index++) {
        fill_project(&settings.homes.rows[index], &settings.projects.rows[index], &kit_projects[index]);
    }
    return &settings;
}

const order_kit_settings *order_kit_set(void) {
    return &settings;
}

const hands_project *order_kit_home(uint32_t project) {
    for (uint32_t index = 0; index < HANDS_PROJECTS; index++) {
        if (settings.homes.rows[index].project == project) return &settings.homes.rows[index];
    }
    return NULL;
}

const order_project *order_kit_project(uint32_t project) {
    for (uint32_t index = 0; index < ORDER_PROJECTS; index++) {
        if (settings.projects.rows[index].project == project) return &settings.projects.rows[index];
    }
    return NULL;
}

static uint16_t fill_inputs(void) {
    uint16_t used = 0;
    for (uint16_t kind = ORDER_WORLD_BROUGHT; kind < ORDER_WORLD_KINDS; kind++) {
        if (kind == ORDER_WORLD_CLOCK_WAKE) continue;
        inputs[used] = (ev_kind_ref){.kind = kind, .entry = order_app_entry(kind)};
        used++;
    }
    return used;
}

bool order_kit_open_filled(void) {
    static evwire_report report;
    const ev_system *system = order_app(&settings.homes, &settings.projects)->systems[0];
    evtest_config config = {.system_name = "landing", .subsystem = system->subsystems, .module = "landing.order", .area = area,
                            .area_bytes = sizeof area, .scratch = &scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_need_config need = {.need = need_now, .wake_selector = "landing.order", .wake_offset = offsetof(order_book, wake_s),
                               .tick_kind = ORDER_WORLD_CLOCK_TICK, .wake_kind = ORDER_WORLD_CLOCK_WAKE, .posters = 3};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = KIT_STEP, .inputs = inputs,
                               .input_count = fill_inputs(), .blobs = order_kit_blob, .need = &need};
    now_s = KIT_START_S;
    process_s = 0;
    clock_unknown = false;
    return evtest_kit_open(&kit, &config, &extra, &report) == EVTEST_OK && order_kit_start(1);
}

bool order_kit_open(void) {
    return order_kit_fill() != NULL && order_kit_open_filled();
}

static bool outputs_are_sound(void) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind < ORDER_WORLD_BROUGHT) return false;
        if (head.kind >= ORDER_WORLD_BLOB_PART) continue;
        if (!landing_sound(order_app_entry(head.kind), (ev_bytes){.bytes = payload, .len = head.len})) return false;
    }
    return true;
}

static bool order_runs_at(uint16_t kind) {
    static const uint16_t kinds[] = {ORDER_WORLD_OFFERED, ORDER_WORLD_WISHED, ORDER_WORLD_JOINED, ORDER_WORLD_HELD, ORDER_WORLD_LEFT,
                                     ORDER_WORLD_FIT_WANTED, ORDER_WORLD_FITTED, ORDER_WORLD_ANSWER_CAME, ORDER_WORLD_SAID,
                                     ORDER_WORLD_LANDED, ORDER_WORLD_MOVED_OUTSIDE, ORDER_WORLD_CLOCK_TICK};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        if (kinds[index] == kind) return true;
    }
    return false;
}

evtest_rc order_kit_step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us()};
    stepped = evtest_next_seq(&kit.bench);
    if (order_runs_at(kind)) seen_by_order = *order_kit_intake();
    evtest_rc code = evtest_kit_step(&kit, &event);
    return code == EVTEST_OK && !outputs_are_sound() ? EVTEST_OUTPUT : code;
}

bool order_kit_tick(uint32_t seconds) {
    now_s += seconds;
    process_s += seconds;
    clock_tick event = {.at_s = process_s};
    return order_kit_step(ORDER_WORLD_CLOCK_TICK, &event, sizeof event) == EVTEST_OK;
}

bool order_kit_start(uint64_t starts) {
    process_s = 0;
    seen_by_order = *order_kit_intake();
    return evtest_kit_start(&kit, starts, now_us()) == EVTEST_OK && outputs_are_sound();
}

bool order_kit_start_filled(uint64_t starts) {
    return order_app(&settings.homes, &settings.projects) != NULL && order_kit_start(starts);
}

static const hands_order *order_of_move(uint64_t order) {
    uint32_t bytes = 0;
    const hands_state *state = evtest_state(&kit.bench, "landing.hands", &bytes);
    for (uint32_t index = 0; index < HANDS_ORDERS && order != 0; index++) {
        if (state->book.desk.orders[index].order == order) return &state->book.desk.orders[index];
    }
    return NULL;
}

bool order_kit_stores_move(uint32_t project) {
    const hands_order *row = order_of_move(order_kit_line(project)->now.wanted);
    if (row == NULL || row->state != HANDS_IS_WRITTEN) return row != NULL && row->state > HANDS_IS_WRITTEN;
    io_blob_stored event = {.stream = row->order, .bytes = row->text_bytes, .system = 1, .source = IO_SOURCE_PARTS, .outcome = IO_STORED_OK};
    uint32_t mark = row->order & UINT16_MAX;
    order_kit_id(event.hash, mark + 1);
    return order_kit_step(ORDER_WORLD_BLOB_STORED, &event, sizeof event) == EVTEST_OK;
}

void order_kit_clock(int32_t seconds) {
    now_s += (uint32_t)seconds;
}

void order_kit_clock_known(bool known) {
    clock_unknown = !known;
}

bool order_kit_folds_again(void) {
    memcpy(&saved, order_kit_book(), sizeof saved);
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(order_kit_book(), &saved, sizeof saved) == 0;
}

uint64_t order_kit_seq(void) {
    return stepped;
}

static const unsigned char *find_output(uint16_t kind, uint32_t which, ev_head *head) {
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, head, &payload) || head->kind != kind) continue;
        if (seen == which) return payload;
        seen++;
    }
    return NULL;
}

uint32_t order_kit_count(uint16_t kind) {
    ev_head head;
    uint32_t count = 0;
    while (find_output(kind, count, &head) != NULL) count++;
    return count;
}

bool order_kit_out(uint16_t kind, uint32_t which, void *event, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = find_output(kind, which, &head);
    memset(event, 0, bytes);
    if (payload == NULL || head.len < bytes) return false;
    memcpy(event, payload, bytes);
    return true;
}

ev_bytes order_kit_tail(uint16_t kind, uint32_t which, uint32_t fixed) {
    ev_head head;
    const unsigned char *payload = find_output(kind, which, &head);
    if (payload == NULL || head.len < fixed) return (ev_bytes){0};
    return (ev_bytes){.bytes = payload + fixed, .len = head.len - fixed};
}

const order_book *order_kit_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "landing.order", &bytes);
}

const intake_book *order_kit_intake(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "landing.intake", &bytes);
}

const order_line *order_kit_line(uint32_t project) {
    return order_line_of(order_kit_book(), project);
}
