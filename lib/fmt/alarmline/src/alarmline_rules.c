#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/alarmline/src/alarmline_rules.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    FIRST_PRINTED = 0x20,
    DELETE_SIGN = 0x7F,
    LAST_CONTROL_LEAD = 0xC2,
    FIRST_AFTER_CONTROL = 0xA0
};

static bool is_letter(uint8_t sign) {
    return sign >= 'a' && sign <= 'z';
}

static bool is_name_sign(uint8_t sign) {
    return is_letter(sign) || (sign >= '0' && sign <= '9') || sign == '-' || sign == '_';
}

bool alarmline_name_ok(core_str_t name) {
    const uint8_t *signs = (const uint8_t *)name.ptr;
    if (signs == NULL || name.len == 0u || name.len > ALARMLINE_NAME_MOST) return false;
    if (!is_letter(signs[0])) return false;
    for (size_t place = 1; place < name.len; place++) {
        if (!is_name_sign(signs[place])) return false;
    }
    return true;
}

static bool is_control(const unsigned char *here, size_t length) {
    if (length == UTF8_MULTIBYTE_MIN_LENGTH) return here[0] == LAST_CONTROL_LEAD && here[1] < FIRST_AFTER_CONTROL;
    return here[0] < FIRST_PRINTED || here[0] == DELETE_SIGN;
}

bool alarmline_text_ok(core_str_t text, size_t least, size_t most) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    if (text.len < least || text.len > most) return false;
    if (text.len > 0u && bytes == NULL) return false;
    while (place < text.len) {
        size_t length = json_utf8_seq_len(bytes + place, text.len - place);
        if (length == 0u || is_control(bytes + place, length)) return false;
        place += length;
    }
    return true;
}

bool alarmline_ok(const alarmline *alarm) {
    return alarmline_name_ok(alarm->kind)
        && alarmline_text_ok(alarm->subject, 1u, ALARMLINE_SUBJECT_MOST)
        && alarmline_text_ok(alarm->title, 1u, ALARMLINE_TITLE_MOST)
        && alarmline_text_ok(alarm->words, 0u, ALARMLINE_WORDS_MOST);
}
