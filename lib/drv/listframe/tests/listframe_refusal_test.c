#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/listframe/tests/listframe_kit.h"

enum { KIND_PLACE = 4, ZERO_PLACE = 6, REST_PLACE = 12, UNTOUCHED = 0xA5, NAME_PLACE = 24, HELD_PLACE = 20, LONGEST_NAME = 256 };

typedef struct name_row {
    const char *text;
    uint32_t bytes;
} name_row;

static unsigned char frame[LISTFRAME_KIT_ROOM];
static unsigned char tight[LISTFRAME_KIT_ROOM];
static listframe into;

static void check_read(ctest_t *test, uint32_t length, listframe_rc want) {
    memcpy(&into, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_SIGN), sizeof into);
    memcpy(tight + sizeof tight - length, frame, length);
    CHECK_EQ_I64(test, listframe_read(tight + sizeof tight - length, length, &into), want);
    CHECK(test, (want == LISTFRAME_OK) != listframe_kit_zeros(&into));
}

static void check_not_written(ctest_t *test, const listframe *from, listframe_rc want) {
    uint32_t length = 1;
    memset(frame, UNTOUCHED, sizeof frame);
    CHECK_EQ_I64(test, listframe_write(frame, &length, from), want);
    CHECK_EQ_U64(test, length, 0);
    CHECK(test, frame[0] == UNTOUCHED && memcmp(frame, frame + 1, sizeof frame - 1u) == 0);
}

static listframe_rc reason_for(uint32_t place) {
    if (place < KIND_PLACE) {
        return LISTFRAME_BAD_LENGTH;
    }
    if (place < ZERO_PLACE) {
        return LISTFRAME_BAD_KIND;
    }
    if (place < LISTFRAME_KIT_SUM_PLACE || (place >= REST_PLACE && place < LISTFRAME_HEAD_BYTES)) {
        return LISTFRAME_BAD_ZERO;
    }
    return LISTFRAME_BAD_CRC;
}

static void t_one_changed_bit_is_refused(ctest_t *test) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < LISTFRAME_KIT_KINDS; index++) {
        uint32_t length = listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, listframe_kit_kind(index));
        for (uint32_t bit = 0; bit < 8u * length; bit++) {
            unsigned char flip = (1u << bit % 8u) & UINT8_MAX;
            frame[bit / 8u] ^= flip;
            check_read(test, length, reason_for(bit / 8u));
            frame[bit / 8u] ^= flip;
            bits++;
        }
        check_read(test, length, LISTFRAME_OK);
    }
    CHECK_EQ_U64(test, bits, 6352);
}

static void t_a_wrong_length_is_refused(ctest_t *test) {
    uint32_t length = listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, LISTFRAME_STORED);
    check_read(test, length - 1u, LISTFRAME_BAD_LENGTH);
    check_read(test, length + 1u, LISTFRAME_BAD_LENGTH);
    check_read(test, 0, LISTFRAME_BAD_LENGTH);
    listframe_kit_seal(frame, LISTFRAME_HEAD_BYTES - 1);
    check_read(test, LISTFRAME_HEAD_BYTES - 1, LISTFRAME_BAD_LENGTH);
    memset(frame, 0, sizeof frame);
    (void)listframe_kit_put(frame, LISTFRAME_KIT_MOST, LISTFRAME_PART);
    listframe_kit_seal(frame, LISTFRAME_MOST_BYTES);
    check_read(test, LISTFRAME_MOST_BYTES, LISTFRAME_BAD_SIZE);
    listframe_kit_seal(frame, LISTFRAME_MOST_BYTES + 1);
    check_read(test, LISTFRAME_MOST_BYTES + 1, LISTFRAME_BAD_LENGTH);
}

static void check_resized(ctest_t *test, listframe_kind kind, uint32_t length, listframe_rc want) {
    memset(frame, 0, sizeof frame);
    (void)listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, kind);
    listframe_kit_seal(frame, length);
    check_read(test, length, want);
}

static void t_a_wrong_size_is_refused(ctest_t *test) {
    static const listframe_kind bare[] = {LISTFRAME_SIGN, LISTFRAME_STORED, LISTFRAME_ASK, LISTFRAME_TAIL_AT, LISTFRAME_TAIL_DROP};
    static listframe vote;
    uint32_t length = 0;
    for (uint32_t index = 0; index < LISTFRAME_KIT_KINDS; index++) {
        check_resized(test, listframe_kit_kind(index), LISTFRAME_HEAD_BYTES, LISTFRAME_BAD_SIZE);
    }
    for (uint32_t index = 0; index < sizeof bare / sizeof bare[0]; index++) {
        length = listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, bare[index]);
        check_resized(test, bare[index], length - 1u, LISTFRAME_BAD_SIZE);
        check_resized(test, bare[index], length + 1u, LISTFRAME_BAD_SIZE);
    }
    check_resized(test, LISTFRAME_VOTE, 533, LISTFRAME_BAD_SIZE);
    check_resized(test, LISTFRAME_PIECE, 4009, LISTFRAME_BAD_SIZE);
    check_resized(test, LISTFRAME_PART, 4033, LISTFRAME_BAD_SIZE);
    check_resized(test, LISTFRAME_TAIL, 3667, LISTFRAME_BAD_SIZE);
    length = listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, LISTFRAME_TAIL_AT);
    listframe_kit_poke(frame, HELD_PLACE, 11, sizeof(uint16_t));
    listframe_kit_seal(frame, length);
    check_read(test, length, LISTFRAME_BAD_SIZE);
    memcpy(&vote, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_VOTE), sizeof vote);
    vote.bytes = NULL;
    check_not_written(test, &vote, LISTFRAME_BAD_SIZE);
}

static uint32_t name_put(const name_row *row) {
    (void)listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, LISTFRAME_TAIL_DROP);
    listframe_kit_poke(frame, HELD_PLACE, row->bytes, sizeof(uint16_t));
    memcpy(frame + NAME_PLACE, row->text, row->bytes);
    listframe_kit_seal(frame, NAME_PLACE + row->bytes);
    return NAME_PLACE + row->bytes;
}

static void check_name(ctest_t *test, const name_row *row, listframe_rc want) {
    static listframe drop;
    uint32_t length = 0;
    memcpy(&drop, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_TAIL_DROP), sizeof drop);
    drop.name = (core_str_t){row->text, row->bytes};
    if (want == LISTFRAME_OK) {
        CHECK_EQ_I64(test, listframe_write(frame, &length, &drop), LISTFRAME_OK);
    } else {
        check_not_written(test, &drop, want);
    }
    check_read(test, name_put(row), want);
}

static void t_a_name_that_leads_elsewhere_is_refused(ctest_t *test) {
    static const name_row bad[] = {{"", 0},      {"/a", 2},   {"a/", 2},     {"a//b", 4}, {".", 1},      {"..", 2},      {"./a", 3},
                                   {"a/.", 3},   {"a/..", 4}, {"a/../b", 6}, {"../a", 4}, {"a\0b", 3},   {"a\nb", 3},    {"a\x1F", 2},
                                   {"a\x7F", 2}, {"/", 1}};
    static const name_row good[] = {{"...", 3}, {".a", 2}, {"a..b", 4}, {"a/b/c", 5}, {"a b", 3}, {"\xC3\xA9", 2}, {"..a/b..", 7}};
    static char longest[LONGEST_NAME];
    static listframe stored;
    const name_row most = {longest, sizeof longest};
    memset(longest, 'n', sizeof longest);
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        check_name(test, &bad[index], LISTFRAME_BAD_NAME);
    }
    for (uint32_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        check_name(test, &good[index], LISTFRAME_OK);
    }
    check_name(test, &most, LISTFRAME_BAD_NAME);
    memcpy(&stored, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_STORED), sizeof stored);
    stored.name = (core_str_t){"n", 1};
    check_not_written(test, &stored, LISTFRAME_BAD_NAME);
}

static void t_an_unknown_kind_is_refused(ctest_t *test) {
    static const uint16_t kinds[] = {0, 1, 2, 4, 7, 8, 11, 13, 14, 16, 19, UINT16_MAX};
    static listframe unknown;
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        uint32_t length = listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, LISTFRAME_STORED);
        listframe_kit_poke(frame, KIND_PLACE, kinds[index], sizeof kinds[index]);
        check_read(test, length, LISTFRAME_BAD_KIND);
        unknown.kind = (listframe_kind)kinds[index];
        check_not_written(test, &unknown, LISTFRAME_BAD_KIND);
    }
}

CTEST_SUITE("listframe_refusal",
            {"one_changed_bit_is_refused", t_one_changed_bit_is_refused},
            {"a_wrong_length_is_refused", t_a_wrong_length_is_refused},
            {"a_wrong_size_is_refused", t_a_wrong_size_is_refused},
            {"a_name_that_leads_elsewhere_is_refused", t_a_name_that_leads_elsewhere_is_refused},
            {"an_unknown_kind_is_refused", t_an_unknown_kind_is_refused})
