#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/verify_client/verify_client.h"
#include "tools/e2e/desk/desk_local_crop_title_focused.h"
#include "tools/e2e/desk/desk_local_crop_title_input.h"
#include "tools/e2e/desk/desk_local_frame_body_filled.h"
#include "tools/e2e/desk/desk_local_frame_body_focused.h"
#include "tools/e2e/desk/desk_local_frame_date_filled.h"
#include "tools/e2e/desk/desk_local_frame_date_focused.h"
#include "tools/e2e/desk/desk_local_frame_post_published.h"
#include "tools/e2e/desk/desk_local_frame_preview_shown.h"
#include "tools/e2e/desk/desk_local_frame_signed_in_home.h"
#include "tools/e2e/desk/desk_local_frame_title_filled.h"
#include "tools/e2e/desk/desk_local_frame_title_focused.h"
#include "tools/e2e/desk/desk_local_frame_title_focused_far.h"
#include "tools/e2e/desk/desk_local_frame_title_focused_near.h"
#include "tools/e2e/desk/desk_local_site.h"
#include "tools/e2e/desk/src/scene_internal.h"

typedef struct desk_scene_local_frame {
    const void *bytes;
    size_t length;
} desk_scene_local_frame;

typedef struct desk_scene_outcome_walk {
    uint8_t *outcomes;
    uint32_t capacity;
    uint32_t count;
} desk_scene_outcome_walk;

static const void *const desk_scene_local_frame_ptrs[DESK_SCENE_SCREEN_COUNT] = {
    [DESK_SCENE_SCREEN_SIGNED_IN_HOME] = desk_local_frame_signed_in_home,
    [DESK_SCENE_SCREEN_TITLE_FOCUSED] = desk_local_frame_title_focused,
    [DESK_SCENE_SCREEN_TITLE_FILLED] = desk_local_frame_title_filled,
    [DESK_SCENE_SCREEN_DATE_FOCUSED] = desk_local_frame_date_focused,
    [DESK_SCENE_SCREEN_DATE_FILLED] = desk_local_frame_date_filled,
    [DESK_SCENE_SCREEN_BODY_FOCUSED] = desk_local_frame_body_focused,
    [DESK_SCENE_SCREEN_BODY_FILLED] = desk_local_frame_body_filled,
    [DESK_SCENE_SCREEN_PREVIEW_SHOWN] = desk_local_frame_preview_shown,
    [DESK_SCENE_SCREEN_POST_PUBLISHED] = desk_local_frame_post_published,
};

static size_t desk_scene_local_frame_len(uint32_t screen_id) {
    if (screen_id == 1u) return desk_local_frame_signed_in_home_len;
    if (screen_id == 2u) return desk_local_frame_title_focused_len;
    if (screen_id == 3u) return desk_local_frame_title_filled_len;
    if (screen_id == 4u) return desk_local_frame_date_focused_len;
    if (screen_id == 5u) return desk_local_frame_date_filled_len;
    if (screen_id == 6u) return desk_local_frame_body_focused_len;
    if (screen_id == 7u) return desk_local_frame_body_filled_len;
    if (screen_id == 8u) return desk_local_frame_preview_shown_len;
    if (screen_id == 9u) return desk_local_frame_post_published_len;
    return 0u;
}

static desk_scene_local_frame desk_scene_local_frame_of(uint32_t screen_id) {
    if (screen_id >= DESK_SCENE_SCREEN_COUNT) return (desk_scene_local_frame){NULL, 0u};
    return (desk_scene_local_frame){desk_scene_local_frame_ptrs[screen_id],
                                    desk_scene_local_frame_len(screen_id)};
}

bool desk_scene_local_case(uint32_t case_id) {
    return case_id >= DESK_SCENE_CASE_LOCAL_HASH_MATCH && case_id <= DESK_SCENE_CASE_LOCAL_CONTROL_MODEL_NO;
}

bool desk_scene_control_case(uint32_t case_id) {
    return case_id >= DESK_SCENE_CASE_LOCAL_CONTROL_CROP_MATCH && case_id <= DESK_SCENE_CASE_LOCAL_CONTROL_MODEL_NO;
}

static desk_scene_local_frame desk_scene_title_focused_frame(uint32_t case_id) {
    if (case_id == DESK_SCENE_CASE_LOCAL_CROP_PASS) {
        return (desk_scene_local_frame){desk_local_frame_title_focused_near,
                                        desk_local_frame_title_focused_near_len};
    }
    if (case_id == DESK_SCENE_CASE_LOCAL_CROP_MODEL) {
        return (desk_scene_local_frame){desk_local_frame_title_focused_far,
                                        desk_local_frame_title_focused_far_len};
    }
    return desk_scene_local_frame_of(DESK_SCENE_SCREEN_TITLE_FOCUSED);
}

bool desk_scene_init_local_screens(desk_scene *scene, uint32_t case_id) {
    for (uint32_t screen_id = 1u; screen_id <= DESK_SCENE_SCREEN_POST_PUBLISHED; screen_id++) {
        desk_scene_local_frame frame = desk_scene_local_frame_of(screen_id);
        if (screen_id == DESK_SCENE_SCREEN_TITLE_FOCUSED) frame = desk_scene_title_focused_frame(case_id);
        if (frame.bytes == NULL || frame.length == 0u) return false;
        scene->screen_data[screen_id] = frame.bytes;
        scene->screen_data_len[screen_id] = desk_scene_u32_of(frame.length);
        if (!sha256_of(frame.bytes, frame.length, scene->screen_hashes[screen_id])) return false;
    }
    return true;
}

static bool desk_scene_place_crop_blob(desk_scene *scene, const void *bytes, size_t length) {
    uint8_t digest[WORK_HASH_BYTES];
    char name[65];
    ports_kfs_t files;
    if (!sha256_of(bytes, length, digest)) return false;
    desk_scene_hex_lower(digest, WORK_HASH_BYTES, name);
    name[64] = '\0';
    files = simfs_port(&scene->blob_fs);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, length}, 0600u) == PORTS_KFS_OK;
}

bool desk_scene_place_local_crop(desk_scene *scene, uint32_t case_id) {
    if (!desk_scene_local_case(case_id)) return true;
    if (case_id == DESK_SCENE_CASE_LOCAL_CROP_MISSING) return true;
    if (!desk_scene_place_crop_blob(scene, desk_local_crop_title_focused,
                                    desk_local_crop_title_focused_len)) return false;
    if (!desk_scene_control_case(case_id)) return true;
    return desk_scene_place_crop_blob(scene, desk_local_crop_title_input, desk_local_crop_title_input_len);
}

bool desk_scene_run_refusal(desk_scene *scene, uint32_t seed) {
    if (!desk_scene_open_scene(scene, seed, DESK_SCENE_CASE_LOCAL_CROP_MISSING)) return false;
    for (uint32_t turn = 0u; turn < DESK_SCENE_SETTLE_TURNS; turn++) {
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
        if (scene->ctl.settings_errors != 0u) break;
    }
    if (scene->ctl.settings_errors == 0u) return false;
    return desk_scene_advance(scene, 8u);
}

static bool desk_scene_outcome_visit(void *context, const rawfile_record *record) {
    desk_scene_outcome_walk *walk = context;
    framecheck_done done;
    if (walk == NULL || record == NULL) return false;
    if (record->type != RAWFILE_EVENT || record->head.kind != WORK_FRAMECHECK_DONE) return true;
    if (record->head.len != sizeof done || walk->count >= walk->capacity) return false;
    memcpy(&done, record->payload, sizeof done);
    walk->outcomes[walk->count] = done.outcome;
    walk->count++;
    return true;
}

bool desk_scene_framecheck_outcomes(desk_scene *scene, uint8_t *outcomes, uint32_t capacity,
                                     uint32_t *out_count) {
    desk_scene_outcome_walk walk;
    if (scene == NULL || outcomes == NULL || out_count == NULL) return false;
    walk = (desk_scene_outcome_walk){outcomes, capacity, 0u};
    if (evhost_scan(&scene->app.host, desk_scene_outcome_visit, &walk) != EVHOST_OK) return false;
    *out_count = walk.count;
    return true;
}

uint32_t desk_scene_step_answers(const desk_scene *scene) {
    return scene == NULL ? 0u : scene->step_answers;
}

uint32_t desk_scene_preview_answers(const desk_scene *scene) {
    return scene == NULL ? 0u : scene->preview_answers;
}

uint32_t desk_scene_readback_answers(const desk_scene *scene) {
    return scene == NULL ? 0u : scene->readback_answers;
}
