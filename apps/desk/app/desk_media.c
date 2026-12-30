#include <string.h>

#include "apps/desk/app/desk_app.h"

enum {
    DESK_MEDIA_FILE_MODE = 0640,
    DESK_MEDIA_LIST_CAP = 4,
    DESK_MEDIA_CLEAR_ROUNDS = 128
};

static bool desk_media_kfs_ok(ports_kfs_t files) {
    return files.ops != NULL && files.ops->list != NULL && files.ops->remove != NULL &&
           files.ops->replace != NULL;
}

static bool desk_media_remove_page(desk_app *app, const ports_kfs_dirent_t *entries, uint32_t count) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        core_str_t name = {entries[idx].name, entries[idx].name_len};
        if (app->config.media_files.ops->remove(app->config.media_files.ctx, name) != PORTS_KFS_OK) {
            if (app->counts.media_clear_failures < UINT64_MAX) app->counts.media_clear_failures++;
            return false;
        }
        if (app->counts.media_cleared_count < UINT64_MAX) app->counts.media_cleared_count++;
    }
    return true;
}

bool desk_media_clear(desk_app *app) {
    ports_kfs_dirent_t entries[DESK_MEDIA_LIST_CAP];
    if (app == NULL || !desk_media_kfs_ok(app->config.media_files)) return true;
    for (uint32_t round = 0u; round < DESK_MEDIA_CLEAR_ROUNDS; round++) {
        uint32_t count = 0u;
        bool more = false;
        if (app->config.media_files.ops->list(app->config.media_files.ctx, (core_str_t){"", 0u},
                                              entries, DESK_MEDIA_LIST_CAP, &count, &more) != PORTS_KFS_OK) {
            if (app->counts.media_clear_failures < UINT64_MAX) app->counts.media_clear_failures++;
            return false;
        }
        if (count == 0u) return true;
        if (!desk_media_remove_page(app, entries, count)) return false;
        if (!more) return true;
    }
    if (app->counts.media_clear_failures < UINT64_MAX) app->counts.media_clear_failures++;
    return false;
}

void desk_media_end(desk_app *app) {
    app->media_left = desk_media_clear(app) ? 0u : 1u;
}

void desk_media_end_again(desk_app *app) {
    if (app->media_left != 0u) desk_media_end(app);
}

static bool desk_media_slot_name(uint8_t slot_idx, char name[WORK_MEDIA_NAME_BYTES]) {
    static const char digits[] = {'1', '2', '3', '4'};
    if (slot_idx >= sizeof digits) return false;
    memcpy(name, "image_", WORK_MEDIA_NAME_DIGIT_AT);
    name[WORK_MEDIA_NAME_DIGIT_AT] = digits[slot_idx];
    return true;
}

static uint8_t desk_media_write_one(desk_app *app, uint8_t slot_idx, const work_club_image_ref *ref) {
    char name[WORK_MEDIA_NAME_BYTES];
    uint32_t blob_bytes = 0u;
    const unsigned char *ptr = blobs_window(&app->blobs_drv, ref->blob_hash, &blob_bytes);
    if (ptr == NULL) {
        if (!desk_content_decode_image(app, slot_idx, ref)) return WORK_MEDIA_ERR_MISSING;
        ptr = app->memory->content_image_work;
        blob_bytes = ref->byte_len;
    }
    if (blob_bytes != ref->byte_len) return WORK_MEDIA_ERR_LENGTH;
    if (!desk_media_slot_name(slot_idx, name)) return WORK_MEDIA_ERR_WRITE;
    if (app->config.media_files.ops->replace(app->config.media_files.ctx, (core_str_t){name, sizeof name}, ptr, blob_bytes,
                                             DESK_MEDIA_FILE_MODE) != PORTS_KFS_OK) {
        return WORK_MEDIA_ERR_WRITE;
    }
    if (app->counts.media_staged_count < UINT64_MAX) app->counts.media_staged_count++;
    return WORK_MEDIA_ERR_NONE;
}

static void desk_media_emit_staged(desk_app *app, const work_media_stage_wanted *req,
                                   uint8_t count, uint8_t reason) {
    work_media_staged staged = {.lease_seq = req->lease_seq,
                                .succeeded = reason == WORK_MEDIA_ERR_NONE ? 1u : 0u,
                                .image_count = reason == WORK_MEDIA_ERR_NONE ? count : 0u,
                                .reason = reason};
    memcpy(staged.job_id, req->job_id, WORK_CONTENT_ID_BYTES);
    memcpy(staged.pub_id, req->pub_id, WORK_CONTENT_ID_BYTES);
    desk_app_tell_host(app, WORK_MEDIA_STAGED, &staged, sizeof staged);
}

static uint8_t desk_media_stage_all(desk_app *app, uint8_t image_count,
                                    const work_club_image_ref images[WORK_CONTENT_IMAGES_MAX]) {
    if (!desk_media_kfs_ok(app->config.media_files)) return WORK_MEDIA_ERR_NO_DIR;
    desk_media_end(app);
    if (app->media_left != 0u) return WORK_MEDIA_ERR_CLEAR;
    for (uint8_t idx = 0u; idx < image_count && idx < WORK_CONTENT_IMAGES_MAX; idx++) {
        uint8_t err = desk_media_write_one(app, idx, &images[idx]);
        if (err != WORK_MEDIA_ERR_NONE) { desk_media_end(app); return err; }
    }
    return WORK_MEDIA_ERR_NONE;
}

void desk_media_run_pending_stage(desk_app *app) {
    work_media_stage_wanted req;
    work_club_image_ref images[WORK_CONTENT_IMAGES_MAX];
    uint8_t err;
    if (app == NULL || app->has_pending_media_stage == 0u) return;
    app->has_pending_media_stage = 0u;
    req = app->pending_media_stage;
    memcpy(images, app->pending_media_images, sizeof images);
    err = desk_media_stage_all(app, req.image_count, images);
    desk_media_emit_staged(app, &req, req.image_count, err);
}

void desk_media_note_stage_wanted(desk_app *app, const unsigned char *payload, uint32_t len) {
    work_media_stage_wanted req;
    if (len < sizeof req) return;
    memcpy(&req, payload, sizeof req);
    if (req.image_count == 0u || req.image_count > WORK_CONTENT_IMAGES_MAX) return;
    if (len != sizeof req + (uint32_t)req.image_count * WORK_CLUB_IMAGE_REF_BYTES) return;
    app->pending_media_stage = req;
    memset(app->pending_media_images, 0, sizeof app->pending_media_images);
    for (uint8_t idx = 0u; idx < req.image_count; idx++) {
        memcpy(&app->pending_media_images[idx], payload + sizeof req + (size_t)idx * WORK_CLUB_IMAGE_REF_BYTES,
               WORK_CLUB_IMAGE_REF_BYTES);
    }
    app->has_pending_media_stage = 1u;
}
