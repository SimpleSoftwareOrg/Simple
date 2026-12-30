#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/file/measurefile.h"

static const char good[] = "m-20260101T120000-12.raw";
static const int64_t good_ms = INT64_C(1767268800000);

static bool reads(const char *name) {
    int64_t at_ms = 0;
    uint32_t start = 0;
    return measurefile_name_read(core_str_from_cstr(name), &at_ms, &start);
}

static void t_a_name_says_time_and_start(ctest_t *test) {
    char name[MEASUREFILE_NAME_MOST + 1];
    core_buf_t into;
    int64_t at_ms = 0;
    uint32_t start = 0;
    (void)core_buf_init(&into, name, sizeof name);
    CHECK(test, measurefile_name_write(&into, good_ms + 999, 12));
    CHECK_EQ_STR(test, name, good);
    CHECK(test, measurefile_name_read(core_str_from_cstr(good), &at_ms, &start));
    CHECK_EQ_I64(test, at_ms, good_ms);
    CHECK_EQ_U64(test, start, 12);
    (void)core_buf_init(&into, name, sizeof name);
    CHECK(test, measurefile_name_write(&into, INT64_C(7258118399999), UINT32_MAX));
    CHECK_EQ_STR(test, name, "m-21991231T235959-4294967295.raw");
    CHECK_EQ_U64(test, strlen(name), MEASUREFILE_NAME_MOST);
    CHECK(test, reads(name));
}

static void t_a_time_or_start_without_a_name_is_refused(ctest_t *test) {
    char name[MEASUREFILE_NAME_MOST + 1];
    core_buf_t into;
    (void)core_buf_init(&into, name, sizeof name);
    CHECK(test, !measurefile_name_write(&into, -1, 1));
    CHECK(test, !measurefile_name_write(&into, good_ms, 0));
    CHECK(test, !measurefile_name_write(&into, INT64_C(7258118400000), 1));
    CHECK(test, !measurefile_name_write(&into, INT64_MAX, 1));
}

static void t_one_other_letter_is_no_name(ctest_t *test) {
    char name[sizeof good];
    for (size_t place = 0; place < sizeof good - 1u; place++) {
        for (int letter = 1; letter <= UINT8_MAX; letter++) {
            memcpy(name, good, sizeof good);
            name[place] = (char)letter;
            if (name[place] == good[place] || (letter >= '0' && letter <= '9')) continue;
            CHECK(test, !reads(name));
        }
    }
}

static void t_a_form_that_is_never_written_is_no_name(ctest_t *test) {
    static const char *const others[] = {
        "", "m-", "m-20260101T120000-.raw", "m-20260101T120000-0.raw", "m-20260101T120000-012.raw", "m-20260101T120000-4294967296.raw",
        "m-20260101T120000-18446744073709551628.raw", "m-20260101T240000-12.raw", "m-20260101T126000-12.raw", "m-20260101T120060-12.raw",
        "m-20260229T120000-12.raw", "m-20261301T120000-12.raw", "m-20260101T120000-12.raw.cut", "m-20260101T120000-12.raw.poisoned",
        "m-20260101T120000-12.ra", "m-20260101T120000-12", "mm-20260101T120000-12.raw", "m-20260101120000-12.raw",
    };
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !reads(others[index]));
    }
}

CTEST_SUITE("measurefile_name",
            {"a_name_says_time_and_start", t_a_name_says_time_and_start},
            {"a_time_or_start_without_a_name_is_refused", t_a_time_or_start_without_a_name_is_refused},
            {"one_other_letter_is_no_name", t_one_other_letter_is_no_name},
            {"a_form_that_is_never_written_is_no_name", t_a_form_that_is_never_written_is_no_name})
