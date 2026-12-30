#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/listframe/tests/listframe_kit.h"

enum { CRASH_TIMES_PLACE = 76, CRASH_DIGEST_PLACE = 112, CRASH_BYTES = 44, STORED_BYTES = 36 };

static unsigned char frame[LISTFRAME_KIT_ROOM];
static unsigned char again[LISTFRAME_MOST_BYTES];
static listframe back;

static void check_there_and_back(ctest_t *test, const listframe *want, uint32_t bytes) {
    uint32_t length = 0;
    CHECK_EQ_I64(test, listframe_write(frame, &length, want), LISTFRAME_OK);
    CHECK_EQ_U64(test, length, bytes);
    CHECK_EQ_I64(test, listframe_read(frame, length, &back), LISTFRAME_OK);
    CHECK(test, listframe_kit_same(&back, want));
    CHECK_EQ_I64(test, listframe_write(again, &length, &back), LISTFRAME_OK);
    CHECK(test, length == bytes && memcmp(frame, again, bytes) == 0);
}

static void t_a_written_frame_reads_back_equal(ctest_t *test) {
    static const uint32_t lengths[LISTFRAME_KIT_SIZES][LISTFRAME_KIT_KINDS] = {
        {264, 128, 36, 56, 72, 122, 42, 34, 40}, {264, 96, 36, 56, 64, 73, 33, 25, 21}, {264, 4008, 36, 56, 4032, 3911, 287, 279, 532}};
    for (uint32_t index = 0; index < LISTFRAME_KIT_KINDS; index++) {
        listframe_kind kind = listframe_kit_kind(index);
        check_there_and_back(test, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, kind), lengths[LISTFRAME_KIT_SAMPLE][index]);
        check_there_and_back(test, listframe_kit_frame(LISTFRAME_KIT_LEAST, kind), lengths[LISTFRAME_KIT_LEAST][index]);
        check_there_and_back(test, listframe_kit_frame(LISTFRAME_KIT_MOST, kind), lengths[LISTFRAME_KIT_MOST][index]);
    }
}

static void t_the_bytes_stay_as_they_are(ctest_t *test) {
    static const uint32_t sums[LISTFRAME_KIT_KINDS] = {0xAE5B526A, 0x31079416, 0x481753DD, 0x6414A477, 0x7100C14C,
                                                       0xAF7FA16A, 0xF7A4F3AA, 0x71BAA666, 0x3F7B6055};
    static const unsigned char stored[STORED_BYTES] = {0x24, 0, 0, 0, 6,    0, 0, 0, 0xDD, 0x53, 0x17, 0x48, 0, 0, 0, 0, 3, 0,
                                                       0,    0, 12, 0, 0, 0, 0, 0x10, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0};
    for (uint32_t index = 0; index < LISTFRAME_KIT_KINDS; index++) {
        CHECK(test, listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, listframe_kit_kind(index)) > 0u);
        CHECK_EQ_U64(test, listframe_kit_peek(frame, LISTFRAME_KIT_SUM_PLACE, sizeof sums[index]), sums[index]);
    }
    CHECK_EQ_U64(test, listframe_kit_put(frame, LISTFRAME_KIT_SAMPLE, LISTFRAME_STORED), sizeof stored);
    CHECK(test, memcmp(frame, stored, sizeof stored) == 0);
}

static void check_crash(ctest_t *test, const listframe_crash *crash) {
    static listframe sign;
    uint32_t length = 0;
    memcpy(&sign, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_SIGN), sizeof sign);
    sign.body.sign.crash = *crash;
    CHECK_EQ_I64(test, listframe_write(frame, &length, &sign), LISTFRAME_OK);
    CHECK_EQ_I64(test, listframe_read(frame, length, &back), LISTFRAME_OK);
    CHECK_EQ_U64(test, back.body.sign.list, 3);
    CHECK_EQ_U64(test, back.body.sign.writer, 12);
    CHECK_EQ_U64(test, back.body.sign.crash.times, crash->times);
    CHECK_EQ_U64(test, back.body.sign.crash.system, crash->system);
    CHECK_EQ_U64(test, back.body.sign.crash.cluster, crash->cluster);
    CHECK_EQ_U64(test, back.body.sign.crash.writer, crash->writer);
    CHECK_EQ_U64(test, back.body.sign.crash.number, crash->number);
    CHECK_EQ_U64(test, back.body.sign.crash.kind, crash->kind);
    CHECK_EQ_U64(test, back.body.sign.crash.place, crash->place);
    CHECK_EQ_U64(test, back.body.sign.crash.length, crash->length);
    CHECK_EQ_U64(test, back.body.sign.crash.digest, crash->digest);
}

static void t_the_event_that_ended_the_program_comes_whole(ctest_t *test) {
    static const listframe_crash record = {.times = 0x01020304, .system = 0x0506, .kind = 0x0708, .cluster = 0x090A0B0C, .writer = 0x0D0E0F10,
                                           .number = 0x1112131415161718, .place = 0x192A3B4C5D6E7F08};
    static const listframe_crash input = {.times = 2, .system = 7, .kind = 4098, .length = 1234, .digest = 0x2122232425262728};
    static const unsigned char want[CRASH_BYTES] = {4,    3,    2,    1,    6,    5,    8,    7,    0,    0,    0,    0,    0x0C, 0x0B, 0x0A,
                                                    9,    0x10, 0x0F, 0x0E, 0x0D, 0x18, 0x17, 0x16, 0x15, 0x14, 0x13, 0x12, 0x11, 8,    0x7F,
                                                    0x6E, 0x5D, 0x4C, 0x3B, 0x2A, 0x19};
    check_crash(test, &record);
    CHECK(test, memcmp(frame + LISTFRAME_HEAD_BYTES + CRASH_TIMES_PLACE, want, sizeof want) == 0);
    check_crash(test, &input);
    CHECK_EQ_U64(test, listframe_kit_peek(frame, LISTFRAME_HEAD_BYTES + CRASH_DIGEST_PLACE, sizeof input.digest), input.digest);
}

CTEST_SUITE("listframe_frame",
            {"a_written_frame_reads_back_equal", t_a_written_frame_reads_back_equal},
            {"the_bytes_stay_as_they_are", t_the_bytes_stay_as_they_are},
            {"the_event_that_ended_the_program_comes_whole", t_the_event_that_ended_the_program_comes_whole})
