#include <stdio.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { QUICK_SOON = POSTING_BENCH_START_UTC + 50, QUICK_HOUR_S = 3600, QUICK_STEP_S = 60, QUICK_SERVICES = 3, QUICK_MORE_BYTES = 200,
       QUICK_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct quick_service {
    const char *online;
    const char *changed;
    const char *deleted;
    const char *refused;
    const char *other;
    uint8_t channel;
    uint8_t reserved[7];
} quick_service;

typedef void (*quick_way)(ctest_t *test);

static const quick_service quick_services[QUICK_SERVICES] = {
    {"{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}",
     "{\"ok\":true,\"result\":{\"message_id\":77,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}", "{\"ok\":true,\"result\":true}",
     "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be edited\"}", "42", 1, {0}},
    {"{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}",
     "{\"name\":\"accounts/100001/locations/200002/localPosts/live77\",\"state\":\"LIVE\"}", "{}",
     "{\"error\":{\"code\":400,\"message\":\"Invalid argument\",\"status\":\"INVALID_ARGUMENT\"}}", "live42", 3, {0}},
    {"{\"id\":\"101\",\"post_id\":\"100000000001_77\"}", "{\"success\":true}", "{\"success\":true}",
     "{\"error\":{\"message\":\"Invalid parameter\",\"type\":\"OAuthException\",\"code\":100}}", "100000000001_42", 4, {0}},
};
static const quick_service *quick;

static uint32_t quick_started(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        channels_started started;
        if (rec.head.kind == CHANNELS_STARTED && rec.head.len == sizeof started) {
            memcpy(&started, rec.payload, sizeof started);
            if (started.operation == operation) count += 1u;
        }
        offset += rec.size;
    }
    return count;
}

static uint32_t quick_words(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(approval_kit_reply(), words); place != NULL; place = strstr(place + 1, words)) count += 1u;
    return count;
}

static uint32_t quick_live(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    return quick_words(" state=live") - quick_words(" superseded=1");
}

static uint32_t quick_alerts(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return quick_words("alert kind=");
}

static void quick_go(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, QUICK_STEP_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
}

static void quick_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) quick_go(test);
}

static bool quick_event_is_open(void) {
    ports_wall_time_t wall = {0};
    const int64_t end_utc = (int64_t)APPROVAL_KIT_START + 2 * QUICK_HOUR_S;
    return simclock_wall_now(&approval_kit_bench()->clock, &wall) == PORTS_WALL_OK && wall.sec < end_utc;
}

static void quick_answer(ctest_t *test, const char *body) {
    approval_kit_answer(test, body);
    quick_wait(test);
}

static void quick_refuse(ctest_t *test) {
    const e2e_answer_spec refused = {.status = 400u, .exchanged = 1u, .body = quick->refused};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refused), EVSTEP_DONE);
    quick_wait(test);
}

static void quick_lose(ctest_t *test) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3u);
}

static void quick_goes_live(ctest_t *test) {
    approval_kit_open(test, quick->channel, QUICK_CAN_BOTH);
    approval_kit_schedule(test, quick->channel, QUICK_SOON);
    approval_kit_run_to_call(test);
    quick_answer(test, quick->online);
    CHECK_EQ_U64(test, quick_live(test), 1u);
}

static void quick_correct(ctest_t *test, const char *text) {
    char more[QUICK_MORE_BYTES];
    (void)snprintf(more, sizeof more, ",\"text\":\"%s\"", text);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, approval_kit_approve(test));
}

static bool quick_says_online(ctest_t *test, uint32_t revision, const char *more) {
    char arguments[QUICK_MORE_BYTES];
    char digits[2 * EDITORIAL_ID_BYTES + 1];
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    CHECK(test, publications_key(approval_kit_post()->post_id, revision, quick->channel, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(digits + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(arguments, sizeof arguments, "{\"pub_id\":\"%s\",\"outcome\":\"online\"%s}", digits, more);
    const bool is_done = approval_kit_tool(test, POSTING_TOOL_RESOLVE, arguments);
    quick_wait(test);
    return is_done;
}

static void quick_ends_with_one(ctest_t *test, uint32_t edits) {
    CHECK_EQ_U64(test, quick_started(CHANNELS_OP_EDIT), edits);
    CHECK_EQ_U64(test, quick_live(test), 1u);
    CHECK_EQ_U64(test, quick_alerts(test), 0u);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    quick_wait(test);
    quick_answer(test, quick->deleted);
    CHECK_EQ_U64(test, quick_started(CHANNELS_OP_DELETE), 1u);
    CHECK_EQ_U64(test, quick_started(CHANNELS_OP_SEND), 1u);
    CHECK_EQ_U64(test, quick_live(test), 0u);
    CHECK_EQ_U64(test, quick_alerts(test), 0u);
}

static void quick_each(ctest_t *test, quick_way way) {
    for (uint32_t index = 0; index < QUICK_SERVICES; index++) {
        quick = &quick_services[index];
        quick_goes_live(test);
        way(test);
        CHECK(test, quick_event_is_open());
    }
}

static void quick_two(ctest_t *test) {
    quick_correct(test, "Second");
    quick_go(test);
    quick_correct(test, "Third");
}

static void quick_way_two(ctest_t *test) {
    quick_two(test);
    quick_answer(test, quick->changed);
    quick_answer(test, quick->changed);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Third"));
    quick_ends_with_one(test, 2u);
}

static void quick_way_event(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + QUICK_HOUR_S, 1);
    quick_correct(test, "Second");
    quick_go(test);
    approval_kit_event(test, APPROVAL_KIT_START + 2 * QUICK_HOUR_S, 1);
    quick_correct(test, "Third");
    quick_answer(test, quick->changed);
    quick_answer(test, quick->changed);
    quick_ends_with_one(test, 2u);
}

static void quick_way_restart(ctest_t *test) {
    quick_two(test);
    quick_answer(test, quick->changed);
    quick_answer(test, quick->changed);
    approval_kit_restart(test);
    quick_ends_with_one(test, 2u);
}

static void quick_way_three(ctest_t *test) {
    quick_two(test);
    quick_correct(test, "Fourth");
    for (uint32_t round = 0; round < 3u; round++) quick_answer(test, quick->changed);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Fourth"));
    quick_ends_with_one(test, 3u);
}

static void quick_way_second_refused(ctest_t *test) {
    quick_two(test);
    quick_answer(test, quick->changed);
    quick_refuse(test);
    CHECK_EQ_U64(test, quick_live(test), 1u);
    CHECK_EQ_U64(test, quick_alerts(test), 1u);
    CHECK(test, approval_kit_says("the channel refused to change it"));
    quick_correct(test, "Fourth");
    quick_wait(test);
    quick_answer(test, quick->changed);
    quick_ends_with_one(test, 3u);
}

static void quick_way_first_refused(ctest_t *test) {
    quick_two(test);
    quick_refuse(test);
    quick_answer(test, quick->changed);
    quick_ends_with_one(test, 2u);
}

static void quick_expect(ctest_t *test, uint32_t live, uint32_t alerts) {
    CHECK_EQ_U64(test, quick_live(test), live);
    CHECK_EQ_U64(test, quick_alerts(test), alerts);
}

static void quick_way_first_lost(ctest_t *test) {
    quick_two(test);
    quick_lose(test);
    quick_wait(test);
    quick_expect(test, 1u, 1u);
    CHECK(test, approval_kit_says("the channel's answer was lost"));
    quick_answer(test, quick->changed);
    quick_expect(test, 1u, 1u);
    CHECK(test, quick_says_online(test, 2u, ""));
    quick_ends_with_one(test, 2u);
}

static void quick_way_both_lost(ctest_t *test) {
    quick_two(test);
    quick_lose(test);
    quick_wait(test);
    quick_lose(test);
    CHECK(test, quick_says_online(test, 2u, ""));
    quick_expect(test, 1u, 1u);
    CHECK(test, approval_kit_says("the channel's answer was lost"));
    CHECK(test, quick_says_online(test, 3u, ""));
    quick_ends_with_one(test, 2u);
}

static void quick_way_other_number(ctest_t *test) {
    char more[QUICK_MORE_BYTES];
    quick_two(test);
    quick_lose(test);
    quick_wait(test);
    quick_answer(test, quick->changed);
    (void)snprintf(more, sizeof more, ",\"message\":\"%s\"", quick->other);
    CHECK(test, !quick_says_online(test, 2u, more));
    CHECK(test, approval_kit_says("a changed message keeps its number"));
}

static void quick_blocked_week(ctest_t *test) {
    static const editorial_rule_week_batch rule = {.channel = 1u, .enabled = 1u};
    struct quick_draft {
        editorial_draft_wanted event;
        char text[8];
    } draft = {.event = {.event_start_utc = APPROVAL_KIT_START, .revision = 1u, .editor = 9u, .text_bytes = sizeof draft.text, .channel = 1u, .brand = 1u,
                         .lang = {'e', 'n'}, .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON}, .text = "Blocking"};
    posting_bench_id(draft.event.post_id, 0x10u, 7u);
    posting_bench_id(draft.event.event_id, 0x20u, 7u);
    posting_approval_mark_no_event(draft.event.event_id);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, &draft, (uint32_t)(sizeof draft.event + sizeof draft.text)),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void t_quick_a_correction_held_for_the_week_says_so(ctest_t *test) {
    quick = &quick_services[0];
    quick_goes_live(test);
    quick_blocked_week(test);
    quick_correct(test, "Second");
    CHECK(test, approval_kit_says("held for the week's batch: "));
    CHECK(test, approval_kit_says("goes out at the latest on"));
    quick_wait(test);
    CHECK_EQ_U64(test, quick_started(CHANNELS_OP_EDIT), 0u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("state=held action=approve reason=held for the week's batch"));
}

static void t_quick_two_corrections_leave_one_live(ctest_t *test) { quick_each(test, quick_way_two); }
static void t_quick_the_event_moves_twice(ctest_t *test) { quick_each(test, quick_way_event); }
static void t_quick_a_restart_between_them(ctest_t *test) { quick_each(test, quick_way_restart); }
static void t_quick_three_corrections_leave_one_live(ctest_t *test) { quick_each(test, quick_way_three); }
static void t_quick_the_second_is_refused(ctest_t *test) { quick_each(test, quick_way_second_refused); }
static void t_quick_the_first_is_refused(ctest_t *test) { quick_each(test, quick_way_first_refused); }
static void t_quick_the_first_answer_is_lost(ctest_t *test) { quick_each(test, quick_way_first_lost); }
static void t_quick_both_answers_are_lost(ctest_t *test) { quick_each(test, quick_way_both_lost); }
static void t_quick_another_number_is_typed(ctest_t *test) { quick_each(test, quick_way_other_number); }

CTEST_SUITE("posting_quick_corrections",
            {"two_corrections_leave_one_live", t_quick_two_corrections_leave_one_live},
            {"the_event_moves_twice", t_quick_the_event_moves_twice},
            {"a_restart_between_them", t_quick_a_restart_between_them},
            {"three_corrections_leave_one_live", t_quick_three_corrections_leave_one_live},
            {"the_second_is_refused", t_quick_the_second_is_refused},
            {"the_first_is_refused", t_quick_the_first_is_refused},
            {"the_first_answer_is_lost", t_quick_the_first_answer_is_lost},
            {"both_answers_are_lost", t_quick_both_answers_are_lost},
            {"a_correction_held_for_the_week_says_so", t_quick_a_correction_held_for_the_week_says_so},
            {"another_number_is_typed", t_quick_another_number_is_typed})
