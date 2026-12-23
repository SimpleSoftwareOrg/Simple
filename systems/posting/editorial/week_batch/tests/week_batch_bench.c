#include <string.h>

#include "systems/posting/editorial/week_batch/tests/week_batch_bench.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_content/tests/posting_content_alone.h"

static _Alignas(16) unsigned char week_batch_bench_area[262144];
static _Alignas(16) unsigned char week_batch_bench_journal[1048576];
static _Alignas(16) unsigned char week_batch_bench_scratch[65536];
static _Alignas(16) unsigned char week_batch_bench_payload[EDITORIAL_POST_DRAFTED_BYTES + EDITORIAL_TEXT_MAX];
static posts_state week_batch_bench_posts_state;
static rules_state week_batch_bench_rules_state;
static week_batch_state week_batch_bench_batch_state;
static publications_book week_batch_bench_pubs_state;
static schedule_state week_batch_bench_schedule_state;
static posting_content_state week_batch_bench_content_state;
static evtest_kit week_batch_bench_kit_state;

static const ev_selector week_batch_bench_pubs_selectors[] = {
    {.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector week_batch_bench_schedule_selectors[] = {{.name = "editorial.schedule", .bytes = sizeof(schedule_state)}};
static const ev_module week_batch_bench_pubs_module = {
    .name = "editorial.publications", .selectors = week_batch_bench_pubs_selectors, .selector_count = 1,
    .state_bytes = sizeof(publications_book)};
static const ev_module week_batch_bench_schedule_module = {
    .name = "editorial.schedule", .selectors = week_batch_bench_schedule_selectors, .selector_count = 1,
    .state_bytes = sizeof(schedule_state)};

static const ev_instance week_batch_bench_instances[] = {
    {.module = &week_batch_module, .state = &week_batch_bench_batch_state,
     .state_bytes = sizeof week_batch_bench_batch_state},
    {.module = &posts_module, .state = &week_batch_bench_posts_state,
     .state_bytes = sizeof week_batch_bench_posts_state},
    {.module = &editorial_rules_module, .state = &week_batch_bench_rules_state,
     .state_bytes = sizeof week_batch_bench_rules_state},
    {.module = &week_batch_bench_pubs_module, .state = &week_batch_bench_pubs_state,
     .state_bytes = sizeof week_batch_bench_pubs_state},
    {.module = &week_batch_bench_schedule_module, .state = &week_batch_bench_schedule_state,
     .state_bytes = sizeof week_batch_bench_schedule_state},
};

static const ev_instance week_batch_bench_shared[] = {
    {.module = &posting_content_alone, .state = &week_batch_bench_content_state,
     .state_bytes = sizeof week_batch_bench_content_state},
};

static const ev_subsystem week_batch_bench_subsystem = {
    .name = "editorial",
    .catalog = &editorial_catalog,
    .instances = week_batch_bench_instances,
    .instance_count = sizeof week_batch_bench_instances / sizeof week_batch_bench_instances[0],
};

static const ev_kind_ref week_batch_bench_inputs[] = {
    {EDITORIAL_POST_DRAFTED, &editorial_post_drafted_entry},
    {EDITORIAL_POST_STALE, &editorial_post_stale_entry},
    {EDITORIAL_POST_APPROVED, &editorial_post_approved_entry},
    {EDITORIAL_POST_REJECTED, &editorial_post_rejected_entry},
    {EDITORIAL_POST_WITHDRAWN, &editorial_post_withdrawn_entry},
    {EDITORIAL_RULE_ZONE_SET, &editorial_rule_zone_set_entry},
    {EDITORIAL_RULE_CADENCE_SET, &editorial_rule_cadence_set_entry},
    {EDITORIAL_RULE_QUIET_DATE_SET, &editorial_rule_quiet_date_set_entry},
    {EDITORIAL_RULE_WEEK_BATCH_SET, &editorial_rule_week_batch_set_entry},
    {EDITORIAL_CLOCK_TICK, &clock_tick_entry},
};

static uint8_t week_batch_bench_u8(uint32_t value) {
    uint8_t out = 0u;
    uint32_t masked = value & 0xFFu;
    memcpy(&out, &masked, sizeof out);
    return out;
}

static uint16_t week_batch_bench_u16(size_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint32_t week_batch_bench_u32(size_t value) {
    uint32_t out = 0u;
    if (value > UINT32_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static evtest_rc week_batch_bench_step_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us};
    if (week_batch_bench_kit_state.journal_used + WEEK_BATCH_BENCH_STEP_BYTES >
        sizeof week_batch_bench_journal) {
        week_batch_bench_kit_state.journal_used = 0u;
    }
    return evtest_kit_step(&week_batch_bench_kit_state, &event);
}

static void week_batch_bench_fill_draft(editorial_post_drafted *event, uint32_t num, uint8_t channel,
                                        int64_t event_start_utc) {
    memset(event, 0, sizeof *event);
    week_batch_bench_post_id(event->post_id, num);
    event->event_id[0] = 0x20u;
    event->event_id[15] = week_batch_bench_u8(num);
    event->event_start_utc = event_start_utc;
    event->revision = 1u;
    event->channel = channel;
    event->brand = 1u;
    event->origin = EDITORIAL_ORIGIN_SYSTEM;
    event->lang[0] = 'e';
    event->lang[1] = 'n';
}

static void week_batch_bench_clear(void) {
    memset(&week_batch_bench_kit_state, 0, sizeof week_batch_bench_kit_state);
    memset(week_batch_bench_area, 0, sizeof week_batch_bench_area);
    memset(week_batch_bench_journal, 0, sizeof week_batch_bench_journal);
    memset(week_batch_bench_scratch, 0, sizeof week_batch_bench_scratch);
    posts_init(&week_batch_bench_posts_state);
    posting_content_alone_open();
    memset(&week_batch_bench_content_state, 0, sizeof week_batch_bench_content_state);
    rules_state_init(&week_batch_bench_rules_state);
    week_batch_init(&week_batch_bench_batch_state);
    memset(&week_batch_bench_pubs_state, 0, sizeof week_batch_bench_pubs_state);
    schedule_init(&week_batch_bench_schedule_state);
}

bool week_batch_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &week_batch_bench_subsystem,
                            .foreign = &posting_foreign, .shared = week_batch_bench_shared, .shared_count = 1u,
                            .module = "editorial.week_batch", .area = week_batch_bench_area,
                            .area_bytes = sizeof week_batch_bench_area, .scratch = week_batch_bench_scratch,
                            .scratch_bytes = sizeof week_batch_bench_scratch, .system_number = 7u};
    evtest_kit_config extra = {.journal = week_batch_bench_journal, .journal_bytes = sizeof week_batch_bench_journal,
                               .step_bytes = WEEK_BATCH_BENCH_STEP_BYTES, .inputs = week_batch_bench_inputs,
                               .input_count = sizeof week_batch_bench_inputs / sizeof week_batch_bench_inputs[0]};
    week_batch_bench_clear();
    return evtest_kit_open(&week_batch_bench_kit_state, &config, &extra, NULL) == EVTEST_OK;
}

posts_state *week_batch_bench_posts(void) { return &week_batch_bench_posts_state; }

void week_batch_bench_post_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = 0x10u;
    out[12] = week_batch_bench_u8(num >> 24);
    out[13] = week_batch_bench_u8(num >> 16);
    out[14] = week_batch_bench_u8(num >> 8);
    out[15] = week_batch_bench_u8(num);
}

evtest_rc week_batch_bench_zone(const editorial_rule_zone_set *zone) {
    return week_batch_bench_step_event(EDITORIAL_RULE_ZONE_SET, zone,
                                       week_batch_bench_u32(sizeof *zone), 0);
}

evtest_rc week_batch_bench_cadence(const editorial_rule_cadence_set *cadence) {
    return week_batch_bench_step_event(EDITORIAL_RULE_CADENCE_SET, cadence,
                                       week_batch_bench_u32(sizeof *cadence), 0);
}

evtest_rc week_batch_bench_rule(uint8_t channel, uint8_t enabled, int64_t time_us) {
    editorial_rule_week_batch event = {.channel = channel, .enabled = enabled};
    return week_batch_bench_step_event(EDITORIAL_RULE_WEEK_BATCH_SET, &event,
                                       week_batch_bench_u32(sizeof event), time_us);
}

evtest_rc week_batch_bench_draft(uint32_t num, uint8_t channel, int64_t event_start_utc, const char *text) {
    editorial_post_drafted event;
    size_t text_len = text != NULL ? strlen(text) : 0u;
    if (text_len > EDITORIAL_TEXT_MAX) return EVTEST_ARG;
    week_batch_bench_fill_draft(&event, num, channel, event_start_utc);
    event.text_bytes = week_batch_bench_u16(text_len);
    memcpy(week_batch_bench_payload, &event, sizeof event);
    if (text_len > 0u) memcpy(week_batch_bench_payload + sizeof event, text, text_len);
    return week_batch_bench_step_event(EDITORIAL_POST_DRAFTED, week_batch_bench_payload,
                                       week_batch_bench_u32(sizeof event + text_len), 0);
}

evtest_rc week_batch_bench_approve(uint32_t num, int64_t time_us) {
    editorial_post_approved event;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    week_batch_bench_post_id(post_id, num);
    entry = posts_find(&week_batch_bench_posts_state, post_id);
    if (entry == NULL) return EVTEST_ARG;
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, post_id, EDITORIAL_ID_BYTES);
    event.revision = entry->revision;
    event.person = 7u;
    memcpy(event.content_hash, entry->content_hash, EDITORIAL_HASH_BYTES);
    return week_batch_bench_step_event(EDITORIAL_POST_APPROVED, &event,
                                       week_batch_bench_u32(sizeof event), time_us);
}

evtest_rc week_batch_bench_withdraw(uint32_t num, int64_t time_us) {
    editorial_post_withdrawn event;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    week_batch_bench_post_id(post_id, num);
    entry = posts_find(&week_batch_bench_posts_state, post_id);
    if (entry == NULL) return EVTEST_ARG;
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, post_id, EDITORIAL_ID_BYTES);
    event.revision = entry->revision;
    event.person = 7u;
    event.reason = EDITORIAL_WITHDRAW_PERSON;
    event.actor = EDITORIAL_ORIGIN_PERSON;
    return week_batch_bench_step_event(EDITORIAL_POST_WITHDRAWN, &event,
                                       week_batch_bench_u32(sizeof event), time_us);
}

evtest_rc week_batch_bench_tick(int64_t time_us, uint32_t at_s) {
    clock_tick tick = {.at_s = at_s};
    return week_batch_bench_step_event(EDITORIAL_CLOCK_TICK, &tick,
                                       week_batch_bench_u32(sizeof tick), time_us);
}

uint32_t week_batch_bench_output_count(uint16_t kind) {
    uint32_t count = evtest_output_count(&week_batch_bench_kit_state.bench);
    uint32_t found = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&week_batch_bench_kit_state.bench, index, &head, &payload) && head.kind == kind) {
            found += 1u;
        }
    }
    return found;
}

bool week_batch_bench_kind_output(uint16_t kind, uint32_t index, ev_head *head, const unsigned char **payload) {
    uint32_t count = evtest_output_count(&week_batch_bench_kit_state.bench);
    uint32_t seen = 0u;
    for (uint32_t at_index = 0u; at_index < count; at_index++) {
        ev_head current;
        const unsigned char *current_payload = NULL;
        if (!evtest_output(&week_batch_bench_kit_state.bench, at_index, &current, &current_payload)) continue;
        if (current.kind != kind) continue;
        if (seen == index) {
            *head = current;
            *payload = current_payload;
            return true;
        }
        seen += 1u;
    }
    return false;
}
