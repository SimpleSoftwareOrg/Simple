#include <string.h>

#include "systems/desk/work/verify_client/verify_client.h"
#include "tools/e2e/desk/src/scene_internal.h"

static const char desk_scene_live_url[] = "https://form.test.example/p/41";

static bool desk_scene_preview_hash_matches(const desk_scene *scene, const desk_app_verifier_wait *wait) {
    for (uint16_t idx = 0u; idx < scene->preview_field_count && idx < 4u; idx++) {
        if (scene->preview_fields[idx].field_code != wait->field_code) continue;
        return memcmp(scene->preview_fields[idx].field_hash, wait->field_hash, WORK_HASH_BYTES) == 0;
    }
    return false;
}

static bool desk_scene_strict_question_only(const desk_scene *scene,
                                             const desk_app_verifier_wait *wait) {
    if (scene->strict_step_question == 0u) return false;
    if (wait->step_index >= scene->step_count) return false;
    if (scene->step_screens[wait->step_index] != DESK_SCENE_SCREEN_TITLE_FOCUSED) return false;
    return wait->question_code != WORK_QID_NO_BLOCKER;
}

static uint8_t desk_scene_choose_screen(const desk_scene *scene, const desk_app_verifier_wait *wait,
                                        uint8_t screen) {
    if (wait->step_index >= scene->step_count) return WORK_VERIFY_NO;
    return screen == scene->step_screens[wait->step_index] ? WORK_VERIFY_YES : WORK_VERIFY_NO;
}

static uint8_t desk_scene_choose_blocker(uint8_t screen) {
    return screen == DESK_SCENE_SCREEN_UNEXPECTED_POPUP ? WORK_VERIFY_NO : WORK_VERIFY_YES;
}

static uint8_t desk_scene_choose_step(const desk_scene *scene, const desk_app_verifier_wait *wait,
                                      uint8_t screen) {
    if (wait->question_code == WORK_QID_LOCATE_CONTROL) return scene->locate_answer;
    if (desk_scene_strict_question_only(scene, wait)) return WORK_VERIFY_UNAVAILABLE;
    if (wait->question_code == WORK_QID_SESSION_ALIVE) {
        return screen == DESK_SCENE_SCREEN_SIGNED_IN_HOME ? WORK_VERIFY_YES : WORK_VERIFY_NO;
    }
    if (wait->question_code == WORK_QID_SCREEN_MATCHES || wait->question_code == WORK_QID_SUBMIT_READY) {
        return desk_scene_choose_screen(scene, wait, screen);
    }
    if (wait->question_code == WORK_QID_NO_BLOCKER) return desk_scene_choose_blocker(screen);
    return WORK_VERIFY_NO;
}

static uint8_t desk_scene_choose_answer(const desk_scene *scene, const desk_app_verifier_wait *wait) {
    uint8_t screen = desk_scene_screen_of_hash(scene, wait->frame_hash);
    if (wait->run_id == WORK_LANDMARK_RUN_ID) return scene->landmark_answer;
    if (wait->question_kind == WORK_QKIND_READBACK) {
        return screen == DESK_SCENE_SCREEN_POST_PUBLISHED ? WORK_VERIFY_PRESENT : WORK_VERIFY_AMBIGUOUS;
    }
    if (wait->question_kind == WORK_QKIND_PREVIEW) {
        if (scene->preview_refused != 0u) return WORK_VERIFY_REFUSED;
        bool match = screen == DESK_SCENE_SCREEN_PREVIEW_SHOWN && desk_scene_preview_hash_matches(scene, wait);
        return match ? WORK_VERIFY_YES : WORK_VERIFY_NO;
    }
    return desk_scene_choose_step(scene, wait, screen);
}

static void desk_scene_note_answer(desk_scene *scene, const desk_app_verifier_wait *wait, bool landmark) {
    if (landmark) {
        scene->landmark_replies++;
        return;
    }
    if (wait->question_kind == WORK_QKIND_STEP) scene->step_answers++;
    else if (wait->question_kind == WORK_QKIND_PREVIEW) scene->preview_answers++;
    else if (wait->question_kind == WORK_QKIND_READBACK) scene->readback_answers++;
}

static void desk_scene_label_from_state(const verify_client_state *state, uint16_t step_index,
                                        char *out_label) {
    uint32_t count;
    if (state == NULL || state->controls.valid == 0u) return;
    count = state->controls.count;
    if (count == 0u || count > WORK_CONTROL_CHECKS_MAX) return;
    for (uint32_t index = 0u; index < count; index++) {
        const work_control_check *record = &state->controls.records[index];
        uint8_t label_len;
        if (record->step_index != step_index) continue;
        label_len = record->label_len;
        if (label_len == 0u || label_len > WORK_CONTROL_LABEL_BYTES) return;
        memcpy(out_label, record->label, label_len);
        out_label[label_len] = '\0';
        return;
    }
}

static void desk_scene_copy_locate_label(const desk_scene *scene, uint16_t step_index,
                                         char *out_label) {
    uint32_t bytes = 0u;
    uint16_t selector = evhost_selector(&scene->app.host, DESK_APP_SYSTEM, "work.verify_client");
    const verify_client_state *state = desk_app_selector_state(&scene->app, selector, &bytes);
    out_label[0] = '\0';
    if (state == NULL || bytes != sizeof *state) return;
    desk_scene_label_from_state(state, step_index, out_label);
}

static void desk_scene_note_locate_ask(desk_scene *scene, const desk_app_verifier_wait *wait) {
    uint32_t slot = scene->locate_ask_count;
    if (slot >= DESK_SCENE_LOCATE_ASK_MAX) return;
    desk_scene_copy_locate_label(scene, wait->step_index, scene->locate_ask_labels[slot]);
    scene->locate_ask_count++;
}

static void desk_scene_fill_locate_reply(desk_scene *scene, const desk_app_verifier_wait *wait,
                                         uint8_t answer, work_verify_replied *reply) {
    if (wait->question_code != WORK_QID_LOCATE_CONTROL) return;
    if (answer == WORK_VERIFY_POINT) {
        reply->point_x = scene->locate_point_x;
        reply->point_y = scene->locate_point_y;
    }
    desk_scene_note_locate_ask(scene, wait);
}

static bool desk_scene_push_reply(desk_scene *scene, const desk_app_verifier_wait *wait, uint8_t answer) {
    work_verify_replied reply = {0};
    bool landmark = wait->run_id == WORK_LANDMARK_RUN_ID;
    memcpy(reply.frame_hash, wait->frame_hash, WORK_HASH_BYTES);
    reply.run_id = wait->run_id;
    reply.step_index = wait->step_index;
    reply.question_code = wait->question_code;
    reply.answer_code = answer;
    reply.question_kind = landmark ? WORK_QKIND_LANDMARK : wait->question_kind;
    desk_scene_fill_locate_reply(scene, wait, answer, &reply);
    if (desk_app_push_input(&scene->app, WORK_VERIFY_REPLIED, &reply, sizeof reply) != DESK_APP_OK) {
        return false;
    }
    desk_scene_note_answer(scene, wait, landmark);
    return true;
}

static bool desk_scene_push_readback_address(desk_scene *scene, uint32_t run_id) {
    work_readback_address header = {0};
    size_t length = strlen(desk_scene_live_url);
    header.run_id = run_id;
    header.step_index = 0u;
    header.url_bytes = desk_scene_u16_of(desk_scene_u32_of(length));
    memcpy(scene->pack_buf, &header, sizeof header);
    memcpy(scene->pack_buf + sizeof header, desk_scene_live_url, length);
    return desk_app_push_input(&scene->app, WORK_READBACK_ADDRESS, scene->pack_buf,
                               desk_scene_u32_of(sizeof header + length)) == DESK_APP_OK;
}

static bool desk_scene_answer_landmark_frame(desk_scene *scene) {
    uint32_t bytes = 0u;
    const screen_state *screen = desk_scene_selector(scene, scene->app.sel_screen, &bytes);
    guestmon_screendump shot = {0};
    evhost_delivery delivery;
    if (screen == NULL || bytes != sizeof *screen) return false;
    if (screen->capturing == 0u || screen->pending_step != (uint32_t)GUEST_SCREEN_LANDMARK_STEP) {
        return true;
    }
    if (guestmon_in_flight(&scene->app.guestmon_drv)) return true;
    if (scene->landmark_screen == DESK_SCENE_SCREEN_NONE ||
        scene->landmark_screen >= DESK_SCENE_SCREEN_COUNT) return false;
    shot.request_num = 1u;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = DESK_APP_SYSTEM;
    delivery.head.kind = GUEST_GUESTMON_SCREENDUMP;
    delivery.head.len = sizeof shot;
    delivery.payload = (const unsigned char *)&shot;
    return scene->app.guestmon_port.take(scene->app.guestmon_port.self, &delivery);
}

static bool desk_scene_preview_ready(const desk_scene *scene) {
    uint32_t bytes = 0u;
    const run_state *run;
    const verify_state *verify;
    uint16_t preview_step;
    run = desk_scene_selector(scene, scene->app.sel_run, &bytes);
    verify = desk_scene_selector(scene, scene->app.sel_verify, &bytes);
    if (run == NULL || verify == NULL || !run_is_active(run)) return false;
    if (scene->preview_pushed != 0u && scene->preview_run_id == run_active_id(run)) return false;
    if (run->gate_step == 0u) return false;
    preview_step = (uint16_t)(run->gate_step - 1u);
    if (run_current_step(run) != preview_step || run_current_phase(run) != WORK_PHASE_CHECK) return false;
    return verify_preview_state(verify) == VERIFY_PV_NONE;
}

static void desk_scene_fill_preview_header(const desk_scene *scene, const run_state *run,
                                           const guest_screen_frame *frame, work_preview_fields *header) {
    memset(header, 0, sizeof *header);
    memcpy(header->frame_hash, frame->hash, WORK_HASH_BYTES);
    header->run_id = run_active_id(run);
    header->step_index = run_current_step(run);
    header->field_count = scene->preview_field_count;
}

static void desk_scene_fill_preview_refs(const desk_scene *scene, work_field_ref refs[4]) {
    memset(refs, 0, 4u * sizeof refs[0]);
    for (uint16_t idx = 0u; idx < scene->preview_field_count && idx < 4u; idx++) {
        refs[idx].field_code = scene->preview_fields[idx].field_code;
        memcpy(refs[idx].field_hash, scene->preview_fields[idx].field_hash, WORK_HASH_BYTES);
    }
}

static bool desk_scene_send_preview(desk_scene *scene, const work_preview_fields *header,
                                    const work_field_ref *refs) {
    uint32_t packed = verify_pack_preview(header, refs, scene->pack_buf, sizeof scene->pack_buf);
    if (packed == 0u) return false;
    if (desk_app_push_input(&scene->app, WORK_PREVIEW_FIELDS, scene->pack_buf, packed) != DESK_APP_OK) return false;
    scene->preview_pushed = 1u;
    scene->preview_run_id = header->run_id;
    return true;
}

static bool desk_scene_push_preview(desk_scene *scene) {
    work_preview_fields header;
    work_field_ref refs[4];
    const screen_state *screen;
    guest_screen_frame frame = {0};
    const run_state *run;
    uint32_t bytes = 0u;
    screen = desk_scene_selector(scene, scene->app.sel_screen, &bytes);
    run = desk_scene_selector(scene, scene->app.sel_run, &bytes);
    if (screen == NULL || run == NULL || !screen_last_frame(screen, &frame)) return false;
    desk_scene_fill_preview_header(scene, run, &frame, &header);
    desk_scene_fill_preview_refs(scene, refs);
    return desk_scene_send_preview(scene, &header, refs);
}

static bool desk_scene_answer_preview_ready(desk_scene *scene) {
    if (!desk_scene_preview_ready(scene)) return true;
    return desk_scene_push_preview(scene);
}

static bool desk_scene_answer_preview_wait(desk_scene *scene) {
    desk_app_verifier_wait wait;
    if (!desk_app_pending_preview(&scene->app, &wait)) return true;
    return desk_scene_push_reply(scene, &wait, desk_scene_choose_answer(scene, &wait));
}

static bool desk_scene_local_pending(const desk_scene *scene) {
    uint32_t bytes = 0u;
    uint16_t selector = evhost_selector(&scene->app.host, DESK_APP_SYSTEM, "work.verify_client");
    const verify_client_state *state = desk_app_selector_state(&scene->app, selector, &bytes);
    return state != NULL && bytes == sizeof *state && state->pending.active != 0u;
}

static bool desk_scene_step_wait_current(const desk_scene *scene, const desk_app_verifier_wait *wait) {
    uint32_t bytes = 0u;
    const run_state *run = desk_scene_selector(scene, scene->app.sel_run, &bytes);
    if (run == NULL || bytes != sizeof *run || !run_is_active(run)) return false;
    if (run_current_step(run) != wait->step_index) return false;
    return run_current_phase(run) == WORK_PHASE_CHECK;
}

static bool desk_scene_locate_wait_current(const desk_scene *scene, const desk_app_verifier_wait *wait) {
    uint32_t bytes = 0u;
    const run_state *run = desk_scene_selector(scene, scene->app.sel_run, &bytes);
    if (run == NULL || bytes != sizeof *run || !run_is_active(run)) return false;
    if (run_current_step(run) != wait->step_index) return false;
    return run_current_phase(run) == WORK_PHASE_LOCATE;
}

static bool desk_scene_locate_wait_ready(desk_scene *scene,
                                         const desk_app_verifier_wait *wait) {
    if (desk_scene_local_pending(scene)) return false;
    if (!desk_scene_locate_wait_current(scene, wait)) return false;
    return !desk_scene_locate_reply_seen(scene, wait->run_id, wait->step_index);
}

static bool desk_scene_wait_ready(desk_scene *scene, const desk_app_verifier_wait *wait) {
    if (wait->question_kind != WORK_QKIND_STEP || wait->run_id == WORK_LANDMARK_RUN_ID) return true;
    if (wait->question_code == WORK_QID_LOCATE_CONTROL) return desk_scene_locate_wait_ready(scene, wait);
    if (desk_scene_local_pending(scene)) return false;
    return desk_scene_step_wait_current(scene, wait);
}

static bool desk_scene_answer_verify_wait(desk_scene *scene) {
    desk_app_verifier_wait wait;
    uint8_t answer;
    if (!desk_app_pending_verify(&scene->app, &wait)) return true;
    if (!desk_scene_wait_ready(scene, &wait)) return true;
    answer = desk_scene_choose_answer(scene, &wait);
    if (wait.question_kind == WORK_QKIND_READBACK && answer == WORK_VERIFY_PRESENT &&
        !desk_scene_push_readback_address(scene, wait.run_id)) return false;
    return desk_scene_push_reply(scene, &wait, answer);
}

bool desk_scene_answer_pending(desk_scene *scene) {
    if (!desk_scene_answer_landmark_frame(scene)) return false;
    if (!desk_scene_answer_preview_ready(scene)) return false;
    if (!desk_scene_answer_preview_wait(scene)) return false;
    return desk_scene_answer_verify_wait(scene);
}
