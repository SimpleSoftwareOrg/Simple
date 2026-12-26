#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/listframe/tests/listframe_kit.h"

enum { CLUSTER = 0, LIST = 4, MACHINE = 8, DISK = 12, GROUP_CRC = 28, END = 32, GROUP = 40, PAST = 48, SUMS_PLACE = 56 };
enum { SUM_COUNT = 64, MARKS = 72, TIMES = 76, SYSTEM = 80, KIND = 82, LENGTH = 84, CRASH_CLUSTER = 88, CRASH_WRITER = 92 };
enum { NUMBER = 96, CRASH_PLACE = 104, DIGEST = 112, SUMS = 120 };
enum { PIECE_LIST = 0, PIECE_PLACE = 8, PIECE_WHOLE = 16, PIECE_BEGIN = 20 };
enum { STORED_LIST = 0, STORED_PLACE = 8, STORED_ANSWER = 16, ASK_BEGIN = 32, PART_WHOLE = 32, PART_BEGIN = 40, VOTE_LIST = 0 };
enum { GENERATION = 0, TAIL_LAST = 6, TAIL_BEGIN = 8, TAIL_WHOLE = 16, TAIL_DIGEST = 24, ANSWER = 6, STEP = 6 };
enum { UNTOUCHED = 0xA5, HEADER_SUM = 0x2F0931E3 };

static unsigned char frame[LISTFRAME_KIT_ROOM];
static unsigned char again[LISTFRAME_MOST_BYTES];
static listframe into;

static void check_change(ctest_t *test, listframe_kit_size size, const listframe_kit_change *change, listframe_rc want) {
    uint32_t length = listframe_kit_change_put(frame, size, change);
    uint32_t written = 0;
    memcpy(&into, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_SIGN), sizeof into);
    CHECK_EQ_I64(test, listframe_read(frame, length, &into), want);
    CHECK(test, (want == LISTFRAME_OK) != listframe_kit_zeros(&into));
    if (want == LISTFRAME_OK) {
        CHECK_EQ_I64(test, listframe_write(again, &written, &into), LISTFRAME_OK);
        CHECK(test, written == length && memcmp(frame, again, length) == 0);
    }
}

static const listframe_kit_change bad_signs[] = {
    {LISTFRAME_SIGN, 0, {{CLUSTER, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{LIST, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{DISK, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{MACHINE, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{MACHINE, 4, 32}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 4095}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 56}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 64}}},
    {LISTFRAME_SIGN, 0, {{END, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_SIGN, 0, {{GROUP, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{GROUP, 8, 0}, {GROUP_CRC, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{PAST, 8, 4104}}},
    {LISTFRAME_SIGN, 0, {{PAST, 8, 2047}}},
    {LISTFRAME_SIGN, 0, {{SUMS_PLACE, 8, 2056}}},
    {LISTFRAME_SIGN, 0, {{SUMS_PLACE, 8, 1023}}},
    {LISTFRAME_SIGN, 0, {{SUMS_PLACE, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 64}, {PAST, 8, 64}, {SUMS_PLACE, 8, 64}}},
    {LISTFRAME_SIGN, 0, {{END, 8, 64}, {PAST, 8, 64}, {SUMS_PLACE, 8, 64}, {GROUP, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{SUM_COUNT, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{SUM_COUNT, 4, 1}}},
    {LISTFRAME_SIGN, 0, {{SUM_COUNT, 4, 17}}},
    {LISTFRAME_SIGN, 0, {{SUM_COUNT, 4, UINT32_MAX}}},
    {LISTFRAME_SIGN, 0, {{SUMS + 8 * 15, 8, 1}}},
    {LISTFRAME_SIGN, 0, {{SUM_COUNT, 4, 0}, {SUMS, 8, 0}, {SUMS + 8, 8, 0}}},
};

static const listframe_kit_change bad_crashes[] = {
    {LISTFRAME_SIGN, 0, {{TIMES, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{SYSTEM, 2, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_WRITER, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_PLACE, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_PLACE, 8, 1025}}},
    {LISTFRAME_SIGN, 0, {{LENGTH, 4, 8}}},
    {LISTFRAME_SIGN, 0, {{DIGEST, 8, 1}}},
    {LISTFRAME_SIGN, 0, {{NUMBER, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{NUMBER, 8, 0}, {CRASH_PLACE, 8, 0}}},
    {LISTFRAME_SIGN, 0, {{NUMBER, 8, 0}, {CRASH_CLUSTER, 4, 0}, {CRASH_WRITER, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 24, 0}, {LENGTH, 4, 65505}}},
};

static const listframe_kit_change lone_crash_fields[] = {
    {LISTFRAME_SIGN, 0, {{SYSTEM, 2, 1}}},        {LISTFRAME_SIGN, 0, {{KIND, 2, 1}}},         {LISTFRAME_SIGN, 0, {{LENGTH, 4, 1}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 4, 1}}}, {LISTFRAME_SIGN, 0, {{CRASH_WRITER, 4, 1}}}, {LISTFRAME_SIGN, 0, {{NUMBER, 8, 1}}},
    {LISTFRAME_SIGN, 0, {{CRASH_PLACE, 8, 1}}},   {LISTFRAME_SIGN, 0, {{DIGEST, 8, 1}}},
};

static const listframe_kit_change bad_pieces[] = {
    {LISTFRAME_PIECE, 88, {{PIECE_LIST, 4, 0}}},
    {LISTFRAME_PIECE, 88, {{PIECE_PLACE, 8, 0}}},
    {LISTFRAME_PIECE, 88, {{PIECE_PLACE, 8, 56}}},
    {LISTFRAME_PIECE, 88, {{PIECE_PLACE, 8, 63}}},
    {LISTFRAME_PIECE, 88, {{PIECE_PLACE, 8, 4097}}},
    {LISTFRAME_PIECE, 88, {{PIECE_PLACE, 8, INT64_MAX - 7}}},
    {LISTFRAME_PIECE, 88, {{PIECE_WHOLE, 4, 80}}},
    {LISTFRAME_PIECE, 88, {{PIECE_WHOLE, 4, 96}}},
    {LISTFRAME_PIECE, 87, {{PIECE_LIST, 4, 3}}},
    {LISTFRAME_PIECE, 89, {{PIECE_LIST, 4, 3}}},
    {LISTFRAME_PIECE, 48, {{PIECE_WHOLE, 4, 48}}},
    {LISTFRAME_PIECE, 60, {{PIECE_WHOLE, 4, 60}}},
    {LISTFRAME_PIECE, 3968, {{PIECE_WHOLE, 4, LISTFRAME_GROUP_MOST + 8}}},
    {LISTFRAME_PIECE, 80, {{PIECE_BEGIN, 4, 8}}},
    {LISTFRAME_PIECE, 0, {{PIECE_WHOLE, 4, 3968}, {PIECE_BEGIN, 4, 3968}}},
    {LISTFRAME_PIECE, 56, {{PIECE_PLACE, 8, 0}, {PIECE_WHOLE, 4, 56}}},
    {LISTFRAME_PIECE, 72, {{PIECE_PLACE, 8, 0}, {PIECE_WHOLE, 4, 72}}},
};

static const listframe_kit_change bad_files[] = {
    {LISTFRAME_STORED, 0, {{STORED_LIST, 4, 0}}},
    {LISTFRAME_STORED, 0, {{STORED_PLACE, 8, 8}}},
    {LISTFRAME_STORED, 0, {{STORED_PLACE, 8, 4097}}},
    {LISTFRAME_STORED, 0, {{STORED_ANSWER, 4, 0}}},
    {LISTFRAME_STORED, 0, {{STORED_ANSWER, 4, 5}}},
    {LISTFRAME_ASK, 0, {{ASK_BEGIN, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_PART, 8, {{PART_WHOLE, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_PART, 8, {{PART_BEGIN, 8, 33}}},
    {LISTFRAME_PART, 8, {{PART_BEGIN, 8, 41}}},
    {LISTFRAME_PART, 9, {{PART_BEGIN, 8, 32}}},
    {LISTFRAME_PART, 0, {{PART_BEGIN, 8, 32}}},
    {LISTFRAME_PART, 0, {{PART_BEGIN, 8, 40}}},
    {LISTFRAME_VOTE, 20, {{VOTE_LIST, 4, 0}}},
    {LISTFRAME_VOTE, 0, {{VOTE_LIST, 4, 3}}},
};

static const listframe_kit_change bad_tails[] = {
    {LISTFRAME_TAIL, 40, {{GENERATION, 4, 0}}},
    {LISTFRAME_TAIL, 40, {{TAIL_BEGIN, 8, 99}}},
    {LISTFRAME_TAIL, 40, {{TAIL_BEGIN, 8, 101}}},
    {LISTFRAME_TAIL, 40, {{TAIL_BEGIN, 8, 141}}},
    {LISTFRAME_TAIL, 40, {{TAIL_WHOLE, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 2}}},
    {LISTFRAME_TAIL, 39, {{TAIL_LAST, 2, 1}}},
    {LISTFRAME_TAIL, 41, {{TAIL_LAST, 2, 1}}},
    {LISTFRAME_TAIL, 0, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}}},
    {LISTFRAME_TAIL, 41, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}, {TAIL_WHOLE, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}, {TAIL_BEGIN, 8, 141}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}, {TAIL_DIGEST + 31, 1, 1}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 2}, {TAIL_DIGEST, 32, 0}}},
    {LISTFRAME_TAIL_AT, 0, {{GENERATION, 4, 0}}},
    {LISTFRAME_TAIL_AT, 0, {{ANSWER, 2, 0}}},
    {LISTFRAME_TAIL_AT, 0, {{ANSWER, 2, 6}}},
    {LISTFRAME_TAIL_AT, 0, {{TAIL_BEGIN, 8, (uint64_t)1 << 63}}},
    {LISTFRAME_TAIL_DROP, 0, {{GENERATION, 4, 0}}},
    {LISTFRAME_TAIL_DROP, 0, {{STEP, 2, 0}}},
    {LISTFRAME_TAIL_DROP, 0, {{STEP, 2, 3}}},
};

static const listframe_kit_change good_edges[] = {
    {LISTFRAME_SIGN, 0, {{MARKS, 4, LISTFRAME_NO_NEW_WORK}}},
    {LISTFRAME_SIGN, 0, {{MARKS, 4, (uint32_t)1 << 31}}},
    {LISTFRAME_SIGN, 0, {{KIND, 2, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 4, 0}, {CRASH_WRITER, 4, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 24, 0}}},
    {LISTFRAME_SIGN, 0, {{CRASH_CLUSTER, 24, 0}, {LENGTH, 4, 40}, {DIGEST, 8, 5}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}}},
    {LISTFRAME_TAIL, 40, {{TAIL_LAST, 2, 0}, {TAIL_DIGEST, 32, 0}, {TAIL_WHOLE, 8, 500}}},
    {LISTFRAME_PIECE, 64, {{PIECE_PLACE, 8, 64}, {PIECE_WHOLE, 4, 64}}},
    {LISTFRAME_PIECE, 32, {{PIECE_WHOLE, 4, 4000}, {PIECE_BEGIN, 4, 3968}}},
};

static void t_an_impossible_number_is_refused(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof bad_signs / sizeof bad_signs[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &bad_signs[index], LISTFRAME_BAD_NUMBER);
    }
    for (uint32_t index = 0; index < sizeof bad_crashes / sizeof bad_crashes[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &bad_crashes[index], LISTFRAME_BAD_NUMBER);
    }
    for (uint32_t index = 0; index < sizeof lone_crash_fields / sizeof lone_crash_fields[0]; index++) {
        check_change(test, LISTFRAME_KIT_LEAST, &lone_crash_fields[index], LISTFRAME_BAD_NUMBER);
    }
    for (uint32_t index = 0; index < sizeof bad_pieces / sizeof bad_pieces[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &bad_pieces[index], LISTFRAME_BAD_NUMBER);
    }
    for (uint32_t index = 0; index < sizeof bad_files / sizeof bad_files[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &bad_files[index], LISTFRAME_BAD_NUMBER);
    }
    for (uint32_t index = 0; index < sizeof bad_tails / sizeof bad_tails[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &bad_tails[index], LISTFRAME_BAD_NUMBER);
    }
}

static void t_what_is_allowed_at_the_edge(ctest_t *test) {
    static const listframe_kit_change header = {LISTFRAME_PIECE, 64, {{PIECE_PLACE, 8, 0}, {PIECE_WHOLE, 4, 64}}};
    static const listframe_kit_change begun = {LISTFRAME_SIGN, 0, {{END, 8, 64}, {PAST, 8, 64}}};
    for (uint32_t index = 0; index < sizeof good_edges / sizeof good_edges[0]; index++) {
        check_change(test, LISTFRAME_KIT_SAMPLE, &good_edges[index], LISTFRAME_OK);
    }
    check_change(test, LISTFRAME_KIT_LEAST, &begun, LISTFRAME_OK);
    check_change(test, LISTFRAME_KIT_SAMPLE, &header, LISTFRAME_OK);
    CHECK_EQ_U64(test, listframe_kit_peek(again, 0, 4), 104);
    CHECK_EQ_U64(test, listframe_kit_peek(again, LISTFRAME_KIT_SUM_PLACE, 4), HEADER_SUM);
}

static void t_an_impossible_number_is_not_written(ctest_t *test) {
    static const listframe wrong[] = {
        {.kind = LISTFRAME_SIGN},
        {.kind = LISTFRAME_PIECE},
        {.kind = LISTFRAME_STORED},
        {.kind = LISTFRAME_ASK, .body.ask = {.begin = (uint64_t)1 << 63}},
        {.kind = LISTFRAME_PART, .body.part = {.begin = 1}},
        {.kind = LISTFRAME_TAIL, .name = {"n", 1}},
        {.kind = LISTFRAME_TAIL_AT, .name = {"n", 1}},
        {.kind = LISTFRAME_TAIL_DROP, .name = {"n", 1}},
        {.kind = LISTFRAME_VOTE},
    };
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        uint32_t length = 1;
        memset(frame, UNTOUCHED, sizeof frame);
        CHECK_EQ_I64(test, listframe_write(frame, &length, &wrong[index]), LISTFRAME_BAD_NUMBER);
        CHECK_EQ_U64(test, length, 0);
        CHECK(test, frame[0] == UNTOUCHED && memcmp(frame, frame + 1, sizeof frame - 1u) == 0);
    }
}

CTEST_SUITE("listframe_number",
            {"an_impossible_number_is_refused", t_an_impossible_number_is_refused},
            {"what_is_allowed_at_the_edge", t_what_is_allowed_at_the_edge},
            {"an_impossible_number_is_not_written", t_an_impossible_number_is_not_written})
