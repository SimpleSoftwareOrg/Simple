#include "lib/io/reqtime/row/timerow.h"

#include <string.h>

enum { HALF_BITS = 4, HALF_SIGNS = 16 };

static const char OTHER[] = "other";

static const char *const KINDS[TIMEROW_KINDS] = {
    [TIMEROW_CALL] = "call", [TIMEROW_PAGE] = "page", [TIMEROW_PRESS] = "press", [TIMEROW_PICTURE] = "picture",
    [TIMEROW_MEASUREMENT] = "measurement", [TIMEROW_FILE] = "file", [TIMEROW_MEDIA] = "media", [TIMEROW_HOOK] = "hook",
    [TIMEROW_KEYS] = "keys", [TIMEROW_TURN] = "turn", [TIMEROW_AHEAD] = "ahead",
};

static const char *const ENDS[TIMEROW_ENDS] = {
    [TIMEROW_WHOLE] = "whole", [TIMEROW_CUT] = "cut", [TIMEROW_UNANSWERED] = "unanswered", [TIMEROW_UNKNOWN] = "unknown",
};

static uint32_t sum_of(const timerow *row) {
    static const uint32_t HALVES[HALF_SIGNS] = {
        0x00000000, 0x105ec76f, 0x20bd8ede, 0x30e349b1, 0x417b1dbc, 0x5125dad3, 0x61c69362, 0x7198540d,
        0x82f63b78, 0x92a8fc17, 0xa24bb5a6, 0xb21572c9, 0xc38d26c4, 0xd3d3e1ab, 0xe330a81a, 0xf36e6f75,
    };
    unsigned char bytes[sizeof *row];
    uint32_t sum = UINT32_MAX;
    memcpy(bytes, row, sizeof bytes);
    for (size_t place = 0; place < offsetof(timerow, check); place++) {
        sum ^= bytes[place];
        sum = sum >> HALF_BITS ^ HALVES[sum % HALF_SIGNS];
        sum = sum >> HALF_BITS ^ HALVES[sum % HALF_SIGNS];
    }
    return ~sum;
}

static bool sign_allowed(uint8_t sign) {
    if (sign >= 'a' && sign <= 'z') return true;
    if (sign >= '0' && sign <= '9') return true;
    return sign == '.' || sign == '_' || sign == '-' || sign == '/';
}

static bool name_allowed(core_str_t name) {
    const uint8_t *signs = (const void *)name.ptr;
    for (size_t index = 0; index < name.len; index++) {
        if (!sign_allowed(signs[index])) return false;
    }
    return true;
}

void timerow_name(timerow *row, core_str_t name) {
    core_str_t kept = name_allowed(name) ? name : core_str_from_cstr(OTHER);
    uint8_t bytes = 0;
    memset(row->name, 0, sizeof row->name);
    while (bytes < TIMEROW_NAME_BYTES && bytes < kept.len) {
        row->name[bytes] = kept.ptr[bytes];
        bytes++;
    }
    row->name_bytes = bytes;
}

void timerow_seal_as(timerow *row, uint16_t layout) {
    row->mark = TIMEROW_MARK;
    row->layout = layout;
    row->check = sum_of(row);
}

void timerow_seal(timerow *row) {
    timerow_seal_as(row, TIMEROW_LAYOUT);
}

static bool row_sound(const timerow *row) {
    if (row->kind == 0 || row->kind >= TIMEROW_KINDS || row->ended == 0 || row->ended >= TIMEROW_ENDS) return false;
    if (row->name_bytes > TIMEROW_NAME_BYTES || row->failed > 1) return false;
    return name_allowed((core_str_t){row->name, row->name_bytes});
}

bool timerow_whole(const unsigned char *bytes, uint16_t layout, timerow *row) {
    timerow found;
    memcpy(&found, bytes, sizeof found);
    if (found.mark != TIMEROW_MARK || found.layout != layout || found.check != sum_of(&found)) return false;
    *row = found;
    return true;
}

bool timerow_read(const unsigned char *bytes, timerow *row) {
    timerow found;
    if (!timerow_whole(bytes, TIMEROW_LAYOUT, &found) || !row_sound(&found)) return false;
    *row = found;
    return true;
}

const char *timerow_kind_name(uint8_t kind) {
    return kind < TIMEROW_KINDS && KINDS[kind] != NULL ? KINDS[kind] : OTHER;
}

const char *timerow_end_name(uint8_t ended) {
    return ended < TIMEROW_ENDS && ENDS[ended] != NULL ? ENDS[ended] : OTHER;
}
