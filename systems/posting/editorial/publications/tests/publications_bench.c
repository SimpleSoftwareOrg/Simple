#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "rt/require.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

enum { BENCH_FOREIGN_BASE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_payload[EDITORIAL_PUB_LIVE_BYTES + EDITORIAL_LIVE_TAIL_MAX];
static _Alignas(8) unsigned char bench_scratch[sizeof(publications_desk_scratch)];
static publications_state bench_state;
static posts_state bench_posts_state;
static drafting_state bench_drafting_state;
static rules_state bench_rules_state;
static pub_follow_state bench_follow_state;
static evtest_kit kit_instance;
static int64_t current_time_us = 1797000000000000;

static const ev_entry *const bench_foreign_entries[] = {
    &assist_job_opened_entry, &assist_job_claimed_entry, &assist_lease_expired_entry, &assist_job_reported_entry,
    &assist_manual_opened_entry, &assist_manual_link_recorded_entry, &assist_manual_closed_entry,
};

static const ev_catalog bench_foreign = {
    .name = "posting.foreign", .scope = EV_SCOPE_FOREIGN,
    .entries = bench_foreign_entries, .entry_count = 7,
};

static const ev_bind bench_binds[] = {
    {0, CHANNELS_STARTED}, {1, CHANNELS_ENDED}, {2, CHANNELS_ALERT}, {3, CHANNELS_REFUSAL_TEXT},
    {4, BENCH_FOREIGN_BASE + 0}, {5, BENCH_FOREIGN_BASE + 1}, {6, BENCH_FOREIGN_BASE + 2},
    {7, BENCH_FOREIGN_BASE + 3}, {8, BENCH_FOREIGN_BASE + 4}, {9, BENCH_FOREIGN_BASE + 5},
    {10, BENCH_FOREIGN_BASE + 6},
};

static const ev_selector bench_stub_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector bench_stub_draft_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector bench_stub_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector bench_stub_follow_sel[] = {{.name = "editorial.pub_follow", .bytes = sizeof(pub_follow_state)}};
static const ev_module bench_stub_posts = {
    .name = "editorial.posts", .selectors = bench_stub_posts_sel, .selector_count = 1, .state_bytes = sizeof(posts_state)};
static const ev_module bench_stub_draft = {
    .name = "editorial.drafting", .selectors = bench_stub_draft_sel, .selector_count = 1, .state_bytes = sizeof(drafting_state)};
static const ev_module bench_stub_rules = {
    .name = "editorial.rules", .selectors = bench_stub_rules_sel, .selector_count = 1, .state_bytes = sizeof(rules_state)};
static const ev_module bench_stub_follow = {
    .name = "editorial.pub_follow", .selectors = bench_stub_follow_sel, .selector_count = 1, .state_bytes = sizeof(pub_follow_state)};

static const ev_instance bench_instances[] = {
    {.module = &publications_module, .state = &bench_state, .state_bytes = sizeof bench_state,
     .binds = bench_binds, .bind_count = 11},
    {.module = &bench_stub_posts, .state = &bench_posts_state, .state_bytes = sizeof bench_posts_state},
    {.module = &bench_stub_draft, .state = &bench_drafting_state, .state_bytes = sizeof bench_drafting_state},
    {.module = &bench_stub_rules, .state = &bench_rules_state, .state_bytes = sizeof bench_rules_state},
    {.module = &bench_stub_follow, .state = &bench_follow_state, .state_bytes = sizeof bench_follow_state},
};

static const ev_subsystem bench_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = bench_instances, .instance_count = 5},
    {.name = "channels", .catalog = &channels_catalog, .instances = NULL, .instance_count = 0},
};

static void bench_configure(void) {
    ev_system system = {.name = "posting", .subsystems = bench_subsystems, .subsystem_count = 2,
                        .foreign = &bench_foreign, .step_bytes = BENCH_STEP_BYTES};
    memset(&kit_instance, 0, sizeof kit_instance);
    kit_instance.bench.config = (evtest_config){
        .system_name = "posting", .subsystem = &bench_subsystems[0], .foreign = &bench_foreign,
        .module = "editorial.publications", .area = bench_area, .area_bytes = sizeof bench_area,
        .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    kit_instance.bench.system = system;
    kit_instance.bench.systems[0] = &kit_instance.bench.system;
    kit_instance.bench.application = (ev_application){
        .name = "bench", .systems = kit_instance.bench.systems, .system_count = 1};
    kit_instance.extra = (evtest_kit_config){
        .journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = BENCH_STEP_BYTES};
}

static evplan_args bench_plan_args(void) {
    return (evplan_args){.application = &kit_instance.bench.application, .mode = EVWIRE_BENCH,
                         .tables = {.kinds = kit_instance.bench.kinds, .kind_cap = EVTEST_MAX_KINDS,
                                    .refs = kit_instance.bench.refs, .ref_cap = EVTEST_MAX_REFS,
                                    .instances = kit_instance.bench.instances,
                                    .instance_cap = EVTEST_MAX_INSTANCES}};
}

bool publications_bench_open(void) {
    evplan_args args;
    bench_configure();
    args = bench_plan_args();
    memset(&bench_state, 0, sizeof bench_state);
    memset(&bench_posts_state, 0, sizeof bench_posts_state);
    memset(&bench_drafting_state, 0, sizeof bench_drafting_state);
    memset(&bench_rules_state, 0, sizeof bench_rules_state);
    memset(&bench_follow_state, 0, sizeof bench_follow_state);
    current_time_us = 1797000000000000;
    if (evplan_build(&kit_instance.bench.plan, &args, NULL) != EVPLAN_OK) return false;
    kit_instance.bench.instance = 0u;
    kit_instance.bench.next_seq = 1u;
    memset(bench_area, 0, sizeof bench_area);
    return true;
}

evtest_kit *publications_bench_kit(void) {
    return &kit_instance;
}

const publications_book *publications_bench_book(void) {
    return &bench_state.book;
}

void publications_bench_set_time(int64_t time_us) {
    current_time_us = time_us;
}

static uint8_t low_byte_of(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

void bench_post_id(uint8_t out_id[16], uint32_t number) {
    memset(out_id, 0, 16);
    out_id[0] = 0xAAu;
    out_id[12] = low_byte_of(number >> 24);
    out_id[13] = low_byte_of(number >> 16);
    out_id[14] = low_byte_of(number >> 8);
    out_id[15] = low_byte_of(number);
}

editorial_pub_due bench_make_due(uint32_t post_num, uint32_t revision, uint8_t channel, uint8_t mode) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    bench_post_id(due.post_id, post_num);
    due.due_utc = 1797000100;
    due.revision = revision;
    due.attempt = 0;
    due.channel = channel;
    due.mode = mode;
    rigor_require(publications_key(due.post_id, revision, channel, due.pub_id));
    return due;
}

bool bench_fold_event(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = current_time_us, .stored = true};
    return evtest_kit_fold(&kit_instance, &event) == EVTEST_OK;
}

bool bench_fold_due(const editorial_pub_due *event) {
    return bench_fold_event(EDITORIAL_PUB_DUE, event, sizeof *event);
}

bool bench_fold_in_flight(const editorial_pub_in_flight *event) {
    return bench_fold_event(EDITORIAL_PUB_IN_FLIGHT, event, sizeof *event);
}

bool bench_fold_live(const editorial_pub_live *event, const char *remote_id, const char *url) {
    uint32_t remote_len = event->remote_id_bytes;
    uint32_t url_len = event->url_bytes;
    if (remote_len + url_len > EDITORIAL_LIVE_TAIL_MAX) return false;
    memcpy(bench_payload, event, sizeof *event);
    if (remote_len > 0 && remote_id != NULL) memcpy(bench_payload + EDITORIAL_PUB_LIVE_BYTES, remote_id, remote_len);
    if (url_len > 0 && url != NULL) memcpy(bench_payload + EDITORIAL_PUB_LIVE_BYTES + remote_len, url, url_len);
    return bench_fold_event(EDITORIAL_PUB_LIVE, bench_payload, EDITORIAL_PUB_LIVE_BYTES + remote_len + url_len);
}

bool bench_fold_failed(const editorial_pub_failed *event, const char *error_text) {
    uint32_t len = event->error_bytes;
    if (len > EDITORIAL_ERROR_MAX) return false;
    memcpy(bench_payload, event, sizeof *event);
    if (len > 0 && error_text != NULL) memcpy(bench_payload + EDITORIAL_PUB_FAILED_BYTES, error_text, len);
    return bench_fold_event(EDITORIAL_PUB_FAILED, bench_payload, EDITORIAL_PUB_FAILED_BYTES + len);
}

bool bench_fold_unknown(const editorial_pub_unknown *event) {
    return bench_fold_event(EDITORIAL_PUB_UNKNOWN, event, sizeof *event);
}

bool bench_fold_wait(const editorial_pub_waits_person *event, const char *note_text) {
    uint32_t len = event->note_bytes;
    if (len > EDITORIAL_NOTE_MAX) return false;
    memcpy(bench_payload, event, sizeof *event);
    if (len > 0 && note_text != NULL) memcpy(bench_payload + EDITORIAL_PUB_WAITS_PERSON_BYTES, note_text, len);
    return bench_fold_event(EDITORIAL_PUB_WAITS_PERSON, bench_payload, EDITORIAL_PUB_WAITS_PERSON_BYTES + len);
}

bool publications_bench_preset(const publications_book *book) {
    return evtest_kit_preset(&kit_instance, "editorial.publications", book, sizeof *book) == EVTEST_OK;
}

static bool seed_flight(const editorial_pub_due *due) {
    editorial_pub_in_flight flight = {.call_seq = 1, .deadline_utc = 1797000200, .call = 1, .attempt = 1,
                                      .channel = due->channel, .actor = EDITORIAL_FLIGHT_ACTOR_SYSTEM};
    memcpy(flight.pub_id, due->pub_id, 16);
    return bench_fold_in_flight(&flight);
}

static bool seed_after_flight(const editorial_pub_due *due, uint8_t target_state, uint8_t retryable) {
    editorial_pub_failed failed = {.http_status = 500, .channel = due->channel, .outcome = 3,
                                   .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .retryable = retryable};
    editorial_pub_live live = {.live_utc = 1797000300, .channel = due->channel,
                               .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 0};
    editorial_pub_unknown unknown = {.call_seq = 1, .next_check_utc = 1797000400, .http_status = 504,
                                     .channel = due->channel, .reason = EDITORIAL_UNKNOWN_TIMEOUT};
    memcpy(failed.pub_id, due->pub_id, 16);
    memcpy(live.pub_id, due->pub_id, 16);
    memcpy(unknown.pub_id, due->pub_id, 16);
    if (target_state == EDITORIAL_PUB_LIVE_STATE) return bench_fold_live(&live, NULL, NULL);
    if (target_state == EDITORIAL_PUB_FAILED_STATE) return bench_fold_failed(&failed, NULL);
    return bench_fold_unknown(&unknown);
}

bool bench_seed_to_state(const editorial_pub_due *due, uint8_t target_state, uint8_t retryable) {
    editorial_pub_waits_person wait = {.call_seq = 1, .channel = due->channel, .reason = EDITORIAL_WAIT_MANUAL};
    if (!bench_fold_due(due)) return false;
    if (target_state == EDITORIAL_PUB_DUE_STATE) return true;
    if (target_state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        memcpy(wait.pub_id, due->pub_id, 16);
        return bench_fold_wait(&wait, NULL);
    }
    if (!seed_flight(due)) return false;
    if (target_state == EDITORIAL_PUB_IN_FLIGHT_STATE) return true;
    return seed_after_flight(due, target_state, retryable);
}
