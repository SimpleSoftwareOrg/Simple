#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

typedef struct late_row {
    uint32_t post_revision;
    uint8_t post_state;
    uint8_t post_reason;
    uint8_t post_actor;
    uint8_t pub_mode;
    uint8_t alert_reason;
} late_row;

static const late_row late_rows[] = {
    {1u, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_PERSON, EDITORIAL_ORIGIN_PERSON,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_PERSON},
    {1u, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_EVENT_CANCELLED, EDITORIAL_ORIGIN_SYSTEM,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_CANCELLED},
    {1u, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_ORIGIN_SYSTEM,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_REMOVED},
    {1u, EDITORIAL_POST_STALE_STATE, EDITORIAL_STALE_EVENT_CHANGED, EDITORIAL_ORIGIN_SYSTEM,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_CHANGED},
    {1u, EDITORIAL_POST_STALE_STATE, EDITORIAL_STALE_EVENT_CANCELLED, EDITORIAL_ORIGIN_SYSTEM,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_CANCELLED},
    {1u, EDITORIAL_POST_STALE_STATE, EDITORIAL_STALE_EVENT_REMOVED, EDITORIAL_ORIGIN_SYSTEM,
     EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_REMOVED},
    {2u, EDITORIAL_POST_DRAFT, 0u, EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_MODE_DESK, EDITORIAL_FOLLOW_ALERT_CHANGED},
    {1u, EDITORIAL_POST_SCHEDULED_STATE, 0u, EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_MODE_DESK, 0u},
    {1u, EDITORIAL_POST_APPROVED_STATE, 0u, EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_MODE_DESK, 0u},
    {1u, EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_WITHDRAW_PERSON, EDITORIAL_ORIGIN_PERSON,
     EDITORIAL_MODE_API, EDITORIAL_FOLLOW_ALERT_PERSON},
    {1u, EDITORIAL_POST_STALE_STATE, EDITORIAL_STALE_EVENT_CHANGED, EDITORIAL_ORIGIN_SYSTEM, EDITORIAL_MODE_API, 0u},
};

enum { LATE_ROW_SCHEDULED = 7 };

static uint32_t late_find_alert(editorial_pub_follow_alert *dest) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != EDITORIAL_PUB_FOLLOW_ALERT) continue;
        if (head.len == sizeof *dest) memcpy(dest, payload, sizeof *dest);
        found += 1u;
    }
    return found;
}

static evtest_rc late_goes_live(void) {
    editorial_pub_live live = {.live_utc = 1800000000, .channel = 7u, .actor = EDITORIAL_PUB_ACTOR_WORKER,
                               .confirmed = 1u};
    pub_follow_bench_id(live.pub_id, 0x30u, 1u);
    return pub_follow_bench_step(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static void late_seed(ctest_t *test, const late_row *row) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posts_entry *entry = &pub_follow_bench_posts()->entries[0];
    CHECK(test, pub_follow_bench_open());
    pub_follow_bench_id(pub_id, 0x30u, 1u);
    pub_follow_bench_id(post_id, 0x10u, 1u);
    pub_follow_bench_id(event_id, 0x20u, 1u);
    pub_follow_bench_seed_pub_channel(pub_id, post_id, 7u, NULL);
    pub_follow_bench_pubs()->records[0].mode = row->pub_mode;
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    pub_follow_bench_seed_post(post_id, event_id, row->post_revision, row->post_state);
    entry->channel = 7u;
    entry->reason = row->post_reason;
    entry->actor = row->post_actor;
}

static void late_check_alert(ctest_t *test, const editorial_pub_follow_alert *alert, uint8_t reason) {
    uint8_t expected[EDITORIAL_ID_BYTES];
    CHECK_EQ_U64(test, alert->reason, reason);
    CHECK_EQ_U64(test, alert->channel, 7u);
    CHECK_EQ_U64(test, alert->revision, 1u);
    pub_follow_bench_id(expected, 0x30u, 1u);
    CHECK_EQ_MEM(test, alert->pub_id, EDITORIAL_ID_BYTES, expected, EDITORIAL_ID_BYTES);
    pub_follow_bench_id(expected, 0x10u, 1u);
    CHECK_EQ_MEM(test, alert->post_id, EDITORIAL_ID_BYTES, expected, EDITORIAL_ID_BYTES);
    pub_follow_bench_id(expected, 0x20u, 1u);
    CHECK_EQ_MEM(test, alert->event_id, EDITORIAL_ID_BYTES, expected, EDITORIAL_ID_BYTES);
}

static void t_late_desk_post_online_tells_a_person(ctest_t *test) {
    for (size_t index = 0; index < sizeof late_rows / sizeof late_rows[0]; index++) {
        editorial_pub_follow_alert alert = {0};
        uint32_t expected = late_rows[index].alert_reason == 0u ? 0u : 1u;
        late_seed(test, &late_rows[index]);
        CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
        CHECK_EQ_U64(test, late_find_alert(&alert), expected);
        if (expected != 0u) late_check_alert(test, &alert, late_rows[index].alert_reason);
    }
}

static void t_late_desk_post_tells_only_once(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    late_seed(test, &late_rows[0]);
    CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
    CHECK_EQ_U64(test, late_find_alert(&alert), 1u);
    CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
    CHECK_EQ_U64(test, late_find_alert(&alert), 0u);
}

static void late_hold_event(uint8_t status, int64_t start_utc) {
    posting_content_state *content = pub_follow_bench_content();
    content->posts[0] = (posting_content_post){.revision = 1u, .channel = 7u, .used = 1u, .event_start_utc = 1800007200,
                                               .state = EDITORIAL_POST_SCHEDULED_STATE};
    pub_follow_bench_id(content->posts[0].post_id, 0x10u, 1u);
    pub_follow_bench_id(content->posts[0].event_id, 0x20u, 1u);
    content->events[0] = (posting_content_event){.used = 1u, .has_core = 1u, .status = status, .start_utc = start_utc};
    pub_follow_bench_id(content->events[0].event_id, 0x20u, 1u);
}

static bool late_remove_event(void) {
    posting_content_state *content = pub_follow_bench_content();
    posting_event_fact removal = {.event_id = content->posts[0].event_id, .source_seq = 9u, .kind = POSTING_EVENT_REMOVED};
    content->events[0].used = 0u;
    return posting_event_times_take(&content->times, &removal);
}

static void late_check_event(ctest_t *test, uint8_t reason) {
    editorial_pub_follow_alert alert = {0};
    CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
    CHECK_EQ_U64(test, late_find_alert(&alert), reason == 0u ? 0u : 1u);
    CHECK_EQ_U64(test, alert.reason, reason);
}

static void t_late_event_changed_before_the_post_is_marked(ctest_t *test) {
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_PUBLISHED, 1800010800);
    late_check_event(test, EDITORIAL_FOLLOW_ALERT_CHANGED);
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_CANCELLED, 1800007200);
    late_check_event(test, EDITORIAL_FOLLOW_ALERT_CANCELLED);
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_PUBLISHED, 1800007200);
    CHECK(test, late_remove_event());
    late_check_event(test, EDITORIAL_FOLLOW_ALERT_REMOVED);
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_PUBLISHED, 1800007200);
    pub_follow_bench_content()->events[0].used = 0u;
    late_check_event(test, 0u);
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_COMPLETED, 1800007200);
    late_check_event(test, 0u);
    late_seed(test, &late_rows[LATE_ROW_SCHEDULED]);
    late_hold_event(POSTING_CONTENT_STATUS_PUBLISHED, 1800007200);
    late_check_event(test, 0u);
}

static void t_late_unknown_records_say_nothing(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    late_seed(test, &late_rows[0]);
    memset(pub_follow_bench_posts(), 0, sizeof *pub_follow_bench_posts());
    CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
    CHECK_EQ_U64(test, late_find_alert(&alert), 0u);
    CHECK(test, pub_follow_bench_open());
    CHECK_EQ_I64(test, late_goes_live(), EVTEST_OK);
    CHECK_EQ_U64(test, late_find_alert(&alert), 0u);
}

CTEST_SUITE("pub_follow_late",
            {"desk_post_online_tells_a_person", t_late_desk_post_online_tells_a_person},
            {"desk_post_tells_only_once", t_late_desk_post_tells_only_once},
            {"event_changed_before_the_post_is_marked", t_late_event_changed_before_the_post_is_marked},
            {"unknown_records_say_nothing", t_late_unknown_records_say_nothing})
