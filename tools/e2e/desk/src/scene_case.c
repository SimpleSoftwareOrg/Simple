#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "tools/e2e/desk/src/scene_internal.h"

enum {
    DESK_SCENE_LOCK_TURNS = 400,
    DESK_SCENE_REPORT_TURNS = 4000,
    DESK_SCENE_IDLE_TURNS = 160
};

uint8_t desk_scene_console_reason(const desk_scene *scene) {
    uint32_t bytes = 0u;
    const console_lock_state *lock;
    if (scene == NULL) return CONSOLE_LOCK_REASON_START;
    lock = desk_scene_selector(scene, scene->app.sel_console, &bytes);
    if (lock == NULL || bytes != sizeof *lock) return CONSOLE_LOCK_REASON_START;
    return console_lock_reason(lock);
}

uint32_t desk_scene_landmark_replies(const desk_scene *scene) {
    return scene == NULL ? 0u : scene->landmark_replies;
}

bool desk_scene_status_text(desk_scene *scene, core_buf_t *out) {
    int64_t now_us = 0;
    if (scene == NULL || out == NULL || !desk_scene_now_us(scene, &now_us)) return false;
    return desk_ctl_render_status(&scene->app, &scene->ctl, now_us / INT64_C(1000000), out);
}

static bool desk_scene_reports_at_least(const desk_scene *scene, uint32_t target) {
    uint32_t bytes = 0u;
    const club_calls_state *club = desk_scene_selector(scene, scene->app.sel_club_calls, &bytes);
    const club_calls_counters *counters = club_calls_get_counters(club);
    return counters != NULL && counters->reports_acked >= target;
}

static bool desk_scene_wait_reports(desk_scene *scene, uint32_t target, uint32_t limit) {
    for (uint32_t turn = 0u; turn < limit; turn++) {
        if (desk_scene_reports_at_least(scene, target)) return true;
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
    }
    return desk_scene_reports_at_least(scene, target);
}

static bool desk_scene_wait_run_done(desk_scene *scene, uint32_t limit) {
    for (uint32_t turn = 0u; turn < limit; turn++) {
        if (desk_scene_run_result(scene) == WORK_RESULT_DONE) return true;
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
    }
    return desk_scene_run_result(scene) == WORK_RESULT_DONE;
}

static bool desk_scene_wait_console(desk_scene *scene, uint8_t reason, uint32_t limit) {
    for (uint32_t turn = 0u; turn < limit; turn++) {
        if (desk_scene_console_reason(scene) == reason) return true;
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
    }
    return desk_scene_console_reason(scene) == reason;
}

bool desk_scene_run_console_yes(desk_scene *scene, uint32_t seed) {
    if (!desk_scene_open_scene(scene, seed, DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK)) return false;
    if (!desk_scene_settle_initial(scene)) return false;
    if (!desk_scene_wait_run_done(scene, DESK_SCENE_REPORT_TURNS)) return false;
    scene->lock_file_present = 1u;
    if (!desk_scene_wait_console(scene, CONSOLE_LOCK_REASON_HELD, DESK_SCENE_LOCK_TURNS)) return false;
    scene->lock_file_present = 0u;
    if (!desk_scene_wait_console(scene, CONSOLE_LOCK_REASON_NONE, DESK_SCENE_LOCK_TURNS)) return false;
    if (!desk_scene_wait_reports(scene, 2u, DESK_SCENE_REPORT_TURNS)) return false;
    return scene->claim_requests == 2u && scene->report_requests == 2u &&
           desk_scene_console_reason(scene) == CONSOLE_LOCK_REASON_NONE;
}

static bool desk_scene_console_no_session(desk_scene *scene) {
    if (!desk_scene_wait_run_done(scene, DESK_SCENE_REPORT_TURNS)) return false;
    scene->lock_file_present = 1u;
    if (!desk_scene_wait_console(scene, CONSOLE_LOCK_REASON_HELD, DESK_SCENE_LOCK_TURNS)) return false;
    if (!desk_scene_wait_reports(scene, 1u, DESK_SCENE_LOCK_TURNS)) return false;
    scene->landmark_answer = WORK_VERIFY_NO;
    scene->landmark_screen = DESK_SCENE_SCREEN_SIGN_IN_PAGE;
    scene->lock_file_present = 0u;
    return desk_scene_wait_console(scene, CONSOLE_LOCK_REASON_SIGNIN, DESK_SCENE_LOCK_TURNS);
}

static bool desk_scene_no_claim_after_signin(desk_scene *scene) {
    uint32_t claims_before = scene->claim_requests;
    uint32_t reports_before = scene->report_requests;
    if (!desk_scene_advance(scene, DESK_SCENE_IDLE_TURNS)) return false;
    return scene->claim_requests == claims_before && scene->report_requests == reports_before &&
           scene->report_requests == 1u &&
           desk_scene_console_reason(scene) == CONSOLE_LOCK_REASON_SIGNIN;
}

bool desk_scene_run_console_no(desk_scene *scene, uint32_t seed) {
    if (!desk_scene_open_scene(scene, seed, DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK_NO)) return false;
    if (!desk_scene_settle_initial(scene)) return false;
    if (!desk_scene_console_no_session(scene)) return false;
    return desk_scene_no_claim_after_signin(scene);
}
