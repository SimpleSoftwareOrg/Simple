#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/jutf8/jutf8.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static a2ui_out_scratch_t out_scratch;
static jpull_t verify_pull;
static char out_storage[A2UI_MAX_OUTBOUND_LINE + 16];

static void verify_utf8(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t pos = 0;
    while (pos < text.len) {
        size_t step = json_utf8_seq_len(bytes + pos, text.len - pos);
        if (step == 0) {
            __builtin_trap();
        }
        pos += step;
    }
}

static void check_line_framing(core_str_t line) {
    if (line.len == 0 || line.len > A2UI_MAX_OUTBOUND_LINE) {
        __builtin_trap();
    }
    if (line.ptr[line.len - 1u] != '\n' || memchr(line.ptr, '\n', line.len - 1u) != NULL) {
        __builtin_trap();
    }
    verify_utf8(line);
}

static void verify_compact(core_str_t body) {
    bool in_str = false;
    bool escaped = false;
    for (size_t index = 0; index < body.len; index++) {
        unsigned char byte = (unsigned char)body.ptr[index];
        if (in_str) {
            if (escaped) {
                escaped = false;
            } else if (byte == '\\') {
                escaped = true;
            } else if (byte == '"') {
                in_str = false;
            }
        } else if (byte == '"') {
            in_str = true;
        } else if (byte == ' ' || byte == '\t' || byte == '\r') {
            __builtin_trap();
        }
    }
}

static void verify_json_line(core_str_t line) {
    check_line_framing(line);
    core_str_t body = {line.ptr, line.len - 1u};
    verify_compact(body);
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = JSON_MAX_DEPTH;
    limits.skip_overlong = true;
    if (!jpull_init(&verify_pull, NULL, 0, &limits) || !jpull_feed(&verify_pull, body, true)) {
        __builtin_trap();
    }
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(&verify_pull, &tok);
    if (kind != JP_BEGIN_OBJ) {
        __builtin_trap();
    }
    while (kind != JP_END) {
        kind = jpull_next(&verify_pull, &tok);
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            __builtin_trap();
        }
    }
}

static a2ui_out_rc_t run_answered(core_buf_t *out, core_str_t bytes) {
    a2ui_press_t press = {0, 0};
    a2ui_press_t again;
    char filled[sizeof press.session + sizeof press.input] = {0};
    for (size_t place = 0; bytes.len > 0u && place < sizeof filled; place++) {
        filled[place] = bytes.ptr[place % bytes.len];
    }
    memcpy(&press.session, filled, sizeof press.session);
    memcpy(&press.input, filled + sizeof press.session, sizeof press.input);
    a2ui_out_rc_t status = a2ui_encode_answered(out, &press);
    if (status != A2UI_OUT_OK || !a2ui_answered_of(core_buf_str(out), &again)) {
        __builtin_trap();
    }
    if (again.session != press.session || again.input != press.input) {
        __builtin_trap();
    }
    return status;
}

static a2ui_out_rc_t run_encoder(core_buf_t *out, uint8_t tag, core_str_t first, core_str_t second) {
    core_str_t version = core_str_from_cstr("1.0");
    unsigned int mode = tag & 3u;
    if (mode == 0u) {
        return a2ui_encode_create_surface(out, version, first, second);
    }
    if (mode == 1u) {
        a2ui_update_components_t msg = {version, first, second};
        return a2ui_encode_update_components(out, &out_scratch, &msg);
    }
    if (mode == 2u) {
        a2ui_update_data_t msg = {version, first, core_str_from_cstr("/k"), (tag & 4u) != 0u, second};
        return a2ui_encode_update_data_model(out, &out_scratch, &msg);
    }
    return a2ui_encode_delete_surface(out, version, first);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2u) {
        return 0;
    }
    core_buf_t out;
    if (!core_buf_init(&out, out_storage, sizeof out_storage)) {
        __builtin_trap();
    }
    size_t rest_len = size - 2u;
    size_t split = rest_len == 0u ? 0u : (size_t)data[1] % (rest_len + 1u);
    const char *rest = (const char *)(data + 2u);
    core_str_t first = {rest, split};
    core_str_t second = {rest + split, rest_len - split};
    bool answers = (data[0] & 8u) != 0u;
    core_str_t whole = {rest, rest_len};
    a2ui_out_rc_t status = answers ? run_answered(&out, whole) : run_encoder(&out, data[0], first, second);
    if (status == A2UI_OUT_OK) {
        verify_json_line(core_buf_str(&out));
    } else if (core_buf_len(&out) != 0u) {
        __builtin_trap();
    }
    return 0;
}
