#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

#include <stddef.h>
#include <string.h>

#include "rt/require.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

static const int64_t bench_time_us = (int64_t)1800000000 * 1000000;

static uint8_t bench_low_byte(uint32_t value) {
    uint8_t out = 0;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint16_t bench_u16(size_t value) {
    uint16_t out = 0;
    if (value <= UINT16_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static _Alignas(8) unsigned char bench_area[PUB_FOLLOW_BENCH_AREA];
static _Alignas(8) unsigned char bench_journal[PUB_FOLLOW_BENCH_JOURNAL];
static _Alignas(8) unsigned char bench_scratch[PUB_FOLLOW_BENCH_SCRATCH];
static publications_book bench_pubs_state;
static posts_state bench_posts_state;
static drafting_state bench_drafting_state;
static posting_content_state bench_content_state;
static pub_follow_state bench_follow_state;
static rules_state bench_rules_state;
static week_batch_state bench_week_batch_state;
static evtest_kit bench_kit;

static const ev_selector bench_stub_pubs_sel[] = {
    {.name = "editorial.publications", .bytes = sizeof(publications_book)}};
static const ev_selector bench_stub_posts_sel[] = {{.name = "editorial.posts", .bytes = sizeof(posts_state)}};
static const ev_selector bench_stub_drafting_sel[] = {{.name = "editorial.drafting", .bytes = sizeof(drafting_state)}};
static const ev_selector bench_stub_content_sel[] = {{.name = "posting.content", .bytes = sizeof(posting_content_state)}};
static const ev_selector bench_stub_rules_sel[] = {{.name = "editorial.rules", .bytes = sizeof(rules_state)}};
static const ev_selector bench_stub_week_sel[] = {{.name = "editorial.week_batch", .bytes = sizeof(week_batch_state)}};

static const ev_module bench_stub_pubs = {
    .name = "editorial.publications", .selectors = bench_stub_pubs_sel, .selector_count = 1,
    .state_bytes = sizeof(publications_book)};
static const ev_module bench_stub_posts = {
    .name = "editorial.posts", .selectors = bench_stub_posts_sel, .selector_count = 1,
    .state_bytes = sizeof(posts_state)};
static const ev_module bench_stub_drafting = {
    .name = "editorial.drafting", .selectors = bench_stub_drafting_sel, .selector_count = 1,
    .state_bytes = sizeof(drafting_state)};
static const ev_module bench_stub_content = {
    .name = "posting.content", .selectors = bench_stub_content_sel, .selector_count = 1,
    .state_bytes = sizeof(posting_content_state)};
static const ev_module bench_stub_rules = {
    .name = "editorial.rules", .selectors = bench_stub_rules_sel, .selector_count = 1,
    .state_bytes = sizeof(rules_state)};
static const ev_module bench_stub_week = {
    .name = "editorial.week_batch", .selectors = bench_stub_week_sel, .selector_count = 1,
    .state_bytes = sizeof(week_batch_state)};

static const ev_instance bench_instances[] = {
    {.module = &pub_follow_module, .state = &bench_follow_state, .state_bytes = sizeof bench_follow_state},
    {.module = &bench_stub_pubs, .state = &bench_pubs_state, .state_bytes = sizeof bench_pubs_state},
    {.module = &bench_stub_posts, .state = &bench_posts_state, .state_bytes = sizeof bench_posts_state},
    {.module = &bench_stub_drafting, .state = &bench_drafting_state, .state_bytes = sizeof bench_drafting_state},
    {.module = &bench_stub_rules, .state = &bench_rules_state, .state_bytes = sizeof bench_rules_state},
    {.module = &bench_stub_week, .state = &bench_week_batch_state, .state_bytes = sizeof bench_week_batch_state},
};

static const ev_instance bench_shared[] = {
    {.module = &bench_stub_content, .state = &bench_content_state, .state_bytes = sizeof bench_content_state},
};

static const ev_subsystem bench_subsystems[] = {
    {.name = "editorial", .catalog = &editorial_catalog, .instances = bench_instances, .instance_count = 6},
    {.name = "channels", .catalog = &channels_catalog, .instances = NULL, .instance_count = 0},
};

static const ev_kind_ref bench_inputs[] = {
    {EDITORIAL_PUB_ATTENTION_NEEDED, &editorial_pub_attention_needed_entry},
    {EDITORIAL_POST_STALE, &editorial_post_stale_entry},
    {EDITORIAL_POST_APPROVED, &editorial_post_approved_entry},
    {EDITORIAL_POST_WITHDRAWN, &editorial_post_withdrawn_entry},
    {EDITORIAL_PUB_LIVE, &editorial_pub_live_entry},
    {EDITORIAL_WEEK_BATCH_RELEASED, &editorial_week_batch_released_entry},
    {EDITORIAL_CLOCK_TICK, &clock_tick_entry},
    {CHANNELS_ENDED, &channels_ended_entry},
    {CHANNELS_GONE, &channels_gone_entry},
};

static const ev_system bench_system = {
    .name = "posting", .subsystems = bench_subsystems, .subsystem_count = 2,
    .shared = bench_shared, .shared_count = 1,
    .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0],
    .step_bytes = PUB_FOLLOW_BENCH_STEP,
};

static evtest_config bench_config(void) {
    return (evtest_config){.system_name = "posting", .subsystem = &bench_subsystems[0],
                           .module = "editorial.pub_follow", .area = bench_area,
                           .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                           .scratch_bytes = sizeof bench_scratch, .system_number = PUB_FOLLOW_BENCH_SYSTEM};
}

static evtest_kit_config bench_extra(void) {
    return (evtest_kit_config){.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = PUB_FOLLOW_BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
}

static void bench_clear_states(void) {
    pub_follow_init(&bench_follow_state);
    memset(&bench_pubs_state, 0, sizeof bench_pubs_state);
    memset(&bench_posts_state, 0, sizeof bench_posts_state);
    memset(&bench_drafting_state, 0, sizeof bench_drafting_state);
    memset(&bench_content_state, 0, sizeof bench_content_state);
    rules_state_init(&bench_rules_state);
    week_batch_init(&bench_week_batch_state);
}

bool pub_follow_bench_open(void) {
    evplan_args args;
    memset(&bench_kit, 0, sizeof bench_kit);
    memset(bench_area, 0, sizeof bench_area);
    bench_clear_states();
    bench_kit.bench.config = bench_config();
    bench_kit.bench.system = bench_system;
    bench_kit.bench.systems[0] = &bench_kit.bench.system;
    bench_kit.bench.application = (ev_application){
        .name = "pub_follow_bench", .systems = bench_kit.bench.systems, .system_count = 1};
    bench_kit.extra = bench_extra();
    args = (evplan_args){.application = &bench_kit.bench.application, .mode = EVWIRE_BENCH,
                         .tables = {.kinds = bench_kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS,
                                    .refs = bench_kit.bench.refs, .ref_cap = EVTEST_MAX_REFS,
                                    .instances = bench_kit.bench.instances, .instance_cap = EVTEST_MAX_INSTANCES}};
    if (evplan_build(&bench_kit.bench.plan, &args, NULL) != EVPLAN_OK) return false;
    bench_kit.bench.instance = 0u;
    bench_kit.bench.next_seq = 1u;
    return true;
}

evtest_rc pub_follow_bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us,
                          .stored = false};
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc pub_follow_bench_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_time_us,
                          .stored = true};
    return evtest_kit_fold(&bench_kit, &event);
}

uint32_t pub_follow_bench_outputs(void) {
    return evtest_output_count(&bench_kit.bench);
}

bool pub_follow_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&bench_kit.bench, index, head, payload);
}

publications_book *pub_follow_bench_pubs(void) { return &bench_pubs_state; }
posts_state *pub_follow_bench_posts(void) { return &bench_posts_state; }
drafting_state *pub_follow_bench_drafting(void) { return &bench_drafting_state; }
posting_content_state *pub_follow_bench_content(void) { return &bench_content_state; }
pub_follow_state *pub_follow_bench_follow(void) { return &bench_follow_state; }

void pub_follow_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = bench_low_byte(num >> 24);
    out[13] = bench_low_byte(num >> 16);
    out[14] = bench_low_byte(num >> 8);
    out[15] = bench_low_byte(num);
}

typedef struct bench_pub_values {
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
} bench_pub_values;

static uint32_t bench_content_post(const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    static posting_content_approval found;
    posting_content_state *content = pub_follow_bench_content();
    uint32_t slot = posting_book_find_post(content->posts, post_id);
    if (slot != UINT32_MAX) return slot;
    slot = 0;
    while (slot < POSTING_CONTENT_POSTS_CAP && content->posts[slot].used != 0) slot++;
    if (slot == POSTING_CONTENT_POSTS_CAP) return UINT32_MAX;
    memcpy(content->posts[slot].post_id, post_id, EDITORIAL_ID_BYTES);
    content->posts[slot].channel = channel;
    content->posts[slot].used = 1u;
    if (!posting_content_kit_rule(content, channel, content->posts[slot].lang)) return UINT32_MAX;
    if (!posting_content_approval_of(content, post_id, &found)) return UINT32_MAX;
    content->posts[slot].setup.route = found.route;
    return slot;
}

static const posting_route_ids *bench_channel_place(uint8_t channel) {
    posting_route_ids *ids = &pub_follow_bench_content()->places.channel_route_ids[channel - 1u];
    if (ids->present == 0) {
        *ids = (posting_route_ids){.present = 1u, .count = 1u, .channel = channel, .items = {{.kind = 1u, .len = 2u, .value = "10"}}};
    }
    return ids;
}

static void seed_place(const publications_record *record) {
    posting_content_state *content = pub_follow_bench_content();
    const posting_route_ids *ids = bench_channel_place(record->channel);
    uint32_t slot = 0;
    if (bench_content_post(record->post_id, record->channel) == UINT32_MAX) return;
    while (slot < POSTING_CONTENT_PUBS_CAP && content->pubs[slot].used != 0) slot++;
    if (slot == POSTING_CONTENT_PUBS_CAP) return;
    content->next_order += 1u;
    content->pubs[slot] = (posting_content_pub){.order = content->next_order, .revision = record->revision,
                                                .channel = record->channel, .state = record->state, .mode = record->mode, .used = 1u,
                                                .sent = {.known = POSTING_BOOK_SENT_PLACE, .place = *ids}};
    memcpy(content->pubs[slot].pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(content->pubs[slot].post_id, record->post_id, EDITORIAL_ID_BYTES);
}

static void seed_pub_values(const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES],
                            const char *remote, bench_pub_values values) {
    publications_book *book = pub_follow_bench_pubs();
    uint32_t slot = book->count;
    publications_record *record;
    size_t len = remote != NULL ? strlen(remote) : 0;
    if (slot >= PUBLICATIONS_CAP || len > EDITORIAL_REMOTE_ID_MAX) return;
    record = &book->records[slot];
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(record->post_id, post_id, EDITORIAL_ID_BYTES);
    record->revision = values.revision;
    record->channel = values.channel;
    record->state = values.state;
    record->mode = EDITORIAL_MODE_API;
    record->remote_id_bytes = bench_u16(len);
    if (len > 0) memcpy(book->remote_ids[slot], remote, len);
    book->count = slot + 1u;
    rigor_require(posting_pub_index_insert(book->index, pub_id, slot));
    seed_place(record);
}

void pub_follow_bench_move_place(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_state *content = pub_follow_bench_content();
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        posting_content_pub *pub = &content->pubs[slot];
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) pub->sent.place.items[0].value[0] = '9';
    }
}

void pub_follow_bench_seed_pub(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                               const uint8_t post_id[EDITORIAL_ID_BYTES], const char *remote) {
    seed_pub_values(pub_id, post_id, remote, (bench_pub_values){1u, 1u, EDITORIAL_PUB_LIVE_STATE});
}

void pub_follow_bench_seed_pub_channel(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                       const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                       const char *remote) {
    seed_pub_values(pub_id, post_id, remote, (bench_pub_values){1u, channel, EDITORIAL_PUB_LIVE_STATE});
}

void pub_follow_bench_seed_pub_rev(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision, const char *remote) {
    seed_pub_values(pub_id, post_id, remote, (bench_pub_values){revision, 1u, EDITORIAL_PUB_LIVE_STATE});
}

void pub_follow_bench_seed_pub_failed(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                      const uint8_t post_id[EDITORIAL_ID_BYTES], const char *remote) {
    seed_pub_values(pub_id, post_id, remote, (bench_pub_values){1u, 1u, EDITORIAL_PUB_FAILED_STATE});
}

void pub_follow_bench_seed_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t event_id[EDITORIAL_ID_BYTES],
                                uint32_t revision, uint8_t state) {
    posts_state *posts = pub_follow_bench_posts();
    uint32_t slot = posts->count;
    posts_entry *entry;
    if (slot >= POSTS_CAP) return;
    entry = &posts->entries[slot];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(entry->event_id, event_id, EDITORIAL_ID_BYTES);
    entry->revision = revision;
    entry->channel = 1u;
    entry->brand = 1u;
    entry->state = state;
    entry->lang[0] = 'e';
    entry->lang[1] = 'n';
    entry->text_bytes = 4u;
    memcpy(posts->texts[slot], "Body", 4u);
    posts->count = slot + 1u;
}

void pub_follow_bench_seed_draft(const uint8_t event_id[EDITORIAL_ID_BYTES], const char *description) {
    drafting_state *drafting = pub_follow_bench_drafting();
    drafting_event *event = &drafting->events[0];
    size_t len = description != NULL ? strlen(description) : 0;
    if (len > CALENDAR_DESCRIPTION_EN_MAX) len = CALENDAR_DESCRIPTION_EN_MAX;
    memset(event, 0, sizeof *event);
    memcpy(event->event_id, event_id, CALENDAR_ID_BYTES);
    memcpy(event->core.event_id, event_id, CALENDAR_ID_BYTES);
    event->core.start_utc = 1800007200;
    event->core.end_utc = 1800018000;
    event->core.brand = 1u;
    event->core.status = 1u;
    event->has_core = 1u;
    event->has_content = 1u;
    event->description_en_bytes = bench_u16(len);
    if (len > 0) memcpy(event->description_en, description, len);
    event->used = 1u;
    drafting->event_count = 1u;
}

void pub_follow_bench_set_channel(uint8_t channel, uint16_t flags) {
    posting_content_state *content = pub_follow_bench_content();
    posting_content_channel *slot;
    if (channel < 1u || channel > EDITORIAL_CHANNELS_MAX) return;
    slot = &content->channels[channel - 1u];
    memset(slot, 0, sizeof *slot);
    slot->has_desc = 1u;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.flags = flags;
    slot->desc.channel = channel;
}
