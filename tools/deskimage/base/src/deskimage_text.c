#include "tools/deskimage/base/deskimage_base.h"

static bool deskimage_is_lower(unsigned char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool deskimage_is_digit(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool deskimage_is_lower_hex(unsigned char byte) {
    return deskimage_is_digit(byte) || (byte >= 'a' && byte <= 'f');
}

bool deskimage_text_matches_name(core_str_t token) {
    if (token.len < DESKIMAGE_NAME_MIN_BYTES || token.len > DESKIMAGE_NAME_MAX_BYTES || token.ptr == NULL) {
        return false;
    }
    if (!deskimage_is_lower((unsigned char)token.ptr[0])) {
        return false;
    }
    for (uint32_t index = 1; index < token.len; index++) {
        unsigned char byte = (unsigned char)token.ptr[index];
        if (!deskimage_is_lower(byte) && !deskimage_is_digit(byte) && byte != '_') {
            return false;
        }
    }
    return true;
}

bool deskimage_text_matches_sha256(core_str_t token) {
    if (token.len != DESKIMAGE_SHA256_HEX_BYTES || token.ptr == NULL) {
        return false;
    }
    for (uint32_t index = 0; index < token.len; index++) {
        if (!deskimage_is_lower_hex((unsigned char)token.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool deskimage_crop_field_end(core_str_t token, uint32_t start, uint32_t *end_out) {
    uint32_t position = start;
    while (position < token.len && token.ptr[position] != ':') {
        position++;
    }
    if (position == start) {
        return false;
    }
    *end_out = position;
    return true;
}

static bool deskimage_crop_field_valid(core_str_t token, uint32_t start, uint32_t end, uint64_t limit) {
    uint64_t value = 0;
    core_str_t field = {token.ptr + start, end - start};
    if (!deskimage_text_parse_uint(field, &value)) {
        return false;
    }
    return value <= limit;
}

static bool deskimage_crop_hash_prefix(core_str_t token) {
    if (token.len <= DESKIMAGE_SHA256_HEX_BYTES || token.ptr == NULL) {
        return false;
    }
    if (token.ptr[DESKIMAGE_SHA256_HEX_BYTES] != ':') {
        return false;
    }
    return deskimage_text_matches_sha256((core_str_t){token.ptr, DESKIMAGE_SHA256_HEX_BYTES});
}

static bool deskimage_crop_tolerance_valid(core_str_t token, uint32_t start, uint32_t *end_out) {
    if (!deskimage_crop_field_end(token, start, end_out)) {
        return false;
    }
    return deskimage_crop_field_valid(token, start, *end_out, DESKIMAGE_MAX_CROP_TOLERANCE);
}

static bool deskimage_crop_delta_valid(core_str_t token, uint32_t start) {
    uint32_t end = 0;
    if (!deskimage_crop_field_end(token, start, &end) || end != token.len) {
        return false;
    }
    return deskimage_crop_field_valid(token, start, end, DESKIMAGE_MAX_CROP_DELTA);
}

bool deskimage_text_matches_crop_ref(core_str_t token) {
    core_str_t none = core_str_from_cstr("none");
    if (core_str_eq(token, none)) {
        return true;
    }
    if (!deskimage_crop_hash_prefix(token)) {
        return false;
    }
    uint32_t tolerance_start = DESKIMAGE_SHA256_HEX_BYTES + 1u;
    uint32_t tolerance_end = 0;
    if (!deskimage_crop_tolerance_valid(token, tolerance_start, &tolerance_end)) {
        return false;
    }
    if (tolerance_end == token.len) {
        return true;
    }
    return deskimage_crop_delta_valid(token, tolerance_end + 1u);
}

bool deskimage_text_matches_control_label(core_str_t token) {
    if (token.len < 1u || token.len > DESKIMAGE_LABEL_MAX_BYTES || token.ptr == NULL) {
        return false;
    }
    for (uint32_t index = 0; index < token.len; index++) {
        unsigned char byte = (unsigned char)token.ptr[index];
        if (byte < 0x20u || byte > 0x7eu) {
            return false;
        }
    }
    unsigned char first = (unsigned char)token.ptr[0];
    unsigned char last = (unsigned char)token.ptr[token.len - 1u];
    return first >= 0x21u && first <= 0x7eu && last >= 0x21u && last <= 0x7eu;
}

bool deskimage_text_matches_uint(core_str_t token) {
    if (token.len == 0u || token.ptr == NULL) {
        return false;
    }
    if (token.len > 1u && token.ptr[0] == '0') {
        return false;
    }
    for (uint32_t index = 0; index < token.len; index++) {
        if (!deskimage_is_digit((unsigned char)token.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool deskimage_text_parse_uint(core_str_t token, uint64_t *out) {
    uint64_t value = 0;
    if (!deskimage_text_matches_uint(token) || out == NULL) {
        return false;
    }
    for (uint32_t index = 0; index < token.len; index++) {
        uint64_t digit = (uint64_t)((unsigned char)token.ptr[index] - '0');
        if (value > (UINT64_MAX - digit) / 10u) {
            value = UINT64_MAX;
            continue;
        }
        value = value * 10u + digit;
    }
    *out = value;
    return true;
}

static const char *const deskimage_field_names[] = {
    "title", "short_text", "body_text", "event_date", "event_time",
    "lineup", "dress_code", "ticket_note", "event_url"
};

static const char *const deskimage_media_names[] = {
    "image_1", "image_2", "image_3", "image_4"
};

static const char *const deskimage_key_names[] = {
    "Enter", "Tab", "Shift+Tab", "Escape", "Backspace", "ArrowDown", "ArrowUp", "Space"
};

static const char *const deskimage_qid_names[] = {
    "session_alive", "no_blocker", "screen_matches", "locate_control",
    "preview_matches", "submit_ready", "readback_outcome", "choose_next_step"
};

static const char *const deskimage_precond_names[] = {
    "session_alive", "console_unlocked", "media_staged", "host_allowed"
};

static const char *const deskimage_step_kind_names[] = {
    "move", "click", "type", "upload", "key", "wait"
};

static bool deskimage_in_table(core_str_t token, const char *const *table, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(token, core_str_from_cstr(table[index]))) {
            return true;
        }
    }
    return false;
}

bool deskimage_text_is_field(core_str_t token) {
    return deskimage_in_table(token, deskimage_field_names,
                              (uint32_t)(sizeof deskimage_field_names / sizeof deskimage_field_names[0]));
}

bool deskimage_text_is_media(core_str_t token) {
    return deskimage_in_table(token, deskimage_media_names,
                              (uint32_t)(sizeof deskimage_media_names / sizeof deskimage_media_names[0]));
}

bool deskimage_text_is_key(core_str_t token) {
    return deskimage_in_table(token, deskimage_key_names,
                              (uint32_t)(sizeof deskimage_key_names / sizeof deskimage_key_names[0]));
}

bool deskimage_text_is_qid(core_str_t token) {
    return deskimage_in_table(token, deskimage_qid_names,
                              (uint32_t)(sizeof deskimage_qid_names / sizeof deskimage_qid_names[0]));
}

bool deskimage_text_is_precond(core_str_t token) {
    return deskimage_in_table(token, deskimage_precond_names,
                              (uint32_t)(sizeof deskimage_precond_names / sizeof deskimage_precond_names[0]));
}

bool deskimage_text_is_step_kind(core_str_t token) {
    return deskimage_in_table(token, deskimage_step_kind_names,
                              (uint32_t)(sizeof deskimage_step_kind_names / sizeof deskimage_step_kind_names[0]));
}

bool deskimage_text_is_preview_item(core_str_t token) {
    return deskimage_text_is_field(token) || deskimage_text_is_media(token);
}

bool deskimage_text_ascii_lower_matches(core_str_t token, const char *word) {
    return core_str_eq(token, core_str_from_cstr(word));
}
