#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

static verify_answer_result verify_answer_accept_result;

static bool verify_answer_accept_run(uint8_t question_id, const char *reply) {
    uint8_t ids[4] = {1u, 3u, 7u, 64u};
    verify_answer_steps steps = {.ids = ids, .count = 4u};
    return verify_answer_parse(question_id, &steps, core_str_from_cstr(reply), &verify_answer_accept_result);
}

static void t_session_alive_accepts_yes_no(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(1u, "{\"answer\":\"yes\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK(test, verify_answer_accept_run(1u, "{\"answer\":\"no\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 2);
}

static void t_no_blocker_accepts_yes_no(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(2u, "{\"answer\":\"yes\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK(test, verify_answer_accept_run(2u, "{\"answer\":\"no\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 2);
}

static void t_screen_matches_accepts_yes_no(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(3u, "{\"answer\":\"yes\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK(test, verify_answer_accept_run(3u, "{\"answer\":\"no\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 2);
}

static void t_locate_control_accepts_point(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(4u, "{\"answer\":\"point\",\"x\":12,\"y\":700}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 3);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_x, 12);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_y, 700);
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 0);
}

static void t_locate_control_accepts_frame_corners(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(4u, "{\"answer\":\"point\",\"x\":0,\"y\":0}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.point_x, 0);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_y, 0);
    CHECK(test, verify_answer_accept_run(4u, "{\"answer\":\"point\",\"x\":1279,\"y\":799}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.point_x, 1279);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_y, 799);
}

static void t_preview_matches_accepts_yes_no(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(5u, "{\"answer\":\"yes\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK(test, verify_answer_accept_run(5u, "{\"answer\":\"no\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 2);
}

static void t_submit_ready_accepts_yes_no(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(6u, "{\"answer\":\"yes\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK(test, verify_answer_accept_run(6u, "{\"answer\":\"no\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 2);
}

static void t_readback_outcome_accepts_all_three(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(7u, "{\"answer\":\"present\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 4);
    CHECK(test, verify_answer_accept_run(7u, "{\"answer\":\"absent\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 5);
    CHECK(test, verify_answer_accept_run(7u, "{\"answer\":\"ambiguous\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 6);
}

static void t_choose_next_step_accepts_listed_ids(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(8u, "{\"answer\":\"step\",\"id\":1}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 1);
    CHECK(test, verify_answer_accept_run(8u, "{\"answer\":\"step\",\"id\":3}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 3);
    CHECK(test, verify_answer_accept_run(8u, "{\"answer\":\"step\",\"id\":7}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 7);
    CHECK(test, verify_answer_accept_run(8u, "{\"answer\":\"step\",\"id\":64}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 64);
}

static void t_choose_next_step_accepts_full_64_list(ctest_t *test) {
    uint8_t ids[64];
    verify_answer_steps steps = {.ids = ids, .count = 64u};
    for (uint8_t index = 0u; index < 64u; index++) {
        ids[index] = (uint8_t)(index + 1u);
    }
    CHECK(test, verify_answer_parse(8u, &steps, core_str_from_cstr("{\"answer\":\"step\",\"id\":64}"),
                                    &verify_answer_accept_result));
    CHECK_EQ_U64(test, verify_answer_accept_result.step_id, 64);
}

static void t_reply_allows_outer_whitespace(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(1u, " \t\r\n{\"answer\":\"yes\"} \r\n"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
}

static void t_point_accepts_reordered_keys(ctest_t *test) {
    CHECK(test, verify_answer_accept_run(4u, "{\"y\":700,\"x\":12,\"answer\":\"point\"}"));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 3);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_x, 12);
    CHECK_EQ_U64(test, verify_answer_accept_result.point_y, 700);
}

static void t_reply_of_256_bytes_is_accepted(ctest_t *test) {
    char reply[256];
    core_str_t text = {reply, 256u};
    memcpy(reply, "{\"answer\":\"yes\"}", 16u);
    memset(reply + 16, ' ', 240u);
    CHECK(test, verify_answer_parse(1u, NULL, text, &verify_answer_accept_result));
    CHECK_EQ_U64(test, verify_answer_accept_result.answer_code, 1);
}

CTEST_SUITE("verify_answer_accept",
    {"session_alive_accepts_yes_no", t_session_alive_accepts_yes_no},
    {"no_blocker_accepts_yes_no", t_no_blocker_accepts_yes_no},
    {"screen_matches_accepts_yes_no", t_screen_matches_accepts_yes_no},
    {"locate_control_accepts_point", t_locate_control_accepts_point},
    {"locate_control_accepts_frame_corners", t_locate_control_accepts_frame_corners},
    {"preview_matches_accepts_yes_no", t_preview_matches_accepts_yes_no},
    {"submit_ready_accepts_yes_no", t_submit_ready_accepts_yes_no},
    {"readback_outcome_accepts_all_three", t_readback_outcome_accepts_all_three},
    {"choose_next_step_accepts_listed_ids", t_choose_next_step_accepts_listed_ids},
    {"choose_next_step_accepts_full_64_list", t_choose_next_step_accepts_full_64_list},
    {"reply_allows_outer_whitespace", t_reply_allows_outer_whitespace},
    {"point_accepts_reordered_keys", t_point_accepts_reordered_keys},
    {"reply_of_256_bytes_is_accepted", t_reply_of_256_bytes_is_accepted})
