#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

typedef struct desk_pb_screen_target {
    desk_ctl_parsed *out;
    desk_ctl_parse_err *err;
} desk_pb_screen_target;

typedef struct desk_pb_crop_ctx {
    const playbook_t *book;
    core_str_t text;
    desk_ctl_crop_blobs *out;
    desk_ctl_parse_err *err;
    uint32_t use_count;
} desk_pb_crop_ctx;

static bool desk_pb_step_screen_index(const playbook_t *book, const playbook_step_t *step,
                                      uint8_t *out_index) {
    uint8_t screen_index = step->kind == PLAYBOOK_STEP_WAIT ? step->arg_index : step->screen_index;
    if (screen_index >= book->screen_count || screen_index >= PLAYBOOK_SCREENS_MAX) return false;
    *out_index = screen_index;
    return true;
}

static void desk_pb_fill_record(work_screen_check *record, uint16_t step_index, uint8_t kind,
                                const playbook_check_t *check) {
    memset(record, 0, sizeof *record);
    record->step_index = step_index;
    record->kind = kind;
    record->left = check->region.pos_x;
    record->top = check->region.pos_y;
    record->width = check->region.width;
    record->height = check->region.height;
    memcpy(record->ref_hash, check->hash, WORK_HASH_BYTES);
    if (kind == WORK_SCREEN_KIND_CROP) {
        record->tol_pct = check->crop_tol;
        record->delta = check->crop_delta;
    }
}

static bool desk_pb_add_check(work_screen_check *records, uint16_t *count,
                              uint16_t step_index, const playbook_check_t *check) {
    uint8_t kind;
    if (check->present == 0u) return true;
    if (check->kind != PLAYBOOK_CHECK_HASH && check->kind != PLAYBOOK_CHECK_CROP) return false;
    kind = check->kind == PLAYBOOK_CHECK_HASH ? WORK_SCREEN_KIND_HASH : WORK_SCREEN_KIND_CROP;
    if (*count >= WORK_SCREEN_CHECKS_MAX) return false;
    desk_pb_fill_record(&records[*count], step_index, kind, check);
    *count = desk_ctl_u16_from_u32((uint32_t)*count + 1u);
    return true;
}

static bool desk_pb_step_checks(const playbook_t *book, const playbook_step_t *step,
                                uint16_t step_index, desk_pb_screen_target target) {
    uint8_t screen_index = 0u;
    const playbook_screen_t *screen;
    if (!desk_pb_step_screen_index(book, step, &screen_index)) {
        desk_ctl_set_err(target.err, 0u, "bad_playbook_screen");
        return false;
    }
    if (screen_index == book->landmark_screen) return true;
    screen = &book->screens[screen_index];
    if (!desk_pb_add_check(target.out->screen_checks, &target.out->screen_checks_hdr.record_count,
                           step_index, &screen->checks[PLAYBOOK_CHECK_HASH])) return false;
    return desk_pb_add_check(target.out->screen_checks, &target.out->screen_checks_hdr.record_count,
                             step_index, &screen->checks[PLAYBOOK_CHECK_CROP]);
}

bool desk_pb_fill_screen_checks(const playbook_t *book, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    desk_pb_screen_target target;
    if (book == NULL || playbook_hash == NULL || out == NULL) return false;
    if (book->step_count > PLAYBOOK_STEPS_MAX || book->step_count > WORK_STEPS_MAX ||
        book->screen_count > PLAYBOOK_SCREENS_MAX) return false;
    memset(&out->screen_checks_hdr, 0, sizeof out->screen_checks_hdr);
    memcpy(out->screen_checks_hdr.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    target = (desk_pb_screen_target){.out = out, .err = err};
    for (uint16_t idx = 0u; idx < book->step_count; idx++) {
        if (!desk_pb_step_checks(book, &book->steps[idx], idx, target)) return false;
    }
    return true;
}

static bool desk_pb_next_line(core_str_t text, size_t *pos, desk_ctl_span *out_line) {
    size_t start = *pos;
    size_t cur = start;
    if (start >= text.len) return false;
    while (cur < text.len && text.ptr[cur] != '\n') cur++;
    out_line->ptr = text.ptr + start;
    out_line->len = cur - start;
    *pos = cur < text.len ? cur + 1u : cur;
    return true;
}

static bool desk_pb_control_crop_use(desk_ctl_span rest, bool *out_use) {
    desk_ctl_span name;
    desk_ctl_span rect;
    desk_ctl_span crop_ref;
    if (!desk_ctl_take_token(&rest, &name) || !desk_ctl_take_token(&rest, &rect) ||
        !desk_ctl_take_token(&rest, &crop_ref)) return false;
    *out_use = !(crop_ref.len == 4u && memcmp(crop_ref.ptr, "none", 4u) == 0);
    return true;
}

static bool desk_pb_check_crop_use(desk_ctl_span rest, bool *out_use) {
    desk_ctl_span name;
    desk_ctl_span kind;
    desk_ctl_span rect;
    desk_ctl_span hash;
    if (!desk_ctl_take_token(&rest, &name) || !desk_ctl_take_token(&rest, &kind) ||
        !desk_ctl_take_token(&rest, &rect) || !desk_ctl_take_token(&rest, &hash)) return false;
    *out_use = kind.len == 4u && memcmp(kind.ptr, "crop", 4u) == 0;
    return true;
}

static bool desk_pb_line_is_crop_use(desk_ctl_span line, bool *out_use) {
    desk_ctl_span keyword;
    *out_use = false;
    if (!desk_ctl_take_token(&line, &keyword)) return false;
    if (keyword.len == 7u && memcmp(keyword.ptr, "control", 7u) == 0) {
        return desk_pb_control_crop_use(line, out_use);
    }
    if (keyword.len == 5u && memcmp(keyword.ptr, "check", 5u) == 0) {
        return desk_pb_check_crop_use(line, out_use);
    }
    return true;
}

static bool desk_pb_find_crop_use_line(core_str_t text, uint32_t wanted_use, uint32_t *out_line) {
    size_t pos = 0u;
    uint32_t line_num = 0u;
    uint32_t seen = 0u;
    desk_ctl_span line;
    *out_line = 0u;
    while (desk_pb_next_line(text, &pos, &line)) {
        bool use = false;
        line_num++;
        if (!desk_pb_line_is_crop_use(line, &use)) return false;
        if (!use) continue;
        if (seen == wanted_use) {
            *out_line = line_num;
            return true;
        }
        seen++;
    }
    return false;
}

static bool desk_pb_rect_blob_length(const playbook_rect_t *rect, uint32_t *out_length) {
    uint32_t width = rect->width;
    uint32_t height = rect->height;
    if (width == 0u || height == 0u || width > PLAYBOOK_FRAME_W || height > PLAYBOOK_FRAME_H) return false;
    *out_length = width * height * 3u;
    return true;
}

static const desk_ctl_crop_blob *desk_pb_find_blob(const desk_ctl_crop_blobs *blobs,
                                                   const uint8_t hash[WORK_HASH_BYTES]) {
    for (uint32_t idx = 0u; idx < blobs->count; idx++) {
        if (memcmp(blobs->blobs[idx].hash, hash, WORK_HASH_BYTES) == 0) return &blobs->blobs[idx];
    }
    return NULL;
}

static void desk_pb_crop_error(desk_pb_crop_ctx *ctx, const char *reason) {
    uint32_t line = 0u;
    (void)desk_pb_find_crop_use_line(ctx->text, ctx->use_count, &line);
    desk_ctl_set_err(ctx->err, line, reason);
}

static bool desk_pb_crop_append(desk_pb_crop_ctx *ctx, const uint8_t hash[WORK_HASH_BYTES], uint32_t length) {
    if (ctx->out->count >= DESK_CTL_CROP_BLOBS_MAX) {
        desk_pb_crop_error(ctx, "crop_blob_list_full");
        return false;
    }
    memcpy(ctx->out->blobs[ctx->out->count].hash, hash, WORK_HASH_BYTES);
    ctx->out->blobs[ctx->out->count].length = length;
    ctx->out->count++;
    return true;
}

static bool desk_pb_crop_use(desk_pb_crop_ctx *ctx, const playbook_rect_t *rect,
                             const uint8_t hash[WORK_HASH_BYTES]) {
    const desk_ctl_crop_blob *existing;
    uint32_t length = 0u;
    if (!desk_pb_rect_blob_length(rect, &length)) {
        desk_ctl_set_err(ctx->err, 0u, "bad_playbook_rect");
        return false;
    }
    existing = desk_pb_find_blob(ctx->out, hash);
    if (existing != NULL && existing->length != length) {
        desk_pb_crop_error(ctx, "crop_blob_size_conflict");
        return false;
    }
    if (existing == NULL && !desk_pb_crop_append(ctx, hash, length)) return false;
    ctx->use_count++;
    return true;
}

static bool desk_pb_collect_controls(desk_pb_crop_ctx *ctx) {
    if (ctx->book->control_count > PLAYBOOK_CONTROLS_MAX) return false;
    for (uint32_t idx = 0u; idx < ctx->book->control_count; idx++) {
        const playbook_control_t *control = &ctx->book->controls[idx];
        if (control->has_crop != 0u && !desk_pb_crop_use(ctx, &control->region, control->crop_hash)) {
            return false;
        }
    }
    return true;
}

static bool desk_pb_collect_screens(desk_pb_crop_ctx *ctx) {
    if (ctx->book->screen_count > PLAYBOOK_SCREENS_MAX) return false;
    for (uint32_t idx = 0u; idx < ctx->book->screen_count; idx++) {
        const playbook_check_t *crop = &ctx->book->screens[idx].checks[PLAYBOOK_CHECK_CROP];
        if (crop->present != 0u && crop->kind == PLAYBOOK_CHECK_CROP &&
            !desk_pb_crop_use(ctx, &crop->region, crop->hash)) {
            return false;
        }
    }
    return true;
}

bool desk_pb_fill_crop_blobs(const playbook_t *book, core_str_t text,
                             desk_ctl_crop_blobs *out, desk_ctl_parse_err *err) {
    desk_pb_crop_ctx ctx;
    if (book == NULL || out == NULL || (text.ptr == NULL && text.len != 0u)) return false;
    memset(out, 0, sizeof *out);
    ctx = (desk_pb_crop_ctx){.book = book, .text = text, .out = out, .err = err, .use_count = 0u};
    if (!desk_pb_collect_controls(&ctx)) return false;
    return desk_pb_collect_screens(&ctx);
}
