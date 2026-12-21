#include <string.h>

#include "lib/fmt/playbook/src/playbook_internal.h"
#include "lib/fmt/sha256/sha256.h"

_Static_assert(PLAYBOOK_HASH_BYTES == SHA256_BYTES, "hash size matches sha256");

static const char hex_digits[] = "0123456789abcdef";

bool playbook_hash(core_str_t text, uint8_t out[PLAYBOOK_HASH_BYTES]) {
    static const uint8_t empty = 0;
    if (out == NULL || (text.ptr == NULL && text.len > 0)) {
        return false;
    }
    if (text.len == 0) {
        return sha256_of(&empty, 0, out);
    }
    return sha256_of(text.ptr, text.len, out);
}

static void put_lit(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void put_hex(core_buf_t *out, const uint8_t hash[PLAYBOOK_HASH_BYTES]) {
    for (size_t idx = 0; idx < PLAYBOOK_HASH_BYTES; idx++) {
        core_buf_put_char(out, hex_digits[(hash[idx] >> 4) & 0x0Fu]);
        core_buf_put_char(out, hex_digits[hash[idx] & 0x0Fu]);
    }
}

static void put_rect(core_buf_t *out, playbook_rect_t rect) {
    core_buf_put_u64(out, rect.pos_x);
    core_buf_put_char(out, ',');
    core_buf_put_u64(out, rect.pos_y);
    core_buf_put_char(out, ',');
    core_buf_put_u64(out, rect.width);
    core_buf_put_char(out, ',');
    core_buf_put_u64(out, rect.height);
}

static bool count_in_range(uint8_t count, uint8_t limit) {
    return count > 0 && count <= limit;
}

static bool book_counts_valid(const playbook_t *book) {
    if (!count_in_range(book->host_count, PLAYBOOK_HOSTS_MAX) ||
        !count_in_range(book->precond_count, PLAYBOOK_PRECONDS_MAX) ||
        !count_in_range(book->control_count, PLAYBOOK_CONTROLS_MAX)) {
        return false;
    }
    if (!count_in_range(book->screen_count, PLAYBOOK_SCREENS_MAX) ||
        !count_in_range(book->step_count, PLAYBOOK_STEPS_MAX) ||
        !count_in_range(book->readback_count, PLAYBOOK_READBACKS_MAX)) {
        return false;
    }
    return book->landmark_screen < book->screen_count && book->name_len >= PLAYBOOK_NAME_MIN &&
           book->name_len <= PLAYBOOK_NAME_MAX;
}

static bool write_header_block(const playbook_t *book, core_buf_t *out) {
    put_lit(out, "playbook ");
    core_buf_put(out, book->name, book->name_len);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, book->format_ver);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, book->frame_width);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, book->frame_height);
    core_buf_put_char(out, '\n');
    for (uint8_t idx = 0; idx < book->host_count; idx++) {
        if (book->hosts[idx].len < PLAYBOOK_HOST_MIN || book->hosts[idx].len > PLAYBOOK_HOST_MAX) {
            return false;
        }
        put_lit(out, "host ");
        core_buf_put(out, book->hosts[idx].name, book->hosts[idx].len);
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool write_precond_landmark(const playbook_t *book, core_buf_t *out) {
    for (uint8_t idx = 0; idx < book->precond_count; idx++) {
        const char *name = playbook_precond_name(book->preconds[idx]);
        if (name == NULL) {
            return false;
        }
        put_lit(out, "precond ");
        put_lit(out, name);
        core_buf_put_char(out, '\n');
    }
    const playbook_screen_t *mark = &book->screens[book->landmark_screen];
    if (mark->name_len < PLAYBOOK_NAME_MIN || mark->name_len > PLAYBOOK_NAME_MAX) {
        return false;
    }
    put_lit(out, "landmark ");
    core_buf_put(out, mark->name, mark->name_len);
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_crop_ref(const playbook_control_t *ctrl, core_buf_t *out) {
    if (ctrl->has_crop == 0) {
        put_lit(out, "none");
        return true;
    }
    if (ctrl->crop_tol > PLAYBOOK_CROP_TOL_MAX) {
        return false;
    }
    put_hex(out, ctrl->crop_hash);
    core_buf_put_char(out, ':');
    core_buf_put_u64(out, ctrl->crop_tol);
    if (ctrl->crop_delta != 0) {
        core_buf_put_char(out, ':');
        core_buf_put_u64(out, ctrl->crop_delta);
    }
    return true;
}

static bool control_fields_valid(const playbook_control_t *ctrl) {
    return ctrl->name_len >= PLAYBOOK_NAME_MIN && ctrl->name_len <= PLAYBOOK_NAME_MAX &&
           ctrl->label_len >= PLAYBOOK_LABEL_MIN && ctrl->label_len <= PLAYBOOK_LABEL_MAX;
}

static bool write_control_prefix(const playbook_control_t *ctrl, core_buf_t *out) {
    put_lit(out, "control ");
    core_buf_put(out, ctrl->name, ctrl->name_len);
    core_buf_put_char(out, ' ');
    put_rect(out, ctrl->region);
    core_buf_put_char(out, ' ');
    return write_crop_ref(ctrl, out);
}

static bool write_one_control(const playbook_control_t *ctrl, core_buf_t *out) {
    const char *qid_name = playbook_qid_name(ctrl->fallback_qid);
    if (qid_name == NULL || !control_fields_valid(ctrl) || !write_control_prefix(ctrl, out)) {
        return false;
    }
    core_buf_put_char(out, ' ');
    put_lit(out, qid_name);
    core_buf_put_char(out, ' ');
    core_buf_put(out, ctrl->label, ctrl->label_len);
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_crop_check_args(const playbook_check_t *check, core_buf_t *out) {
    if (check->crop_tol > PLAYBOOK_CROP_TOL_MAX) {
        return false;
    }
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, check->crop_tol);
    if (check->crop_delta != 0) {
        core_buf_put_char(out, ' ');
        core_buf_put_u64(out, check->crop_delta);
    }
    return true;
}

static bool write_check_tail(const playbook_check_t *check, uint8_t kind, core_buf_t *out) {
    if (kind == PLAYBOOK_CHECK_MODEL) {
        const char *qid_name = playbook_qid_name(check->qid);
        if (qid_name == NULL || check->qid == PLAYBOOK_QID_NONE) {
            return false;
        }
        put_lit(out, qid_name);
        return true;
    }
    put_hex(out, check->hash);
    if (kind == PLAYBOOK_CHECK_CROP) {
        return write_crop_check_args(check, out);
    }
    return true;
}

static bool write_one_check(const playbook_screen_t *screen, uint8_t kind, core_buf_t *out) {
    const playbook_check_t *check = &screen->checks[kind];
    put_lit(out, "check ");
    core_buf_put(out, screen->name, screen->name_len);
    core_buf_put_char(out, ' ');
    put_lit(out, playbook_check_name(kind));
    core_buf_put_char(out, ' ');
    put_rect(out, check->region);
    core_buf_put_char(out, ' ');
    if (!write_check_tail(check, kind, out)) {
        return false;
    }
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_screens(const playbook_t *book, core_buf_t *out) {
    for (uint8_t idx = 0; idx < book->screen_count; idx++) {
        const playbook_screen_t *screen = &book->screens[idx];
        if (screen->name_len < PLAYBOOK_NAME_MIN || screen->name_len > PLAYBOOK_NAME_MAX ||
            screen->check_count == 0 || screen->check_count > PLAYBOOK_CHECKS_MAX) {
            return false;
        }
        put_lit(out, "screen ");
        core_buf_put(out, screen->name, screen->name_len);
        core_buf_put_char(out, '\n');
        for (uint8_t kind = 0; kind < PLAYBOOK_CHECKS_MAX; kind++) {
            if (screen->checks[kind].present != 0 && !write_one_check(screen, kind, out)) {
                return false;
            }
        }
    }
    return true;
}

static const char *step_arg_name(const playbook_t *book, const playbook_step_t *step) {
    if (step->kind == PLAYBOOK_STEP_MOVE || step->kind == PLAYBOOK_STEP_CLICK) {
        return step->arg_index < book->control_count ? book->controls[step->arg_index].name : NULL;
    }
    if (step->kind == PLAYBOOK_STEP_TYPE) {
        return playbook_field_name(step->arg_index);
    }
    if (step->kind == PLAYBOOK_STEP_UPLOAD) {
        return playbook_media_name(step->arg_index);
    }
    if (step->kind == PLAYBOOK_STEP_KEY) {
        return playbook_key_name(step->arg_index);
    }
    if (step->kind == PLAYBOOK_STEP_WAIT) {
        return step->arg_index < book->screen_count ? book->screens[step->arg_index].name : NULL;
    }
    return NULL;
}

static bool write_one_step(const playbook_t *book, const playbook_step_t *step, core_buf_t *out) {
    const char *kind_name = playbook_step_name(step->kind);
    const char *arg_name = step_arg_name(book, step);
    if (kind_name == NULL || arg_name == NULL || step->screen_index >= book->screen_count) {
        return false;
    }
    put_lit(out, "step ");
    core_buf_put_u64(out, step->seq);
    core_buf_put_char(out, ' ');
    put_lit(out, kind_name);
    core_buf_put_char(out, ' ');
    put_lit(out, arg_name);
    core_buf_put_char(out, ' ');
    core_buf_put(out, book->screens[step->screen_index].name, book->screens[step->screen_index].name_len);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, step->wait_ms);
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_preview_items(const playbook_preview_t *preview, core_buf_t *out) {
    for (uint8_t idx = 0; idx < preview->field_count; idx++) {
        const char *item = playbook_preview_item_name(preview->fields[idx]);
        if (item == NULL) {
            return false;
        }
        if (idx > 0) {
            core_buf_put_char(out, ',');
        }
        put_lit(out, item);
    }
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_preview(const playbook_t *book, core_buf_t *out) {
    const char *qid_name = playbook_qid_name(book->preview.qid);
    if (qid_name == NULL || book->preview.qid == PLAYBOOK_QID_NONE || book->preview.field_count == 0 ||
        book->preview.field_count > PLAYBOOK_PREVIEW_FIELDS_MAX) {
        return false;
    }
    put_lit(out, "preview ");
    put_rect(out, book->preview.region);
    core_buf_put_char(out, ' ');
    put_lit(out, qid_name);
    core_buf_put_char(out, ' ');
    return write_preview_items(&book->preview, out);
}

static bool write_gate(const playbook_t *book, core_buf_t *out) {
    const char *gate_qid = playbook_qid_name(book->gate.qid);
    if (gate_qid == NULL || book->gate.qid == PLAYBOOK_QID_NONE || book->gate.control_index >= book->control_count) {
        return false;
    }
    put_lit(out, "gate ");
    core_buf_put_u64(out, book->gate.step_seq);
    core_buf_put_char(out, ' ');
    core_buf_put(out, book->controls[book->gate.control_index].name,
                 book->controls[book->gate.control_index].name_len);
    core_buf_put_char(out, ' ');
    put_lit(out, gate_qid);
    core_buf_put_char(out, '\n');
    return true;
}

static bool write_readbacks(const playbook_t *book, core_buf_t *out) {
    for (uint8_t idx = 0; idx < book->readback_count; idx++) {
        const playbook_readback_t *rb_item = &book->readbacks[idx];
        const char *rb_qid = playbook_qid_name(rb_item->qid);
        if (rb_qid == NULL || rb_item->qid == PLAYBOOK_QID_NONE || rb_item->screen_index >= book->screen_count) {
            return false;
        }
        put_lit(out, "readback ");
        core_buf_put(out, book->screens[rb_item->screen_index].name, book->screens[rb_item->screen_index].name_len);
        core_buf_put_char(out, ' ');
        put_lit(out, rb_qid);
        core_buf_put_char(out, ' ');
        core_buf_put_u64(out, rb_item->wait_ms);
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool write_body(const playbook_t *book, core_buf_t *out) {
    for (uint8_t idx = 0; idx < book->control_count; idx++) {
        if (!write_one_control(&book->controls[idx], out)) {
            return false;
        }
    }
    if (!write_screens(book, out)) {
        return false;
    }
    for (uint8_t idx = 0; idx < book->step_count; idx++) {
        if (!write_one_step(book, &book->steps[idx], out)) {
            return false;
        }
    }
    return write_preview(book, out) && write_gate(book, out) && write_readbacks(book, out);
}

playbook_rc playbook_write(const playbook_t *book, core_buf_t *out) {
    if (book == NULL || out == NULL || !book_counts_valid(book)) {
        return PLAYBOOK_REFUSED_ARG;
    }
    if (!write_header_block(book, out) || !write_precond_landmark(book, out) || !write_body(book, out)) {
        return PLAYBOOK_REFUSED_ARG;
    }
    if (core_buf_overflow(out)) {
        return PLAYBOOK_REFUSED_BOUND;
    }
    return PLAYBOOK_OK;
}
