#include <string.h>

#include "ctest/ctest.h"
#include "tools/e2e/desk/desk_scene.h"
#include "tools/e2e/desk/kit/desk_scene_kit.h"

static desk_scene desk_control_e2e_scene;
static desk_scene_move desk_control_e2e_moves[8];
static uint32_t desk_control_e2e_move_count;
static desk_scene_locate_reply desk_control_e2e_replies[8];
static uint32_t desk_control_e2e_reply_count;
static char desk_control_e2e_listing_first[DESK_SCENE_LISTING_BYTES];
static char desk_control_e2e_listing_second[DESK_SCENE_LISTING_BYTES];
static char desk_control_e2e_status[8192];

static void desk_control_e2e_load_moves(ctest_t *test) {
    desk_control_e2e_move_count = 0u;
    CHECK(test, desk_scene_moves(&desk_control_e2e_scene, desk_control_e2e_moves, 8u,
                                 &desk_control_e2e_move_count));
}

static void desk_control_e2e_load_replies(ctest_t *test) {
    desk_control_e2e_reply_count = 0u;
    CHECK(test, desk_scene_locate_replies(&desk_control_e2e_scene, desk_control_e2e_replies, 8u,
                                          &desk_control_e2e_reply_count));
}

static void desk_control_e2e_check_outcomes(ctest_t *test, const uint8_t *expected, uint32_t count) {
    uint8_t outcomes[DESK_SCENE_FRAMECHECK_MAX];
    uint32_t got = 0u;
    memset(outcomes, 0, sizeof outcomes);
    CHECK(test, desk_scene_framecheck_outcomes(&desk_control_e2e_scene, outcomes, DESK_SCENE_FRAMECHECK_MAX,
                                               &got));
    CHECK_EQ_U64(test, got, count);
    if (got == count && count > 0u) CHECK_EQ_MEM(test, outcomes, got, expected, count);
}

static void desk_control_e2e_check_live_run(ctest_t *test) {
    CHECK_EQ_U64(test, desk_scene_report_count(&desk_control_e2e_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&desk_control_e2e_scene), "live");
    CHECK_EQ_STR(test, desk_scene_report_reason(&desk_control_e2e_scene), "");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&desk_control_e2e_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_run_result(&desk_control_e2e_scene), 1u);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&desk_control_e2e_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&desk_control_e2e_scene), 12u);
    CHECK(test, desk_scene_preview_matched(&desk_control_e2e_scene));
    CHECK(test, desk_scene_gate_opened(&desk_control_e2e_scene));
}

static void desk_control_e2e_check_stop(ctest_t *test) {
    desk_scene_site_snapshot site = {0};
    core_buf_t out;
    CHECK_EQ_U64(test, desk_scene_report_count(&desk_control_e2e_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_report_result(&desk_control_e2e_scene), "stopped");
    CHECK_EQ_STR(test, desk_scene_report_reason(&desk_control_e2e_scene), "control");
    CHECK_EQ_U64(test, desk_scene_report_submitted(&desk_control_e2e_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_report_stop_reason(&desk_control_e2e_scene), 6u);
    CHECK_EQ_U64(test, desk_scene_run_result(&desk_control_e2e_scene), 2u);
    CHECK_EQ_U64(test, desk_scene_run_stop_reason(&desk_control_e2e_scene), 11u);
    CHECK_EQ_U64(test, desk_scene_run_next_action(&desk_control_e2e_scene), 2u);
    CHECK_EQ_U64(test, desk_scene_run_steps_taken(&desk_control_e2e_scene), 2u);
    CHECK(test, desk_scene_site_state(&desk_control_e2e_scene, &site));
    CHECK_EQ_U64(test, site.stopped, 1u);
    CHECK_EQ_U64(test, site.stop_reason, 11u);
    CHECK(test, core_buf_init(&out, desk_control_e2e_status, sizeof desk_control_e2e_status));
    CHECK(test, desk_scene_status_text(&desk_control_e2e_scene, &out));
    CHECK(test, core_str_find(core_buf_str(&out), core_str_from_cstr("stop_reason=control_missing\n")) != CORE_NPOS);
}

static void desk_control_e2e_t_crop_match(ctest_t *test) {
    static const uint8_t outcomes[] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    CHECK(test, desk_scene_run(&desk_control_e2e_scene, 42u,
                               DESK_SCENE_CASE_LOCAL_CONTROL_CROP_MATCH));
    desk_control_e2e_check_live_run(test);
    desk_control_e2e_check_outcomes(test, outcomes, 13u);
    desk_control_e2e_load_moves(test);
    CHECK_EQ_U64(test, desk_control_e2e_move_count, 4u);
    CHECK_EQ_U64(test, desk_control_e2e_moves[0].pos_x, 560u);
    CHECK_EQ_U64(test, desk_control_e2e_moves[0].pos_y, 200u);
    desk_control_e2e_load_replies(test);
    CHECK_EQ_U64(test, desk_control_e2e_reply_count, 1u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].answer_code, 3u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_x, 560u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_y, 200u);
    CHECK_EQ_U64(test, desk_scene_locate_asks(&desk_control_e2e_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_step_answers(&desk_control_e2e_scene), 0u);
}

static void desk_control_e2e_t_crop_locate(ctest_t *test) {
    static const uint8_t outcomes[] = {1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    CHECK(test, desk_scene_run(&desk_control_e2e_scene, 42u,
                               DESK_SCENE_CASE_LOCAL_CONTROL_CROP_LOCATE));
    desk_control_e2e_check_live_run(test);
    desk_control_e2e_check_outcomes(test, outcomes, 13u);
    desk_control_e2e_load_moves(test);
    CHECK_EQ_U64(test, desk_control_e2e_move_count, 4u);
    CHECK_EQ_U64(test, desk_control_e2e_moves[0].pos_x, 321u);
    CHECK_EQ_U64(test, desk_control_e2e_moves[0].pos_y, 456u);
    desk_control_e2e_load_replies(test);
    CHECK_EQ_U64(test, desk_control_e2e_reply_count, 1u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].answer_code, 3u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_x, 321u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_y, 456u);
    CHECK_EQ_U64(test, desk_scene_locate_asks(&desk_control_e2e_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_locate_ask_label(&desk_control_e2e_scene, 0u), "Title");
    CHECK_EQ_U64(test, desk_scene_step_answers(&desk_control_e2e_scene), 1u);
}

static void desk_control_e2e_t_crop_none(ctest_t *test) {
    static const uint8_t outcomes[] = {1u, 1u, 2u};
    CHECK(test, desk_scene_run(&desk_control_e2e_scene, 42u,
                               DESK_SCENE_CASE_LOCAL_CONTROL_CROP_NONE));
    desk_control_e2e_check_outcomes(test, outcomes, 3u);
    desk_control_e2e_check_stop(test);
    desk_control_e2e_load_moves(test);
    CHECK_EQ_U64(test, desk_control_e2e_move_count, 0u);
    desk_control_e2e_load_replies(test);
    CHECK_EQ_U64(test, desk_control_e2e_reply_count, 1u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].answer_code, 2u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_x, 0u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_y, 0u);
    CHECK_EQ_U64(test, desk_scene_locate_asks(&desk_control_e2e_scene), 0u);
    CHECK_EQ_U64(test, desk_scene_step_answers(&desk_control_e2e_scene), 0u);
}

static void desk_control_e2e_t_model_no(ctest_t *test) {
    static const uint8_t outcomes[] = {1u, 1u, 2u};
    CHECK(test, desk_scene_run(&desk_control_e2e_scene, 42u,
                               DESK_SCENE_CASE_LOCAL_CONTROL_MODEL_NO));
    desk_control_e2e_check_outcomes(test, outcomes, 3u);
    desk_control_e2e_check_stop(test);
    desk_control_e2e_load_moves(test);
    CHECK_EQ_U64(test, desk_control_e2e_move_count, 0u);
    desk_control_e2e_load_replies(test);
    CHECK_EQ_U64(test, desk_control_e2e_reply_count, 1u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].answer_code, 2u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_x, 0u);
    CHECK_EQ_U64(test, desk_control_e2e_replies[0].point_y, 0u);
    CHECK_EQ_U64(test, desk_scene_locate_asks(&desk_control_e2e_scene), 1u);
    CHECK_EQ_STR(test, desk_scene_locate_ask_label(&desk_control_e2e_scene, 0u), "Title");
    CHECK_EQ_U64(test, desk_scene_step_answers(&desk_control_e2e_scene), 1u);
}

static void desk_control_e2e_check_same_bytes(ctest_t *test, uint32_t case_id) {
    core_buf_t first;
    core_buf_t second;
    CHECK(test, core_buf_init(&first, desk_control_e2e_listing_first,
                              sizeof desk_control_e2e_listing_first));
    CHECK(test, core_buf_init(&second, desk_control_e2e_listing_second,
                              sizeof desk_control_e2e_listing_second));
    CHECK(test, desk_scene_listing(&desk_control_e2e_scene, 42u, case_id, &first));
    CHECK(test, desk_scene_listing(&desk_control_e2e_scene, 42u, case_id, &second));
    CHECK(test, strcmp(core_buf_cstr(&first), core_buf_cstr(&second)) == 0);
    CHECK(test, core_str_find(core_buf_str(&first),
                              core_str_from_cstr("  data/events.raw\n")) != CORE_NPOS);
}

static void desk_control_e2e_t_same_bytes_13(ctest_t *test) {
    desk_control_e2e_check_same_bytes(test, 13u);
}

static void desk_control_e2e_t_same_bytes_14(ctest_t *test) {
    desk_control_e2e_check_same_bytes(test, 14u);
}

static void desk_control_e2e_t_same_bytes_15(ctest_t *test) {
    desk_control_e2e_check_same_bytes(test, 15u);
}

static void desk_control_e2e_t_same_bytes_16(ctest_t *test) {
    desk_control_e2e_check_same_bytes(test, 16u);
}

CTEST_SUITE("desk_control_e2e",
            {"desk_e2e_local_control_crop_match_moves_centre",
             desk_control_e2e_t_crop_match},
            {"desk_e2e_local_control_crop_miss_locate_point",
             desk_control_e2e_t_crop_locate},
            {"desk_e2e_local_control_crop_miss_none_control_missing",
             desk_control_e2e_t_crop_none},
            {"desk_e2e_local_control_model_no_control_missing",
             desk_control_e2e_t_model_no},
            {"desk_e2e_local_control_same_bytes_case_13",
             desk_control_e2e_t_same_bytes_13},
            {"desk_e2e_local_control_same_bytes_case_14",
             desk_control_e2e_t_same_bytes_14},
            {"desk_e2e_local_control_same_bytes_case_15",
             desk_control_e2e_t_same_bytes_15},
            {"desk_e2e_local_control_same_bytes_case_16",
             desk_control_e2e_t_same_bytes_16})
