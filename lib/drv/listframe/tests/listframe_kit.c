#include "lib/drv/listframe/tests/listframe_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { KIT_NAME_BYTES = 10, KIT_LAST_PLACE = 7 };

static unsigned char kit_up[LISTFRAME_PIECE_BYTES];
static char kit_long_name[LISTFRAME_NAME_BYTES];

static const listframe kit_samples[LISTFRAME_KIT_KINDS] = {
    {.kind = LISTFRAME_SIGN,
     .body.sign = {.cluster = 1, .list = 3, .machine = 2, .disk = 5, .boot = 9, .writer = 12, .group_crc = 0x01020304, .end = 4096, .group = 7,
                   .past = 2048, .sums_place = 1024, .sum_count = 2, .sums = {11, 12}, .jobs = 6, .marks = LISTFRAME_WANTS_RESTART,
                   .crash = {.times = 1, .system = 2, .kind = 4097, .cluster = 1, .writer = 11, .number = 88413, .place = 1024}}},
    {.kind = LISTFRAME_PIECE, .count = 88, .bytes = kit_up, .body.piece = {.list = 3, .writer = 12, .place = 4096, .whole = 88}},
    {.kind = LISTFRAME_STORED, .body.stored = {.list = 3, .writer = 12, .place = 4096, .answer = LISTFRAME_BEHIND}},
    {.kind = LISTFRAME_ASK,
     .body.ask = {.digest = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32},
                  .begin = 3968}},
    {.kind = LISTFRAME_PART, .count = 8, .bytes = kit_up,
     .body.part = {.digest = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32},
                   .whole = 40, .begin = 32}},
    {.kind = LISTFRAME_TAIL, .count = 40, .bytes = kit_up, .name = {"runs/7/out", KIT_NAME_BYTES},
     .body.tail = {.generation = 1, .begin = 100, .whole = 140, .last = 1,
                   .digest = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32}}},
    {.kind = LISTFRAME_TAIL_AT, .name = {"runs/7/out", KIT_NAME_BYTES},
     .body.tail_at = {.generation = 1, .begin = 140, .answer = LISTFRAME_TAIL_FITS}},
    {.kind = LISTFRAME_TAIL_DROP, .name = {"runs/7/out", KIT_NAME_BYTES}, .body.tail_drop = {.generation = 1, .step = LISTFRAME_DROP_IT}},
    {.kind = LISTFRAME_VOTE, .count = 20, .bytes = kit_up, .body.vote = {.list = 3}},
};

static const listframe kit_least[LISTFRAME_KIT_KINDS] = {
    {.kind = LISTFRAME_SIGN, .body.sign = {.cluster = 1, .list = 1, .machine = 1, .disk = 1}},
    {.kind = LISTFRAME_PIECE, .count = 56, .bytes = kit_up, .body.piece = {.list = 1, .place = 64, .whole = LISTFRAME_GROUP_LEAST}},
    {.kind = LISTFRAME_STORED, .body.stored = {.list = 1, .answer = LISTFRAME_FITS}},
    {.kind = LISTFRAME_ASK},
    {.kind = LISTFRAME_PART},
    {.kind = LISTFRAME_TAIL, .name = {"n", 1}, .body.tail = {.generation = 1, .last = 1}},
    {.kind = LISTFRAME_TAIL_AT, .name = {"n", 1}, .body.tail_at = {.generation = 1, .answer = LISTFRAME_TAIL_FITS}},
    {.kind = LISTFRAME_TAIL_DROP, .name = {"n", 1}, .body.tail_drop = {.generation = 1, .step = LISTFRAME_DROP_IT}},
    {.kind = LISTFRAME_VOTE, .count = 1, .bytes = kit_up, .body.vote = {.list = 1}},
};

static const listframe kit_most[LISTFRAME_KIT_KINDS] = {
    {.kind = LISTFRAME_SIGN,
     .body.sign = {.cluster = UINT32_MAX, .list = UINT32_MAX, .machine = LISTFRAME_MACHINES, .disk = UINT32_MAX, .boot = UINT64_MAX,
                   .writer = UINT32_MAX, .group_crc = UINT32_MAX, .end = INT64_MAX - KIT_LAST_PLACE, .group = UINT64_MAX,
                   .past = INT64_MAX - KIT_LAST_PLACE, .sums_place = INT64_MAX - KIT_LAST_PLACE, .sum_count = LISTFRAME_SYSTEMS,
                   .sums = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX,
                            UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX},
                   .jobs = UINT32_MAX, .marks = UINT32_MAX,
                   .crash = {.times = UINT32_MAX, .system = UINT16_MAX, .kind = UINT16_MAX, .length = LISTFRAME_EVENT_BYTES, .digest = UINT64_MAX}}},
    {.kind = LISTFRAME_PIECE, .count = LISTFRAME_PIECE_BYTES, .bytes = kit_up,
     .body.piece = {.list = UINT32_MAX, .writer = UINT32_MAX, .place = INT64_MAX - KIT_LAST_PLACE - LISTFRAME_GROUP_MOST,
                    .whole = LISTFRAME_GROUP_MOST}},
    {.kind = LISTFRAME_STORED,
     .body.stored = {.list = UINT32_MAX, .writer = UINT32_MAX, .place = INT64_MAX - KIT_LAST_PLACE, .answer = LISTFRAME_FULL}},
    {.kind = LISTFRAME_ASK, .body.ask = {.digest = {[0] = 255, [31] = 255}, .begin = INT64_MAX}},
    {.kind = LISTFRAME_PART, .count = LISTFRAME_PIECE_BYTES, .bytes = kit_up,
     .body.part = {.digest = {[0] = 255, [31] = 255}, .whole = INT64_MAX, .begin = INT64_MAX - LISTFRAME_PIECE_BYTES}},
    {.kind = LISTFRAME_TAIL, .count = LISTFRAME_TAIL_BYTES, .bytes = kit_up, .name = {kit_long_name, LISTFRAME_NAME_BYTES},
     .body.tail = {.generation = UINT32_MAX, .begin = INT64_MAX - LISTFRAME_TAIL_BYTES, .whole = INT64_MAX, .last = 1,
                   .digest = {[0] = 255, [31] = 255}}},
    {.kind = LISTFRAME_TAIL_AT, .name = {kit_long_name, LISTFRAME_NAME_BYTES},
     .body.tail_at = {.generation = UINT32_MAX, .begin = INT64_MAX, .answer = LISTFRAME_TAIL_DIFFERS}},
    {.kind = LISTFRAME_TAIL_DROP, .name = {kit_long_name, LISTFRAME_NAME_BYTES},
     .body.tail_drop = {.generation = UINT32_MAX, .step = LISTFRAME_GONE_HERE}},
    {.kind = LISTFRAME_VOTE, .count = LISTFRAME_VOTE_BYTES, .bytes = kit_up, .body.vote = {.list = UINT32_MAX}},
};

static const listframe *const kit_tables[LISTFRAME_KIT_SIZES] = {kit_samples, kit_least, kit_most};

listframe_kind listframe_kit_kind(uint32_t index) {
    return kit_samples[index % LISTFRAME_KIT_KINDS].kind;
}

const listframe *listframe_kit_frame(listframe_kit_size size, listframe_kind kind) {
    const listframe *row = kit_tables[size];
    for (uint32_t index = 0; index < sizeof kit_up; index++) {
        kit_up[index] = testfit_low_u8(index);
    }
    memset(kit_long_name, 'n', sizeof kit_long_name);
    while (row->kind != kind) {
        row++;
    }
    return row;
}

uint32_t listframe_kit_put(unsigned char *frame, listframe_kit_size size, listframe_kind kind) {
    uint32_t length = 0;
    return listframe_write(frame, &length, listframe_kit_frame(size, kind)) == LISTFRAME_OK ? length : 0u;
}

void listframe_kit_poke(unsigned char *frame, uint32_t place, uint64_t value, uint32_t width) {
    for (uint32_t index = 0; index < width; index++) {
        frame[place + index] = index < sizeof value ? value >> 8u * index & UINT8_MAX : 0u;
    }
}

uint64_t listframe_kit_peek(const unsigned char *frame, uint32_t place, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) {
        value |= (uint64_t)frame[place + index] << 8u * index;
    }
    return value;
}

void listframe_kit_seal(unsigned char *frame, uint32_t length) {
    uint32_t sum = UINT32_MAX;
    for (uint32_t index = LISTFRAME_HEAD_BYTES; index < length; index++) {
        sum ^= frame[index];
        for (uint32_t bit = 0; bit < 8u; bit++) {
            sum = sum >> 1 ^ (sum % 2u == 1u ? 0x82F63B78u : 0u);
        }
    }
    listframe_kit_poke(frame, 0, length, sizeof length);
    listframe_kit_poke(frame, LISTFRAME_KIT_SUM_PLACE, sum ^ UINT32_MAX, sizeof sum);
}

uint32_t listframe_kit_change_put(unsigned char *frame, listframe_kit_size size, const listframe_kit_change *change) {
    uint32_t length = listframe_kit_put(frame, size, change->kind);
    uint32_t front = length - listframe_kit_frame(size, change->kind)->count;
    memcpy(frame + front, kit_up, change->bytes);
    for (uint32_t index = 0; index < LISTFRAME_KIT_STEPS; index++) {
        const listframe_kit_step *step = &change->steps[index];
        listframe_kit_poke(frame, LISTFRAME_HEAD_BYTES + step->place, step->value, step->width);
    }
    listframe_kit_seal(frame, front + change->bytes);
    return front + change->bytes;
}

bool listframe_kit_same(const listframe *left, const listframe *right) {
    return left->kind == right->kind && left->count == right->count && core_str_eq(left->name, right->name) &&
           (left->count == 0u || memcmp(left->bytes, right->bytes, left->count) == 0) &&
           memcmp(&left->body, &right->body, sizeof left->body) == 0;
}

bool listframe_kit_zeros(const listframe *frame) {
    static const listframe zeros;
    return memcmp(frame, &zeros, sizeof zeros) == 0;
}
