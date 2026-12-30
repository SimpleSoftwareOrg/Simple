#include "lib/view/facelist/src/face_list_clean.h"

#include "lib/fmt/jutf8/jutf8.h"

enum {
    FACE_LIST_LINE_SEP = 0x2028,
    FACE_LIST_PARA_SEP = 0x2029,
    FACE_LIST_LEAD_MASK = 0x7F,
    FACE_LIST_CONT_BITS = 6,
    FACE_LIST_CONT_MASK = 0x3F,
    FACE_LIST_ZWJ_CODE = 0x200D,
    FACE_LIST_VS16_CODE = 0xFE0F,
    FACE_LIST_KEYCAP_CODE = 0x20E3,
    FACE_LIST_SKIN_FIRST = 0x1F3FB,
    FACE_LIST_SKIN_LAST = 0x1F3FF,
    FACE_LIST_FLAG_FIRST = 0x1F1E6,
    FACE_LIST_FLAG_LAST = 0x1F1FF,
    FACE_LIST_TAG_FIRST = 0xE0020,
    FACE_LIST_TAG_LAST = 0xE007F
};

static const uint32_t face_list_clean_quotes[] = {
    0x0022u, 0x00ABu, 0x00BBu, 0x201Cu, 0x201Du, 0x201Eu, 0x201Fu,
    0x275Du, 0x275Eu, 0x301Du, 0x301Eu, 0x301Fu, 0xFF02u
};

static uint32_t face_list_clean_code_point(const unsigned char *bytes, size_t size) {
    if (size == 1) {
        return bytes[0];
    }
    uint32_t value = (uint32_t)(bytes[0] & (FACE_LIST_LEAD_MASK >> size));
    for (size_t step = 1; step < size; step++) {
        value = (value << FACE_LIST_CONT_BITS) | (uint32_t)(bytes[step] & FACE_LIST_CONT_MASK);
    }
    return value;
}

static bool face_list_clean_is_quote(uint32_t code) {
    size_t count = sizeof face_list_clean_quotes / sizeof face_list_clean_quotes[0];
    for (size_t index = 0; index < count; index++) {
        if (face_list_clean_quotes[index] == code) {
            return true;
        }
    }
    return false;
}

static bool face_list_clean_is_break(uint32_t code) {
    if (code <= FACE_LIST_SPACE_BYTE || code == FACE_LIST_DELETE_BYTE) {
        return true;
    }
    if (code >= FACE_LIST_CTRL_FIRST && code <= FACE_LIST_CTRL_LAST) {
        return true;
    }
    return code == FACE_LIST_LINE_SEP || code == FACE_LIST_PARA_SEP;
}

static bool face_list_clean_is_drop_mark(uint32_t code) {
    return code == '{' || code == '}' || code == FACE_LIST_ELLIPSIS_CODE;
}

static face_list_kind face_list_clean_classify(const unsigned char *bytes, size_t length, size_t place, bool keep_marks) {
    size_t taken = json_utf8_seq_len(bytes + place, length - place);
    uint32_t code = face_list_clean_code_point(bytes + place, taken);
    if (face_list_clean_is_break(code)) {
        return FACE_LIST_SPACE;
    }
    if (!keep_marks && face_list_clean_is_quote(code)) {
        return FACE_LIST_QUOTE;
    }
    if (!keep_marks && face_list_clean_is_drop_mark(code)) {
        return FACE_LIST_LEFT_OUT;
    }
    if (json_utf8_hidden(bytes + place, taken)) {
        return json_utf8_in_emoji(bytes, length, place) ? FACE_LIST_SEEN : FACE_LIST_LEFT_OUT;
    }
    return FACE_LIST_SEEN;
}

face_list_sign face_list_read_sign(core_str_t text, size_t place, bool keep_marks) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t taken = json_utf8_seq_len(bytes + place, text.len - place);
    face_list_sign sign = {.bytes = {.ptr = text.ptr + place, .len = taken == 0 ? 1 : taken}, .kind = FACE_LIST_BROKEN};
    if (taken == 0) {
        return sign;
    }
    sign.code = face_list_clean_code_point(bytes + place, taken);
    sign.kind = face_list_clean_classify(bytes, text.len, place, keep_marks);
    return sign;
}

static bool face_list_clean_in_range(uint32_t code, uint32_t first, uint32_t last) {
    return code >= first && code <= last;
}

static bool face_list_clean_is_joiner(uint32_t code) {
    if (code == FACE_LIST_ZWJ_CODE || code == FACE_LIST_VS16_CODE || code == FACE_LIST_KEYCAP_CODE) {
        return true;
    }
    if (face_list_clean_in_range(code, FACE_LIST_SKIN_FIRST, FACE_LIST_SKIN_LAST)) {
        return true;
    }
    return face_list_clean_in_range(code, FACE_LIST_TAG_FIRST, FACE_LIST_TAG_LAST);
}

bool face_list_sign_is_flag(uint32_t code) {
    return face_list_clean_in_range(code, FACE_LIST_FLAG_FIRST, FACE_LIST_FLAG_LAST);
}

bool face_list_sign_joins(uint32_t prev_code, face_list_sign sign, bool flag_odd) {
    if (sign.kind != FACE_LIST_SEEN || prev_code == 0) {
        return false;
    }
    if (prev_code == FACE_LIST_ZWJ_CODE || face_list_clean_is_joiner(sign.code)) {
        return true;
    }
    return flag_odd && face_list_sign_is_flag(sign.code);
}
