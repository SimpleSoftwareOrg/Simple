#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

enum { DAY_SECONDS = 86400, UNTOUCHED = 777 };

static void t_a_text_gives_its_day_and_second(ctest_t *t) {
    int32_t day = UNTOUCHED;
    int32_t second = UNTOUCHED;
    CHECK(t, eutime_day_second_read(core_str_from_cstr("1970-01-01T00:00:00"), &day, &second));
    CHECK_EQ_I64(t, day, 0);
    CHECK_EQ_I64(t, second, 0);
    CHECK(t, eutime_day_second_read(core_str_from_cstr("2199-12-31 23:59:59.125+02:00"), &day, &second));
    CHECK_EQ_I64(t, day, 84005);
    CHECK_EQ_I64(t, second, DAY_SECONDS - 1);
    CHECK(t, eutime_day_second_read(core_str_from_cstr("2024-02-29x01:02:03"), &day, &second));
    CHECK_EQ_I64(t, day, 19782);
    CHECK_EQ_I64(t, second, 3723);
}

static void t_every_other_text_is_refused(ctest_t *t) {
    static const char *const others[] = {
        "", "2024-01-01T00:00:0", "1969-12-31T23:59:59", "2200-01-01T00:00:00", "2023-02-29T00:00:00", "0000-00-00 00:00:00",
        "2024-01-01T24:00:00", "2024-01-01T23:60:00", "2024-01-01T23:59:60", "2024-01-01T0:00:000", "2024/01/01T00:00:00",
        "2024-01-01T00.00:00", "2024-01-01T00:00.00", "2024-01-01T 1:00:00", "2024-01-01T00:+1:00"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        int32_t day = UNTOUCHED;
        int32_t second = UNTOUCHED;
        bool taken = eutime_day_second_read(core_str_from_cstr(others[index]), &day, &second);
        CHECK_EQ_STR(t, taken || day != UNTOUCHED || second != UNTOUCHED ? others[index] : "", "");
    }
}

static void t_nothing_to_read_or_write_is_refused(ctest_t *t) {
    core_str_t text = core_str_from_cstr("2024-01-01T00:00:00");
    int32_t number = UNTOUCHED;
    CHECK(t, !eutime_day_second_read(text, NULL, &number));
    CHECK(t, !eutime_day_second_read(text, &number, NULL));
    CHECK(t, !eutime_day_second_read((core_str_t){NULL, EUTIME_STAMP_TEXT_BYTES}, &number, &number));
    CHECK_EQ_I64(t, number, UNTOUCHED);
}

static void t_every_second_of_a_day_is_written_and_read(ctest_t *t) {
    char text[] = "2024-02-29T--------";
    core_str_t whole = {text, EUTIME_STAMP_TEXT_BYTES};
    for (int32_t second = 0; second < DAY_SECONDS; second++) {
        int32_t day = 0;
        int32_t again = -1;
        CHECK_EQ_U64(t, eutime_clock_to_text(second, text + EUTIME_DAY_TEXT_BYTES + 1, EUTIME_CLOCK_TEXT_BYTES), EUTIME_CLOCK_TEXT_BYTES);
        CHECK(t, eutime_day_second_read(whole, &day, &again) && again == second);
    }
    CHECK_EQ_STR(t, text, "2024-02-29T23:59:59");
}

static void t_no_clock_is_written_outside_a_day_or_without_room(ctest_t *t) {
    char text[] = "--------";
    CHECK_EQ_U64(t, eutime_clock_to_text(-1, text, sizeof text), 0);
    CHECK_EQ_U64(t, eutime_clock_to_text(DAY_SECONDS, text, sizeof text), 0);
    CHECK_EQ_U64(t, eutime_clock_to_text(0, text, EUTIME_CLOCK_TEXT_BYTES - 1), 0);
    CHECK_EQ_U64(t, eutime_clock_to_text(0, NULL, sizeof text), 0);
    CHECK_EQ_STR(t, text, "--------");
    CHECK_EQ_U64(t, eutime_clock_to_text(0, text, sizeof text), EUTIME_CLOCK_TEXT_BYTES);
    CHECK_EQ_STR(t, text, "00:00:00");
}

CTEST_SUITE("eutime_clock",
    {"a_text_gives_its_day_and_second", t_a_text_gives_its_day_and_second},
    {"every_other_text_is_refused", t_every_other_text_is_refused},
    {"nothing_to_read_or_write_is_refused", t_nothing_to_read_or_write_is_refused},
    {"every_second_of_a_day_is_written_and_read", t_every_second_of_a_day_is_written_and_read},
    {"no_clock_is_written_outside_a_day_or_without_room", t_no_clock_is_written_outside_a_day_or_without_room})
