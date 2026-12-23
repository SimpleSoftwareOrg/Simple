#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/notices/tests/notices_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_SEED_BYTES = 6, FUZZ_ALERTS_MAX = 24, FUZZ_TICKS_MAX = 24, FUZZ_EVENTS = 8 };

static notices_scratch fuzz_room;
static notices_state fuzz_state;
static posting_alerts_state fuzz_alerts;
static notice_words_bench fuzz_words;
static bool fuzz_seeded;
static rules_state fuzz_rules;
static posting_ask_access fuzz_access;

static void require(bool holds) {
    if (!holds) abort();
}

static void fuzz_events(const uint8_t *seed) {
    if (!fuzz_seeded) notice_bench_open(&fuzz_words);
    for (uint32_t num = 1u; num <= FUZZ_EVENTS; num++) {
        posting_content_event *event;
        if (!fuzz_seeded) (void)notice_bench_add(&fuzz_words, num, POSTING_ALERT_POST_FAILED, 1u);
        event = notice_bench_event(num, "Winter ball");
        event->start_utc = NOTICES_BENCH_NOON + (int64_t)seed[3] * num * INT64_C(120) - 3600;
        event->end_utc = event->start_utc + seed[4] * INT64_C(60);
    }
    fuzz_seeded = true;
}

static void fuzz_open(const uint8_t *seed) {
    editorial_notices_set set = {.chat_id = NOTICES_BENCH_CHAT, .daily_min = (uint16_t)(seed[0] * 6u), .quiet_from_min = (uint16_t)(seed[1] * 6u),
                                 .quiet_to_min = (uint16_t)(seed[2] * 6u), .enabled = 1u};
    const ev_head head = {.len = sizeof set, .seq = 1u};
    memset(&fuzz_alerts, 0, sizeof fuzz_alerts);
    memset(&fuzz_access, 0, sizeof fuzz_access);
    memset(&fuzz_rules, 0, sizeof fuzz_rules);
    notices_init(&fuzz_state);
    fuzz_events(seed);
    fuzz_rules.zone_set = 1u;
    fuzz_access.approvers[0] = (posting_ask_approver){.person = 2u, .enabled = 1u, .used = 1u};
    fuzz_access.approver_count = 1u;
    notices_state_on_notices_set(&fuzz_state, &head, &set);
    require(fuzz_state.settings.enabled == (notices_times_valid(&set) ? 1u : 0u));
}

static void fuzz_alert(const uint8_t *seed, int64_t utc) {
    posting_alert_record *record = &fuzz_alerts.records[seed[0] % FUZZ_ALERTS_MAX];
    record->active = (seed[1] & 3u) != 0u ? 1u : 0u;
    record->kind = (uint8_t)(1u + seed[1] / 4u % (POSTING_ALERT_MAX + 2u));
    record->reason = seed[2] % 16u;
    record->channel = seed[3] % 17u;
    record->first_us = (utc - seed[3]) * 1000000;
    record->last_us = record->first_us;
    record->due_utc = utc + seed[2] * INT64_C(1800);
    record->subject[0] = seed[0] % FUZZ_ALERTS_MAX;
    posting_view_bench_id(record->post_id, 0x10u, 1u + seed[0] % (FUZZ_EVENTS + 1u));
}

static void fuzz_send(const notices_facts *facts, uint8_t is_daily) {
    posting_view_buf text = {.data = fuzz_room.text, .cap = sizeof fuzz_room.text};
    const ev_head head = {.seq = 2u, .time_us = facts->now_us};
    editorial_notices_told told = {.number = fuzz_state.number + 1u};
    editorial_notice_wanted wanted = {.number = told.number, .local_day = notices_now(facts).local_day, .is_daily = is_daily};
    notices_pick(facts, is_daily != 0u ? NOTICES_CLASS_DAILY : NOTICES_CLASS_AT_ONCE, &fuzz_room.list);
    for (uint32_t index = 0; index < fuzz_room.list.count; index++) {
        require(notices_is_shown(facts, &facts->words.alerts->records[fuzz_room.list.slots[index]]));
    }
    require((fuzz_room.list.count > 0u || fuzz_room.list.unsure > 0u) && notices_now(facts).is_quiet == 0u);
    notice_words_write(&text, &facts->words, &fuzz_room.list, &fuzz_room.room);
    require(!text.overflow && text.used > 0u && text.used <= EDITORIAL_NOTICE_TEXT_MAX);
    told.count = (uint16_t)notices_rows(facts, &fuzz_room.list, fuzz_room.rows);
    require(told.count >= fuzz_room.list.count);
    notices_state_on_notices_told(&fuzz_state, &head, &told, (ev_bytes){.bytes = (const unsigned char *)fuzz_room.rows,
                                                      .len = told.count * EDITORIAL_NOTICES_ROW_BYTES});
    notices_state_on_notice_wanted(&fuzz_state, &head, &wanted);
    require(fuzz_state.unapplied == 0u && fuzz_state.number == wanted.number);
    notices_pick(facts, is_daily != 0u ? NOTICES_CLASS_DAILY : NOTICES_CLASS_AT_ONCE, &fuzz_room.list);
    require(fuzz_room.list.count == 0u);
}

static void fuzz_first(const notices_facts *facts) {
    const ev_head head = {.seq = 2u, .time_us = facts->now_us};
    const editorial_notice_wanted wanted = {.number = fuzz_state.number + 1u, .local_day = notices_now(facts).local_day, .is_first = 1u};
    require(fuzz_state.is_started == 0u && notices_now(facts).is_quiet == 0u);
    notices_state_on_notice_wanted(&fuzz_state, &head, &wanted);
    require(fuzz_state.unapplied == 0u && fuzz_state.number == wanted.number && fuzz_state.is_started == 0u);
}

static void fuzz_again(uint8_t pick) {
    editorial_notices_set set = fuzz_state.settings;
    const ev_head head = {.len = sizeof set, .seq = 4u};
    if (fuzz_state.has_settings == 0u || set.enabled != 0u || (pick & 0x20u) == 0u) return;
    set.enabled = 1u;
    set.chat_id = (pick & 0x40u) == 0u ? NOTICES_BENCH_CHAT : NOTICES_BENCH_CHAT - 1;
    notices_state_on_notices_set(&fuzz_state, &head, &set);
    require(fuzz_state.settings.enabled == 1u && fuzz_state.is_started == 0u && fuzz_state.stop_why == 0u);
}

static void fuzz_end(uint8_t pick, int64_t utc) {
    const ev_head head = {.seq = 3u, .time_us = utc * 1000000};
    const channels_notice_ended ended = {.number = fuzz_state.number, .result = pick % 4u, .stopped = (pick & 0x10u) != 0u ? 1u : 0u};
    if (ended.result == 0u || fuzz_state.is_waiting == 0u) return;
    notices_state_on_notice_ended(&fuzz_state, &head, &ended);
    require(fuzz_state.is_waiting == 0u && fuzz_state.last_result == ended.result);
    require(ended.stopped == 0u || fuzz_state.settings.enabled == 0u);
    for (uint32_t index = 0; index < fuzz_state.told_count && ended.result == CHANNELS_NOTICE_NOT_SENT; index++) {
        require(fuzz_state.told[index].told_us != fuzz_state.last_us);
    }
}

static void fuzz_tick(int64_t utc) {
    notices_facts facts = {.words = notice_bench_facts(), .access = &fuzz_access, .state = &fuzz_state, .now_us = utc * 1000000};
    notices_plan plan;
    facts.words.alerts = &fuzz_alerts;
    facts.words.rules = &fuzz_rules;
    facts.words.now_utc = utc;
    plan = notices_plan_of(&facts);
    require(plan.is_due == 0u || plan.wait_s == 0u);
    require(plan.wait_s <= NOTICES_BENCH_DAY);
    require(plan.is_due == 0u || !notices_in_flight(&fuzz_state, facts.now_us));
    require(plan.is_due == 0u || fuzz_state.settings.enabled == 1u);
    require(plan.is_due == 0u || (plan.is_first != 0u) == (fuzz_state.is_started == 0u));
    if (plan.is_first != 0u) fuzz_first(&facts);
    if (plan.is_due != 0u && plan.is_first == 0u) fuzz_send(&facts, plan.is_daily);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int64_t utc = NOTICES_BENCH_NOON;
    size_t count = size / FUZZ_SEED_BYTES;
    if (count < 2u) return 0;
    if (count > FUZZ_TICKS_MAX) count = FUZZ_TICKS_MAX;
    fuzz_open(data);
    for (size_t index = 1u; index < count; index++) {
        const uint8_t *seed = data + index * FUZZ_SEED_BYTES;
        utc += seed[4] * INT64_C(60) + seed[5];
        fuzz_alert(seed, utc);
        fuzz_tick(utc);
        fuzz_end(seed[2], utc);
        fuzz_again(seed[2]);
    }
    return 0;
}
