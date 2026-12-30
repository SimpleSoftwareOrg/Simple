#include "lib/mod/explore/exploreplan/tests/exploreplan_kit.h"

#include <stddef.h>
#include <string.h>

static const ev_catalog *const exploreplan_test_libs[] = {&explore_library, &clock_library};

static const ev_entry *const exploreplan_test_entries[EXPLOREPLAN_BIND_COUNT] = {
    &explore_version_told_entry, &explore_target_entry, &explore_tally_entry, &explore_rested_entry,
    &explore_case_opened_entry, &explore_case_closed_entry, &explore_switched_entry, &explore_refused_entry,
    &clock_tick_entry, &clock_wake_entry,
};

static const ev_catalog exploreplan_test_catalog = {
    .name = "explore.exploreplan",
    .scope = EV_SCOPE_FIRST_SUBSYSTEM,
    .entries = exploreplan_test_entries,
    .entry_count = EXPLOREPLAN_BIND_COUNT,
    .libraries = exploreplan_test_libs,
    .library_count = 2,
};

static const ev_kind_ref exploreplan_test_inputs[] = {
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_VERSION_TOLD, .entry = &explore_version_told_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_TALLY, .entry = &explore_tally_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_RESTED, .entry = &explore_rested_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_CASE_OPENED, .entry = &explore_case_opened_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_CASE_CLOSED, .entry = &explore_case_closed_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_SWITCHED, .entry = &explore_switched_entry},
    {.kind = EXPLOREPLAN_TEST_BASE + EXPLOREPLAN_BIND_CLOCK_TICK, .entry = &clock_tick_entry},
};

uint16_t exploreplan_test_kind(uint16_t slot) {
    static const uint16_t kinds[EXPLOREPLAN_BIND_COUNT] = {
        EXPLOREPLAN_TEST_BASE + 0, EXPLOREPLAN_TEST_BASE + 1, EXPLOREPLAN_TEST_BASE + 2,
        EXPLOREPLAN_TEST_BASE + 3, EXPLOREPLAN_TEST_BASE + 4, EXPLOREPLAN_TEST_BASE + 5,
        EXPLOREPLAN_TEST_BASE + 6, EXPLOREPLAN_TEST_BASE + 7, EXPLOREPLAN_TEST_BASE + 8,
        EXPLOREPLAN_TEST_BASE + 9,
    };
    return slot < EXPLOREPLAN_BIND_COUNT ? kinds[slot] : EV_NO_KIND;
}

static evtest_need test_need_cb(const evtest *bench, void *context, bool time_known) {
    const exploreplan_test_run *run = context;
    uint32_t bytes = 0;
    const exploreplan_book *book = evtest_state(bench, "explore.exploreplan", &bytes);
    clockwake_need need = exploreplan_need(book, run->now_s * EXPLOREPLAN_MICROS_PER_S, time_known);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static void setup_instance(exploreplan_test_run *run) {
    exploreplan_state_init(&run->initial);
    for (uint16_t slot = 0; slot < EXPLOREPLAN_BIND_COUNT; slot++) {
        run->binds[slot] = (ev_bind){.slot = slot, .kind = exploreplan_test_kind(slot)};
    }
    run->instance = (ev_instance){.module = &exploreplan_module, .state = &run->state, .initial = &run->initial,
                                  .state_bytes = sizeof run->state, .binds = run->binds,
                                  .bind_count = EXPLOREPLAN_BIND_COUNT};
    run->subsystem = (ev_subsystem){.name = "exploreplan", .catalog = &exploreplan_test_catalog,
                                    .instances = &run->instance, .instance_count = 1};
    run->need = (evtest_need_config){.need = test_need_cb, .context = run, .wake_selector = "explore.exploreplan",
                                     .wake_offset = offsetof(exploreplan_book, wake_s),
                                     .tick_kind = exploreplan_test_kind(EXPLOREPLAN_BIND_CLOCK_TICK),
                                     .wake_kind = exploreplan_test_kind(EXPLOREPLAN_BIND_CLOCK_WAKE)};
}

bool exploreplan_test_open(exploreplan_test_run *run) {
    evwire_report report;
    memset(run, 0, sizeof *run);
    setup_instance(run);
    evtest_config config = {.system_name = "explore", .subsystem = &run->subsystem, .module = "explore.exploreplan",
                            .area = run->area, .area_bytes = sizeof run->area, .scratch = &run->scratch,
                            .scratch_bytes = sizeof run->scratch, .system_number = 1,
                            .pages = run->pages, .page_count = EXPLOREPLAN_TEST_PAGES};
    evtest_kit_config extra = {.journal = run->journal, .journal_bytes = sizeof run->journal,
                               .step_bytes = EXPLOREPLAN_TEST_STEP_BYTES, .inputs = exploreplan_test_inputs,
                               .input_count = sizeof exploreplan_test_inputs / sizeof exploreplan_test_inputs[0],
                               .need = &run->need};
    run->now_s = 1798100000;
    return evtest_kit_open(&run->kit, &config, &extra, &report) == EVTEST_OK;
}

evtest_rc exploreplan_test_start(exploreplan_test_run *run, uint64_t starts, int64_t sec) {
    run->now_s = sec;
    return evtest_kit_start(&run->kit, starts, sec * EXPLOREPLAN_MICROS_PER_S);
}

static void record_step_outputs(exploreplan_test_run *run) {
    uint32_t total = evtest_output_count(&run->kit.bench);
    for (uint32_t idx = 0; idx < total; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&run->kit.bench, idx, &head, &payload)) continue;
        if (head.kind < EXPLOREPLAN_TEST_BASE) continue;
        uint32_t slot = head.kind - EXPLOREPLAN_TEST_BASE;
        if (slot < EXPLOREPLAN_BIND_COUNT) run->slot_totals[slot]++;
        if (run->hist_count >= EXPLOREPLAN_TEST_HIST_MAX || head.len > EXPLOREPLAN_TEST_HIST_BYTES - run->hist_used) {
            continue;
        }
        memcpy(run->hist + run->hist_used, payload, head.len);
        run->hist_recs[run->hist_count] = (exploreplan_test_hist_rec){.head = head, .offset = run->hist_used,
                                                                      .slot = slot};
        run->hist_used += head.len;
        run->hist_count++;
    }
}

evtest_rc exploreplan_test_step_raw(exploreplan_test_run *run, const exploreplan_test_raw_args *args) {
    evtest_event event = {.kind = exploreplan_test_kind(args->slot), .len = args->len, .payload = args->payload,
                          .time_us = args->sec * EXPLOREPLAN_MICROS_PER_S};
    run->now_s = args->sec;
    evtest_rc code = evtest_kit_step(&run->kit, &event);
    if (code == EVTEST_OK) record_step_outputs(run);
    return code;
}

evtest_rc exploreplan_test_step_us(exploreplan_test_run *run, const exploreplan_test_raw_args *args, int64_t time_us) {
    evtest_event event = {.kind = exploreplan_test_kind(args->slot), .len = args->len, .payload = args->payload,
                          .time_us = time_us};
    if (time_us != INT64_MIN) run->now_s = time_us / EXPLOREPLAN_MICROS_PER_S;
    evtest_rc code = evtest_kit_step(&run->kit, &event);
    if (code == EVTEST_OK) record_step_outputs(run);
    return code;
}

static uint32_t low_seconds(int64_t sec) {
    uint32_t low = 0;
    uint64_t raw = 0;
    if (sec < 0 || sec > UINT32_MAX) return 0;
    raw = (uint64_t)sec;
    memcpy(&low, &raw, sizeof low);
    return low;
}

evtest_rc exploreplan_test_tick(exploreplan_test_run *run, int64_t sec) {
    clock_tick tick = {0};
    uint32_t at_s = low_seconds(sec);
    tick.at_s = at_s;
    tick.asked_s = at_s;
    exploreplan_test_raw_args raw = {.payload = &tick, .len = sizeof tick, .sec = sec,
                                     .slot = EXPLOREPLAN_BIND_CLOCK_TICK};
    return exploreplan_test_step_raw(run, &raw);
}

void exploreplan_test_digest(uint8_t digest[EXPLORE_DIGEST_BYTES], uint8_t mark, uint8_t sub) {
    memset(digest, 0, EXPLORE_DIGEST_BYTES);
    digest[0] = mark;
    digest[1] = sub;
}

evtest_rc exploreplan_test_screens(exploreplan_test_run *run, uint8_t mark) {
    explore_version_told told;
    memset(&told, 0, sizeof told);
    told.what = EXPLORE_TOLD_SCREENS;
    exploreplan_test_digest(told.screens_digest, mark, 0);
    exploreplan_test_raw_args raw = {.payload = &told, .len = sizeof told, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    return exploreplan_test_step_raw(run, &raw);
}

static uint16_t name_bytes_of(const char *name) {
    uint16_t len = 0;
    if (name == NULL) return 0;
    while (len < EXPLORE_NAME_MOST && name[len] != '\0') len++;
    return len;
}

static void fill_version_told(explore_version_told *told, const exploreplan_test_told_args *args, uint16_t name_len) {
    memset(told, 0, sizeof *told);
    told->source = args->source;
    told->good_version = args->good_version;
    told->project = args->project;
    told->name_bytes = name_len;
    told->kind = args->kind;
    told->what = args->what;
    told->has_screen = args->has_screen;
    told->source_system = args->source_system;
    if (args->app_mark != 0 || args->app_sub != 0) exploreplan_test_digest(told->app_digest, args->app_mark, args->app_sub);
    if (args->screens_mark != 0) exploreplan_test_digest(told->screens_digest, args->screens_mark, 0);
}

evtest_rc exploreplan_test_told(exploreplan_test_run *run, const exploreplan_test_told_args *args) {
    explore_version_told told;
    uint16_t name_len = name_bytes_of(args->name);
    fill_version_told(&told, args, name_len);
    memcpy(run->buf, &told, sizeof told);
    if (name_len > 0) memcpy(run->buf + sizeof told, args->name, name_len);
    uint32_t fixed = sizeof told;
    exploreplan_test_raw_args raw = {.payload = run->buf, .len = fixed + name_len, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_VERSION_TOLD};
    return exploreplan_test_step_raw(run, &raw);
}

evtest_rc exploreplan_test_tally(exploreplan_test_run *run, const exploreplan_test_tally_args *args) {
    explore_tally tally;
    memset(&tally, 0, sizeof tally);
    tally.version = args->version;
    tally.steps = args->steps;
    tally.target = args->target;
    tally.hour = args->hour == 0 ? 1 : args->hour;
    tally.pieces = args->pieces;
    tally.dropped = args->dropped;
    tally.fresh = args->fresh;
    tally.finds = args->finds;
    tally.dull_pieces = args->dull_pieces;
    tally.node = args->node == 0 ? 1 : args->node;
    exploreplan_test_raw_args raw = {.payload = &tally, .len = sizeof tally, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_TALLY};
    return exploreplan_test_step_raw(run, &raw);
}

evtest_rc exploreplan_test_rested(exploreplan_test_run *run, const exploreplan_test_rested_args *args) {
    explore_rested rested;
    memset(&rested, 0, sizeof rested);
    rested.version = args->version;
    rested.until_us = args->until_us;
    rested.target = args->target;
    rested.code = args->code;
    rested.node = args->node == 0 ? 1 : args->node;
    rested.failed = args->failed == 0 ? 1 : args->failed;
    rested.why = args->why == 0 ? EXPLORE_REST_FAILED : args->why;
    exploreplan_test_raw_args raw = {.payload = &rested, .len = sizeof rested, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_RESTED};
    return exploreplan_test_step_raw(run, &raw);
}

static void fill_case_tail(explore_case_opened *opened) {
    opened->place = 1;
    opened->limit = 20;
    opened->name_bytes = 4;
    opened->rule_bytes = 4;
    opened->rule_family = EXPLORE_FAMILY_PLATFORM;
    opened->way = EXPLORE_WAY_USED;
    opened->about = EXPLORE_ABOUT_PRODUCT;
    opened->runs = 3;
    opened->came_back = 3;
    opened->finished = 1;
}

static void fill_case_opened(explore_case_opened *opened, int64_t now_s,
                             uint32_t target, uint64_t version) {
    memset(opened, 0, sizeof *opened);
    opened->find = 1;
    opened->checked = 2;
    opened->version = version;
    opened->found_us = now_s * EXPLOREPLAN_MICROS_PER_S;
    opened->rule_part = 10;
    exploreplan_test_digest(opened->list_digest, 7, 1);
    opened->list_bytes = 64;
    opened->steps_before = 10;
    opened->steps = 5;
    opened->target = target;
    opened->project = 1;
    fill_case_tail(opened);
}

evtest_rc exploreplan_test_case_opened(exploreplan_test_run *run, uint32_t target, uint64_t version, uint64_t cause) {
    explore_case_opened opened;
    fill_case_opened(&opened, run->now_s, target, version);
    opened.cause = cause;
    memcpy(run->buf, &opened, sizeof opened);
    memcpy(run->buf + sizeof opened, "shoprule", 8);
    uint32_t fixed = sizeof opened;
    exploreplan_test_raw_args raw = {.payload = run->buf, .len = fixed + 8u, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_CASE_OPENED};
    return exploreplan_test_step_raw(run, &raw);
}

evtest_rc exploreplan_test_case_closed(exploreplan_test_run *run, const exploreplan_test_closed_args *args) {
    explore_case_closed closed;
    memset(&closed, 0, sizeof closed);
    closed.case_number = args->case_num;
    closed.version = args->version;
    closed.cause = args->cause;
    closed.item.seq = 500;
    closed.item.cluster = 1;
    closed.item.epoch = 1;
    closed.target = args->target;
    closed.project = 1;
    closed.how = EXPLORE_HOW_REPAIRED;
    closed.quiet = EXPLORE_QUIET_UNTIL_NEWER;
    exploreplan_test_raw_args raw = {.payload = &closed, .len = sizeof closed, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_CASE_CLOSED};
    return exploreplan_test_step_raw(run, &raw);
}

evtest_rc exploreplan_test_switch(exploreplan_test_run *run, uint32_t target, uint8_t is_on, uint8_t caller) {
    explore_switched switched;
    memset(&switched, 0, sizeof switched);
    switched.target = target;
    switched.person = 1;
    switched.is_on = is_on;
    switched.caller = caller;
    exploreplan_test_raw_args raw = {.payload = &switched, .len = sizeof switched, .sec = run->now_s,
                                     .slot = EXPLOREPLAN_BIND_SWITCHED};
    return exploreplan_test_step_raw(run, &raw);
}

const exploreplan_book *exploreplan_test_book(const exploreplan_test_run *run) {
    uint32_t bytes = 0;
    return evtest_state(&run->kit.bench, "explore.exploreplan", &bytes);
}

uint32_t exploreplan_test_count_slot(const exploreplan_test_run *run, uint16_t slot) {
    return slot < EXPLOREPLAN_BIND_COUNT ? run->slot_totals[slot] : 0;
}

bool exploreplan_test_last_target(const exploreplan_test_run *run, exploreplan_test_target_out *result) {
    for (uint32_t idx = run->hist_count; idx > 0; idx--) {
        const exploreplan_test_hist_rec *rec = &run->hist_recs[idx - 1];
        if (rec->slot != EXPLOREPLAN_BIND_TARGET) continue;
        memset(result, 0, sizeof *result);
        result->head = rec->head;
        memcpy(&result->target, run->hist + rec->offset, sizeof result->target);
        result->name_len = result->target.name_bytes;
        if (result->name_len > 0 && result->name_len <= EXPLORE_NAME_MOST) {
            memcpy(result->name, run->hist + rec->offset + sizeof result->target, result->name_len);
        }
        return true;
    }
    return false;
}

bool exploreplan_test_last_refused(const exploreplan_test_run *run, ev_head *head, explore_refused *refused) {
    for (uint32_t idx = run->hist_count; idx > 0; idx--) {
        const exploreplan_test_hist_rec *rec = &run->hist_recs[idx - 1];
        if (rec->slot != EXPLOREPLAN_BIND_REFUSED) continue;
        if (head != NULL) *head = rec->head;
        memcpy(refused, run->hist + rec->offset, sizeof *refused);
        return true;
    }
    return false;
}

uint32_t exploreplan_test_records(const exploreplan_test_run *run, uint64_t version, uint8_t is_on) {
    uint32_t count = 0;
    explore_target target;
    for (uint32_t idx = 0; idx < run->hist_count; idx++) {
        if (run->hist_recs[idx].slot != EXPLOREPLAN_BIND_TARGET) continue;
        memcpy(&target, run->hist + run->hist_recs[idx].offset, sizeof target);
        if (target.version == version && target.is_on == is_on) count++;
    }
    return count;
}

void exploreplan_test_format_name(char *buf, uint32_t index) {
    static const char digit_chars[11] = "0123456789";
    buf[0] = 'a';
    buf[1] = 'p';
    buf[2] = 'p';
    buf[3] = '_';
    buf[4] = digit_chars[(index / 1000u) % 10u];
    buf[5] = digit_chars[(index / 100u) % 10u];
    buf[6] = digit_chars[(index / 10u) % 10u];
    buf[7] = digit_chars[index % 10u];
    buf[8] = '\0';
}
