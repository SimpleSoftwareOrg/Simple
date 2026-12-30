#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { LOOK_GOOGLE = 3, LOOK_FEED = 4, LOOK_PHOTO = 5, LOOK_SERVICES = 3, LOOK_SOON = POSTING_BENCH_START_UTC + 50, LOOK_WAIT_S = 900,
       LOOK_ROUNDS = 12, LOOK_FINE = 200, LOOK_NOT_FOUND = 404, LOOK_DOWN = 503, LOOK_LATER_S = 3600,
       LOOK_TWO_STEPS = EDITORIAL_CHAN_TWO_STEP | EDITORIAL_CHAN_HAS_ALBUM,
       LOOK_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct look_service {
    const char *online;
    const char *elsewhere;
    const char *nothing;
    const char *fits;
    uint16_t nothing_status;
    uint8_t channel;
    uint8_t reserved[5];
} look_service;

static const char LOOK_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char LOOK_CONTAINER[] = "{\"id\":\"container1\"}";
static const char LOOK_NO_LIST[] = "{\"data\":[]}";
static const look_service LOOK_ROWS[LOOK_SERVICES] = {
    {.channel = LOOK_GOOGLE, .nothing = "{\"localPosts\":[]}", .nothing_status = LOOK_NOT_FOUND,
     .online = "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}",
     .elsewhere = "{\"name\":\"accounts/100001/locations/200003/localPosts/live99\",\"state\":\"LIVE\"}",
     .fits = "{\"localPosts\":[{\"name\":\"accounts/100001/locations/200002/localPosts/fits42\",\"state\":\"LIVE\","
             "\"createTime\":\"2027-01-15T09:30:00Z\",\"event\":{\"title\":\"Winter Show\",\"schedule\":{"
             "\"startDate\":{\"year\":2027,\"month\":1,\"day\":15},\"startTime\":{\"hours\":12}}}}]}"},
    {.channel = LOOK_FEED, .nothing = LOOK_NO_LIST, .nothing_status = LOOK_FINE,
     .online = "{\"id\":\"9001\",\"post_id\":\"100000000001_9002\"}",
     .elsewhere = "{\"id\":\"9001\",\"post_id\":\"100000000009_9002\"}",
     .fits = "{\"data\":[{\"id\":\"100000000001_42\",\"message\":\"Come and dance\",\"created_time\":\"2027-01-15T09:30:00+0000\"}]}"},
    {.channel = LOOK_PHOTO, .nothing = LOOK_NO_LIST, .nothing_status = LOOK_FINE, .online = "{\"id\":\"media99\"}",
     .fits = "{\"data\":[{\"id\":\"media42\",\"caption\":\"Come and dance\",\"timestamp\":\"2027-01-15T09:30:00+0000\"}]}"}
};

static const publications_record *look_record(uint32_t index) {
    return publications_at(posting_bench_pubs(approval_kit_bench()), index);
}

static void look_answer(ctest_t *test, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void look_to_the_send(ctest_t *test, const look_service *row) {
    approval_kit_open(test, row->channel, row->channel == LOOK_PHOTO ? LOOK_TWO_STEPS : LOOK_CAN_BOTH);
    approval_kit_schedule(test, row->channel, LOOK_SOON);
    approval_kit_run_to_call(test);
    if (row->channel != LOOK_PHOTO) return;
    if (e2e_area_has_request_text(approval_kit_bench(), "content_publishing_limit")) {
        look_answer(test, LOOK_FINE, LOOK_QUOTA);
        approval_kit_run_to_call(test);
    }
    look_answer(test, LOOK_FINE, LOOK_CONTAINER);
}

static void look_sent(ctest_t *test, const look_service *row, uint16_t status, const char *body) {
    look_to_the_send(test, row);
    if (row->channel == LOOK_PHOTO) approval_kit_run_to_call(test);
    look_answer(test, status, body);
}

static uint32_t look_rounds(ctest_t *test, uint16_t status, const char *body) {
    uint32_t looks = 0;
    for (uint32_t round = 0; round < LOOK_ROUNDS; round++) {
        uint32_t calls = approval_kit_calls();
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), LOOK_WAIT_S), EVSTEP_DONE);
        if (approval_kit_calls() == calls) continue;
        look_answer(test, status, body);
        looks += 1u;
    }
    return looks;
}

static uint32_t look_verdicts(uint8_t verdict) {
    const posting_bench *bench = approval_kit_bench();
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record record;
    channels_check_result result;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &record)) {
        offset += record.size;
        if (record.head.kind != CHANNELS_CHECK_RESULT) continue;
        memcpy(&result, record.payload, sizeof result);
        if (result.verdict == verdict) found += 1u;
    }
    return found;
}

static void look_change_the_event(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + LOOK_LATER_S, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_approve(test));
}

static uint64_t look_number_bytes(uint32_t index) {
    return publications_remote_id(posting_bench_pubs(approval_kit_bench()), look_record(index)).len;
}

static void t_moved_look_a_lost_send_is_never_said_to_be_missing(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        look_sent(test, row, LOOK_DOWN, "{}");
        CHECK(test, look_rounds(test, LOOK_FINE, row->nothing) > 0u);
        CHECK(test, look_verdicts(CHANNELS_CHECK_ABSENT) > 1u);
        look_sent(test, row, LOOK_DOWN, "{}");
        approval_kit_move_place(test);
        CHECK(test, look_rounds(test, LOOK_FINE, row->nothing) > 0u);
        CHECK_EQ_U64(test, look_verdicts(CHANNELS_CHECK_ABSENT), 0);
        CHECK(test, publications_unclear(look_record(0)));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" kind=pub_wait "));
    }
}

static void t_moved_look_a_post_of_the_new_place_is_not_taken_for_ours(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        look_sent(test, row, LOOK_DOWN, "{}");
        CHECK(test, look_rounds(test, LOOK_FINE, row->fits) > 0u);
        CHECK(test, look_number_bytes(0) > 0u);
        look_sent(test, row, LOOK_DOWN, "{}");
        approval_kit_move_place(test);
        CHECK(test, look_rounds(test, LOOK_FINE, row->fits) > 0u);
        CHECK(test, publications_unclear(look_record(0)));
        CHECK_EQ_U64(test, look_number_bytes(0), 0);
    }
}

static void t_moved_look_a_live_post_is_not_gone_because_the_new_place_lacks_it(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        look_sent(test, row, LOOK_FINE, row->online);
        CHECK(test, look_rounds(test, row->nothing_status, row->nothing) > 1u);
        CHECK_EQ_U64(test, approval_kit_count(CHANNELS_GONE), 1);
        look_sent(test, row, LOOK_FINE, row->online);
        approval_kit_move_place(test);
        CHECK(test, look_rounds(test, row->nothing_status, row->nothing) > 1u);
        CHECK_EQ_U64(test, approval_kit_count(CHANNELS_GONE), 0);
    }
}

static void t_moved_look_an_approval_for_the_new_place_does_not_make_the_old_post_gone(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        look_sent(test, row, LOOK_FINE, row->online);
        approval_kit_move_place(test);
        look_change_the_event(test);
        CHECK(test, look_rounds(test, row->nothing_status, row->nothing) > 1u);
        CHECK_EQ_U64(test, approval_kit_count(CHANNELS_GONE), 0);
    }
}

static void look_waiting_call_stays(ctest_t *test) {
    approval_kit_move_place(test);
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
}

static void t_moved_look_a_waiting_change_or_deletion_does_not_go_to_the_new_place(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        if (row->channel == LOOK_PHOTO) continue;
        look_sent(test, row, LOOK_FINE, row->online);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        look_waiting_call_stays(test);
        look_sent(test, row, LOOK_FINE, row->online);
        look_change_the_event(test);
        look_waiting_call_stays(test);
    }
}

static void t_moved_look_a_send_answered_from_another_place_is_unclear(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        if (row->elsewhere == NULL) continue;
        look_sent(test, row, LOOK_FINE, row->elsewhere);
        CHECK(test, publications_unclear(look_record(0)));
        CHECK_EQ_U64(test, look_number_bytes(0), 0);
        CHECK_EQ_U64(test, approval_kit_calls(), 1);
    }
}

static void look_move_away(ctest_t *test, uint8_t channel) {
    approval_kit_move_place(test);
    if (channel != LOOK_GOOGLE) return;
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), LOOK_GOOGLE, EDITORIAL_ROUTE_ID_LOCATION, "200003"), EVSTEP_DONE);
}

static void t_moved_look_a_send_under_way_when_the_place_moves_is_still_ours(ctest_t *test) {
    for (uint32_t index = 0; index < LOOK_SERVICES; index++) {
        const look_service *row = &LOOK_ROWS[index];
        look_to_the_send(test, row);
        if (row->channel == LOOK_PHOTO) approval_kit_run_to_call(test);
        look_move_away(test, row->channel);
        look_answer(test, LOOK_FINE, row->online);
        CHECK_EQ_U64(test, look_record(0)->state, EDITORIAL_PUB_LIVE_STATE);
        CHECK(test, look_number_bytes(0) > 0u);
    }
}

static void t_moved_look_a_change_answered_for_another_post_keeps_the_number(ctest_t *test) {
    static const char other[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/other7\",\"state\":\"LIVE\"}";
    look_sent(test, &LOOK_ROWS[0], LOOK_FINE, LOOK_ROWS[0].online);
    look_change_the_event(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    look_answer(test, LOOK_FINE, other);
    CHECK(test, publications_unclear(look_record(1)));
    CHECK_EQ_U64(test, look_number_bytes(1), 0);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(approval_kit_bench()), look_record(0)),
                            core_str_from_cstr("live99")));
}

static void t_moved_look_a_container_is_not_published_at_the_new_account(ctest_t *test) {
    look_to_the_send(test, &LOOK_ROWS[2]);
    approval_kit_move_place(test);
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "media_publish"));
}

CTEST_SUITE("posting_moved_look",
            {"a_lost_send_is_never_said_to_be_missing", t_moved_look_a_lost_send_is_never_said_to_be_missing},
            {"a_post_of_the_new_place_is_not_taken_for_ours", t_moved_look_a_post_of_the_new_place_is_not_taken_for_ours},
            {"a_live_post_is_not_gone_because_the_new_place_lacks_it",
             t_moved_look_a_live_post_is_not_gone_because_the_new_place_lacks_it},
            {"an_approval_for_the_new_place_does_not_make_the_old_post_gone",
             t_moved_look_an_approval_for_the_new_place_does_not_make_the_old_post_gone},
            {"a_waiting_change_or_deletion_does_not_go_to_the_new_place",
             t_moved_look_a_waiting_change_or_deletion_does_not_go_to_the_new_place},
            {"a_send_answered_from_another_place_is_unclear", t_moved_look_a_send_answered_from_another_place_is_unclear},
            {"a_send_under_way_when_the_place_moves_is_still_ours", t_moved_look_a_send_under_way_when_the_place_moves_is_still_ours},
            {"a_change_answered_for_another_post_keeps_the_number", t_moved_look_a_change_answered_for_another_post_keeps_the_number},
            {"a_container_is_not_published_at_the_new_account", t_moved_look_a_container_is_not_published_at_the_new_account})
