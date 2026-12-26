#include "lib/mod/explore/explorebook/tests/explorebook_kit.h"

#include <stddef.h>
#include <string.h>

static const ev_catalog *const explorebook_test_libs[] = {&explore_library, &clock_library};

static const ev_entry *const explorebook_test_entries[EXPLOREBOOK_BIND_COUNT] = {
    &explore_target_entry, &explore_judged_entry, &explore_found_entry, &explore_checked_entry,
    &explore_case_opened_entry, &explore_case_seen_entry, &explore_case_closed_entry, &explore_rule_changed_entry,
    &explore_paused_entry, &explore_limit_set_entry, &explore_found_again_entry, &explore_rule_named_entry,
    &explore_rule_said_entry, &explore_switched_entry, &explore_refused_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_catalog explorebook_test_catalog = {
    .name = "explore.explorebook",
    .scope = EV_SCOPE_FIRST_SUBSYSTEM,
    .entries = explorebook_test_entries,
    .entry_count = EXPLOREBOOK_BIND_COUNT,
    .libraries = explorebook_test_libs,
    .library_count = 2,
};

static const ev_kind_ref explorebook_test_inputs[] = {
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_TARGET, .entry = &explore_target_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_JUDGED, .entry = &explore_judged_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_FOUND, .entry = &explore_found_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_CHECKED, .entry = &explore_checked_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_CASE_CLOSED, .entry = &explore_case_closed_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_LIMIT_SET, .entry = &explore_limit_set_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_FOUND_AGAIN, .entry = &explore_found_again_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_RULE_NAMED, .entry = &explore_rule_named_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_RULE_SAID, .entry = &explore_rule_said_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_SWITCHED, .entry = &explore_switched_entry},
    {.kind = EXPLOREBOOK_TEST_BASE + EXPLOREBOOK_BIND_CLOCK_TICK, .entry = &clock_tick_entry},
};

uint16_t explorebook_test_kind(uint16_t slot) {
    static const uint16_t kinds[EXPLOREBOOK_BIND_COUNT] = {
        EXPLOREBOOK_TEST_BASE + 0,  EXPLOREBOOK_TEST_BASE + 1,  EXPLOREBOOK_TEST_BASE + 2,
        EXPLOREBOOK_TEST_BASE + 3,  EXPLOREBOOK_TEST_BASE + 4,  EXPLOREBOOK_TEST_BASE + 5,
        EXPLOREBOOK_TEST_BASE + 6,  EXPLOREBOOK_TEST_BASE + 7,  EXPLOREBOOK_TEST_BASE + 8,
        EXPLOREBOOK_TEST_BASE + 9,  EXPLOREBOOK_TEST_BASE + 10, EXPLOREBOOK_TEST_BASE + 11,
        EXPLOREBOOK_TEST_BASE + 12, EXPLOREBOOK_TEST_BASE + 13, EXPLOREBOOK_TEST_BASE + 14,
        EXPLOREBOOK_TEST_BASE + 15, EXPLOREBOOK_TEST_BASE + 16,
    };
    return slot < EXPLOREBOOK_BIND_COUNT ? kinds[slot] : EV_NO_KIND;
}

static evtest_need test_need_cb(const evtest *bench, void *context, bool time_known) {
    const explorebook_test_run *run = context;
    uint32_t bytes = 0;
    const explorebook_book *book = evtest_state(bench, "explore.explorebook", &bytes);
    clockwake_need need = explorebook_need(book, time_known ? run->now_s * 1000000LL : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static void setup_instance(explorebook_test_run *run) {
    explorebook_state_init(&run->initial);
    for (uint16_t slot = 0; slot < EXPLOREBOOK_BIND_COUNT; slot++) {
        run->binds[slot] = (ev_bind){.slot = slot, .kind = explorebook_test_kind(slot)};
    }
    run->instance = (ev_instance){.module = &explorebook_module, .state = &run->state, .initial = &run->initial,
                                  .state_bytes = sizeof run->state, .binds = run->binds,
                                  .bind_count = EXPLOREBOOK_BIND_COUNT};
    run->subsystem = (ev_subsystem){.name = "explorebook", .catalog = &explorebook_test_catalog,
                                    .instances = &run->instance, .instance_count = 1};
    run->need = (evtest_need_config){.need = test_need_cb, .context = run, .wake_selector = "explore.explorebook",
                                     .wake_offset = offsetof(explorebook_book, wake_s),
                                     .tick_kind = explorebook_test_kind(EXPLOREBOOK_BIND_CLOCK_TICK),
                                     .wake_kind = explorebook_test_kind(EXPLOREBOOK_BIND_CLOCK_WAKE)};
}

bool explorebook_test_open(explorebook_test_run *run) {
    evwire_report report;
    memset(run, 0, sizeof *run);
    setup_instance(run);
    evtest_config config = {.system_name = "explore", .subsystem = &run->subsystem, .module = "explore.explorebook",
                            .area = run->area, .area_bytes = sizeof run->area, .scratch = &run->scratch,
                            .scratch_bytes = sizeof run->scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = run->journal, .journal_bytes = sizeof run->journal,
                               .step_bytes = EXPLOREBOOK_TEST_STEP_BYTES, .inputs = explorebook_test_inputs,
                               .input_count = sizeof explorebook_test_inputs / sizeof explorebook_test_inputs[0],
                               .need = &run->need};
    run->now_s = 1798100000;
    return evtest_kit_open(&run->kit, &config, &extra, &report) == EVTEST_OK;
}

evtest_rc explorebook_test_start(explorebook_test_run *run, uint64_t starts, int64_t sec) {
    run->now_s = sec;
    return evtest_kit_start(&run->kit, starts, sec * 1000000LL);
}

static void record_step_outputs(explorebook_test_run *run) {
    uint32_t total = evtest_output_count(&run->kit.bench);
    for (uint32_t index = 0; index < total; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&run->kit.bench, index, &head, &payload)) continue;
        if (head.kind < EXPLOREBOOK_TEST_BASE) continue;
        uint32_t slot = head.kind - EXPLOREBOOK_TEST_BASE;
        if (slot < EXPLOREBOOK_BIND_COUNT) run->slot_totals[slot]++;
        if (run->hist_count >= EXPLOREBOOK_TEST_HIST_MAX || head.len > EXPLOREBOOK_TEST_HIST_BYTES - run->hist_used) {
            continue;
        }
        memcpy(run->hist + run->hist_used, payload, head.len);
        run->hist_recs[run->hist_count] = (explorebook_test_hist_rec){.head = head, .offset = run->hist_used,
                                                                      .slot = slot};
        run->hist_used += head.len;
        run->hist_count++;
    }
}

evtest_rc explorebook_test_step_raw(explorebook_test_run *run, const explorebook_test_raw_args *args) {
    evtest_event event = {.kind = explorebook_test_kind(args->slot), .len = args->len, .payload = args->payload,
                          .time_us = args->sec * 1000000LL};
    run->now_s = args->sec;
    run->last_outputs = evtest_output_count(&run->kit.bench);
    evtest_rc code = evtest_kit_step(&run->kit, &event);
    if (code == EVTEST_OK) record_step_outputs(run);
    return code;
}

const explorebook_book *explorebook_test_book(const explorebook_test_run *run) {
    uint32_t bytes = 0;
    return evtest_state(&run->kit.bench, "explore.explorebook", &bytes);
}

uint32_t explorebook_test_count_slot(const explorebook_test_run *run, uint16_t slot) {
    return slot < EXPLOREBOOK_BIND_COUNT ? run->slot_totals[slot] : 0;
}

bool explorebook_test_find_slot(const explorebook_test_run *run, explorebook_test_found_event *out) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < run->hist_count; index++) {
        const explorebook_test_hist_rec *rec = &run->hist_recs[index];
        if (rec->slot != out->slot) continue;
        if (seen == out->occurrence) {
            out->head = rec->head;
            out->payload = run->hist + rec->offset;
            return true;
        }
        seen++;
    }
    return false;
}

static bool last_slot(const explorebook_test_run *run, uint16_t slot, explorebook_test_found_event *out) {
    uint32_t count = explorebook_test_count_slot(run, slot);
    if (count == 0) return false;
    out->slot = slot;
    out->occurrence = count - 1;
    return explorebook_test_find_slot(run, out);
}

bool explorebook_test_last_opened(const explorebook_test_run *run, explorebook_test_opened_out *out) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_CASE_OPENED, &found)) return false;
    out->head = found.head;
    memcpy(&out->opened, found.payload, sizeof out->opened);
    out->tail_len = found.head.len > sizeof out->opened ? found.head.len - sizeof out->opened : 0;
    if (out->tail_len > sizeof out->tail) out->tail_len = sizeof out->tail;
    if (out->tail_len > 0) memcpy(out->tail, found.payload + sizeof out->opened, out->tail_len);
    return true;
}

bool explorebook_test_last_paused(const explorebook_test_run *run, ev_head *head, explore_paused *paused) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_PAUSED, &found)) return false;
    *head = found.head;
    memcpy(paused, found.payload, sizeof *paused);
    return true;
}

bool explorebook_test_last_refused(const explorebook_test_run *run, ev_head *head, explore_refused *refused) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_REFUSED, &found)) return false;
    *head = found.head;
    memcpy(refused, found.payload, sizeof *refused);
    return true;
}

bool explorebook_test_last_rule_changed(const explorebook_test_run *run, ev_head *head, explore_rule_changed *changed) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_RULE_CHANGED, &found)) return false;
    *head = found.head;
    memcpy(changed, found.payload, sizeof *changed);
    return true;
}

bool explorebook_test_last_case_seen(const explorebook_test_run *run, ev_head *head, explore_case_seen *seen) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_CASE_SEEN, &found)) return false;
    *head = found.head;
    memcpy(seen, found.payload, sizeof *seen);
    return true;
}

bool explorebook_test_last_case_closed(const explorebook_test_run *run, ev_head *head, explore_case_closed *closed) {
    explorebook_test_found_event found;
    if (!last_slot(run, EXPLOREBOOK_BIND_CASE_CLOSED, &found)) return false;
    *head = found.head;
    memcpy(closed, found.payload, sizeof *closed);
    return true;
}
