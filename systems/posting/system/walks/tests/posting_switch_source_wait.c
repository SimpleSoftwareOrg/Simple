#include "posting_switch_source_wait.h"

#include <stdio.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_bench.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    SWITCH_WAIT_STORIES = 3,
    SWITCH_WAIT_CAUSES = 4,
    SWITCH_WAIT_DAY_STEPS = 288,
    SWITCH_WAIT_DAY_S = 600,
    SWITCH_WAIT_SETTLE_TURNS = 8,
    SWITCH_WAIT_UNTIL_STEPS = 64,
    SWITCH_WAIT_UNTIL_S = 1800,
    SWITCH_WAIT_LATER_S = 7200,
    SWITCH_WAIT_MISSED_LIMIT_S = 604800,
    SWITCH_WAIT_DRIVER_NO_SECRET = 6
};

typedef struct switch_wait_case {
    const char *story;
    uint8_t waits;
    uint8_t reserved[3];
} switch_wait_case;

static const switch_wait_case switch_source_wait_cases[SWITCH_WAIT_CAUSES][SWITCH_WAIT_STORIES] = {
    [0] = {{"Q", SWITCH_LIST_WAITS_ENABLED, {0}}, {"Qv", SWITCH_LIST_WAITS_ENABLED, {0}},
           {"Qvv", SWITCH_LIST_WAITS_ENABLED, {0}}},
    [1] = {{"Q", SWITCH_LIST_WAITS_QUIET_DAY, {0}}, {"Qv", SWITCH_LIST_WAITS_QUIET_DAY, {0}},
           {"Qvv", SWITCH_LIST_WAITS_QUIET_DAY, {0}}},
    [2] = {{"Q", SWITCH_LIST_WAITS_TOO_LONG, {0}}, {"Qv", SWITCH_LIST_WAITS_TOO_LONG, {0}},
           {"Qvv", SWITCH_LIST_WAITS_TOO_LONG, {0}}},
    [3] = {{"Q", SWITCH_LIST_WAITS_KEY, {0}}, {"Qv", SWITCH_LIST_WAITS_KEY, {0}},
           {"Qvv", SWITCH_LIST_WAITS_KEY, {0}}}
};

static change_held_facts switch_source_wait_held;
static goes_out_facts switch_source_wait_goes;
static switch_source_facts switch_source_wait_facts;
static uint32_t switch_source_wait_keyless;

static const void *switch_source_wait_state(const char *name) {
    const evplan *plan = &approval_kit_bench()->plan;
    uint32_t bytes = 0u;
    return evplan_state(plan, 0u, evplan_selector_named(plan, 0u, name), &bytes);
}

static void switch_source_wait_prepare_facts(void) {
    const posting_bench *bench = approval_kit_bench();
    const posting_content_state *content = posting_bench_content(bench);
    const publications_book *pubs = posting_bench_pubs(bench);
    const posting_alerts_state *alerts = posting_bench_alerts(bench);
    switch_source_wait_held = (change_held_facts){.alerts = alerts, .follow = switch_source_wait_state("editorial.pub_follow"),
                                                  .channels = pubs->channels, .now_utc = walk_clock()};
    switch_source_wait_goes = (goes_out_facts){.content = content, .rules = posting_bench_rules(bench),
                                               .refuses = rules_refuse_text, .held = switch_source_wait_held,
                                               .keys_gone = goes_out_keys_gone(alerts)};
    switch_source_wait_facts = (switch_source_facts){.goes = &switch_source_wait_goes, .channel = walk_now()->channel};
}

static bool switch_source_wait_read_row(const uint8_t *post_id, uint8_t kind, switch_list_item *out) {
    switch_source_wait_prepare_facts();
    for (uint32_t place = 0u; place < SWITCH_SOURCE_PLACES; place++) {
        switch_list_item item;
        if (!switch_source_read(&switch_source_wait_facts, place, &item)) continue;
        if (item.kind != kind) continue;
        if (post_id != NULL && memcmp(item.post_id, post_id, SWITCH_LIST_ID_BYTES) != 0) continue;
        *out = item;
        return true;
    }
    return false;
}

static bool switch_source_wait_missed_limit(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = SWITCH_WAIT_MISSED_LIMIT_S};
    (void)test;
    if (posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit) != EVSTEP_DONE)
        return false;
    walk_read_log();
    return true;
}

static bool switch_source_wait_schedule_later(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)walk_clock() + SWITCH_WAIT_LATER_S);
    if (!walk_post_tool(test, POSTING_TOOL_SCHEDULE, more)) return false;
    walk_read_log();
    return true;
}

static bool switch_source_wait_channel(ctest_t *test, uint8_t enabled) {
    static const char name[] = "chan";
    unsigned char room[sizeof(editorial_channel_set) + sizeof name - 1u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API,
                                        .enabled = enabled, .lang_count = 1u, .name_bytes = sizeof name - 1u};
    (void)test;
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, name, sizeof name - 1u);
    if (posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, posting_kit_u32(sizeof room)) != EVSTEP_DONE)
        return false;
    if (enabled != 0u) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 1u), EVSTEP_DONE);
    walk_read_log();
    return true;
}

static int32_t switch_source_wait_plan_day(void) {
    const int64_t when = walk_now()->planned_utc != 0 ? walk_now()->planned_utc :
                         (walk_is_in_a_week() ? APPROVAL_KIT_START : POSTING_BENCH_START_UTC);
    return rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, when);
}

static bool switch_source_wait_quiet_off(ctest_t *test) {
    const editorial_rule_quiet_date date = {.local_day = switch_source_wait_plan_day()};
    (void)test;
    if (posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_REMOVED, &date, sizeof date) != EVSTEP_DONE)
        return false;
    walk_read_log();
    return true;
}

static bool switch_source_wait_key(ctest_t *test, bool is_missing) {
    channels_key_changed event = {.at_utc = walk_clock() + (is_missing ? 1 : 2), .change = is_missing ? 1u : 2u,
                                  .person = 1u, .key = POSTING_KEYS_TELEGRAM_BOT_LIVE,
                                  .action = is_missing ? CHANNELS_KEY_REMOVED : CHANNELS_KEY_SET, .is_set = is_missing ? 0u : 1u};
    (void)test;
    if (!is_missing) event.fingerprint[0] = 0x42u;
    if (posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event) != EVSTEP_DONE) return false;
    walk_read_log();
    return true;
}

static bool switch_source_wait_key_back(ctest_t *test) {
    const chan_sync_channel *channel = &posting_bench_sync(approval_kit_bench())->channels[walk_now()->channel - 1u];
    if (!switch_source_wait_key(test, false)) return false;
    CHECK(test, channel->halted != 0u);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 1u), EVSTEP_DONE);
    walk_read_log();
    return true;
}

static bool switch_source_wait_apply(ctest_t *test, uint8_t cause, bool is_on) {
    if (cause == POSTING_SWITCH_WAIT_DISABLED) return switch_source_wait_channel(test, is_on ? 0u : 1u);
    if (cause == POSTING_SWITCH_WAIT_QUIET) return is_on ? walk_act(test, '~') : switch_source_wait_quiet_off(test);
    if (cause == POSTING_SWITCH_WAIT_TOO_LONG) return is_on ? walk_act(test, '<') : false;
    if (cause == POSTING_SWITCH_WAIT_KEY) return is_on ? switch_source_wait_key(test, true) : switch_source_wait_key_back(test);
    return false;
}

static bool switch_source_wait_leaves(uint16_t operation) {
    return operation != CHANNELS_OP_CHECK && operation != CHANNELS_OP_TOKEN_REFRESH;
}

static uint16_t switch_source_wait_started(const rawfile_record *record, uint16_t operation) {
    channels_started started;
    if (record->head.kind == CHANNELS_STARTED && record->head.len == sizeof started) {
        memcpy(&started, record->payload, sizeof started);
        return started.operation;
    }
    return record->head.kind == CHANNELS_WATCH_STARTED ? CHANNELS_OP_CHECK : operation;
}

static bool switch_source_wait_request(const rawfile_record *record) {
    return record->head.kind == CHANNELS_OUTCALL_REQUEST || record->head.kind == CHANNELS_OUTCALL_REQUEST_HEADERS;
}

static uint32_t switch_source_wait_leaving_calls(void) {
    const evstep_area *area = &approval_kit_bench()->area;
    rawfile_record record;
    uint32_t cursor = 0u;
    uint32_t count = 0u;
    uint16_t operation = 0u;
    while (cursor < area->used && rawfile_parse(area->bytes + cursor, area->used - cursor, cursor, &record)) {
        operation = switch_source_wait_started(&record, operation);
        if (switch_source_wait_request(&record) && switch_source_wait_leaves(operation)) count++;
        cursor += record.size;
    }
    return count - switch_source_wait_keyless;
}

static void switch_source_wait_answer(ctest_t *test, uint8_t cause) {
    const e2e_answer_spec no_key = {.status = 0u, .outcome = SWITCH_WAIT_DRIVER_NO_SECRET, .exchanged = 0u, .body = ""};
    const uint64_t go_seq = walk_now()->call.go_seq;
    if (cause != POSTING_SWITCH_WAIT_KEY) {
        (void)walk_answer_call(test, WALK_OK);
        return;
    }
    switch_source_wait_keyless += walk_now()->call.method == WALK_LOOK ? 0u : 1u;
    walk_lose_the_call(0u);
    CHECK_EQ_I64(test, walk_answer_to(go_seq, &no_key), EVSTEP_DONE);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3u);
    walk_read_log();
}

static void switch_source_wait_settle(ctest_t *test, uint8_t cause) {
    for (uint32_t turn = 0u; turn < SWITCH_WAIT_SETTLE_TURNS && walk_now()->call.is_open != 0u; turn++) {
        switch_source_wait_answer(test, cause);
        walk_pass(0u);
    }
}

static void switch_source_wait_days(ctest_t *test, uint8_t cause) {
    for (uint32_t step = 0u; step < SWITCH_WAIT_DAY_STEPS; step++) {
        walk_pass(SWITCH_WAIT_DAY_S);
        switch_source_wait_settle(test, cause);
    }
}

static bool switch_source_wait_until_leaves(ctest_t *test, uint32_t before) {
    if (switch_source_wait_leaving_calls() > before) return true;
    for (uint32_t round = 0u; round < SWITCH_WAIT_UNTIL_STEPS; round++) {
        walk_pass(SWITCH_WAIT_UNTIL_S);
        switch_source_wait_settle(test, 0u);
        if (switch_source_wait_leaving_calls() > before) return true;
    }
    return false;
}

static bool switch_source_wait_row_is(ctest_t *test, const uint8_t *post_id, uint8_t waits, switch_list_item *out) {
    const bool found = switch_source_wait_read_row(post_id, SWITCH_LIST_NEW_POST, out);
    CHECK(test, found);
    if (found) CHECK_EQ_U64(test, out->waits, waits);
    return found && out->waits == waits;
}

static bool switch_source_wait_begin(ctest_t *test, const switch_wait_case *entry, uint8_t cause,
                                     switch_list_item *item) {
    CHECK(test, walk_play(test, entry->story));
    CHECK(test, switch_source_wait_missed_limit(test));
    CHECK(test, switch_source_wait_schedule_later(test));
    CHECK(test, switch_source_wait_apply(test, cause, true));
    return switch_source_wait_row_is(test, NULL, entry->waits, item);
}

static void switch_source_wait_run(ctest_t *test, const switch_wait_case *entry, uint8_t cause) {
    switch_list_item item = {0};
    uint32_t before;
    switch_source_wait_keyless = 0u;
    if (!switch_source_wait_begin(test, entry, cause, &item)) return;
    before = switch_source_wait_leaving_calls();
    switch_source_wait_days(test, cause);
    CHECK_EQ_U64(test, switch_source_wait_leaving_calls(), before);
    if (!switch_source_wait_row_is(test, item.post_id, entry->waits, &item)) return;
    if (cause == POSTING_SWITCH_WAIT_TOO_LONG) return;
    CHECK(test, switch_source_wait_apply(test, cause, false));
    if (!switch_source_wait_row_is(test, item.post_id, SWITCH_LIST_WAITS_NOTHING, &item)) return;
    CHECK(test, switch_source_wait_until_leaves(test, before));
    CHECK(test, switch_source_wait_leaving_calls() > before);
}

void posting_switch_source_wait_case(ctest_t *test, uint8_t cause, uint8_t story_index) {
    if (cause == 0u || cause > SWITCH_WAIT_CAUSES || story_index >= SWITCH_WAIT_STORIES) {
        CHECK(test, false);
        return;
    }
    switch_source_wait_run(test, &switch_source_wait_cases[cause - 1u][story_index], cause);
}

void posting_switch_source_wait_cause(ctest_t *test, uint8_t cause) {
    if (cause == 0u || cause > SWITCH_WAIT_CAUSES) {
        CHECK(test, false);
        return;
    }
    for (uint8_t story_index = 0u; story_index < SWITCH_WAIT_STORIES; story_index++) {
        switch_source_wait_run(test, &switch_source_wait_cases[cause - 1u][story_index], cause);
    }
}
