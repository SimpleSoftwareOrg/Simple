#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/press/src/press_glue.h"
#include "lib/mod/press/tests/press_bench.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"

enum {
    PRESS_BENCH_AREA_BYTES = 1048576,
    PRESS_BENCH_JOURNAL_BYTES = 1048576,
    PRESS_BENCH_STEP_BYTES = 262144,
    PRESS_BENCH_REPLY_ROOM = 16384
};

static _Alignas(8) unsigned char press_bench_area[PRESS_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char press_bench_journal[PRESS_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char press_bench_wire_buf[PRESS_ASKED_BYTES + PRESS_ARGS_MAX + 16];
static press_state press_bench_state;
static press_state press_bench_initial;
static evtest_kit press_bench_kit_inst;
static int64_t press_bench_now;
static int64_t press_bench_step_time;
static press_direct_out press_bench_direct;

static const ev_entry *const press_bench_entries[] = {
    &press_asked_entry,
    &press_answered_entry,
    &call_reply_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};
static const ev_catalog *const press_bench_libs[] = {&press_library, &call_library, &clock_library};
static const ev_catalog press_bench_catalog = {
    .name = "bench.page", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = press_bench_entries,
    .entry_count = 5, .libraries = press_bench_libs, .library_count = 3};

static const ev_entry *const press_bench_foreign_entries[] = {&call_request_1_entry, &call_request_2_entry};
static const ev_catalog press_bench_foreign = {
    .name = "bench.foreign", .scope = EV_SCOPE_FOREIGN, .entries = press_bench_foreign_entries, .entry_count = 2};

static const ev_bind press_bench_binds[] = {
    {.slot = 4, .kind = PRESS_BENCH_REQUEST_1},
    {.slot = 5, .kind = PRESS_BENCH_REQUEST_2},
};

static const ev_instance press_bench_instances[] = {
    {.module = &press_module, .state = &press_bench_state, .initial = &press_bench_initial,
     .state_bytes = sizeof press_bench_state, .binds = press_bench_binds, .bind_count = 2},
};

static const ev_subsystem press_bench_sub = {
    .name = "page", .catalog = &press_bench_catalog, .instances = press_bench_instances, .instance_count = 1};

static const ev_kind_ref press_bench_inputs[] = {
    {PRESS_BENCH_ASKED, &press_asked_entry},
    {PRESS_BENCH_REPLY, &call_reply_entry},
    {PRESS_BENCH_TICK, &clock_tick_entry},
};

static evtest_need press_bench_need(const evtest *bench, void *context, bool time_known) {
    const int64_t *step_time = context;
    clockwake_need need = press_need(press_bench_book(), time_known ? *step_time : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    return judged;
}

static const evtest_need_config press_bench_need_config = {
    .need = press_bench_need, .context = &press_bench_step_time, .wake_selector = "press.book",
    .wake_offset = offsetof(press_book, wake_s), .tick_kind = PRESS_BENCH_TICK, .wake_kind = PRESS_BENCH_WAKE};

static evtest_rc press_bench_step(const evtest_event *event) {
    press_bench_step_time = event->time_us;
    return evtest_kit_step(&press_bench_kit_inst, event);
}

static void require(bool holds) {
    if (!holds) abort();
}

void press_bench_default_settings(press_settings *settings) {
    press_rule create_rule = {.address = {1, 2}, .family = PRESS_BENCH_FAM_BOOK,
                              .action = PRESS_BENCH_ACT_CREATE, .tool = 5, .at_once = 0};
    press_rule read_rule = {.address = {1, 2}, .family = PRESS_BENCH_FAM_BOOK,
                            .action = PRESS_BENCH_ACT_READ, .tool = 6, .at_once = 1};
    press_rule save_rule = {.address = {2, 3}, .family = PRESS_BENCH_FAM_NOTE,
                            .action = PRESS_BENCH_ACT_SAVE, .tool = 11, .at_once = 0};
    press_rule unbound_rule = {.address = {3, 1}, .family = PRESS_BENCH_FAM_NOTE,
                               .action = PRESS_BENCH_ACT_BAD_SYSTEM, .tool = 12, .at_once = 0};
    require(press_settings_init(settings, PRESS_BOOK_MAX, PRESS_OPEN_MAX, PRESS_DEFAULT_TIMEOUT_S));
    require(press_settings_add(settings, &create_rule));
    require(press_settings_add(settings, &read_rule));
    require(press_settings_add(settings, &save_rule));
    require(press_settings_add(settings, &unbound_rule));
}

bool press_bench_open(const press_settings *settings) {
    evtest_config config = {.system_name = "bench", .subsystem = &press_bench_sub, .foreign = &press_bench_foreign,
                            .module = "press.book", .area = press_bench_area, .area_bytes = sizeof press_bench_area,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = press_bench_journal, .journal_bytes = sizeof press_bench_journal,
                               .step_bytes = PRESS_BENCH_STEP_BYTES, .inputs = press_bench_inputs, .input_count = 3, .need = &press_bench_need_config};
    press_bench_now = press_bench_base_time;
    if (!press_state_init(&press_bench_initial, settings)) return false;
    return evtest_kit_open(&press_bench_kit_inst, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *press_bench_kit(void) {
    return &press_bench_kit_inst;
}

const press_book *press_bench_book(void) {
    return evtest_state(&press_bench_kit_inst.bench, "press.book", NULL);
}

press_status press_bench_status(const press_asked *event, uint32_t person) {
    const press_wanted wanted = {.number = event->number, .shown = event->shown, .person = person,
                                 .family = event->family, .action = event->action};
    return press_lookup(press_bench_book(), &wanted);
}

uint64_t press_bench_conn(uint64_t starts, uint32_t counter) {
    return (UINT64_C(1) << 63) | ((starts & UINT64_C(0x3FFFFFFF)) << 32) | (uint64_t)counter;
}

void press_bench_number(uint8_t number[PRESS_NUMBER_BYTES], uint32_t value) {
    memset(number, 0, PRESS_NUMBER_BYTES);
    memcpy(number, &value, sizeof value);
}

press_asked press_bench_asked(uint32_t number_val, uint64_t starts, uint32_t counter, uint32_t person) {
    press_asked event;
    memset(&event, 0, sizeof event);
    press_bench_number(event.number, number_val);
    event.conn = press_bench_conn(starts, counter);
    event.starts = starts;
    event.person = person;
    event.family = PRESS_BENCH_FAM_BOOK;
    event.action = PRESS_BENCH_ACT_CREATE;
    event.kind = PRESS_KIND_ASKED;
    return event;
}

evtest_rc press_bench_send_asked(const press_asked *event, const void *tail, uint32_t tail_bytes, bool stored) {
    evtest_event wrapped = {.kind = PRESS_BENCH_ASKED, .len = sizeof *event + tail_bytes,
                            .payload = press_bench_wire_buf, .time_us = press_bench_now, .stored = stored};
    memcpy(press_bench_wire_buf, event, sizeof *event);
    if (tail_bytes > 0u && tail != NULL) memcpy(press_bench_wire_buf + sizeof *event, tail, tail_bytes);
    press_bench_now += 1000;
    return press_bench_step(&wrapped);
}

evtest_rc press_bench_send_reply(uint64_t conn, uint8_t is_error, bool stored) {
    call_reply reply = {.conn = conn, .is_error = is_error, .overflow = 0, .rows = 0, .bytes = 0};
    evtest_event wrapped = {.kind = PRESS_BENCH_REPLY, .len = sizeof reply, .payload = &reply,
                            .time_us = press_bench_now, .stored = stored};
    press_bench_now += 1000;
    return press_bench_step(&wrapped);
}

static void press_bench_fill_words(rows *builder, const void *subject) {
    rows_begin(builder, 1);
    rows_text(builder, 1, core_str_from_cstr(subject));
}

evtest_rc press_bench_send_words(uint64_t conn, uint8_t is_error, const char *words) {
    static _Alignas(8) unsigned char wire[PRESS_BENCH_REPLY_ROOM];
    rows_reply reply = {.fill = press_bench_fill_words, .subject = words, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    evtest_event wrapped = {.kind = PRESS_BENCH_REPLY, .len = sizeof fixed + bytes, .payload = wire, .time_us = press_bench_now};
    if (bytes == 0u || bytes > sizeof wire - sizeof fixed) return EVTEST_ARG;
    memcpy(wire, &fixed, sizeof fixed);
    rows_fill(&reply, wire + sizeof fixed, bytes);
    press_bench_now += 1000;
    return press_bench_step(&wrapped);
}

evtest_rc press_bench_send_refusal(uint64_t conn, const char *words) {
    return press_bench_send_words(conn, 1, words);
}

evtest_rc press_bench_fold_answered(const press_answered *event) {
    evtest_event wrapped = {.kind = PRESS_BENCH_ANSWERED, .len = sizeof *event, .payload = event,
                            .time_us = press_bench_now, .stored = true};
    press_bench_now += 1000;
    return evtest_kit_fold(&press_bench_kit_inst, &wrapped);
}

evtest_rc press_bench_tick_at(int64_t time_us, uint32_t missed) {
    clock_tick tick = {.missed = missed};
    evtest_event wrapped = {.kind = PRESS_BENCH_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_us, .stored = false};
    return press_bench_step(&wrapped);
}

evtest_rc press_bench_tick(uint32_t missed) {
    press_bench_now += press_bench_second * (int64_t)(1u + missed);
    return press_bench_tick_at(press_bench_now, missed);
}

evtest_rc press_bench_start(uint64_t starts) {
    press_bench_now += press_bench_second;
    press_bench_step_time = press_bench_now;
    return evtest_kit_start(&press_bench_kit_inst, starts, press_bench_now);
}

uint32_t press_bench_count_kind(uint16_t kind) {
    uint32_t total = evtest_output_count(&press_bench_kit_inst.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        if (evtest_output(&press_bench_kit_inst.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

bool press_bench_get_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t total = evtest_output_count(&press_bench_kit_inst.bench);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < total; index++) {
        if (!evtest_output(&press_bench_kit_inst.bench, index, head, payload) || head->kind != kind) continue;
        if (seen == nth) return true;
        seen++;
    }
    return false;
}

static unsigned char *press_direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    press_direct_out *box = out->host;
    if (len > sizeof box->bytes) return NULL;
    box->kind = kind;
    box->len = len;
    box->reserves++;
    return box->bytes;
}

static void press_direct_commit(ev_out *out) {
    press_direct_out *box = out->host;
    box->commits++;
}

static const ev_out_ops press_direct_out_ops = {.reserve = press_direct_reserve, .commit = press_direct_commit};

void press_bench_direct_asked(const press_state *state, const press_asked *event, const unsigned char *tail,
                              uint32_t tail_bytes) {
    ev_view_read reads[2] = {
        {&state->settings, sizeof state->settings, 0},
        {&state->book, sizeof state->book, 0},
    };
    uint16_t slots[6] = {PRESS_BENCH_ASKED, PRESS_BENCH_ANSWERED, PRESS_BENCH_REPLY,
                         PRESS_BENCH_TICK, PRESS_BENCH_REQUEST_1, PRESS_BENCH_REQUEST_2};
    ev_view view = {.reads = reads, .slots = slots, .tail = tail, .read_count = 2,
                    .tail_bytes = tail_bytes, .slot_count = 6, .system = 1, .base = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS};
    ev_out out = {.ops = &press_direct_out_ops, .host = &press_bench_direct};
    ev_head head = {.len = sizeof *event + tail_bytes, .kind = PRESS_BENCH_ASKED, .seq = 1, .time_us = press_bench_base_time};
    memset(&press_bench_direct, 0, sizeof press_bench_direct);
    memcpy(press_bench_wire_buf, event, sizeof *event);
    if (tail_bytes > 0u && tail != NULL) memcpy(press_bench_wire_buf + sizeof *event, tail, tail_bytes);
    press_on_asked(&view, &head, event, &out);
}

const press_direct_out *press_bench_direct_result(void) {
    return &press_bench_direct;
}
