#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/listframe/src/listframe_internal.h"

enum { LISTFRAME_LEAST_PRINTED = 32, LISTFRAME_DELETE_BYTE = 127, LISTFRAME_ABOVE_BYTES = 2 };

static bool listframe_place_sound(uint64_t place) {
    return place == 0u || (place >= LISTFRAME_FILE_HEAD_BYTES && place % LISTFRAME_PLACE_STEP == 0u && place <= INT64_MAX);
}

static bool listframe_rest_sound(uint64_t whole, uint64_t begin, uint32_t count) {
    return whole <= INT64_MAX && begin <= whole && count <= whole - begin;
}

static bool listframe_who_sound(const listframe_sign *sign) {
    return sign->cluster > 0u && sign->list > 0u && sign->disk > 0u && sign->machine > 0u && sign->machine <= LISTFRAME_MACHINES;
}

static bool listframe_far_sound(const listframe_sign *sign) {
    return listframe_place_sound(sign->end) && listframe_place_sound(sign->past) && listframe_place_sound(sign->sums_place) &&
           sign->past <= sign->end && sign->sums_place <= sign->past && (sign->group > 0u) == (sign->end > LISTFRAME_FILE_HEAD_BYTES) &&
           (sign->group > 0u || sign->group_crc == 0u);
}

static bool listframe_sums_sound(const listframe_sign *sign) {
    bool good = sign->sum_count <= LISTFRAME_SYSTEMS && (sign->sum_count > 0u) == (sign->sums_place > 0u);
    for (uint32_t index = sign->sum_count; index < LISTFRAME_SYSTEMS; index++) {
        good = good && sign->sums[index] == 0u;
    }
    return good;
}

static bool listframe_crash_none(const listframe_crash *crash) {
    return crash->system == 0u && crash->kind == 0u && crash->length == 0u && crash->cluster == 0u && crash->writer == 0u &&
           crash->number == 0u && crash->place == 0u && crash->digest == 0u;
}

static bool listframe_crash_record(const listframe_crash *crash) {
    return listframe_place_sound(crash->place) && crash->place > 0u && crash->length == 0u && crash->digest == 0u;
}

static bool listframe_crash_sound(const listframe_crash *crash) {
    if (crash->times == 0u) {
        return listframe_crash_none(crash);
    }
    if (crash->system == 0u || crash->length > LISTFRAME_EVENT_BYTES || (crash->cluster > 0u) != (crash->writer > 0u)) {
        return false;
    }
    return crash->number > 0u ? listframe_crash_record(crash) : crash->place == 0u && crash->writer == 0u;
}

bool listframe_sign_sound(const listframe *frame) {
    const listframe_sign *sign = &frame->body.sign;
    return listframe_who_sound(sign) && listframe_far_sound(sign) && listframe_sums_sound(sign) && listframe_crash_sound(&sign->crash);
}

static bool listframe_group_sound(const listframe_piece *piece) {
    return piece->list > 0u && listframe_place_sound(piece->place) && (piece->place > 0u || piece->whole == LISTFRAME_FILE_HEAD_BYTES) &&
           piece->whole >= LISTFRAME_GROUP_LEAST && piece->whole <= LISTFRAME_GROUP_MOST && piece->whole % LISTFRAME_PLACE_STEP == 0u &&
           piece->place <= (uint64_t)INT64_MAX - piece->whole;
}

bool listframe_piece_sound(const listframe *frame) {
    const listframe_piece *piece = &frame->body.piece;
    uint32_t rest = piece->whole - piece->begin;
    uint32_t want = rest < LISTFRAME_PIECE_BYTES ? rest : LISTFRAME_PIECE_BYTES;
    return listframe_group_sound(piece) && piece->begin % LISTFRAME_PIECE_BYTES == 0u && piece->begin < piece->whole && frame->count == want;
}

bool listframe_stored_sound(const listframe *frame) {
    const listframe_stored *stored = &frame->body.stored;
    return stored->list > 0u && listframe_place_sound(stored->place) && stored->answer >= LISTFRAME_FITS && stored->answer <= LISTFRAME_FULL;
}

bool listframe_ask_sound(const listframe *frame) {
    return frame->body.ask.begin <= INT64_MAX;
}

bool listframe_part_sound(const listframe *frame) {
    const listframe_part *part = &frame->body.part;
    return listframe_rest_sound(part->whole, part->begin, frame->count) && (frame->count > 0u || part->whole == 0u);
}

static bool listframe_open_sound(const listframe *frame) {
    static const unsigned char zeros[LISTFRAME_DIGEST_BYTES];
    return frame->count > 0u && memcmp(frame->body.tail.digest, zeros, sizeof zeros) == 0;
}

bool listframe_tail_sound(const listframe *frame) {
    const listframe_tail *tail = &frame->body.tail;
    if (tail->generation == 0u || tail->last > 1u || !listframe_rest_sound(tail->whole, tail->begin, frame->count)) {
        return false;
    }
    return tail->last == 0u ? listframe_open_sound(frame) : frame->count == tail->whole - tail->begin;
}

bool listframe_tail_at_sound(const listframe *frame) {
    const listframe_tail_at *tail_at = &frame->body.tail_at;
    return tail_at->generation > 0u && tail_at->answer >= LISTFRAME_TAIL_FITS && tail_at->answer <= LISTFRAME_TAIL_DIFFERS &&
           tail_at->begin <= INT64_MAX;
}

bool listframe_tail_drop_sound(const listframe *frame) {
    const listframe_tail_drop *tail_drop = &frame->body.tail_drop;
    return tail_drop->generation > 0u && tail_drop->step >= LISTFRAME_DROP_IT && tail_drop->step <= LISTFRAME_GONE_HERE;
}

bool listframe_vote_sound(const listframe *frame) {
    return frame->body.vote.list > 0u && frame->count > 0u;
}

static bool listframe_step_sound(core_str_t name, size_t begin, size_t end) {
    bool here = end - begin == 1u && name.ptr[begin] == '.';
    bool above = end - begin == LISTFRAME_ABOVE_BYTES && name.ptr[begin] == '.' && name.ptr[begin + 1u] == '.';
    return end > begin && !here && !above;
}

static bool listframe_name_sound(core_str_t name) {
    size_t begin = 0;
    bool good = name.len <= LISTFRAME_NAME_BYTES;
    for (size_t index = 0; good && index <= name.len; index++) {
        if (index == name.len || name.ptr[index] == '/') {
            good = listframe_step_sound(name, begin, index);
            begin = index + 1u;
        } else {
            unsigned char byte = (unsigned char)name.ptr[index];
            good = byte >= LISTFRAME_LEAST_PRINTED && byte != LISTFRAME_DELETE_BYTE;
        }
    }
    return good;
}

listframe_rc listframe_judge(const listframe_row *row, const listframe *frame) {
    if (frame->count > row->most || (frame->count > 0u && frame->bytes == NULL)) {
        return LISTFRAME_BAD_SIZE;
    }
    if (row->named ? !listframe_name_sound(frame->name) : frame->name.len > 0u) {
        return LISTFRAME_BAD_NAME;
    }
    return row->sound(frame) ? LISTFRAME_OK : LISTFRAME_BAD_NUMBER;
}
