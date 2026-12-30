#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg_internal.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"

enum { READBACK_TRIES = 0, READBACK_SPACING = 1, READBACK_ADDRESS_STEP = 2, READBACK_NUMBERS = 3, READBACK_WORDS = 1 + READBACK_NUMBERS };
enum { STEP_X = 0, STEP_Y = 1, STEP_CAP = 2, STEP_KEY = 3, STEP_FLAGS = 4, STEP_QUESTION = 5, STEP_NUMBERS = 6 };
enum {
    STEP_WORD_KIND = 0,
    STEP_WORD_NUMBERS = 1,
    STEP_WORD_TEXT = STEP_WORD_NUMBERS + STEP_NUMBERS,
    STEP_WORD_TARGET,
    STEP_WORD_LANDMARK,
    STEP_WORDS
};

typedef struct desk_pb_key_row {
    uint8_t pb_key;
    uint8_t mods;
    uint16_t guest_key;
} desk_pb_key_row;

static bool desk_pb_map_key(uint8_t pb_key, uint16_t *out_key, uint8_t *out_mods) {
    static const desk_pb_key_row rows[] = {
        {PLAYBOOK_KEY_ENTER, 0u, GUEST_KEY_ENTER}, {PLAYBOOK_KEY_TAB, 0u, GUEST_KEY_TAB},
        {PLAYBOOK_KEY_SHIFT_TAB, GUEST_MOD_SHIFT, GUEST_KEY_TAB}, {PLAYBOOK_KEY_ESCAPE, 0u, GUEST_KEY_ESCAPE},
        {PLAYBOOK_KEY_BACKSPACE, 0u, GUEST_KEY_BACKSPACE}, {PLAYBOOK_KEY_ARROW_DOWN, 0u, GUEST_KEY_ARROW_DOWN},
        {PLAYBOOK_KEY_ARROW_UP, 0u, GUEST_KEY_ARROW_UP}, {PLAYBOOK_KEY_SPACE, 0u, GUEST_KEY_SPACE},
    };
    *out_mods = 0u;
    *out_key = GUEST_KEY_NONE;
    for (uint32_t idx = 0u; idx < sizeof rows / sizeof rows[0]; idx++) {
        if (rows[idx].pb_key == pb_key) {
            *out_key = rows[idx].guest_key;
            *out_mods = rows[idx].mods;
            return true;
        }
    }
    return false;
}

static bool desk_pb_chord_sendable(uint16_t key_code, uint8_t mods) {
    uint16_t driver_key = 0u;
    if (key_code < GUEST_KEY_A || key_code >= GUEST_KEY_SHIFT) return false;
    if (!desk_app_map_key(key_code, &driver_key)) return false;
    if ((mods & GUEST_MOD_SHIFT) != 0u && !desk_app_map_key(GUEST_KEY_SHIFT, &driver_key)) return false;
    return mods == 0u || (mods == GUEST_MOD_SHIFT && key_code == GUEST_KEY_TAB);
}

static const char *desk_pb_field_text(uint8_t field_idx) {
    static const char *const names[PLAYBOOK_FIELD_KIND_COUNT] = {
        "title", "short_text", "body_text", "event_date", "event_time",
        "lineup", "dress_code", "ticket_note", "event_url",
    };
    return field_idx < PLAYBOOK_FIELD_KIND_COUNT ? names[field_idx] : NULL;
}

static const char *desk_pb_media_text(uint8_t slot_idx) {
    static const char *const names[PLAYBOOK_MEDIA_SLOT_COUNT] = {
        "image_1", "image_2", "image_3", "image_4",
    };
    return slot_idx < PLAYBOOK_MEDIA_SLOT_COUNT ? names[slot_idx] : NULL;
}

static void desk_pb_copy_name(char dst[WORK_NAME_BYTES], const char *src, size_t len) {
    size_t copy_len = len >= WORK_NAME_BYTES ? WORK_NAME_BYTES - 1u : len;
    memset(dst, 0, WORK_NAME_BYTES);
    if (src != NULL && copy_len > 0u) memcpy(dst, src, copy_len);
}

static uint32_t desk_pb_ticks_of(uint32_t wait_ms) {
    if (wait_ms == 0u) return 0u;
    return (wait_ms + CORE_MILLIS_PER_SECOND - 1u) / CORE_MILLIS_PER_SECOND;
}

static uint8_t desk_pb_screen_qid(const playbook_screen_t *screen) {
    const playbook_check_t *model = &screen->checks[PLAYBOOK_CHECK_MODEL];
    if (model->present != 0u && model->kind == PLAYBOOK_CHECK_MODEL &&
        model->qid <= WORK_QID_MAX) {
        return model->qid;
    }
    return WORK_QID_NONE;
}

static const uint32_t PLAYBOOK_CENTER_DIVISOR = 2u;
static const uint32_t PLAYBOOK_PREVIEW_MIN_GATE = 2u;

static bool desk_pb_fill_control(const playbook_t *book, uint8_t ctrl_idx, work_step *step) {
    const playbook_control_t *ctrl;
    if (ctrl_idx >= book->control_count) return false;
    ctrl = &book->controls[ctrl_idx];
    step->pos_x = (uint32_t)ctrl->region.pos_x + (uint32_t)ctrl->region.width / PLAYBOOK_CENTER_DIVISOR;
    step->pos_y = (uint32_t)ctrl->region.pos_y + (uint32_t)ctrl->region.height / PLAYBOOK_CENTER_DIVISOR;
    desk_pb_copy_name(step->target, ctrl->name, ctrl->name_len);
    return true;
}

static bool desk_pb_fill_ref_step(const playbook_step_t *src, work_step *dst,
                                  desk_ctl_parse_err *err) {
    const char *ref = NULL;
    if (src->kind == PLAYBOOK_STEP_TYPE) {
        dst->kind = WORK_STEP_TYPE;
        ref = desk_pb_field_text(src->arg_index);
    } else {
        dst->kind = WORK_STEP_UPLOAD;
        ref = desk_pb_media_text(src->arg_index);
    }
    if (ref == NULL) {
        desk_ctl_set_err(err, src->seq, "bad_playbook_step_arg");
        return false;
    }
    desk_pb_copy_name(dst->text_ref, ref, strlen(ref));
    return true;
}

typedef struct desk_pb_step_out {
    work_step *step;
    uint8_t *mod;
} desk_pb_step_out;

static bool desk_pb_fill_key(const playbook_step_t *src, desk_pb_step_out target,
                             desk_ctl_parse_err *err) {
    uint16_t mapped = GUEST_KEY_NONE;
    uint8_t mods = 0u;
    if (!desk_pb_map_key(src->arg_index, &mapped, &mods) || !desk_pb_chord_sendable(mapped, mods)) {
        desk_ctl_set_err(err, src->seq, "unsupported_playbook_key");
        return false;
    }
    target.step->kind = WORK_STEP_KEY;
    target.step->key_code = mapped;
    *target.mod = mods;
    return true;
}

static bool desk_pb_fill_key_or_wait(const playbook_t *book, const playbook_step_t *src,
                                     desk_pb_step_out target, desk_ctl_parse_err *err) {
    if (src->kind == PLAYBOOK_STEP_KEY) return desk_pb_fill_key(src, target, err);
    if (src->arg_index >= book->screen_count) {
        desk_ctl_set_err(err, src->seq, "bad_playbook_screen");
        return false;
    }
    target.step->kind = WORK_STEP_WAIT;
    desk_pb_copy_name(target.step->landmark, book->screens[src->arg_index].name,
                      book->screens[src->arg_index].name_len);
    if (src->arg_index == book->landmark_screen) target.step->flags |= WORK_STEP_FLAG_LANDMARK;
    return true;
}

static bool desk_pb_fill_pointer(const playbook_t *book, const playbook_step_t *src,
                                 work_step *dst, desk_ctl_parse_err *err) {
    dst->kind = src->kind == PLAYBOOK_STEP_MOVE ? WORK_STEP_MOVE : WORK_STEP_CLICK;
    if (!desk_pb_fill_control(book, src->arg_index, dst)) {
        desk_ctl_set_err(err, src->seq, "bad_playbook_control");
        return false;
    }
    if (src->seq == book->gate.step_seq) dst->flags |= WORK_STEP_FLAG_SUBMIT;
    return true;
}

static bool desk_pb_convert_step(const playbook_t *book, const playbook_step_t *src,
                                 desk_pb_step_out target, desk_ctl_parse_err *err) {
    memset(target.step, 0, sizeof *target.step);
    *target.mod = 0u;
    target.step->cap_ticks = desk_pb_ticks_of(src->wait_ms);
    if (src->screen_index < book->screen_count) {
        target.step->question_code = desk_pb_screen_qid(&book->screens[src->screen_index]);
    }
    if (src->kind == PLAYBOOK_STEP_MOVE || src->kind == PLAYBOOK_STEP_CLICK) {
        return desk_pb_fill_pointer(book, src, target.step, err);
    }
    if (src->kind == PLAYBOOK_STEP_TYPE || src->kind == PLAYBOOK_STEP_UPLOAD) {
        return desk_pb_fill_ref_step(src, target.step, err);
    }
    if (src->kind == PLAYBOOK_STEP_KEY || src->kind == PLAYBOOK_STEP_WAIT) {
        return desk_pb_fill_key_or_wait(book, src, target, err);
    }
    desk_ctl_set_err(err, src->seq, "bad_playbook_step_kind");
    return false;
}

static void desk_pb_fill_rb_entry(const playbook_t *book, const playbook_readback_t *src,
                                  work_step *dst) {
    memset(dst, 0, sizeof *dst);
    dst->kind = WORK_STEP_WAIT;
    dst->cap_ticks = desk_pb_ticks_of(src->wait_ms);
    dst->question_code = src->qid <= WORK_QID_MAX ? src->qid : WORK_QID_READBACK_OUTCOME;
    if (src->screen_index < book->screen_count) {
        desk_pb_copy_name(dst->landmark, book->screens[src->screen_index].name,
                          book->screens[src->screen_index].name_len);
    }
}

static void desk_pb_derive_readback(const playbook_t *book, const uint8_t digest[WORK_HASH_BYTES],
                                    desk_ctl_parsed *out) {
    if (book->readback_count == 0u || book->readback_count > WORK_READBACK_STEPS_MAX) return;
    memset(&out->readback_hdr, 0, sizeof out->readback_hdr);
    memcpy(out->readback_hdr.playbook_hash, digest, WORK_HASH_BYTES);
    out->readback_hdr.max_tries = WORK_READBACK_TRIES_DEFAULT;
    out->readback_hdr.spacing_ticks = WORK_READBACK_SPACING_DEFAULT;
    out->readback_hdr.step_count = book->readback_count;
    out->readback_hdr.address_step = 0u;
    for (uint8_t idx = 0u; idx < book->readback_count; idx++) {
        desk_pb_fill_rb_entry(book, &book->readbacks[idx], &out->readback_steps[idx]);
    }
    out->has_readback = 1u;
}

static void desk_pb_mark_preview(const playbook_t *book, const playbook_step_t *src, work_step *dst) {
    if (book->gate.step_seq < PLAYBOOK_PREVIEW_MIN_GATE || src->seq + 1u != book->gate.step_seq) return;
    dst->flags |= WORK_STEP_FLAG_PREVIEW;
    dst->question_code = book->preview.qid <= WORK_QID_MAX ? book->preview.qid : WORK_QID_PREVIEW_MATCHES;
}

static bool desk_pb_fill_all_steps(const playbook_t *scratch, desk_ctl_parsed *out,
                                   desk_ctl_parse_err *err) {
    memset(out->playbook_mods, 0, sizeof out->playbook_mods);
    for (uint8_t idx = 0u; idx < scratch->step_count; idx++) {
        desk_pb_step_out target = {&out->playbook_steps[idx], &out->playbook_mods[idx]};
        if (!desk_pb_convert_step(scratch, &scratch->steps[idx], target, err)) {
            return false;
        }
        desk_pb_mark_preview(scratch, &scratch->steps[idx], &out->playbook_steps[idx]);
    }
    return true;
}

static bool desk_pb_check_hash_and_parse(const desk_pb_input *input, uint8_t digest[WORK_HASH_BYTES],
                                         desk_ctl_parse_err *err) {
    playbook_error_t pb_err = {0};
    if (!playbook_hash(input->text, digest) || memcmp(digest, input->expected_hash, WORK_HASH_BYTES) != 0) {
        desk_ctl_set_err(err, 0u, "playbook_hash_mismatch");
        return false;
    }
    if (playbook_parse(input->text, input->scratch, &pb_err) != PLAYBOOK_OK ||
        input->scratch->step_count == 0u || input->scratch->step_count > WORK_STEPS_MAX ||
        input->scratch->gate.step_seq == 0u || input->scratch->gate.step_seq > input->scratch->step_count) {
        desk_ctl_set_err(err, pb_err.line, "bad_playbook");
        return false;
    }
    return true;
}

static void desk_pb_fill_playbook_hdr(const playbook_t *book, const uint8_t digest[WORK_HASH_BYTES],
                                      desk_ctl_parsed *out) {
    memset(&out->playbook_hdr, 0, sizeof out->playbook_hdr);
    memcpy(out->playbook_hdr.playbook_hash, digest, WORK_HASH_BYTES);
    out->playbook_hdr.wait_budget_ticks = desk_pb_ticks_of(book->total_wait_ms);
    out->playbook_hdr.step_cap = book->step_count;
    out->playbook_hdr.step_count = book->step_count;
    out->playbook_hdr.gate_step = desk_ctl_u16_from_u32((uint32_t)book->gate.step_seq - 1u);
}

static bool desk_pb_input_valid(const desk_pb_input *input, const desk_ctl_parsed *out) {
    if (input == NULL || out == NULL) return false;
    return input->scratch != NULL && input->expected_hash != NULL;
}

bool desk_pb_convert_file(const desk_pb_input *input, desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    uint8_t digest[WORK_HASH_BYTES];
    if (!desk_pb_input_valid(input, out)) return false;
    if (!desk_pb_check_hash_and_parse(input, digest, err)) return false;
    desk_pb_fill_playbook_hdr(input->scratch, digest, out);
    if (!desk_pb_fill_all_steps(input->scratch, out, err)) return false;
    if (!desk_pb_landmark_is_checked(input->scratch, out, err)) return false;
    if (!desk_pb_fill_screen_checks(input->scratch, digest, out, err)) return false;
    if (!desk_pb_fill_control_checks(input->scratch, digest, out, err)) return false;
    if (!desk_pb_fill_crop_blobs(input->scratch, input->text, &out->crop_blobs, err)) return false;
    out->has_playbook = 1u;
    if (out->has_readback_ref == 0u) desk_pb_derive_readback(input->scratch, digest, out);
    return true;
}

static uint8_t desk_pb_rb_kind_code(desk_ctl_span tok) {
    static const char *const names[] = {"move", "click", "type", "upload", "key", "wait"};
    for (uint8_t idx = 0u; idx < sizeof names / sizeof names[0]; idx++) {
        size_t nlen = strlen(names[idx]);
        if (tok.len == nlen && memcmp(tok.ptr, names[idx], nlen) == 0) {
            return desk_ctl_u8_from_u32((uint32_t)idx + 1u);
        }
    }
    return 0u;
}

static bool desk_pb_rb_opt_name(desk_ctl_span tok, char dst[WORK_NAME_BYTES]) {
    memset(dst, 0, WORK_NAME_BYTES);
    if (desk_cfg_key_eq(tok, "none")) return true;
    if (!desk_ctl_site_name_ok((core_str_t){tok.ptr, tok.len})) return false;
    memcpy(dst, tok.ptr, tok.len >= WORK_NAME_BYTES ? WORK_NAME_BYTES - 1u : tok.len);
    return true;
}

static bool desk_pb_rb_header(desk_ctl_span rest, work_readback_loaded *hdr) {
    desk_ctl_span toks[READBACK_WORDS];
    uint32_t vals[READBACK_NUMBERS] = {0u, 0u, 0u};
    for (uint32_t idx = 0u; idx < READBACK_WORDS; idx++) {
        if (!desk_ctl_take_token(&rest, &toks[idx])) return false;
    }
    if (rest.len != 0u) return false;
    if (!desk_ctl_parse_hex_bytes(toks[0], hdr->playbook_hash, WORK_HASH_BYTES)) return false;
    for (uint32_t idx = 0u; idx < READBACK_NUMBERS; idx++) {
        if (!desk_ctl_parse_u32_span(toks[idx + 1u], &vals[idx])) return false;
    }
    if (vals[READBACK_TRIES] > WORK_READBACK_TRIES_MAX || vals[READBACK_SPACING] > WORK_READBACK_SPACING_MAX ||
        vals[READBACK_ADDRESS_STEP] >= WORK_READBACK_STEPS_MAX) {
        return false;
    }
    hdr->max_tries = desk_ctl_u16_from_u32(vals[READBACK_TRIES]);
    hdr->spacing_ticks = desk_ctl_u16_from_u32(vals[READBACK_SPACING]);
    hdr->address_step = desk_ctl_u16_from_u32(vals[READBACK_ADDRESS_STEP]);
    return true;
}

static bool desk_pb_rb_read_toks(desk_ctl_span rest, desk_ctl_span toks[STEP_WORDS],
                                 uint32_t nums[STEP_NUMBERS], uint8_t *out_kind) {
    for (uint32_t idx = 0u; idx < STEP_WORDS; idx++) {
        if (!desk_ctl_take_token(&rest, &toks[idx])) return false;
    }
    *out_kind = desk_pb_rb_kind_code(toks[STEP_WORD_KIND]);
    if (rest.len != 0u || *out_kind == 0u) return false;
    for (uint32_t idx = 0u; idx < STEP_NUMBERS; idx++) {
        if (!desk_ctl_parse_u32_span(toks[STEP_WORD_NUMBERS + idx], &nums[idx])) return false;
    }
    return nums[STEP_KEY] <= GUEST_KEY_MAX && nums[STEP_FLAGS] <= UINT8_MAX && nums[STEP_QUESTION] <= WORK_QID_MAX;
}

static bool desk_pb_rb_step(desk_ctl_span rest, work_step *step) {
    desk_ctl_span toks[STEP_WORDS];
    uint32_t nums[STEP_NUMBERS] = {0u, 0u, 0u, 0u, 0u, 0u};
    uint8_t kind = 0u;
    memset(step, 0, sizeof *step);
    if (!desk_pb_rb_read_toks(rest, toks, nums, &kind)) return false;
    step->kind = kind;
    step->pos_x = nums[STEP_X];
    step->pos_y = nums[STEP_Y];
    step->cap_ticks = nums[STEP_CAP];
    step->key_code = desk_ctl_u16_from_u32(nums[STEP_KEY]);
    step->flags = desk_ctl_u8_from_u32(nums[STEP_FLAGS]);
    step->question_code = desk_ctl_u8_from_u32(nums[STEP_QUESTION]);
    if (step->kind == WORK_STEP_KEY && !desk_pb_chord_sendable(step->key_code, 0u)) return false;
    return desk_pb_rb_opt_name(toks[STEP_WORD_TEXT], step->text_ref) &&
           desk_pb_rb_opt_name(toks[STEP_WORD_TARGET], step->target) &&
           desk_pb_rb_opt_name(toks[STEP_WORD_LANDMARK], step->landmark);
}

typedef struct desk_pb_rb_acc {
    work_readback_loaded *hdr;
    work_step *steps;
    uint16_t count;
    uint8_t saw_hdr;
    uint8_t reserved;
} desk_pb_rb_acc;

static bool desk_pb_rb_line(desk_ctl_span line, uint32_t line_num, desk_pb_rb_acc *acc) {
    desk_ctl_span head;
    if (!desk_ctl_take_token(&line, &head)) return false;
    if (line_num == 1u) {
        if (!desk_cfg_key_eq(head, "readback")) return false;
        acc->saw_hdr = 1u;
        return desk_pb_rb_header(line, acc->hdr);
    }
    if (acc->saw_hdr == 0u || !desk_cfg_key_eq(head, "step")) return false;
    if (acc->count >= WORK_READBACK_STEPS_MAX) return false;
    if (!desk_pb_rb_step(line, &acc->steps[acc->count])) return false;
    acc->count += 1u;
    return true;
}

static bool desk_pb_take_line(core_str_t text, size_t *pos, desk_ctl_span *out_line) {
    size_t start = *pos;
    size_t cur = start;
    if (start >= text.len) return false;
    while (cur < text.len && text.ptr[cur] != '\n') {
        unsigned char byte = (unsigned char)text.ptr[cur];
        if (core_ascii_control(byte)) return false;
        cur++;
    }
    if (cur - start == 0u || cur - start > DESK_CTL_LINE_MAX) return false;
    out_line->ptr = text.ptr + start;
    out_line->len = cur - start;
    *pos = cur < text.len ? cur + 1u : cur;
    return true;
}

static bool desk_pb_finish_readback(const desk_pb_rb_acc *acc, uint32_t line_num,
                                    desk_ctl_parse_err *err) {
    if (acc->saw_hdr == 0u || acc->count == 0u || acc->hdr->address_step >= acc->count) {
        desk_ctl_set_err(err, line_num, "bad_readback_bounds");
        return false;
    }
    return true;
}

static bool desk_pb_scan_readback(core_str_t text, desk_pb_rb_acc *acc, desk_ctl_parse_err *err) {
    size_t pos = 0u;
    uint32_t line_num = 0u;
    while (pos < text.len) {
        desk_ctl_span line;
        line_num++;
        if (!desk_pb_take_line(text, &pos, &line) || !desk_pb_rb_line(line, line_num, acc)) {
            desk_ctl_set_err(err, line_num, "bad_readback_line");
            return false;
        }
    }
    return desk_pb_finish_readback(acc, line_num, err);
}

bool desk_pb_parse_readback_file(core_str_t text, const uint8_t expected_hash[WORK_HASH_BYTES],
                                 desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    uint8_t digest[WORK_HASH_BYTES];
    desk_pb_rb_acc acc;
    if (out == NULL || expected_hash == NULL || text.len == 0u || text.len > DESK_CTL_READBACK_FILE_MAX) {
        desk_ctl_set_err(err, 0u, "readback_bad_size");
        return false;
    }
    if (!sha256_of(text.ptr, text.len, digest) || memcmp(digest, expected_hash, WORK_HASH_BYTES) != 0) {
        desk_ctl_set_err(err, 0u, "readback_hash_mismatch");
        return false;
    }
    memset(&out->readback_hdr, 0, sizeof out->readback_hdr);
    acc = (desk_pb_rb_acc){.hdr = &out->readback_hdr, .steps = out->readback_steps};
    if (!desk_pb_scan_readback(text, &acc, err)) return false;
    out->readback_hdr.step_count = acc.count;
    out->has_readback = 1u;
    return true;
}
