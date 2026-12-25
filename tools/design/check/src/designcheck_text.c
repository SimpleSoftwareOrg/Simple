#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

static bool is_c1_control(core_str_t text, size_t index) {
    if (index + 1u >= text.len) return false;
    unsigned char lead = (unsigned char)text.ptr[index];
    unsigned char next = (unsigned char)text.ptr[index + 1u];
    return lead == 0xc2u && next >= 0x80u && next <= 0x9fu;
}

static size_t put_json_one(core_buf_t *into, core_str_t text, size_t index) {
    unsigned char byte = (unsigned char)text.ptr[index];
    if (is_c1_control(text, index)) {
        core_buf_put_char(into, ' ');
        return 2u;
    }
    if (byte < 0x20u || byte == 0x7fu) {
        core_buf_put_char(into, ' ');
        return 1u;
    }
    if (byte == '"' || byte == '\\') core_buf_put_char(into, '\\');
    core_buf_put_char(into, text.ptr[index]);
    return 1u;
}

void designcheck_put_safe(core_buf_t *into, core_str_t text) {
    size_t index = 0;
    while (index < text.len) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (is_c1_control(text, index)) {
            core_buf_put_char(into, ' ');
            index += 2u;
        } else if (byte < 0x20u || byte == 0x7fu) {
            core_buf_put_char(into, ' ');
            index += 1u;
        } else {
            core_buf_put_char(into, text.ptr[index]);
            index += 1u;
        }
    }
}

void designcheck_put_hex(core_buf_t *into, const uint8_t hash[DESIGNFORM_HASH_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < DESIGNFORM_HASH_BYTES; index++) {
        uint32_t value = hash[index];
        core_buf_put_char(into, digits[(value >> 4u) & 0x0fu]);
        core_buf_put_char(into, digits[value & 0x0fu]);
    }
}

void designcheck_put_json_str(core_buf_t *into, core_str_t text) {
    size_t index = 0;
    core_buf_put_char(into, '"');
    while (index < text.len) index += put_json_one(into, text, index);
    core_buf_put_char(into, '"');
}

uint32_t designcheck_u32(size_t value) {
    return value > UINT32_MAX ? UINT32_MAX : (uint32_t)(value & UINT32_MAX);
}

static void copy_safe_buf(char *dest, size_t cap, core_str_t text) {
    core_buf_t buf;
    if (!core_buf_init(&buf, dest, cap)) return;
    designcheck_put_safe(&buf, text);
}

void designcheck_set_error(designcheck_state *state, designcheck_place where, const char *rule, core_str_t message) {
    if (state->error_count > 0u) return;
    size_t name_len = where.file.len < DESIGNCHECK_PATH_BYTES - 1u ? where.file.len : DESIGNCHECK_PATH_BYTES - 1u;
    copy_safe_buf(state->error_file, sizeof state->error_file, (core_str_t){where.file.ptr, name_len});
    state->error.file = core_str_from_cstr(state->error_file);
    state->error.line = where.line;
    state->error.rule = rule;
    copy_safe_buf(state->error.message, sizeof state->error.message, message);
    state->error_count = 1u;
}

void designcheck_add_finding(designcheck_state *state, designcheck_place where, const char *rule, core_str_t message) {
    if (state->finding_count >= DESIGNCHECK_FINDINGS) {
        state->finding_count++;
        return;
    }
    designcheck_finding *slot = &state->findings[state->finding_count++];
    slot->file = where.file;
    slot->line = where.line;
    slot->rule = rule;
    copy_safe_buf(slot->message, sizeof slot->message, message);
}

uint32_t designcheck_not_shown(const designcheck_state *state) {
    if (state == NULL) return 0u;
    uint32_t over = state->finding_count > DESIGNCHECK_FINDINGS ? state->finding_count - DESIGNCHECK_FINDINGS : 0u;
    return state->fit_cut + over;
}

void designcheck_add_finding_text(designcheck_state *state, designcheck_place where, const char *rule, const char *message) {
    designcheck_add_finding(state, where, rule, core_str_from_cstr(message));
}
