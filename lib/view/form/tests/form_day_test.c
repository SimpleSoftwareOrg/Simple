#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/form/form_read.h"

enum { UNTOUCHED = -7777, ZONE = 7200 };

typedef struct day_right {
    const char *typed;
    int32_t day;
} day_right;

typedef struct text_wrong {
    const char *typed;
    const char *said;
} text_wrong;

typedef struct moment_right {
    const char *typed;
    int64_t utc;
    const char *said;
} moment_right;

static const day_right days[] = {
    {"2026-12-31", 20818},      {"31.12.2026", 20818}, {"31.12.26", 20818},  {" 31.12.2026\xc2\xa0", 20818},
    {"1.1.2027", 20819},        {"1.02.26", 20485},    {"29.02.2028", 21243}, {"1.1.2000", 10957},
    {"31.12.2099", 47481},   {"31.12.79", 40176},
};

static const text_wrong day_wrong[] = {
    {"31.02.2026", "There is no such day."},
    {"29.02.2027", "There is no such day."},
    {"31.04.2026", "There is no such day."},
    {"32.01.2026", "There is no such day."},
    {"00.01.2026", "There is no such day."},
    {"01.13.2026", "There is no such day."},
    {"2026-02-30", "There is no such day."},
    {"31 Feb", "Write a day, for example 31.12.2026."},
    {"2026-12-31x", "Write a day, for example 31.12.2026."},
    {"31.12.80", "Write a day, for example 31.12.2026."},
    {"31.12.99", "Write a day, for example 31.12.2026."},
    {"31.12", "Write a day, for example 31.12.2026."},
    {"31/12/2026", "Write a day, for example 31.12.2026."},
    {"12-31-2026", "Write a day, for example 31.12.2026."},
    {"31.12.202", "Write a day, for example 31.12.2026."},
    {"31.12.1999", "Write a day, for example 31.12.2026."},
    {"31.12.2100", "Write a day, for example 31.12.2026."},
    {"tomorrow", "Write a day, for example 31.12.2026."},
    {"\xd1\x83\xd1\x82\xd1\x80\xd0\xb5", "Write a day, for example 31.12.2026."},
    {"31.12.2026 \xd0\xb3.", "Write a day, for example 31.12.2026."},
    {"31. 12. 2026", "Write a day, for example 31.12.2026."},
    {"2026.12.31", "Write a day, for example 31.12.2026."},
    {"2026-1-1", "Write a day, for example 31.12.2026."},
    {"20261231", "Write a day, for example 31.12.2026."},
    {"31,12,2026", "Write a day, for example 31.12.2026."},
    {"31\xe2\x80\x8b.12.2026", "Write a day, for example 31.12.2026."},
    {"\xef\xbc\x93\xef\xbc\x91.12.2026", "Write a day, for example 31.12.2026."},
    {"\xc0\xaf", "The text holds signs that cannot be saved."},
};

static const day_right clocks[] = {{"22:00", 1320}, {"9:30", 570},  {"09:30", 570}, {"22.00", 1320},
                                   {"2200", 1320},  {"0000", 0},    {"23:59", 1439}, {" 7:05 ", 425}};

static const char *const clock_wrong[] = {
    "25:00", "24:00", "23:60", "930",      "9",    "22",     "22:0",   "22:000", "22h00",   "22-00",
    "22 00", "10 pm", "2200 pm", "22:00:00", ":30",   "2260", "2400",   "-1:00",  "22,00",  "123:00", "\xef\xbc\x92\xef\xbc\x92:00",
    "22\xe2\x80\x8b:00", "\xd0\xbf\xd0\xbe\xd0\xbb\xd1\x83\xd0\xbd\xd0\xbe\xd1\x89",
};

static const moment_right moments[] = {
    {"31.12.2026 22:00", 1798747200, ""},
    {"2027-07-01\xc2\xa0""22:00", 1814468400, ""},
    {"28.03.2027 02:59", 1806195540, ""},
    {"28.03.2027 04:00", 1806195600, ""},
    {"25.10.2026 02:59", 1792886340, ""},
    {"25.10.2026 03:30", 1792888200, "This hour comes twice that night; the first one is meant."},
    {"25.10.2026 04:00", 1792893600, ""},
};

static const text_wrong moment_wrong[] = {
    {"28.03.2027 03:00", "This hour does not exist in that night."},
    {"28.03.2027 03:59", "This hour does not exist in that night."},
    {"31.12.2026", "Write a day and a time, for example 31.12.2026 22:00."},
    {"22:00", "Write a day and a time, for example 31.12.2026 22:00."},
    {"31.02.2026 22:00", "There is no such day."},
    {"31.12.2026 25:00", "Write a time, for example 22:00."},
    {"22:00 31.12.2026", "Write a day, for example 31.12.2026."},
};

static core_str_t typed_of(const char *text) {
    return core_str_from_cstr(text);
}

static void t_days_are_read_in_three_spellings(ctest_t *test) {
    for (size_t index = 0; index < sizeof days / sizeof days[0]; index++) {
        form_sentence said;
        int32_t day = UNTOUCHED;
        CHECK_EQ_I64(test, form_read_day(typed_of(days[index].typed), true, &day, &said), FORM_READ);
        CHECK_EQ_I64(test, day, days[index].day);
        CHECK_EQ_STR(test, said.text, "");
    }
}

static void t_days_refuse_every_wrong_way(ctest_t *test) {
    for (size_t index = 0; index < sizeof day_wrong / sizeof day_wrong[0]; index++) {
        form_sentence said;
        int32_t day = UNTOUCHED;
        CHECK_EQ_I64(test, form_read_day(typed_of(day_wrong[index].typed), false, &day, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, day_wrong[index].said);
        CHECK_EQ_I64(test, day, UNTOUCHED);
    }
}

static void t_clocks_are_read(ctest_t *test) {
    for (size_t index = 0; index < sizeof clocks / sizeof clocks[0]; index++) {
        form_sentence said;
        uint32_t minute = 0;
        CHECK_EQ_I64(test, form_read_clock(typed_of(clocks[index].typed), true, &minute, &said), FORM_READ);
        CHECK_EQ_I64(test, minute, clocks[index].day);
    }
}

static void t_clocks_refuse_every_wrong_way(ctest_t *test) {
    for (size_t index = 0; index < sizeof clock_wrong / sizeof clock_wrong[0]; index++) {
        form_sentence said;
        uint32_t minute = 7777;
        CHECK_EQ_I64(test, form_read_clock(typed_of(clock_wrong[index]), false, &minute, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, "Write a time, for example 22:00.");
        CHECK_EQ_I64(test, minute, 7777);
    }
}

static void t_empty_day_clock_and_moment_are_missing_or_nothing(ctest_t *test) {
    form_moment_rule rule = {ZONE, true, {0}};
    form_sentence said;
    int32_t day = 0;
    uint32_t minute = 0;
    int64_t utc = 0;
    CHECK_EQ_I64(test, form_read_day(typed_of(""), false, &day, &said), FORM_EMPTY);
    CHECK_EQ_I64(test, form_read_clock(typed_of(" "), false, &minute, &said), FORM_EMPTY);
    CHECK_EQ_I64(test, form_read_moment(typed_of(""), &rule, &utc, &said), FORM_FAULT);
    CHECK_EQ_STR(test, said.text, "Please fill this in.");
    CHECK_EQ_I64(test, form_read_day(typed_of(""), true, &day, &said), FORM_FAULT);
    CHECK_EQ_I64(test, form_read_clock(typed_of(""), true, &minute, &said), FORM_FAULT);
}

static void t_moments_follow_the_change_of_clocks(ctest_t *test) {
    form_moment_rule rule = {ZONE, true, {0}};
    for (size_t index = 0; index < sizeof moments / sizeof moments[0]; index++) {
        form_sentence said;
        int64_t utc = 0;
        CHECK_EQ_I64(test, form_read_moment(typed_of(moments[index].typed), &rule, &utc, &said), FORM_READ);
        CHECK_EQ_I64(test, utc, moments[index].utc);
        CHECK_EQ_STR(test, said.text, moments[index].said);
    }
}

static void t_moments_refuse_the_skipped_hour_and_half_answers(ctest_t *test) {
    form_moment_rule rule = {ZONE, false, {0}};
    for (size_t index = 0; index < sizeof moment_wrong / sizeof moment_wrong[0]; index++) {
        form_sentence said;
        int64_t utc = UNTOUCHED;
        CHECK_EQ_I64(test, form_read_moment(typed_of(moment_wrong[index].typed), &rule, &utc, &said), FORM_FAULT);
        CHECK_EQ_STR(test, said.text, moment_wrong[index].said);
        CHECK_EQ_I64(test, utc, UNTOUCHED);
    }
}

static void t_a_moment_of_a_minute_past_the_day_is_refused(ctest_t *test) {
    form_sentence said;
    int64_t utc = 0;
    form_wall late = {20818, 1439};
    CHECK_EQ_I64(test, form_moment_at(&late, ZONE, &utc, &said), FORM_READ);
    late.minute = 1440;
    CHECK_EQ_I64(test, form_moment_at(&late, ZONE, &utc, &said), FORM_FAULT);
}

static core_str_t example_in(const form_sentence *said) {
    core_str_t whole = core_str_from_cstr(said->text);
    core_str_t lead = core_str_from_cstr("for example ");
    size_t first = core_str_find(whole, lead);
    if (first == CORE_NPOS) return (core_str_t){NULL, 0};
    first += lead.len;
    return (core_str_t){whole.ptr + first, whole.len - first - 1};
}

static void t_day_clock_and_moment_examples_are_read_back(ctest_t *test) {
    form_moment_rule rule = {ZONE, true, {0}};
    form_sentence said;
    form_sentence again;
    int32_t day = 0;
    uint32_t minute = 0;
    int64_t utc = 0;
    CHECK_EQ_I64(test, form_read_day(typed_of("x"), true, &day, &said), FORM_FAULT);
    CHECK_EQ_I64(test, form_read_day(example_in(&said), true, &day, &again), FORM_READ);
    CHECK_EQ_I64(test, day, 20818);
    CHECK_EQ_I64(test, form_read_clock(typed_of("x"), true, &minute, &said), FORM_FAULT);
    CHECK_EQ_I64(test, form_read_clock(example_in(&said), true, &minute, &again), FORM_READ);
    CHECK_EQ_U64(test, minute, 1320);
    CHECK_EQ_I64(test, form_read_moment(typed_of("x"), &rule, &utc, &said), FORM_FAULT);
    CHECK_EQ_I64(test, form_read_moment(example_in(&said), &rule, &utc, &again), FORM_READ);
    CHECK_EQ_I64(test, utc, 1798747200);
}

CTEST_SUITE("form_day", {"days_are_read_in_three_spellings", t_days_are_read_in_three_spellings},
            {"days_refuse_every_wrong_way", t_days_refuse_every_wrong_way}, {"clocks_are_read", t_clocks_are_read},
            {"clocks_refuse_every_wrong_way", t_clocks_refuse_every_wrong_way},
            {"empty_day_clock_and_moment_are_missing_or_nothing", t_empty_day_clock_and_moment_are_missing_or_nothing},
            {"moments_follow_the_change_of_clocks", t_moments_follow_the_change_of_clocks},
            {"moments_refuse_the_skipped_hour_and_half_answers", t_moments_refuse_the_skipped_hour_and_half_answers},
            {"a_moment_of_a_minute_past_the_day_is_refused", t_a_moment_of_a_minute_past_the_day_is_refused},
            {"day_clock_and_moment_examples_are_read_back", t_day_clock_and_moment_examples_are_read_back})
