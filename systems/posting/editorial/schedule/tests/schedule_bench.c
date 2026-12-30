#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

static _Alignas(8) unsigned char bench_area[SCHED_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[SCHED_BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_scratch[sizeof(schedule_tick_result)];
static schedule_state bench_state;
static publications_book bench_pubs_state;
static posts_state bench_posts_state;
static posting_content_state bench_content_state;
static rules_state bench_rules_state;
static evtest_kit bench_kit;
static simclock_t bench_clock;
static sched_log_entry bench_log[SCHED_BENCH_LOG_CAP];
static size_t bench_log_len;
static uint64_t bench_seq;

static const ev_selector bench_pubs_selectors[] = {{.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static uint32_t bench_posts_slot(const posts_state *posts, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        if (posts->entries[slot].state != 0u && memcmp(posts->entries[slot].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return slot;
    }
    return posts->count;
}

static void bench_posts_on_approved(void *state, const ev_head *head, const unsigned char *payload) {
    posts_state *posts = state;
    editorial_post_approved event;
    uint32_t slot;
    (void)head;
    if (posts == NULL || payload == NULL) return;
    memcpy(&event, payload, sizeof event);
    slot = bench_posts_slot(posts, event.post_id);
    if (slot >= POSTS_CAP) return;
    posts->entries[slot].revision = event.revision;
    posts->entries[slot].state = EDITORIAL_POST_APPROVED_STATE;
    if (slot < posts->count) return;
    memcpy(posts->entries[slot].post_id, event.post_id, EDITORIAL_ID_BYTES);
    posts->entries[slot].text_bytes = 2u;
    memcpy(posts->texts[slot], "ok", 2u);
    posts->count += 1u;
}

static const ev_fold bench_posts_folds[] = {
    {.kind = EDITORIAL_POST_APPROVED, .least = sizeof(editorial_post_approved),
     .entry = &editorial_post_approved_entry, .fold = bench_posts_on_approved},
};

static const ev_selector bench_posts_selectors[] = {
    {.name = "editorial.posts", .bytes = sizeof(posts_state),
     .folds = bench_posts_folds, .fold_count = sizeof bench_posts_folds / sizeof bench_posts_folds[0]},
};
static const ev_selector bench_rules_selectors[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_module bench_rules_module = {
    .name = "editorial.rules", .selectors = bench_rules_selectors, .selector_count = 1, .state_bytes = sizeof(rules_state)};
static const ev_selector bench_content_selectors[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_module bench_content_module = {
    .name = "posting.content", .selectors = bench_content_selectors, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module bench_pubs_module = {
    .name = "editorial.publications", .selectors = bench_pubs_selectors, .selector_count = 1,
    .state_bytes = sizeof(publications_book)};
static const ev_module bench_posts_module = {
    .name = "editorial.posts", .selectors = bench_posts_selectors, .selector_count = 1, .state_bytes = sizeof(posts_state)};

static const ev_instance bench_instances[] = {
    {.module = &schedule_module, .state = &bench_state, .state_bytes = sizeof bench_state},
    {.module = &bench_pubs_module, .state = &bench_pubs_state, .state_bytes = sizeof bench_pubs_state},
    {.module = &bench_posts_module, .state = &bench_posts_state, .state_bytes = sizeof bench_posts_state},
    {.module = &bench_rules_module, .state = &bench_rules_state, .state_bytes = sizeof bench_rules_state},
};

static const ev_instance bench_shared[] = {
    {.module = &bench_content_module, .state = &bench_content_state, .state_bytes = sizeof bench_content_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "editorial",
    .catalog = &editorial_catalog,
    .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0],
};

bool sched_bench_open(void) {
    evtest_config config = {.system_name = "posting", .subsystem = &bench_subsystem,
                            .shared = bench_shared, .shared_count = 1u, .module = "editorial.schedule", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = SCHED_BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = SCHED_BENCH_STEP_BYTES};
    schedule_init(&bench_state);
    memset(&bench_content_state, 0, sizeof bench_content_state);
    memset(&bench_rules_state, 0, sizeof bench_rules_state);
    simclock_init(&bench_clock, 1000u);
    simclock_wall_set(&bench_clock, SCHED_BENCH_START_UTC, 0u);
    sched_bench_log_clear();
    bench_seq = 1u;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *sched_bench_kit(void) {
    return &bench_kit;
}

posting_content_state *sched_bench_content(void) {
    return &bench_content_state;
}

rules_state *sched_bench_rules(void) {
    return &bench_rules_state;
}

schedule_state *sched_bench_state(void) {
    return &bench_state;
}

simclock_t *sched_bench_clock(void) {
    return &bench_clock;
}

static uint8_t low_byte_of(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte = 0;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

void sched_bench_post_id(uint8_t out_id[EDITORIAL_ID_BYTES], uint32_t number) {
    memset(out_id, 0, EDITORIAL_ID_BYTES);
    out_id[0] = 0x5Cu;
    out_id[12] = low_byte_of(number >> 24);
    out_id[13] = low_byte_of(number >> 16);
    out_id[14] = low_byte_of(number >> 8);
    out_id[15] = low_byte_of(number);
}

posts_entry *sched_bench_post(uint32_t number) {
    memset(&bench_posts_state, 0, sizeof bench_posts_state);
    bench_posts_state.count = 1u;
    sched_bench_post_id(bench_posts_state.entries[0].post_id, number);
    bench_posts_state.entries[0].state = EDITORIAL_POST_SCHEDULED_STATE;
    return &bench_posts_state.entries[0];
}

void sched_bench_advance_s(uint64_t seconds) {
    simclock_advance(&bench_clock, seconds * 1000u);
}

int64_t sched_bench_now_utc(void) {
    ports_wall_time_t wall;
    if (simclock_wall_now(&bench_clock, &wall) != PORTS_WALL_OK) return INT64_MIN;
    return wall.sec;
}

ev_head sched_bench_tick_head(uint32_t at_s, clock_tick *out_tick) {
    ev_head head;
    ports_wall_time_t wall;
    memset(&head, 0, sizeof head);
    memset(out_tick, 0, sizeof *out_tick);
    out_tick->at_s = at_s;
    head.seq = bench_seq;
    bench_seq += 1u;
    if (simclock_wall_now(&bench_clock, &wall) == PORTS_WALL_OK) {
        head.time_us = wall.sec * 1000000 + (int64_t)wall.ms * 1000;
    } else {
        head.time_us = INT64_MIN;
    }
    return head;
}

void sched_bench_log_clear(void) {
    memset(bench_log, 0, sizeof bench_log);
    bench_log_len = 0u;
}

static void log_append(const ev_head *head, const void *payload) {
    if (bench_log_len >= SCHED_BENCH_LOG_CAP || head->len > sizeof bench_log[0].payload) return;
    bench_log[bench_log_len].head = *head;
    if (head->len > 0 && payload != NULL) memcpy(bench_log[bench_log_len].payload, payload, head->len);
    bench_log_len += 1u;
}

bool sched_bench_record_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us, .stored = true};
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.seq = bench_seq;
    head.time_us = time_us;
    bench_seq += 1u;
    log_append(&head, payload);
    return evtest_kit_fold(&bench_kit, &event) == EVTEST_OK;
}

bool sched_bench_approve(uint32_t post_num, uint32_t revision, uint32_t person) {
    editorial_post_approved event;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, post_num);
    event.revision = revision;
    event.person = person;
    event.content_hash[0] = 0xABu;
    return sched_bench_record_event(EDITORIAL_POST_APPROVED, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_schedule(uint32_t post_num, uint32_t revision, uint8_t channel, int64_t due_utc) {
    editorial_post_scheduled event;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, post_num);
    event.due_utc = due_utc;
    event.revision = revision;
    event.channel = channel;
    return sched_bench_record_event(EDITORIAL_POST_SCHEDULED, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_stale(uint32_t post_num, uint32_t revision, uint8_t reason) {
    editorial_post_stale event;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, post_num);
    event.cause_event_seq = bench_seq;
    event.revision = revision;
    event.reason = reason;
    return sched_bench_record_event(EDITORIAL_POST_STALE, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_withdraw(uint32_t post_num, uint32_t revision, uint8_t actor, uint8_t reason) {
    editorial_post_withdrawn event;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, post_num);
    event.revision = revision;
    event.person = actor == EDITORIAL_ORIGIN_PERSON ? 42u : 0u;
    event.reason = reason;
    event.actor = actor;
    return sched_bench_record_event(EDITORIAL_POST_WITHDRAWN, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_reject(uint32_t post_num, uint32_t revision, uint8_t actor, uint8_t reason) {
    editorial_post_rejected event;
    memset(&event, 0, sizeof event);
    sched_bench_post_id(event.post_id, post_num);
    event.revision = revision;
    event.person = actor == EDITORIAL_ORIGIN_PERSON ? 42u : 0u;
    event.reason = reason;
    event.actor = actor;
    return sched_bench_record_event(EDITORIAL_POST_REJECTED, &event, sizeof event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_fold_pub_due(const editorial_pub_due *event) {
    return sched_bench_record_event(EDITORIAL_PUB_DUE, event, sizeof *event, sched_bench_now_utc() * 1000000);
}

bool sched_bench_channel_set(uint8_t channel, uint8_t mode, uint8_t enabled) {
    uint8_t buffer[EDITORIAL_CHANNEL_SET_BYTES + 4u];
    editorial_channel_set event;
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.mode = mode;
    event.enabled = enabled;
    event.lang_count = 1u;
    event.name_bytes = 4u;
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, "chan", 4u);
    return sched_bench_record_event(EDITORIAL_CHANNEL_SET, buffer, sizeof buffer, sched_bench_now_utc() * 1000000);
}

bool sched_bench_channel_desc(uint8_t channel, uint8_t mode, uint8_t enabled) {
    uint8_t buffer[EDITORIAL_CHANNEL_DESC_BYTES + 4u];
    editorial_channel_desc event;
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.mode = mode;
    event.enabled = enabled;
    event.lang_count = 1u;
    event.name_bytes = 4u;
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, "desc", 4u);
    return sched_bench_record_event(EDITORIAL_CHANNEL_DESC, buffer, sizeof buffer, sched_bench_now_utc() * 1000000);
}

bool sched_bench_log_replay(schedule_state *target) {
    if (target == NULL) return false;
    for (size_t index = 0; index < bench_log_len; index++) {
        if (!schedule_fold(target, &bench_log[index].head, bench_log[index].payload)) return false;
    }
    return true;
}

bool sched_bench_preset(const schedule_state *image) {
    return evtest_kit_preset(&bench_kit, "editorial.schedule", image, sizeof *image) == EVTEST_OK;
}
