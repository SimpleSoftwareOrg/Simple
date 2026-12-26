#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/verwire/tests/verwirekit.h"

enum { STREAM_BYTES = 722, STEP_MOST = 1048552, ASK_MOST = 1048544, ANSWER_MOST = 1048528 };

typedef struct expected_message {
    uint32_t bytes;
    uint32_t body_sum;
    uint32_t head_sum;
} expected_message;

static const expected_message expected[VERWIRE_TYPES] = {
    {0, 0, 0},
    {106, 0xA10E3F7C, 0xE7549B81},
    {48, 0x6F385BFB, 0xD9E97168},
    {120, 0x90DDB7E7, 0x9D54420E},
    {48, 0x6F385BFB, 0x20CB7FB9},
    {80, 0x3EAD7CD3, 0xAA051E28},
    {144, 0xDDFC1B3B, 0x23F31C20},
    {48, 0x442FD22E, 0x803E7E3A},
    {96, 0x20D466F2, 0xF662F229},
    {32, 0x1E5048C4, 0x32DFE39B},
};

static const uint8_t bye_bytes[] = {0x20, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC4, 0x48, 0x50, 0x1E, 0x9B, 0xE3, 0xDF, 0x32, 2, 0, 0, 0, 0, 0, 0, 0};

static verwire_message sample;
static verwire_message seen;
static uint8_t file[VERWIREKIT_SAMPLE_BYTES];
static uint8_t again[VERWIREKIT_SAMPLE_BYTES];
static uint8_t stream[STREAM_BYTES];
static uint8_t collected[STREAM_BYTES];
static uint8_t rewritten[STREAM_BYTES];
static uint8_t large[VERWIRE_MOST_BYTES];
static uint8_t large_tail[STEP_MOST];

static uint32_t write_sample(verwire_type type) {
    verwirekit_sample(type, &sample);
    return verwire_write(&sample, file, sizeof file);
}

static bool taken_is(verwire_taken taken, verwire_state state, uint32_t bytes) {
    return taken.state == state && taken.reason == VERWIRE_OK && taken.bytes == bytes;
}

static bool goes_there_and_back(uint32_t bytes) {
    return verwire_write(&sample, file, sizeof file) == bytes && taken_is(verwire_read(file, bytes, false, &seen), VERWIRE_READ, bytes)
        && verwirekit_same(&seen, &sample);
}

static void t_every_message_comes_back(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        uint32_t bytes = expected[type].bytes;
        verwirekit_sample(type, &sample);
        CHECK(test, goes_there_and_back(bytes));
        CHECK_EQ_U64(test, seen.type, type);
        CHECK_EQ_U64(test, verwire_write(&seen, again, bytes), bytes);
        CHECK(test, memcmp(file, again, bytes) == 0);
    }
}

static void t_the_bytes_stay_as_they_are(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        uint32_t sums[2];
        CHECK_EQ_U64(test, write_sample(type), expected[type].bytes);
        memcpy(sums, file + 16, sizeof sums);
        CHECK_EQ_U64(test, sums[0], expected[type].body_sum);
        CHECK_EQ_U64(test, sums[1], expected[type].head_sum);
        CHECK_EQ_U64(test, verwirekit_force(&sample, again), expected[type].bytes);
        CHECK(test, memcmp(file, again, expected[type].bytes) == 0);
    }
    CHECK(test, memcmp(file, bye_bytes, sizeof bye_bytes) == 0);
}

static uint32_t write_stream(void) {
    uint32_t bytes = 0;
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        verwirekit_sample(type, &sample);
        bytes += verwire_write(&sample, stream + bytes, STREAM_BYTES - bytes);
    }
    return bytes;
}

static uint32_t take_all(ctest_t *test, uint32_t held, uint32_t *written) {
    verwire_taken taken = verwire_read(collected, held, false, &seen);
    while (taken.state == VERWIRE_READ) {
        verwirekit_sample(seen.type, &sample);
        CHECK(test, verwirekit_same(&seen, &sample));
        *written += verwire_write(&seen, rewritten + *written, STREAM_BYTES - *written);
        held -= taken.bytes;
        memmove(collected, collected + taken.bytes, held);
        taken = verwire_read(collected, held, false, &seen);
    }
    CHECK_EQ_U64(test, taken.state, VERWIRE_MORE);
    CHECK(test, taken.bytes > held);
    return held;
}

static void read_in_pieces(ctest_t *test, uint32_t piece) {
    uint32_t held = 0;
    uint32_t written = 0;
    memset(rewritten, 0, sizeof rewritten);
    for (uint32_t place = 0; place < STREAM_BYTES; place += piece) {
        uint32_t left = STREAM_BYTES - place;
        uint32_t count = left < piece ? left : piece;
        memcpy(collected + held, stream + place, count);
        held = take_all(test, held + count, &written);
    }
    CHECK_EQ_U64(test, held, 0);
    CHECK_EQ_U64(test, written, STREAM_BYTES);
    CHECK(test, memcmp(rewritten, stream, STREAM_BYTES) == 0);
    CHECK(test, taken_is(verwire_read(collected, held, true, &seen), VERWIRE_MORE, VERWIRE_HEAD_BYTES));
}

static void t_whole_byte_by_byte_and_in_pieces_of_seven(ctest_t *test) {
    CHECK_EQ_U64(test, write_stream(), STREAM_BYTES);
    read_in_pieces(test, STREAM_BYTES);
    read_in_pieces(test, 1);
    read_in_pieces(test, 7);
}

static void t_more_says_how_long_the_message_is(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        uint32_t bytes = write_sample(type);
        for (uint32_t cut = 0; cut < bytes; cut++) {
            uint32_t want = cut < VERWIRE_HEAD_BYTES ? VERWIRE_HEAD_BYTES : bytes;
            CHECK(test, taken_is(verwire_read(file, cut, false, &seen), VERWIRE_MORE, want));
            CHECK(test, verwirekit_zeros(&seen));
        }
    }
    CHECK(test, taken_is(verwire_read(NULL, 0, false, &seen), VERWIRE_MORE, VERWIRE_HEAD_BYTES));
}

static void t_a_step_as_large_as_allowed_and_one_byte_more(ctest_t *test) {
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_STEP, STEP_MOST), VERWIRE_MOST_BYTES);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_STEP, STEP_MOST + 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_ASK, ASK_MOST), VERWIRE_MOST_BYTES);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_ASK, ASK_MOST + 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_ANSWER, ANSWER_MOST), VERWIRE_MOST_BYTES);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_ANSWER, ANSWER_MOST + 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_STEP, 0), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_STEP, UINT32_MAX), 0);
    memset(large_tail, 7, sizeof large_tail);
    sample = (verwire_message){.type = VERWIRE_STEP, .number = 42, .tail = large_tail, .tail_bytes = sizeof large_tail};
    CHECK_EQ_U64(test, verwire_write(&sample, large, sizeof large), VERWIRE_MOST_BYTES);
    CHECK(test, taken_is(verwire_read(large, sizeof large, false, &seen), VERWIRE_READ, VERWIRE_MOST_BYTES));
    CHECK(test, verwirekit_same(&seen, &sample));
}

static void t_only_a_tail_that_fits_has_a_size(ctest_t *test) {
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_HELLO, 0), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_HELLO, 47), 143);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_HELLO, 48), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_ASK, 0), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_FEED, 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_CLOSED, 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_DIFFERS, 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_FIGURES, 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_BYE, 1), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_NO_TYPE, 0), 0);
    CHECK_EQ_U64(test, verwire_bytes(VERWIRE_TYPES, 0), 0);
}

static void t_an_answer_that_nobody_waits_for_is_read(ctest_t *test) {
    static const uint64_t numbers[] = {43, 44, 43, 12};
    uint32_t held = 0;
    uint32_t place = 0;
    for (uint32_t index = 0; index < 4; index++) {
        verwirekit_sample(index < 2 ? VERWIRE_ASK : VERWIRE_ANSWER, &sample);
        sample.number = numbers[index];
        held += verwire_write(&sample, stream + held, STREAM_BYTES - held);
    }
    for (uint32_t index = 0; index < 4; index++) {
        verwire_taken taken = verwire_read(stream + place, held - place, false, &seen);
        CHECK_EQ_U64(test, taken.state, VERWIRE_READ);
        CHECK_EQ_U64(test, seen.number, numbers[index]);
        place += taken.bytes;
    }
    CHECK_EQ_U64(test, place, held);
}

static void t_an_answer_may_have_no_records(ctest_t *test) {
    for (uint32_t verdict = VERWIRE_SAME; verdict <= VERWIRE_NOT_READY; verdict++) {
        verwirekit_sample(VERWIRE_ANSWER, &sample);
        sample.body.answer.verdict = verdict;
        sample.tail = NULL;
        sample.tail_bytes = 0;
        CHECK(test, goes_there_and_back(48));
        CHECK(test, seen.tail == NULL && seen.tail_bytes == 0);
    }
}

static void t_an_answer_may_bring_records(ctest_t *test) {
    for (uint32_t verdict = VERWIRE_SAME; verdict <= VERWIRE_WRONG; verdict++) {
        verwirekit_sample(VERWIRE_ANSWER, &sample);
        sample.body.answer.verdict = verdict;
        CHECK(test, goes_there_and_back(144));
        CHECK_EQ_U64(test, seen.body.answer.verdict, verdict);
    }
}

static void t_a_change_that_did_not_show_is_told(ctest_t *test) {
    for (uint32_t due = 0; due <= 1; due++) {
        verwirekit_sample(VERWIRE_ANSWER, &sample);
        sample.body.answer.verdict = VERWIRE_SAME;
        sample.body.answer.due = due;
        CHECK(test, goes_there_and_back(144));
        CHECK_EQ_U64(test, seen.body.answer.due, due);
    }
}

static void t_every_farewell_and_every_sign_of_a_name_is_read(ctest_t *test) {
    static const uint8_t names[] = "az09_.z";
    for (uint32_t farewell = VERWIRE_DONE; farewell <= VERWIRE_OTHER_CONTRACT; farewell++) {
        verwirekit_sample(VERWIRE_BYE, &sample);
        sample.body.bye.farewell = farewell;
        CHECK(test, goes_there_and_back(32));
    }
    verwirekit_sample(VERWIRE_HELLO, &sample);
    sample.tail = names;
    sample.tail_bytes = sizeof names - 1;
    CHECK(test, goes_there_and_back(103));
    sample.tail = names + 1;
    sample.tail_bytes = 1;
    CHECK(test, goes_there_and_back(97));
}

CTEST_SUITE("verwire_message",
            {"every_message_comes_back", t_every_message_comes_back},
            {"the_bytes_stay_as_they_are", t_the_bytes_stay_as_they_are},
            {"whole_byte_by_byte_and_in_pieces_of_seven", t_whole_byte_by_byte_and_in_pieces_of_seven},
            {"more_says_how_long_the_message_is", t_more_says_how_long_the_message_is},
            {"a_step_as_large_as_allowed_and_one_byte_more", t_a_step_as_large_as_allowed_and_one_byte_more},
            {"only_a_tail_that_fits_has_a_size", t_only_a_tail_that_fits_has_a_size},
            {"an_answer_that_nobody_waits_for_is_read", t_an_answer_that_nobody_waits_for_is_read},
            {"an_answer_may_have_no_records", t_an_answer_may_have_no_records},
            {"an_answer_may_bring_records", t_an_answer_may_bring_records},
            {"a_change_that_did_not_show_is_told", t_a_change_that_did_not_show_is_told},
            {"every_farewell_and_every_sign_of_a_name_is_read", t_every_farewell_and_every_sign_of_a_name_is_read})
