#include "lib/mod/landing/intake/tests/intake_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/catalog/landing_checks.h"

enum { KIT_BASE = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS, KIT_AREA = 1048576, KIT_JOURNAL = 4194304, KIT_STEP = 131072,
       KIT_START_S = 1798100000, KIT_MICROS = 1000000 };

static const ev_entry *const entries[INTAKE_BIND_COUNT] = {
    &landing_brought_entry, &landing_offered_entry, &landing_agreed_entry, &landing_not_agreed_entry, &landing_wished_entry,
    &landing_answered_entry, &landing_joined_entry, &landing_held_entry, &landing_left_entry, &landing_fit_wanted_entry,
    &landing_fitted_entry, &landing_opened_entry, &landing_said_entry, &landing_landed_entry,
    &landing_moved_outside_entry, &landing_door_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_catalog *const libraries[] = {&landing_library, &clock_library};

static const ev_catalog catalog = {.name = "landing.line", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = entries,
                                   .entry_count = INTAKE_BIND_COUNT, .libraries = libraries, .library_count = 2};

static evtest_kit kit;
static intake_state state;
static intake_state initial;
static intake_book saved;
static intake_scratch scratch;
static _Alignas(8) unsigned char area[KIT_AREA];
static _Alignas(8) unsigned char journal[KIT_JOURNAL];
static ev_bind binds[INTAKE_BIND_COUNT];
static ev_kind_ref inputs[INTAKE_BIND_COUNT - 1];
static ev_instance instance;
static ev_subsystem subsystem;
static uint32_t now_s;
static bool clock_unknown;

static int64_t now_us(void) {
    return clock_unknown ? INT64_MIN : (int64_t)now_s * KIT_MICROS;
}

static evtest_need need_now(const evtest *bench, void *context, bool time_known) {
    uint32_t bytes = 0;
    const intake_book *book = evtest_state(bench, "landing.intake", &bytes);
    (void)context;
    clockwake_need need = intake_need(book, time_known ? now_us() : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static void bind_all(void) {
    for (uint16_t slot = 0; slot < INTAKE_BIND_COUNT; slot++) {
        uint16_t kind = KIT_BASE;
        kind += slot;
        binds[slot] = (ev_bind){.slot = slot, .kind = kind};
        if (slot != INTAKE_BIND_CLOCK_WAKE) inputs[slot] = (ev_kind_ref){.kind = kind, .entry = entries[slot]};
    }
    instance = (ev_instance){.module = &intake_module, .state = &state, .initial = &initial, .state_bytes = sizeof state,
                             .binds = binds, .bind_count = INTAKE_BIND_COUNT};
    subsystem = (ev_subsystem){.name = "line", .catalog = &catalog, .instances = &instance, .instance_count = 1};
}

bool intake_kit_open_empty(void) {
    evwire_report report;
    bind_all();
    evtest_config config = {.system_name = "landing", .subsystem = &subsystem, .module = "landing.intake", .area = area,
                            .area_bytes = sizeof area, .scratch = &scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_need_config need = {.need = need_now, .wake_selector = "landing.intake", .wake_offset = offsetof(intake_book, wake_s),
                               .tick_kind = KIT_BASE + INTAKE_BIND_CLOCK_TICK, .wake_kind = KIT_BASE + INTAKE_BIND_CLOCK_WAKE,
                               .posters = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = KIT_STEP, .inputs = inputs,
                               .input_count = INTAKE_BIND_COUNT - 1, .need = &need};
    now_s = KIT_START_S;
    clock_unknown = false;
    intake_kit_use(1);
    return evtest_kit_open(&kit, &config, &extra, &report) == EVTEST_OK;
}

bool intake_kit_open(void) {
    return intake_kit_open_empty() && intake_kit_moves(1);
}

const intake_book *intake_kit_book(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "landing.intake", &bytes);
}

static bool all_are_sound(void) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind < KIT_BASE) return false;
        if (!landing_sound(entries[head.kind - KIT_BASE], (ev_bytes){.bytes = payload, .len = head.len})) return false;
    }
    return true;
}

evtest_rc intake_kit_fold(uint16_t bind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = binds[bind].kind, .len = bytes, .payload = payload, .time_us = now_us()};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc intake_kit_step(uint16_t bind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = binds[bind].kind, .len = bytes, .payload = payload, .time_us = now_us()};
    evtest_rc code = evtest_kit_step(&kit, &event);
    if (code == EVTEST_OK && !all_are_sound()) return EVTEST_OUTPUT;
    return code;
}

evtest_rc intake_kit_start(void) {
    return evtest_kit_start(&kit, 1, now_us());
}

evtest_rc intake_kit_tick(uint32_t seconds) {
    now_s += seconds;
    clock_tick event = {.at_s = now_s};
    return intake_kit_step(INTAKE_BIND_CLOCK_TICK, &event, sizeof event);
}

void intake_kit_clock_known(bool known) {
    clock_unknown = !known;
}

bool intake_kit_quiet(void) {
    uint32_t wake_s = intake_kit_book()->wake_s;
    return wake_s == 0 || wake_s > INTAKE_WAIT_MOST_S;
}

bool intake_kit_folds_again(void) {
    memcpy(&saved, intake_kit_book(), sizeof saved);
    return evtest_kit_refold(&kit) == EVTEST_OK && memcmp(intake_kit_book(), &saved, sizeof saved) == 0;
}

uint32_t intake_kit_records(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *find_output(uint16_t bind, uint32_t which, ev_head *head) {
    const unsigned char *payload = NULL;
    uint32_t seen = 0;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, head, &payload) || head->kind != KIT_BASE + bind) continue;
        if (seen == which) return payload;
        seen++;
    }
    return NULL;
}

uint32_t intake_kit_count(uint16_t bind) {
    ev_head head;
    uint32_t count = 0;
    while (find_output(bind, count, &head) != NULL) count++;
    return count;
}

bool intake_kit_out(uint16_t bind, uint32_t which, void *event, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = find_output(bind, which, &head);
    memset(event, 0, bytes);
    if (payload == NULL || head.len < bytes) return false;
    memcpy(event, payload, bytes);
    return true;
}

ev_bytes intake_kit_tail(uint16_t bind, uint32_t which, uint32_t fixed) {
    ev_head head;
    const unsigned char *payload = find_output(bind, which, &head);
    if (payload == NULL || head.len < fixed) return (ev_bytes){0};
    return (ev_bytes){.bytes = payload + fixed, .len = head.len - fixed};
}
