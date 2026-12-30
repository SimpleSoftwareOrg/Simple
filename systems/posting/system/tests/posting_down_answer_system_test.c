#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { DOWN_BOT = 1, DOWN_PHOTO = 5, DOWN_TURNS = 14, DOWN_TURN_S = 400, DOWN_BROKEN = 500, DOWN_AWAY = 503, DOWN_ROUNDS = 3,
       DOWN_SOON = POSTING_BENCH_START_UTC + 50 };

static const char DOWN_QUOTA[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char DOWN_CONTAINER[] = "{\"id\":\"17900000000000001\"}";
static const char DOWN_LOST[] = "the channel gave no clear answer; the post may be online";

static const char *const down_photo_answers[] = {
    "{\"error\":{\"message\":\"Error validating access token\",\"code\":190}}",
    "{\"error\":{\"message\":\"No permission\",\"code\":10}}",
    "{\"error\":{\"message\":\"Application request limit reached\",\"code\":4}}",
    "{\"error\":{\"message\":\"User request limit reached\",\"code\":17}}",
    "{\"error\":{\"message\":\"Page request limit reached\",\"code\":32}}",
    "{\"error\":{\"message\":\"Too many calls\",\"code\":613}}",
    "{\"error\":{\"message\":\"Too many posts today\",\"code\":9,\"error_subcode\":2207042}}",
    "{\"error\":{\"message\":\"Media is not ready\",\"code\":9007}}",
    "{\"error\":{\"message\":\"Invalid parameter\",\"code\":100}}",
};

static const char *const down_bot_answers[] = {
    "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}",
    "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden\"}",
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":5}}",
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request\"}",
};

static void down_answer(ctest_t *test, uint16_t status, const char *body) {
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), DOWN_ROUNDS);
}

static void down_passes(ctest_t *test, uint32_t step_s) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), step_s), EVSTEP_DONE);
}

static void down_runs(ctest_t *test) {
    for (uint32_t round = 0; round < DOWN_ROUNDS; round++) down_passes(test, 1u);
}

static void down_a_person_switches_on_and_waits(ctest_t *test, uint8_t channel) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), channel, 1u), EVSTEP_DONE);
    for (uint32_t turn = 0; turn < DOWN_TURNS; turn++) {
        const uint32_t calls = approval_kit_calls();
        down_passes(test, DOWN_TURN_S);
        if (approval_kit_calls() != calls) down_answer(test, DOWN_AWAY, "{}");
    }
}

static void down_asks_whether_it_is_online(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_STR(test, approval_kit_says(DOWN_LOST) ? DOWN_LOST : approval_kit_reply(), DOWN_LOST);
    CHECK(test, approval_kit_says(" action=resolve pub_id=") && !approval_kit_says("schedule it again"));
}

static void t_a_publish_step_is_never_repeated_after_5xx(ctest_t *test) {
    for (size_t row = 0; row < sizeof down_photo_answers / sizeof down_photo_answers[0]; row++) {
        approval_kit_open(test, DOWN_PHOTO, 0);
        approval_kit_schedule(test, DOWN_PHOTO, DOWN_SOON);
        down_runs(test);
        approval_kit_answer(test, DOWN_QUOTA);
        down_runs(test);
        approval_kit_answer(test, DOWN_CONTAINER);
        down_runs(test);
        CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/media_publish"), 1u);
        down_answer(test, DOWN_BROKEN, down_photo_answers[row]);
        down_a_person_switches_on_and_waits(test, DOWN_PHOTO);
        CHECK_EQ_U64(test, e2e_area_count_request_text(approval_kit_bench(), "/media_publish"), 1u);
        down_asks_whether_it_is_online(test);
    }
}

static void t_a_message_is_never_repeated_after_5xx(ctest_t *test) {
    for (size_t row = 0; row < sizeof down_bot_answers / sizeof down_bot_answers[0]; row++) {
        approval_kit_open(test, DOWN_BOT, 0);
        approval_kit_schedule(test, DOWN_BOT, DOWN_SOON);
        down_runs(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1u);
        down_answer(test, DOWN_BROKEN, down_bot_answers[row]);
        down_a_person_switches_on_and_waits(test, DOWN_BOT);
        CHECK_EQ_U64(test, approval_kit_calls(), 1u);
        down_asks_whether_it_is_online(test);
    }
}

CTEST_SUITE("posting_down_answer",
            {"a_publish_step_is_never_repeated_after_5xx", t_a_publish_step_is_never_repeated_after_5xx},
            {"a_message_is_never_repeated_after_5xx", t_a_message_is_never_repeated_after_5xx})
