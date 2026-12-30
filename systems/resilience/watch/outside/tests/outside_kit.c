#include "systems/resilience/watch/outside/tests/outside_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/mod/resilience/catalog/resilience_checks.h"

static const ev_kind_ref outside_kit_inputs[] = {
    {.kind = RESILIENCE_WATCH_OUTSIDE_SEEN, .entry = &resilience_outside_seen_entry},
    {.kind = RESILIENCE_WATCH_CLOCK_TICK, .entry = &clock_tick_entry},
};

outside_rule outside_kit_rule(const char *name, uint32_t copy_s, uint32_t restore_s, uint32_t oldest_s) {
    outside_rule rule;
    size_t length = strlen(name);
    memset(&rule, 0, sizeof rule);
    if (length > RESILIENCE_SET_BYTES) length = RESILIENCE_SET_BYTES;
    memcpy(rule.set, name, length);
    rule.copy_limit_s = copy_s;
    rule.restore_limit_s = restore_s;
    rule.oldest_limit_s = oldest_s;
    return rule;
}

static evtest_need outside_kit_need(const evtest *bench, void *context, bool time_known) {
    const outside_kit_run *run = context;
    uint32_t bytes = 0;
    const outside_book *book = evtest_state(bench, "resilience.outside", &bytes);
    clockwake_need need = outside_need(book, time_known ? run->now_us : INT64_MIN);
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static void fill_bench_need(outside_kit_run *run) {
    memset(&run->need, 0, sizeof run->need);
    run->need.need = outside_kit_need;
    run->need.context = run;
    run->need.wake_selector = "resilience.outside";
    run->need.wake_offset = offsetof(outside_book, wake_s);
    run->need.tick_kind = RESILIENCE_WATCH_CLOCK_TICK;
    run->need.wake_kind = RESILIENCE_WATCH_CLOCK_WAKE;
}

static void fill_bench_config(outside_kit_run *run, evtest_config *config, evtest_kit_config *extra) {
    memset(config, 0, sizeof *config);
    config->system_name = "resilience";
    config->subsystem = &run->subsystem;
    config->module = "resilience.outside";
    config->area = run->area;
    config->area_bytes = sizeof run->area;
    config->scratch = &run->scratch;
    config->scratch_bytes = sizeof run->scratch;
    config->system_number = 1;
    memset(extra, 0, sizeof *extra);
    extra->journal = run->journal;
    extra->journal_bytes = sizeof run->journal;
    extra->step_bytes = OUTSIDE_KIT_STEP_BYTES;
    extra->inputs = outside_kit_inputs;
    extra->input_count = sizeof outside_kit_inputs / sizeof outside_kit_inputs[0];
    extra->need = &run->need;
}

bool outside_kit_open(outside_kit_run *run, const outside_rule *rules, uint32_t count) {
    evtest_config config;
    evtest_kit_config extra;
    evwire_report report;
    memset(run, 0, sizeof *run);
    if (!outside_state_init(&run->initial, rules, count)) return false;
    run->instance.module = &outside_module;
    run->instance.state = &run->state;
    run->instance.initial = &run->initial;
    run->instance.state_bytes = sizeof run->state;
    run->subsystem.name = "watch";
    run->subsystem.catalog = &resilience_watch_catalog;
    run->subsystem.instances = &run->instance;
    run->subsystem.instance_count = 1;
    fill_bench_need(run);
    fill_bench_config(run, &config, &extra);
    return evtest_kit_open(&run->kit, &config, &extra, &report) == EVTEST_OK;
}

static void note_wakes(outside_kit_run *run, int64_t sec) {
    uint32_t count = evtest_wake_count(&run->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        evtest_wake_record wake;
        int64_t due = 0;
        if (!evtest_wake(&run->kit.bench, index, &wake)) continue;
        due = sec + (wake.after_s > 0 ? wake.after_s : 1);
        if (run->asked_s == 0 || due < run->asked_s) run->asked_s = due;
    }
}

evtest_rc outside_kit_start(outside_kit_run *run, uint64_t starts, int64_t sec) {
    evtest_rc code = EVTEST_OK;
    run->now_us = sec * OUTSIDE_MICROS_PER_S;
    run->asked_s = 0;
    code = evtest_kit_start(&run->kit, starts, run->now_us);
    note_wakes(run, sec);
    return code;
}

evtest_rc outside_kit_tick(outside_kit_run *run, uint32_t sec) {
    clock_tick tick;
    evtest_event event;
    evtest_rc code = EVTEST_OK;
    memset(&tick, 0, sizeof tick);
    tick.at_s = sec;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_CLOCK_TICK;
    event.len = sizeof tick;
    event.payload = &tick;
    event.time_us = (int64_t)sec * OUTSIDE_MICROS_PER_S;
    run->now_us = event.time_us;
    run->asked_s = 0;
    code = evtest_kit_step(&run->kit, &event);
    note_wakes(run, sec);
    return code;
}

int64_t outside_kit_tick_when_asked(outside_kit_run *run) {
    int64_t asked = run->asked_s;
    if (asked <= 0 || asked > UINT32_MAX) return 0;
    return outside_kit_tick(run, asked & UINT32_MAX) == EVTEST_OK ? asked : 0;
}

evtest_rc outside_kit_send(outside_kit_run *run, int64_t sec, const resilience_outside_seen *seen) {
    evtest_event event;
    evtest_rc code = EVTEST_OK;
    memset(&event, 0, sizeof event);
    event.kind = RESILIENCE_WATCH_OUTSIDE_SEEN;
    event.len = sizeof *seen;
    event.payload = seen;
    event.time_us = sec * OUTSIDE_MICROS_PER_S;
    run->now_us = event.time_us;
    code = evtest_kit_step(&run->kit, &event);
    note_wakes(run, sec);
    return code;
}

resilience_outside_seen outside_kit_seen(const char *name, uint8_t outcome, int64_t taken_s, uint64_t bytes) {
    resilience_outside_seen seen;
    size_t length = strlen(name);
    memset(&seen, 0, sizeof seen);
    if (length > RESILIENCE_SET_BYTES) length = RESILIENCE_SET_BYTES;
    memcpy(seen.set, name, length);
    seen.outcome = outcome;
    seen.taken_us = taken_s * OUTSIDE_MICROS_PER_S;
    seen.bytes = bytes;
    return seen;
}

const outside_book *outside_kit_book(const outside_kit_run *run) {
    uint32_t bytes = 0;
    return evtest_state(&run->kit.bench, "resilience.outside", &bytes);
}

const outside_row *outside_kit_row(const outside_kit_run *run, const char *name) {
    char packed[RESILIENCE_SET_BYTES];
    size_t length = strlen(name);
    memset(packed, 0, sizeof packed);
    if (length > RESILIENCE_SET_BYTES) length = RESILIENCE_SET_BYTES;
    memcpy(packed, name, length);
    return outside_find(outside_kit_book(run), packed);
}

static bool same_set_name(const char set[RESILIENCE_SET_BYTES], const char *name) {
    char packed[RESILIENCE_SET_BYTES];
    size_t length = strlen(name);
    memset(packed, 0, sizeof packed);
    if (length > RESILIENCE_SET_BYTES) length = RESILIENCE_SET_BYTES;
    memcpy(packed, name, length);
    return memcmp(set, packed, RESILIENCE_SET_BYTES) == 0;
}

bool outside_kit_has_warn(const outside_kit_run *run, const char *name, uint8_t what, int64_t since_s) {
    uint32_t count = evtest_output_count(&run->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        resilience_warned warned;
        if (!evtest_output(&run->kit.bench, index, &head, &payload)) continue;
        if (head.kind != RESILIENCE_WATCH_WARNED || head.len != sizeof warned) continue;
        memcpy(&warned, payload, sizeof warned);
        if (warned.what == what && warned.since_us == since_s * OUTSIDE_MICROS_PER_S && same_set_name(warned.set, name)) {
            return resilience_warned_sound(&warned);
        }
    }
    return false;
}

bool outside_kit_has_over(const outside_kit_run *run, const char *name, uint8_t what, uint8_t how) {
    uint32_t count = evtest_output_count(&run->kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        resilience_over over;
        if (!evtest_output(&run->kit.bench, index, &head, &payload)) continue;
        if (head.kind != RESILIENCE_WATCH_OVER || head.len != sizeof over) continue;
        memcpy(&over, payload, sizeof over);
        if (over.what == what && over.how == how && same_set_name(over.set, name)) {
            return resilience_over_sound(&over);
        }
    }
    return false;
}

uint32_t outside_kit_count_kind(const outside_kit_run *run, uint16_t kind) {
    uint32_t count = evtest_output_count(&run->kit.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&run->kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}
