#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/verwire/tests/verwirekit.h"

enum { ROOM = 256, UNTOUCHED = 0x5A };

typedef struct changed_byte {
    verwire_type type;
    size_t place;
    uint8_t value;
} changed_byte;

static verwire_message sample;
static verwire_message seen;
static uint8_t file[ROOM];

static bool ends(size_t length, bool closed, verwire_reason reason) {
    verwirekit_sample(VERWIRE_HELLO, &seen);
    verwire_taken taken = verwire_read(file, length, closed, &seen);
    return taken.state == VERWIRE_ENDED && taken.reason == reason && taken.bytes == 0 && verwirekit_zeros(&seen);
}

static bool sealed_ends(const verwirekit_head *head, uint32_t body, verwire_reason reason) {
    memset(file, 0, sizeof file);
    return ends(verwirekit_seal(file, head, body), false, reason);
}

static bool refused_both_ways(verwire_reason reason) {
    bool written = verwire_write(&sample, file, sizeof file) != 0;
    return !written && ends(verwirekit_force(&sample, file), false, reason);
}

static void t_a_flipped_bit_ends_the_connection(ctest_t *test) {
    uint32_t bits = 0;
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        verwirekit_sample(type, &sample);
        uint32_t length = verwire_write(&sample, file, sizeof file);
        for (uint32_t bit = 0; bit < length * 8; bit++) {
            uint8_t flip = (1u << bit % 8) & UINT8_MAX;
            file[bit / 8] ^= flip;
            CHECK(test, ends(length, false, VERWIRE_BAD_SUM));
            file[bit / 8] ^= flip;
            bits++;
        }
    }
    CHECK_EQ_U64(test, bits, 5776);
}

static void t_a_question_names_the_number_it_stands_on(ctest_t *test) {
    verwirekit_sample(VERWIRE_ASK, &sample);
    sample.number = 0;
    CHECK(test, refused_both_ways(VERWIRE_BAD_NUMBER));
    CHECK(test, ends(VERWIRE_HEAD_BYTES, false, VERWIRE_BAD_NUMBER));
}

static void t_a_number_where_none_belongs_is_refused(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        verwirekit_sample(type, &sample);
        sample.number = sample.number == 0 ? 1 : 0;
        CHECK(test, refused_both_ways(VERWIRE_BAD_NUMBER));
    }
}

static void t_a_length_of_four_gigabytes_reserves_nothing(ctest_t *test) {
    verwirekit_head head = {.length = UINT32_MAX, .type = VERWIRE_STEP, .number = 42};
    CHECK(test, sealed_ends(&head, 0, VERWIRE_TOO_LONG));
    head.length = VERWIRE_MOST_BYTES + 1;
    CHECK(test, sealed_ends(&head, 0, VERWIRE_TOO_LONG));
    head.length = VERWIRE_MOST_BYTES;
    verwire_taken taken = verwire_read(file, verwirekit_seal(file, &head, 0), false, &seen);
    CHECK_EQ_U64(test, taken.state, VERWIRE_MORE);
    CHECK_EQ_U64(test, taken.bytes, VERWIRE_MOST_BYTES);
}

static void t_an_unknown_type_is_refused(ctest_t *test) {
    static const uint16_t types[] = {0, 10, UINT16_MAX};
    for (uint32_t index = 0; index < 3; index++) {
        const verwirekit_head head = {.length = VERWIRE_HEAD_BYTES, .type = types[index]};
        CHECK(test, sealed_ends(&head, 0, VERWIRE_UNKNOWN_TYPE));
    }
}

static void t_a_length_that_does_not_fit_the_type_is_refused(ctest_t *test) {
    static const verwirekit_head heads[] = {
        {.length = 24, .type = VERWIRE_STEP, .number = 42}, {.length = 28, .type = VERWIRE_BYE},    {.length = 31, .type = VERWIRE_BYE},
        {.length = 33, .type = VERWIRE_BYE},                {.length = 96, .type = VERWIRE_HELLO},  {.length = 144, .type = VERWIRE_HELLO},
        {.length = 0, .type = VERWIRE_BYE},                 {.length = 23, .type = VERWIRE_BYE},
    };
    for (uint32_t index = 0; index < sizeof heads / sizeof heads[0]; index++) {
        uint32_t body = heads[index].length > VERWIRE_HEAD_BYTES ? heads[index].length - VERWIRE_HEAD_BYTES : 0;
        CHECK(test, sealed_ends(&heads[index], body, VERWIRE_BAD_LENGTH));
    }
}

static void t_a_message_that_is_cut_ends_the_connection(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        verwirekit_sample(type, &sample);
        uint32_t length = verwire_write(&sample, file, sizeof file);
        for (uint32_t cut = 1; cut < length; cut++) {
            CHECK(test, ends(cut, true, VERWIRE_CUT));
        }
    }
}

static void t_a_value_outside_its_list_is_refused(ctest_t *test) {
    static const changed_byte changes[] = {
        {VERWIRE_HELLO, offsetof(verwire_body, hello.zero), 1},      {VERWIRE_FEED, offsetof(verwire_body, place.zero), 1},
        {VERWIRE_CLOSED, offsetof(verwire_body, place.zero), 1},     {VERWIRE_DIFFERS, offsetof(verwire_body, differs.zero), 1},
        {VERWIRE_BYE, offsetof(verwire_body, bye.zero), 1},          {VERWIRE_BYE, offsetof(verwire_body, bye.farewell), 0},
        {VERWIRE_BYE, offsetof(verwire_body, bye.farewell), 5},      {VERWIRE_ANSWER, offsetof(verwire_body, answer.verdict), 0},
        {VERWIRE_ANSWER, offsetof(verwire_body, answer.verdict), 6},
    };
    for (uint32_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        verwirekit_sample(changes[index].type, &sample);
        memcpy((uint8_t *)&sample.body + changes[index].place, &changes[index].value, 1);
        CHECK(test, refused_both_ways(VERWIRE_BAD_VALUE));
    }
    const verwirekit_head head = {.length = 32, .type = VERWIRE_BYE, .zero = 1};
    CHECK(test, sealed_ends(&head, 0, VERWIRE_BAD_VALUE));
}

static bool answer_is_refused(uint32_t verdict, uint32_t due, uint32_t tail_bytes) {
    verwirekit_sample(VERWIRE_ANSWER, &sample);
    sample.body.answer.verdict = verdict;
    sample.body.answer.due = due;
    sample.tail_bytes = tail_bytes;
    return refused_both_ways(VERWIRE_BAD_VALUE);
}

static void t_an_answer_that_contradicts_itself_is_refused(ctest_t *test) {
    CHECK(test, answer_is_refused(VERWIRE_NO_VERDICT, 0, 0));
    CHECK(test, answer_is_refused(VERWIRE_NOT_READY + 1, 0, 0));
    CHECK(test, answer_is_refused(VERWIRE_REFUSED, 0, 1));
    CHECK(test, answer_is_refused(VERWIRE_NOT_READY, 0, 1));
    CHECK(test, answer_is_refused(VERWIRE_SAME, 2, 0));
    for (uint32_t verdict = VERWIRE_WANTED; verdict <= VERWIRE_NOT_READY; verdict++) {
        CHECK(test, answer_is_refused(verdict, 1, 0));
    }
}

static void t_a_name_with_another_sign_is_refused(ctest_t *test) {
    static const char *const names[] = {"Demo", "a b", "7a", "_a", ".a", "a/", "a:", "a`", "a{", "aB", "a-b"};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        verwirekit_sample(VERWIRE_HELLO, &sample);
        sample.tail = (const uint8_t *)names[index];
        sample.tail_bytes = strlen(names[index]) & UINT8_MAX;
        CHECK(test, refused_both_ways(VERWIRE_BAD_VALUE));
    }
}

static void t_a_missing_argument_is_refused(ctest_t *test) {
    verwirekit_sample(VERWIRE_HELLO, &seen);
    verwire_taken taken = verwire_read(NULL, 5, false, &seen);
    CHECK(test, taken.state == VERWIRE_ENDED && taken.reason == VERWIRE_BAD_ARGUMENT && taken.bytes == 0);
    CHECK(test, verwirekit_zeros(&seen));
    taken = verwire_read(file, sizeof file, false, NULL);
    CHECK(test, taken.state == VERWIRE_ENDED && taken.reason == VERWIRE_BAD_ARGUMENT && taken.bytes == 0);
    verwirekit_sample(VERWIRE_STEP, &sample);
    CHECK_EQ_U64(test, verwire_write(NULL, file, sizeof file), 0);
    CHECK_EQ_U64(test, verwire_write(&sample, NULL, sizeof file), 0);
    sample.tail = NULL;
    sample.tail_bytes = 3;
    CHECK_EQ_U64(test, verwire_write(&sample, file, sizeof file), 0);
}

static bool is_untouched(void) {
    bool same = true;
    for (uint32_t place = 0; place < sizeof file; place++) {
        same = same && file[place] == UNTOUCHED;
    }
    return same;
}

static void t_a_buffer_that_is_too_small_is_not_touched(ctest_t *test) {
    for (uint32_t type = VERWIRE_HELLO; type < VERWIRE_TYPES; type++) {
        verwirekit_sample(type, &sample);
        memset(file, UNTOUCHED, sizeof file);
        CHECK_EQ_U64(test, verwire_write(&sample, file, verwire_bytes(type, sample.tail_bytes) - 1), 0);
        CHECK(test, is_untouched());
        sample.number = sample.number == 0 ? 1 : 0;
        CHECK_EQ_U64(test, verwire_write(&sample, file, sizeof file), 0);
        CHECK(test, is_untouched());
    }
}

CTEST_SUITE("verwire_refusal",
            {"a_flipped_bit_ends_the_connection", t_a_flipped_bit_ends_the_connection},
            {"a_question_names_the_number_it_stands_on", t_a_question_names_the_number_it_stands_on},
            {"a_number_where_none_belongs_is_refused", t_a_number_where_none_belongs_is_refused},
            {"a_length_of_four_gigabytes_reserves_nothing", t_a_length_of_four_gigabytes_reserves_nothing},
            {"an_unknown_type_is_refused", t_an_unknown_type_is_refused},
            {"a_length_that_does_not_fit_the_type_is_refused", t_a_length_that_does_not_fit_the_type_is_refused},
            {"a_message_that_is_cut_ends_the_connection", t_a_message_that_is_cut_ends_the_connection},
            {"a_value_outside_its_list_is_refused", t_a_value_outside_its_list_is_refused},
            {"an_answer_that_contradicts_itself_is_refused", t_an_answer_that_contradicts_itself_is_refused},
            {"a_name_with_another_sign_is_refused", t_a_name_with_another_sign_is_refused},
            {"a_missing_argument_is_refused", t_a_missing_argument_is_refused},
            {"a_buffer_that_is_too_small_is_not_touched", t_a_buffer_that_is_too_small_is_not_touched})
