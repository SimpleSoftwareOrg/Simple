#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_pieces/knowhow_pieces.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint8_t knowhow_pieces_fuzz_mapped[4096];
static uint8_t knowhow_pieces_fuzz_cover_steps[4096];
static uint8_t knowhow_pieces_fuzz_cover_body[4096];
static knowhow_piece knowhow_pieces_fuzz_first[4096];
static char knowhow_pieces_fuzz_full[802];
static char knowhow_pieces_fuzz_part[802];

static void knowhow_pieces_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool knowhow_pieces_fuzz_blank(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

static bool knowhow_pieces_fuzz_allowed_gap(unsigned char byte) {
    if (knowhow_pieces_fuzz_blank(byte)) {
        return true;
    }
    if (byte >= '0' && byte <= '9') {
        return true;
    }
    return byte == '#' || byte == '-' || byte == '*' || byte == '+' || byte == '.';
}

static bool knowhow_pieces_fuzz_utf8_three(unsigned char lead, unsigned char second) {
    if (lead == 0xE0u && second < 0xA0u) {
        return false;
    }
    if (lead == 0xEDu && second > 0x9Fu) {
        return false;
    }
    return true;
}

static bool knowhow_pieces_fuzz_utf8_four(unsigned char lead, unsigned char second) {
    if (lead == 0xF0u && second < 0x90u) {
        return false;
    }
    if (lead == 0xF4u && second > 0x8Fu) {
        return false;
    }
    return true;
}

static bool knowhow_pieces_fuzz_utf8_range(unsigned char lead, unsigned char second, size_t extra) {
    if (extra == 2) {
        return knowhow_pieces_fuzz_utf8_three(lead, second);
    }
    if (extra == 3) {
        return knowhow_pieces_fuzz_utf8_four(lead, second);
    }
    return true;
}

static size_t knowhow_pieces_fuzz_utf8_extra(unsigned char lead) {
    if ((lead & 0xE0u) == 0xC0u && lead >= 0xC2u) {
        return 1;
    }
    if ((lead & 0xF0u) == 0xE0u) {
        return 2;
    }
    if ((lead & 0xF8u) == 0xF0u && lead <= 0xF4u) {
        return 3;
    }
    return 0;
}

static bool knowhow_pieces_fuzz_utf8_step(const uint8_t *bytes, size_t len, size_t *pos) {
    unsigned char lead = bytes[*pos];
    if (lead < 0x80u) {
        (*pos)++;
        return true;
    }
    size_t extra = knowhow_pieces_fuzz_utf8_extra(lead);
    if (extra == 0 || *pos + extra >= len) {
        return false;
    }
    for (size_t step = 1; step <= extra; step++) {
        if ((bytes[*pos + step] & 0xC0u) != 0x80u) {
            return false;
        }
    }
    if (!knowhow_pieces_fuzz_utf8_range(lead, bytes[*pos + 1], extra)) {
        return false;
    }
    *pos += extra + 1;
    return true;
}

static bool knowhow_pieces_fuzz_valid_utf8(const char *data, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        if (!knowhow_pieces_fuzz_utf8_step((const uint8_t *)data, len, &pos)) {
            return false;
        }
    }
    return true;
}

static void knowhow_pieces_fuzz_check_piece(core_str_t slice, uint8_t *cover, const knowhow_piece *piece, bool utf8) {
    knowhow_pieces_fuzz_require(piece->bytes >= 1 && piece->bytes <= 800);
    knowhow_pieces_fuzz_require(piece->start <= slice.len && piece->bytes <= slice.len - piece->start);
    knowhow_pieces_fuzz_require(!knowhow_pieces_fuzz_blank((unsigned char)slice.ptr[piece->start]));
    knowhow_pieces_fuzz_require(!knowhow_pieces_fuzz_blank((unsigned char)slice.ptr[piece->start + piece->bytes - 1]));
    if (utf8) {
        knowhow_pieces_fuzz_require(knowhow_pieces_fuzz_valid_utf8(slice.ptr + piece->start, piece->bytes));
    }
    memset(cover + piece->start, 1, piece->bytes);
}

static void knowhow_pieces_fuzz_check_gaps(core_str_t steps, core_str_t body) {
    for (size_t idx = 0; idx < steps.len; idx++) {
        knowhow_pieces_fuzz_require(knowhow_pieces_fuzz_cover_steps[idx] || knowhow_pieces_fuzz_blank((unsigned char)steps.ptr[idx]));
    }
    for (size_t idx = 0; idx < body.len; idx++) {
        knowhow_pieces_fuzz_require(knowhow_pieces_fuzz_cover_body[idx] || knowhow_pieces_fuzz_allowed_gap((unsigned char)body.ptr[idx]));
    }
}

static void knowhow_pieces_fuzz_replay(core_str_t steps, core_str_t body, size_t count, bool first_cut) {
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, steps, body);
    size_t replay = 0;
    while (knowhow_pieces_next(&walk, &piece)) {
        knowhow_pieces_fuzz_require(replay < count);
        knowhow_pieces_fuzz_require(memcmp(&piece, &knowhow_pieces_fuzz_first[replay], sizeof piece) == 0);
        replay++;
    }
    knowhow_pieces_fuzz_require(replay == count && knowhow_pieces_cut(&walk) == first_cut);
}

typedef struct knowhow_pieces_fuzz_tracker {
    size_t count;
    size_t prev_step;
    size_t prev_body;
    bool seen_body;
    bool steps_utf8;
    bool body_utf8;
    uint8_t reserved[5];
} knowhow_pieces_fuzz_tracker;

static void knowhow_pieces_fuzz_record(knowhow_pieces_fuzz_tracker *tracker, core_str_t steps,
                                       core_str_t body, const knowhow_piece *piece) {
    knowhow_pieces_fuzz_require(tracker->count < 4096);
    knowhow_pieces_fuzz_require(piece->kind >= 1 && piece->kind <= 4);
    if (piece->kind == KNOWHOW_PIECE_STEP) {
        knowhow_pieces_fuzz_require(!tracker->seen_body && piece->start >= tracker->prev_step);
        knowhow_pieces_fuzz_check_piece(steps, knowhow_pieces_fuzz_cover_steps, piece, tracker->steps_utf8);
        tracker->prev_step = piece->start + piece->bytes;
    } else {
        tracker->seen_body = true;
        knowhow_pieces_fuzz_require(piece->start >= tracker->prev_body);
        knowhow_pieces_fuzz_check_piece(body, knowhow_pieces_fuzz_cover_body, piece, tracker->body_utf8);
        tracker->prev_body = piece->start + piece->bytes;
    }
    knowhow_pieces_fuzz_first[tracker->count] = *piece;
    tracker->count++;
}

static void knowhow_pieces_fuzz_check_walk(core_str_t steps, core_str_t body) {
    knowhow_pieces_fuzz_tracker tracker = {
        .steps_utf8 = knowhow_pieces_fuzz_valid_utf8(steps.ptr, steps.len),
        .body_utf8 = knowhow_pieces_fuzz_valid_utf8(body.ptr, body.len),
    };
    memset(knowhow_pieces_fuzz_cover_steps, 0, steps.len);
    memset(knowhow_pieces_fuzz_cover_body, 0, body.len);
    knowhow_pieces walk;
    knowhow_piece piece = {0};
    knowhow_pieces_open(&walk, steps, body);
    while (knowhow_pieces_next(&walk, &piece)) {
        knowhow_pieces_fuzz_record(&tracker, steps, body, &piece);
    }
    bool first_cut = knowhow_pieces_cut(&walk);
    knowhow_pieces_fuzz_check_gaps(steps, body);
    knowhow_pieces_fuzz_replay(steps, body, tracker.count, first_cut);
}

static void knowhow_pieces_fuzz_check_plain(core_str_t source, size_t room) {
    bool source_utf8 = knowhow_pieces_fuzz_valid_utf8(source.ptr, source.len);
    size_t full_room = source.len > 800 ? 800 : source.len;
    size_t clamped_room = room > full_room ? full_room : room;
    knowhow_pieces_fuzz_full[full_room] = 0x5A;
    size_t full_len = knowhow_pieces_plain(source, knowhow_pieces_fuzz_full, full_room);
    knowhow_pieces_fuzz_require((unsigned char)knowhow_pieces_fuzz_full[full_room] == 0x5A);
    knowhow_pieces_fuzz_require(full_len <= source.len && full_len <= full_room);
    if (source_utf8) {
        knowhow_pieces_fuzz_require(knowhow_pieces_fuzz_valid_utf8(knowhow_pieces_fuzz_full, full_len));
    }
    knowhow_pieces_fuzz_part[clamped_room] = 0x5A;
    size_t part_len = knowhow_pieces_plain(source, knowhow_pieces_fuzz_part, clamped_room);
    knowhow_pieces_fuzz_require((unsigned char)knowhow_pieces_fuzz_part[clamped_room] == 0x5A);
    knowhow_pieces_fuzz_require(part_len <= full_len && part_len <= clamped_room);
    knowhow_pieces_fuzz_require(memcmp(knowhow_pieces_fuzz_part, knowhow_pieces_fuzz_full, part_len) == 0);
    if (source_utf8) {
        knowhow_pieces_fuzz_require(knowhow_pieces_fuzz_valid_utf8(knowhow_pieces_fuzz_part, part_len));
    }
}

static void knowhow_pieces_fuzz_map(const uint8_t *data, size_t len) {
    static const unsigned char table[16] = {
        '\n', '#', '-', '*', '+', '.', ' ', '`', '[', ']', '(', ')', '0', '1', '\r', '_'
    };
    for (size_t idx = 0; idx < len; idx++) {
        knowhow_pieces_fuzz_mapped[idx] = (data[idx] & 0x80u) != 0 ? table[data[idx] & 0x0Fu] : data[idx];
    }
}

static void knowhow_pieces_fuzz_run_bytes(const uint8_t *bytes, size_t len, size_t split, size_t room) {
    core_str_t steps = {(const char *)bytes, split};
    core_str_t body = {(const char *)(bytes + split), len - split};
    knowhow_pieces_fuzz_check_walk(steps, body);
    size_t plain_len = len > 800 ? 800 : len;
    knowhow_pieces_fuzz_check_plain((core_str_t){(const char *)bytes, plain_len}, room);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) {
        return 0;
    }
    size_t clamped = size > 4096 ? 4096 : size;
    size_t split = clamped > 1 ? data[0] % clamped : 0;
    size_t room = clamped > 2 ? (size_t)data[1] * 4 : clamped;
    knowhow_pieces_fuzz_run_bytes(data, clamped, split, room);
    knowhow_pieces_fuzz_map(data, clamped);
    knowhow_pieces_fuzz_run_bytes(knowhow_pieces_fuzz_mapped, clamped, split, room);
    return 0;
}
