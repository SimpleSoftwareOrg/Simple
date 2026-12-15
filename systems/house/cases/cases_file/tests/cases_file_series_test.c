#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_file/cases_file_show.h"

enum { ID_BYTES = CASES_SERIES_BYTES / CASES_SERIES };

static const char one[] = "00112233445566778899aabbccddeeff";
static uint8_t series[CASES_SERIES_BYTES];
static uint8_t count;

static bool reads(const char *text) {
    memset(series, 0, sizeof series);
    return cases_file_show_series((core_str_t){text, strlen(text)}, series, &count);
}

static void t_one_id_reads_in_either_case(ctest_t *test) {
    CHECK(test, reads(one));
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, series[0], 0x00);
    CHECK_EQ_U64(test, series[1], 0x11);
    CHECK_EQ_U64(test, series[ID_BYTES - 1], 0xff);
    CHECK(test, reads("00112233445566778899AABBCCDDEEFF"));
    CHECK_EQ_U64(test, series[ID_BYTES - 1], 0xff);
}

static void t_four_ids_fit_and_a_fifth_does_not(ctest_t *test) {
    char text[(CASES_SERIES + 1) * sizeof one];
    uint32_t used = 0;
    for (uint32_t index = 0; index <= CASES_SERIES; index++) {
        memcpy(text + used, one, sizeof one);
        if (index + 1u == CASES_SERIES) CHECK(test, reads(text) && count == CASES_SERIES);
        used += sizeof one;
        text[used - 1u] = ' ';
    }
    text[used - 1u] = 0;
    CHECK(test, !reads(text));
}

static void t_a_broken_id_or_no_id_is_refused(ctest_t *test) {
    CHECK(test, !reads(""));
    CHECK(test, !reads("   "));
    CHECK(test, !reads("0011"));
    CHECK(test, !reads("00112233445566778899aabbccddeefg"));
    CHECK(test, !reads("00112233445566778899aabbccddeeff0"));
}

CTEST_SUITE("cases_file_series", {"one_id_reads_in_either_case", t_one_id_reads_in_either_case},
            {"four_ids_fit_and_a_fifth_does_not", t_four_ids_fit_and_a_fifth_does_not},
            {"a_broken_id_or_no_id_is_refused", t_a_broken_id_or_no_id_is_refused})
