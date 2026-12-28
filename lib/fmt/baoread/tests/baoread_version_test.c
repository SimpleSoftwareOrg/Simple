#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/baoread/baoread.h"

static const char note[] = "typed-by-a-person-0123456789";

static baoread reader;

typedef struct version_case {
    const char *answer;
    baoread_rc wanted;
    uint32_t number;
} version_case;

static baoread_rc read_version(const char *text) {
    if (!baoread_start(&reader, BAOREAD_VERSION)) return BAOREAD_BAD;
    if (!baoread_feed(&reader, core_str_from_cstr(text))) return BAOREAD_BAD;
    return baoread_end(&reader);
}

static void check_cases(ctest_t *test, const version_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, read_version(cases[index].answer), cases[index].wanted);
        CHECK_EQ_U64(test, baoread_number(&reader), cases[index].number);
    }
}

static void t_the_current_version_is_read(ctest_t *test) {
    static const version_case cases[] = {
        {"{\"data\":{\"current_version\":1,\"versions\":{\"1\":{\"deletion_time\":\"\",\"destroyed\":false}}}}", BAOREAD_OK, 1},
        {"{\"data\":{\"versions\":{\"10\":{\"deletion_time\":\"\",\"destroyed\":false},\"9\":{\"deletion_time\":\"2026-01-01T00:00:00Z\","
         "\"destroyed\":true}},\"current_version\":10}}", BAOREAD_OK, 10},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_deleted_or_destroyed_newest_version_is_missing(ctest_t *test) {
    static const version_case cases[] = {
        {"{\"data\":{\"current_version\":2,\"versions\":{\"1\":{\"deletion_time\":\"\",\"destroyed\":false},"
         "\"2\":{\"deletion_time\":\"2026-12-28T20:00:00Z\",\"destroyed\":false}}}}", BAOREAD_LACKS, 0},
        {"{\"data\":{\"current_version\":2,\"versions\":{\"1\":{\"deletion_time\":\"\",\"destroyed\":false},"
         "\"2\":{\"deletion_time\":\"\",\"destroyed\":true}}}}", BAOREAD_LACKS, 0},
        {"{\"data\":{\"current_version\":0,\"versions\":{}}}", BAOREAD_LACKS, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_list_that_does_not_fit_together_is_bad(ctest_t *test) {
    static const version_case cases[] = {
        {"{\"data\":{\"versions\":{}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":3,\"versions\":{\"1\":{\"deletion_time\":\"\",\"destroyed\":false}}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":1,\"versions\":{\"1\":{\"destroyed\":false},\"1\":{\"destroyed\":false}}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":1,\"versions\":{\"one\":{\"destroyed\":false}}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":1,\"versions\":{\"1\":true}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":-1,\"versions\":{}}}", BAOREAD_BAD, 0},
        {"{\"data\":{\"current_version\":9999999999,\"versions\":{}}}", BAOREAD_BAD, 0},
    };
    check_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static bool reader_holds(const char *text) {
    const char *bytes = (const char *)&reader;
    size_t len = strlen(text);
    for (size_t at = 0; at + len <= sizeof reader; at++) {
        if (memcmp(bytes + at, text, len) == 0) return true;
    }
    return false;
}

static void t_a_persons_notes_are_not_kept_as_an_answer(ctest_t *test) {
    CHECK_EQ_I64(test, read_version("{\"data\":{\"current_version\":4,\"custom_metadata\":{\"current_version\":\"typed-by-a-person-0123456789\","
                                    "\"versions\":\"typed\"},\"versions\":{\"4\":{\"created_time\":\"2026-12-28T20:26:28.742265216Z\","
                                    "\"deletion_time\":\"\",\"destroyed\":false}}}}"), BAOREAD_OK);
    CHECK_EQ_U64(test, baoread_number(&reader), 4);
    CHECK(test, baoread_text(&reader).len == 0);
    CHECK(test, !reader_holds(note));
}

CTEST_SUITE("baoread_version",
            {"the_current_version_is_read", t_the_current_version_is_read},
            {"a_deleted_or_destroyed_newest_version_is_missing", t_a_deleted_or_destroyed_newest_version_is_missing},
            {"a_list_that_does_not_fit_together_is_bad", t_a_list_that_does_not_fit_together_is_bad},
            {"a_persons_notes_are_not_kept_as_an_answer", t_a_persons_notes_are_not_kept_as_an_answer})
