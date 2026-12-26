#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/e2e/desk/src/scene_internal.h"

typedef struct desk_scene_screen_name {
    const char *name;
    uint8_t screen;
} desk_scene_screen_name;

static const desk_scene_screen_name desk_scene_screen_names[] = {
    {"signed_in_home", DESK_SCENE_SCREEN_SIGNED_IN_HOME},
    {"title_focused", DESK_SCENE_SCREEN_TITLE_FOCUSED},
    {"title_filled", DESK_SCENE_SCREEN_TITLE_FILLED},
    {"date_focused", DESK_SCENE_SCREEN_DATE_FOCUSED},
    {"date_filled", DESK_SCENE_SCREEN_DATE_FILLED},
    {"body_focused", DESK_SCENE_SCREEN_BODY_FOCUSED},
    {"body_filled", DESK_SCENE_SCREEN_BODY_FILLED},
    {"preview_shown", DESK_SCENE_SCREEN_PREVIEW_SHOWN},
    {"post_published", DESK_SCENE_SCREEN_POST_PUBLISHED},
};

static const char desk_scene_greeting[] =
    "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";

uint8_t desk_scene_screen_from_name(core_str_t name) {
    size_t count = sizeof desk_scene_screen_names / sizeof desk_scene_screen_names[0];
    for (size_t idx = 0u; idx < count; idx++) {
        size_t length = strlen(desk_scene_screen_names[idx].name);
        if (length == name.len && memcmp(name.ptr, desk_scene_screen_names[idx].name, length) == 0) {
            return desk_scene_screen_names[idx].screen;
        }
    }
    return DESK_SCENE_SCREEN_NONE;
}

static bool desk_scene_draw_screen(desk_scene *scene, uint32_t screen_id) {
    unsigned char *image = scene->screen_images[screen_id];
    for (uint32_t index = 0u; index < DESK_SCENE_IMAGE_BYTES; index++) {
        image[index] = desk_scene_u8_of(screen_id * 29u + index * 11u + 7u);
    }
    if (simforeign_picture_head(image, DESK_SCENE_IMAGE_BYTES, scene->settings.display_width,
                                scene->settings.display_height) == 0u) return false;
    scene->screen_data[screen_id] = image;
    scene->screen_data_len[screen_id] = DESK_SCENE_IMAGE_BYTES;
    return sha256_of(image, DESK_SCENE_IMAGE_BYTES, scene->screen_hashes[screen_id]);
}

bool desk_scene_init_screens(desk_scene *scene, uint32_t case_id) {
    if (desk_scene_local_case(case_id)) return desk_scene_init_local_screens(scene, case_id);
    for (uint32_t screen_id = 1u; screen_id < DESK_SCENE_SCREEN_COUNT; screen_id++) {
        if (!desk_scene_draw_screen(scene, screen_id)) return false;
    }
    return true;
}

uint8_t desk_scene_screen_of_hash(const desk_scene *scene, const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t screen_id = 1u; screen_id < DESK_SCENE_SCREEN_COUNT; screen_id++) {
        if (memcmp(scene->screen_hashes[screen_id], hash, WORK_HASH_BYTES) == 0) {
            return desk_scene_u8_of(screen_id);
        }
    }
    return DESK_SCENE_SCREEN_NONE;
}

static uint8_t desk_scene_current_screen(const desk_scene *scene) {
    uint32_t bytes = 0u;
    const verify_state *verify = desk_scene_selector(scene, scene->app.sel_verify, &bytes);
    const run_state *run;
    if (verify != NULL && verify_readback_state(verify) == VERIFY_RB_WAIT_FRAME) {
        return scene->readback_screen;
    }
    run = desk_scene_selector(scene, scene->app.sel_run, &bytes);
    if (run == NULL || !run_is_active(run)) return scene->landmark_screen;
    if (run_current_phase(run) == WORK_PHASE_LOCATE && scene->locate_frame != DESK_SCENE_SCREEN_NONE) {
        return scene->locate_frame;
    }
    if (run_current_step(run) >= scene->step_count) return DESK_SCENE_SCREEN_UNEXPECTED_POPUP;
    if (scene->override_step == run_current_step(run)) return scene->override_screen;
    return scene->step_screens[run_current_step(run)];
}

static bool desk_scene_extract_shot_name(const char *command, size_t length, char out_name[26]) {
    for (size_t idx = 0u; idx + 25u <= length; idx++) {
        if (memcmp(command + idx, "shot-", 5u) == 0 && memcmp(command + idx + 21u, ".png", 4u) == 0) {
            memcpy(out_name, command + idx, 25u);
            out_name[25u] = '\0';
            return true;
        }
    }
    return false;
}

static void desk_scene_write_shot(desk_scene *scene, const char *command, size_t length) {
    char shot_name[26];
    uint8_t screen_id;
    if (!desk_scene_extract_shot_name(command, length, shot_name)) return;
    screen_id = desk_scene_current_screen(scene);
    if (screen_id == DESK_SCENE_SCREEN_NONE || screen_id >= DESK_SCENE_SCREEN_COUNT) return;
    if (scene->screen_data[screen_id] == NULL) return;
    (void)desk_scene_put_file(&scene->shots_fs, shot_name,
                              (core_str_t){scene->screen_data[screen_id], scene->screen_data_len[screen_id]}, 0600u);
}

static uint64_t desk_scene_parse_cmd_id(const char *command, size_t length) {
    uint64_t value = 0u;
    for (size_t idx = 0u; idx + 5u <= length; idx++) {
        if (memcmp(command + idx, "\"id\":", 5u) != 0) continue;
        idx += 5u;
        while (idx < length) {
            unsigned char byte = desk_scene_byte_of(command, idx);
            if (byte < '0' || byte > '9') break;
            value = value * 10u + (uint64_t)(byte - '0');
            idx++;
        }
        return value;
    }
    return 0u;
}

static void desk_scene_format_ok_reply(desk_scene *scene, uint64_t command_id) {
    core_buf_t out;
    (void)core_buf_init(&out, scene->qmp_line_buf, sizeof scene->qmp_line_buf);
    core_buf_put_str(&out, core_str_from_cstr("{\"return\":{},\"id\":"));
    core_buf_put_u64(&out, command_id);
    core_buf_put_char(&out, '}');
    scene->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_LINE, core_buf_str(&out)};
    scene->qmp.config.steps = &scene->qmp_reply_step;
    scene->qmp.config.step_count = 1u;
    scene->qmp.step_pos = 0u;
}

static qmp_io_rc desk_scene_qmp_connect(void *context, core_str_t socket_path) {
    desk_scene *scene = context;
    scene->qmp_reply_step = (qmpsim_step){QMPSIM_STEP_LINE, core_str_from_cstr(desk_scene_greeting)};
    scene->qmp.config.steps = &scene->qmp_reply_step;
    scene->qmp.config.step_count = 1u;
    scene->qmp.step_pos = 0u;
    return qmpsim_connect(&scene->qmp, socket_path);
}

static qmp_io_rc desk_scene_qmp_send(void *context, const void *buf, size_t len, size_t *sent) {
    desk_scene *scene = context;
    const char *text = buf;
    uint64_t command_id = desk_scene_parse_cmd_id(text, len);
    if (desk_scene_has_text(text, len, "\"screendump\"")) desk_scene_write_shot(scene, text, len);
    desk_scene_format_ok_reply(scene, command_id);
    return qmpsim_send(&scene->qmp, buf, len, sent);
}

static qmp_io_rc desk_scene_qmp_recv(void *context, char *out_buf, size_t out_cap, size_t *out_len) {
    desk_scene *scene = context;
    return qmpsim_recv_line(&scene->qmp, out_buf, out_cap, out_len);
}

static qmp_io_rc desk_scene_qmp_close(void *context) {
    desk_scene *scene = context;
    return qmpsim_close(&scene->qmp);
}

const qmp_port_ops desk_scene_qmp_ops = {
    .connect = desk_scene_qmp_connect,
    .send = desk_scene_qmp_send,
    .recv_line = desk_scene_qmp_recv,
    .close = desk_scene_qmp_close,
};
