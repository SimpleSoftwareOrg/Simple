#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit check_kit;

static bool check_begin(void) {
    static const work_step steps[] = {{.kind = WORK_STEP_WAIT, .flags = WORK_STEP_FLAG_LANDMARK, .cap_ticks = 2u, .question_code = WORK_QID_SESSION_ALIVE},
                                      {.kind = WORK_STEP_CLICK, .flags = WORK_STEP_FLAG_SUBMIT, .cap_ticks = 2u, .pos_x = 9u, .pos_y = 9u}};
    desk_kit_reset(&check_kit, 1800000000);
    if (!desk_kit_start(&check_kit)) return false;
    desk_kit_bring_qmp_up(&check_kit);
    return desk_kit_configure_desk(&check_kit) && desk_kit_load_custom_playbook(&check_kit, steps, 2u, 1u) &&
           desk_app_turn(&check_kit.app) == DESK_APP_OK;
}

static uint32_t check_pictures(void) {
    return desk_kit_count_qmp_substr(&check_kit, "\"screendump\"");
}

static bool check_until_asked(desk_app_verifier_wait *wait) {
    for (uint32_t turn = 0u; turn < 60u; turn++) {
        if (desk_app_pending_verify(&check_kit.app, wait)) return true;
        if (!desk_kit_run_turns(&check_kit, 1u, 1000u)) return false;
    }
    return false;
}

static bool check_answer(const desk_app_verifier_wait *wait, uint8_t answer) {
    work_verify_replied reply = {.run_id = wait->run_id, .step_index = wait->step_index, .question_code = wait->question_code,
                                 .answer_code = answer, .question_kind = WORK_QKIND_LANDMARK};
    memcpy(reply.frame_hash, wait->frame_hash, sizeof reply.frame_hash);
    return desk_app_push_input(&check_kit.app, WORK_VERIFY_REPLIED, &reply, sizeof reply) == DESK_APP_OK && desk_kit_run_turns(&check_kit, 3u, 10u);
}

static void t_the_locked_console_is_looked_at_and_then_opens(ctest_t *test) {
    desk_app_verifier_wait wait;
    CHECK(test, check_begin());
    CHECK(test, desk_app_host_locked(&check_kit.app));
    CHECK(test, check_until_asked(&wait));
    CHECK_EQ_U64(test, check_pictures(), 1);
    CHECK_EQ_U64(test, wait.run_id, WORK_LANDMARK_RUN_ID);
    CHECK(test, desk_app_host_locked(&check_kit.app));
    CHECK(test, check_answer(&wait, WORK_VERIFY_YES));
    CHECK(test, !desk_app_host_locked(&check_kit.app));
}

static void t_a_no_keeps_the_console_locked(ctest_t *test) {
    desk_app_verifier_wait wait;
    CHECK(test, check_begin());
    CHECK(test, check_until_asked(&wait));
    CHECK(test, check_answer(&wait, WORK_VERIFY_NO));
    CHECK(test, desk_app_host_locked(&check_kit.app));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&check_kit, "input-send-event"), 0);
}

static void t_with_a_person_there_no_picture_is_taken(ctest_t *test) {
    desk_app_verifier_wait wait;
    CHECK(test, check_begin());
    check_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&check_kit, 60u, 1000u));
    CHECK_EQ_U64(test, check_pictures(), 0);
    check_kit.lock_file_present = 0u;
    CHECK(test, check_until_asked(&wait));
    CHECK_EQ_U64(test, check_pictures(), 1);
}

static bool check_person_comes(void) {
    check_kit.lock_file_present = 1u;
    return desk_kit_run_turns(&check_kit, 5u, 1000u);
}

static bool check_person_goes(void) {
    check_kit.lock_file_present = 0u;
    return desk_kit_run_turns(&check_kit, 2u, 1000u);
}

static bool check_says_yes(void) {
    desk_app_verifier_wait wait;
    return check_until_asked(&wait) && check_answer(&wait, WORK_VERIFY_YES);
}

static void t_a_person_in_the_middle_of_the_check_stops_it_for_now(ctest_t *test) {
    desk_app_verifier_wait wait;
    CHECK(test, check_begin());
    CHECK(test, check_until_asked(&wait));
    CHECK(test, check_person_comes());
    CHECK(test, check_answer(&wait, WORK_VERIFY_YES));
    CHECK(test, desk_app_host_locked(&check_kit.app));
    CHECK(test, check_person_goes());
    CHECK(test, desk_app_host_locked(&check_kit.app));
    CHECK(test, check_says_yes());
    CHECK(test, !desk_app_host_locked(&check_kit.app));
}

CTEST_SUITE("desk_root_screen_check",
            {"the_locked_console_is_looked_at_and_then_opens", t_the_locked_console_is_looked_at_and_then_opens},
            {"a_no_keeps_the_console_locked", t_a_no_keeps_the_console_locked},
            {"with_a_person_there_no_picture_is_taken", t_with_a_person_there_no_picture_is_taken},
            {"a_person_in_the_middle_of_the_check_stops_it_for_now", t_a_person_in_the_middle_of_the_check_stops_it_for_now})
