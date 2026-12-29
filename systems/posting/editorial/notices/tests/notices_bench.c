#include "systems/posting/editorial/notices/tests/notices_bench.h"

#include <stdlib.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum { BENCH_STUBS = 9, BENCH_SLOTS = 7, BENCH_PAYLOAD = 1024 };

static notices_state bench_state;
static posting_ask_access bench_access;
static _Alignas(16) unsigned char bench_area[NOTICES_BENCH_AREA];
static _Alignas(16) unsigned char bench_journal[NOTICES_BENCH_JOURNAL];
static _Alignas(16) unsigned char bench_scratch[sizeof(notices_scratch) * 2u];
static ev_selector stub_selectors[BENCH_STUBS];
static ev_module stub_modules[BENCH_STUBS];
static ev_instance bench_instances[BENCH_STUBS];
static ev_instance bench_shared[1];

static const ev_entry *const bench_foreign_entries[BENCH_SLOTS] = {
    &channels_alert_entry, &channels_ended_entry, &channels_story_refused_entry, &assist_manual_alerted_entry,
    &assist_job_reported_entry, &channels_notice_ended_entry, &channels_store_seen_entry,
};

static const ev_catalog bench_foreign = {.name = "posting.foreign", .scope = EV_SCOPE_FOREIGN,
                                         .entries = bench_foreign_entries, .entry_count = BENCH_SLOTS};

static const ev_bind bench_binds[BENCH_SLOTS] = {
    {0, NOTICES_BENCH_FOREIGN + 0}, {1, NOTICES_BENCH_FOREIGN + 1}, {2, NOTICES_BENCH_FOREIGN + 2},
    {3, NOTICES_BENCH_FOREIGN + 3}, {4, NOTICES_BENCH_FOREIGN + 4}, {5, NOTICES_BENCH_FOREIGN + 5}, {6, NOTICES_BENCH_FOREIGN + 6},
};

static ev_subsystem bench_subsystem = {.name = "editorial", .catalog = &editorial_catalog, .instances = bench_instances,
                                       .instance_count = BENCH_STUBS};

static const ev_kind_ref bench_inputs[] = {{EDITORIAL_CLOCK_TICK, &clock_tick_entry},
                                            {EDITORIAL_NOTICES_SET, &editorial_notices_set_entry}};

static ev_instance stub(uint32_t index, const char *name, void *state, uint32_t bytes) {
    stub_selectors[index] = (ev_selector){.name = name, .bytes = bytes};
    stub_modules[index] = (ev_module){.name = name, .selectors = &stub_selectors[index], .selector_count = 1, .state_bytes = bytes};
    return (ev_instance){.module = &stub_modules[index], .state = state, .state_bytes = bytes};
}

static void bench_wire(void) {
    bench_instances[0] = (ev_instance){.module = &notices_module, .state = &bench_state, .state_bytes = sizeof bench_state,
                                       .binds = bench_binds, .bind_count = BENCH_SLOTS};
    bench_instances[1] = stub(0, "editorial.posting_alerts", posting_view_bench_alerts(), sizeof(posting_alerts_state));
    bench_instances[2] = stub(1, "editorial.posts", posting_view_bench_posts(), sizeof(posts_state));
    bench_instances[3] = stub(2, "editorial.publications", posting_view_bench_pubs(), sizeof(publications_book));
    bench_instances[4] = stub(3, "editorial.drafting", posting_view_bench_drafting(), sizeof(drafting_state));
    bench_instances[5] = stub(4, "editorial.rules", posting_view_bench_rules(), sizeof(rules_state));
    bench_instances[6] = stub(5, "editorial.posting_access", &bench_access, sizeof bench_access);
    bench_instances[7] = stub(6, "editorial.pub_follow", posting_view_bench_follow(), sizeof(pub_follow_state));
    bench_instances[8] = stub(7, "editorial.pub_marks", posting_view_bench_marks(), sizeof(pub_marks_state));
    bench_shared[0] = stub(8, "posting.content", posting_view_bench_content(), sizeof(posting_content_state));
}

static void bench_approver(void) {
    memset(&bench_access, 0, sizeof bench_access);
    bench_access.approvers[0] = (posting_ask_approver){.person = 2u, .enabled = 1u, .used = 1u};
    bench_access.approver_count = 1u;
}

void notices_bench_open(notices_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &bench_subsystem, .shared = bench_shared, .shared_count = 1u,
                         .foreign = &bench_foreign, .module = "editorial.notices", .area = bench_area,
                         .area_bytes = sizeof bench_area, .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch,
                         .system_number = 1u};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = NOTICES_BENCH_STEP,
                               .inputs = bench_inputs, .input_count = 2};
    bench_wire();
    notices_init(&bench_state);
    if (evtest_kit_open(&bench->kit, &cfg, &extra, &report) != EVTEST_OK) abort();
    notice_bench_open(&bench->words);
    bench_approver();
    bench->is_silent = 0u;
}

void notices_bench_restart(notices_bench *bench) {
    static posting_alerts_state alerts;
    alerts = *posting_view_bench_alerts();
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) abort();
    *posting_view_bench_alerts() = alerts;
    posting_view_bench_rules()->zone_set = 1u;
    bench_approver();
}

const notices_state *notices_bench_state(void) { return &bench_state; }
notices_state *notices_bench_edit(void) { return &bench_state; }
posting_ask_access *notices_bench_access(void) { return &bench_access; }

notices_facts notices_bench_facts(int64_t utc) {
    notices_facts facts = {.words = notice_bench_facts(), .access = &bench_access, .state = &bench_state, .now_us = utc * 1000000};
    facts.words.now_utc = utc;
    return facts;
}

posting_alert_record *notices_bench_alert(notices_bench *bench, uint8_t kind, int64_t opened_utc) {
    posting_alert_record *record = notice_bench_add(&bench->words, bench->words.list.count + 1u, kind, 1u);
    record->first_us = opened_utc * 1000000;
    record->last_us = record->first_us;
    return record;
}

static void bench_take(notices_bench *bench) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    bench->has_sent = 0u;
    bench->wake_s = 0u;
    for (uint32_t index = 0; index < count; index++) {
        const unsigned char *payload = NULL;
        clock_wake wake;
        ev_head head;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) continue;
        if (head.kind == EDITORIAL_CLOCK_WAKE) {
            memcpy(&wake, payload, sizeof wake);
            bench->wake_s = wake.after_s;
        }
        if (head.kind != EDITORIAL_NOTICE_WANTED) continue;
        memset(bench->sent, 0, sizeof bench->sent);
        memcpy(&bench->wanted, payload, sizeof bench->wanted);
        memcpy(bench->sent, payload + sizeof bench->wanted, bench->wanted.text_bytes);
        bench->has_sent = 1u;
    }
}

static void bench_step(notices_bench *bench, const evtest_event *event) {
    if (bench->kit.journal_used + NOTICES_BENCH_STEP > sizeof bench_journal) bench->kit.journal_used = 0;
    if (evtest_kit_step(&bench->kit, event) != EVTEST_OK) abort();
    bench_take(bench);
    if (evtest_kit_fold_outputs(&bench->kit) != EVTEST_OK) abort();
}

void notices_bench_set(notices_bench *bench, const editorial_notices_set *set, int64_t utc) {
    const evtest_event event = {.kind = EDITORIAL_NOTICES_SET, .len = sizeof *set, .payload = set, .time_us = utc * 1000000};
    bench_step(bench, &event);
}

void notices_bench_choose(notices_bench *bench, int64_t chat_id, uint8_t enabled, int64_t utc) {
    const editorial_notices_set set = {.chat_id = chat_id, .person = 1u, .daily_min = NOTICES_DAILY_DEFAULT_MIN, .enabled = enabled,
                                       .quiet_from_min = NOTICES_QUIET_FROM_DEFAULT_MIN,
                                       .quiet_to_min = NOTICES_QUIET_TO_DEFAULT_MIN};
    notices_bench_set(bench, &set, utc);
}

static int64_t noon_before(int64_t utc) {
    int64_t noon = NOTICES_BENCH_NOON;
    while (noon > utc) noon -= NOTICES_BENCH_DAY;
    while (noon + NOTICES_BENCH_DAY <= utc) noon += NOTICES_BENCH_DAY;
    return noon;
}

static void bench_begin(notices_bench *bench, int64_t utc) {
    notices_bench_choose(bench, NOTICES_BENCH_CHAT, 1u, utc);
    if (!notices_bench_tick(bench, utc) || bench->wanted.is_first == 0u) abort();
    if (bench_state.is_started == 0u) notices_bench_end(bench, CHANNELS_NOTICE_ARRIVED, utc);
}

void notices_bench_switch(notices_bench *bench, uint8_t enabled, int64_t utc) {
    if (enabled != 0u && bench_state.is_started == 0u) bench_begin(bench, noon_before(utc - NOTICES_GAP_S));
    notices_bench_choose(bench, NOTICES_BENCH_CHAT, enabled, utc);
}

void notices_bench_end(notices_bench *bench, uint8_t result, int64_t utc) {
    const channels_notice_ended ended = {.number = bench->wanted.number, .result = result,
                                         .why = result == CHANNELS_NOTICE_ARRIVED ? CHANNELS_NOTICE_WHY_NONE : CHANNELS_NOTICE_WHY_NO_ANSWER};
    notices_bench_ended(bench, &ended, utc);
}

void notices_bench_ended(notices_bench *bench, const channels_notice_ended *ended, int64_t utc) {
    const evtest_event event = {.kind = NOTICES_BENCH_FOREIGN + 5, .len = sizeof *ended, .payload = ended,
                                .time_us = utc * 1000000};
    if (evtest_kit_fold(&bench->kit, &event) != EVTEST_OK) abort();
}

void notices_bench_store(notices_bench *bench, const channels_store_seen *seen) {
    const evtest_event event = {.kind = NOTICES_BENCH_FOREIGN + 6, .len = sizeof *seen, .payload = seen, .time_us = NOTICES_BENCH_NOON * INT64_C(1000000)};
    if (evtest_kit_deliver(&bench->kit, &event) != EVTEST_OK) abort();
    bench_take(bench);
    if (evtest_kit_fold(&bench->kit, &event) != EVTEST_OK) abort();
}

bool notices_bench_tick(notices_bench *bench, int64_t utc) {
    clock_tick tick = {0};
    const evtest_event event = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                                .time_us = utc > 0 ? utc * 1000000 : INT64_MIN};
    memcpy(&tick.at_s, &utc, sizeof tick.at_s);
    tick.asked_s = tick.at_s;
    bench_step(bench, &event);
    if (bench->has_sent != 0u && bench->is_silent == 0u) notices_bench_end(bench, CHANNELS_NOTICE_ARRIVED, utc);
    return bench->has_sent != 0;
}

static void bench_least(const ev_field *field, unsigned char *payload) {
    if (field->bounded && field->low > 0) memcpy(payload + field->offset, &field->low, field->scalar == EV_U8 ? 1u : 2u);
}

uint32_t notices_bench_raise(notices_bench *bench, const ev_handler *handler, uint16_t kind) {
    static _Alignas(8) unsigned char payload[BENCH_PAYLOAD];
    const evtest_event event = {.kind = kind, .len = handler->least, .payload = payload,
                                .time_us = NOTICES_BENCH_NOON * INT64_C(1000000)};
    memset(payload, 0, sizeof payload);
    for (uint16_t index = 0; index < handler->entry->field_count; index++) bench_least(&handler->entry->fields[index], payload);
    if (evtest_kit_deliver(&bench->kit, &event) != EVTEST_OK) abort();
    bench_take(bench);
    return bench->wake_s;
}

uint32_t notices_bench_run(notices_bench *bench, int64_t from, int64_t until) {
    uint32_t sent = 0u;
    for (int64_t utc = from; utc < until;) {
        const int64_t quiet_s = utc < from + NOTICES_BENCH_DAY ? 3600 : 6 * 3600;
        sent += notices_bench_tick(bench, utc) ? 1u : 0u;
        utc += bench->wake_s > 0u ? bench->wake_s : quiet_s;
    }
    return sent;
}
