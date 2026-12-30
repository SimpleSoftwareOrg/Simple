#include <string.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"

static bool desk_st_find_updated(core_str_t text, int64_t *out_sec) {
    static const char key[] = "updated_utc=";
    size_t key_len = sizeof key - 1u;
    size_t pos = 0u;
    while (pos < text.len) {
        size_t start = pos;
        while (pos < text.len && text.ptr[pos] != '\n') pos++;
        if (pos - start > key_len && memcmp(text.ptr + start, key, key_len) == 0) {
            desk_ctl_span val = {text.ptr + start + key_len, pos - start - key_len};
            return desk_ctl_parse_i64_span(val, out_sec) && *out_sec >= 0;
        }
        if (pos < text.len) pos++;
    }
    return false;
}

static bool desk_st_stale_msg(int64_t updated, core_buf_t *out_msg) {
    core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=stale\n"));
    desk_st_put_i64(out_msg, "updated_utc", updated);
    return false;
}

bool desk_ctl_eval_status_text(core_str_t text, int64_t now_utc_s, uint32_t max_age_s,
                               core_buf_t *out_msg) {
    int64_t updated = 0;
    if (out_msg == NULL) return false;
    if (text.ptr == NULL || text.len == 0u) {
        core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=missing\n"));
        return false;
    }
    if (!desk_st_find_updated(text, &updated)) {
        core_buf_put_str(out_msg, core_str_from_cstr("worker=not_running\nreason=bad_file\n"));
        return false;
    }
    if (now_utc_s < 0 || (now_utc_s > updated && (uint64_t)(now_utc_s - updated) > max_age_s)) {
        return desk_st_stale_msg(updated, out_msg);
    }
    core_buf_put_str(out_msg, core_str_from_cstr("worker=running\n"));
    core_buf_put_str(out_msg, text);
    if (text.ptr[text.len - 1u] != '\n') core_buf_put_char(out_msg, '\n');
    return true;
}
