#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static posting_bench posting_follow_carousel_bench;
static unsigned char posting_follow_carousel_buf[4096];

static const char posting_follow_carousel_quota[] =
    "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const e2e_image_spec posting_follow_carousel_rows[3] = {
    {.variant = "poster", .url = "https://media.example.test/poster.jpg"},
    {.variant = "wide", .url = "https://media.example.test/wide.jpg"},
    {.variant = "square", .url = "https://media.example.test/square.jpg"}
};

static evstep_rc posting_follow_carousel_content(uint32_t num, const char *description) {
    calendar_event_content_set req;
    uint16_t bytes = 0;
    uint32_t total = 0;
    size_t len = strlen(description);
    memset(&req, 0, sizeof req);
    posting_bench_id(req.event_id, 0x20u, num);
    memcpy(&bytes, &len, sizeof bytes);
    req.description_en_bytes = bytes;
    memcpy(posting_follow_carousel_buf, &req, sizeof req);
    memcpy(posting_follow_carousel_buf + sizeof req, description, len);
    memcpy(&total, &(size_t){sizeof req + len}, sizeof total);
    return posting_bench_routed(&posting_follow_carousel_bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                posting_follow_carousel_buf, total);
}

static evstep_rc posting_follow_carousel_event(uint32_t num) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    posting_bench_id(event.event_id, 0x20u, num);
    event.start_utc = POSTING_BENCH_START_UTC + 7200;
    event.end_utc = POSTING_BENCH_START_UTC + 18000;
    event.brand = 1u;
    event.status = 1u;
    event.kind = 0u;
    return posting_bench_routed(&posting_follow_carousel_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event,
                                sizeof event);
}

static evstep_rc posting_follow_carousel_route(uint16_t route_id, uint8_t channel) {
    editorial_route_set req = {.route_id = route_id, .channel = channel, .brand = 1u, .kind_mask = 1u,
                               .enabled = 1u, .lang = {'e', 'n'}};
    return posting_bench_step(&posting_follow_carousel_bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

static evstep_rc posting_follow_carousel_approve(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    memcpy(req.post_id, post_id, EDITORIAL_ID_BYTES);
    req.revision = revision;
    req.person = 9u;
    req.actor = 2u;
    if (!posting_bench_approval_hash(&posting_follow_carousel_bench, post_id, req.content_hash)) {
        return EVSTEP_ARG;
    }
    return posting_bench_approve_ex(&posting_follow_carousel_bench, &req);
}

static evstep_rc posting_follow_carousel_schedule(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    editorial_schedule_wanted sched = {.due_utc = POSTING_BENCH_START_UTC + 50, .revision = revision,
                                       .channel = 5u, .actor = 1u};
    memcpy(sched.post_id, post_id, EDITORIAL_ID_BYTES);
    return posting_bench_step(&posting_follow_carousel_bench, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

static evstep_rc posting_follow_carousel_answer(const char *body, uint16_t status, uint8_t outcome) {
    e2e_answer_spec ans = {.status = status, .outcome = outcome, .exchanged = 1u, .body = body};
    return e2e_answer_latest_go(&posting_follow_carousel_bench, &ans);
}

static void posting_follow_carousel_open(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 5u, .mode = 1u, .outcome_class = 1u, .service = 5u,
                          .flags = 1u | 2u | 8u | 32u, .image_max = 4u};
    editorial_channel_set cset = {.channel = 5u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 4u};
    ev_started started = {.starts = 1u};
    CHECK(test, e2e_open(&posting_follow_carousel_bench));
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_carousel_bench, EV_KIND_STARTED, &started,
                                          sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_follow_carousel_bench, &chan), EVSTEP_DONE);
    memcpy(posting_follow_carousel_buf, &cset, sizeof cset);
    memcpy(posting_follow_carousel_buf + sizeof cset, "five", 4u);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_carousel_bench, EDITORIAL_CHANNEL_SET,
                                          posting_follow_carousel_buf,
                                          (uint32_t)sizeof cset + 4u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&posting_follow_carousel_bench, 5u, 7u, "17841400000000001"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&posting_follow_carousel_bench, "https://media.example.test/"),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&posting_follow_carousel_bench, 5u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_route(1u, 5u), EVSTEP_DONE);
}

static void posting_follow_carousel_carousel(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                             uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    static const char *const ids[5] = {"{\"id\":\"item_1\"}", "{\"id\":\"item_2\"}", "{\"id\":\"item_3\"}",
                                       "{\"id\":\"ctr_car\"}", "{\"id\":\"med_car\"}"};
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_carousel_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_answer(posting_follow_carousel_quota, 200u, 0u), EVSTEP_DONE);
    for (uint32_t index = 0; index < 5u; index++) {
        CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_carousel_bench, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, posting_follow_carousel_answer(ids[index], 200u, 0u), EVSTEP_DONE);
    }
    e2e_drain_editorial(&posting_follow_carousel_bench, 4u);
    CHECK(test, publications_key(post_id, 1u, 5u, pub_id));
    {
        const publications_record *rec = publications_by_id(posting_bench_pubs(&posting_follow_carousel_bench), pub_id);
        CHECK(test, rec != NULL);
        if (rec != NULL) CHECK_EQ_U64(test, rec->state, EDITORIAL_PUB_LIVE_STATE);
    }
}

static void posting_follow_carousel_publish_initial(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES],
                                                    uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, 1u);
    CHECK(test, drafting_post_id(event_id, 5u, (const char[2]){'e', 'n'}, post_id));
    CHECK_EQ_I64(test, e2e_seed_event_images(&posting_follow_carousel_bench, 1u, posting_follow_carousel_rows, 3u),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_content(1u, "First carousel body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_event(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_approve(post_id, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_carousel_schedule(post_id, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_carousel_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    posting_follow_carousel_carousel(test, post_id, pub_id);
}

static void posting_follow_carousel_edit(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                         uint8_t new_pub_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry;
    CHECK_EQ_I64(test, posting_follow_carousel_content(1u, "Second carousel body"), EVSTEP_DONE);
    entry = posts_find(posting_bench_posts(&posting_follow_carousel_bench), post_id);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, entry->revision, 2u);
    CHECK_EQ_I64(test, posting_follow_carousel_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_carousel_bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&posting_follow_carousel_bench, 4u);
    CHECK(test, publications_key(post_id, 2u, 5u, new_pub_id));
}

static const pub_follow_state *posting_follow_carousel_state(void) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&posting_follow_carousel_bench.plan, 0, "editorial.pub_follow");
    return evplan_state(&posting_follow_carousel_bench.plan, 0, sel, &bytes);
}

static uint32_t posting_follow_carousel_alerts(uint8_t reason) {
    const posting_alerts_state *alerts = posting_bench_alerts(&posting_follow_carousel_bench);
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active != 0 && record->kind == POSTING_ALERT_PUB_ATTENTION && record->reason == reason) {
            found += 1u;
        }
    }
    return found;
}

static void t_carousel_edit_keeps_carousel_and_reports_refusal(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t new_pub_id[EDITORIAL_ID_BYTES];
    const pub_follow_action *action;
    const pub_follow_mark *mark;
    const publications_record *old_live;
    posting_follow_carousel_open(test);
    posting_follow_carousel_publish_initial(test, post_id, pub_id);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_carousel_bench, CHANNELS_OUTCALL_REQUEST), 6u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_carousel_bench, CHANNELS_CAROUSEL_ITEM_READY), 3u);
    posting_follow_carousel_edit(test, post_id, new_pub_id);
    action = pub_follow_action_for(posting_follow_carousel_state(), new_pub_id, 5u);
    mark = pub_follow_mark_for(posting_follow_carousel_state(), pub_id, 5u);
    old_live = publications_by_id(posting_bench_pubs(&posting_follow_carousel_bench), pub_id);
    CHECK(test, action != NULL && action->status == PUB_FOLLOW_STATUS_FAILED);
    CHECK(test, action != NULL && action->operation == CHANNELS_OP_EDIT);
    CHECK(test, mark == NULL);
    CHECK(test, old_live != NULL && old_live->state == EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_carousel_bench, CHANNELS_OUTCALL_REQUEST), 6u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_carousel_bench, CHANNELS_CAROUSEL_ITEM_READY), 3u);
    CHECK_EQ_U64(test, posting_follow_carousel_alerts(POSTING_ALERT_REASON_CHANGE_REFUSED), 1u);
}

CTEST_SUITE("posting_follow_carousel",
            {"carousel_edit_keeps_carousel_and_reports_refusal",
             t_carousel_edit_keeps_carousel_and_reports_refusal})
