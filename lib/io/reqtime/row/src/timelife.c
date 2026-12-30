#include "lib/io/reqtime/row/timelife.h"

#include <string.h>

static const char OTHER[] = "other";

static const char *const KINDS[TIMELIFE_KINDS] = {
    [TIMELIFE_START] = "start", [TIMELIFE_STOP] = "stop", [TIMELIFE_SWITCH] = "switch",
    [TIMELIFE_VERSION] = "version", [TIMELIFE_SIZE] = "size",
};

static bool digit_allowed(uint8_t digit) {
    return (digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f');
}

core_str_t timelife_text(const char *digits) {
    size_t count = 0;
    while (count < TIMELIFE_DIGITS && digits[count] != '\0') count++;
    return (core_str_t){digits, count};
}

static bool digits_sound(const char *digits) {
    const uint8_t *signs = (const void *)digits;
    core_str_t text = timelife_text(digits);
    for (size_t place = 0; place < text.len; place++) {
        if (!digit_allowed(signs[place])) return false;
    }
    return text.len == 0 || text.len == TIMELIFE_DIGITS;
}

void timelife_digits(char *digits, core_str_t digest) {
    memset(digits, 0, TIMELIFE_DIGITS);
    if (digest.len < TIMELIFE_DIGITS) return;
    memcpy(digits, digest.ptr, TIMELIFE_DIGITS);
    if (!digits_sound(digits)) memset(digits, 0, TIMELIFE_DIGITS);
}

timerow timelife_row(const timelife *life) {
    timerow row;
    memcpy(&row, life, sizeof row);
    return row;
}

bool timelife_read(const unsigned char *bytes, timelife *life) {
    timerow row;
    timelife found;
    if (!timerow_whole(bytes, TIMEROW_LAYOUT_LIFE, &row)) return false;
    memcpy(&found, &row, sizeof found);
    if (found.kind == 0 || found.kind >= TIMELIFE_KINDS || found.ended == 0 || found.ended >= TIMEROW_ENDS) return false;
    if (!digits_sound(found.host) || !digits_sound(found.application) || !digits_sound(found.before)) return false;
    *life = found;
    return true;
}

const char *timelife_kind_name(uint8_t kind) {
    return kind < TIMELIFE_KINDS && KINDS[kind] != NULL ? KINDS[kind] : OTHER;
}
