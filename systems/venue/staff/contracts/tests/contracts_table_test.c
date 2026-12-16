#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

typedef struct shift_case {
    const char *name;
    const char *start_day;
    const char *end_day;
    int32_t start_minute;
    int32_t end_minute;
    uint8_t break_minutes;
    int32_t worked;
    int32_t night;
    int32_t converted;
} shift_case;

static const shift_case shift_cases[] = {
    {"autumn, the whole night", "2026-10-24", "2026-10-25", 1320, 360, 30, 510, 510, 583},
    {"autumn, two to five is four hours", "2026-10-25", "2026-10-25", 120, 300, 0, 240, 240, 274},
    {"autumn, over before the clock changes", "2026-10-24", "2026-10-25", 1200, 120, 0, 360, 240, 394},
    {"autumn, begun after the clock changed", "2026-10-25", "2026-10-25", 300, 780, 30, 450, 60, 450},
    {"autumn, evening to morning", "2026-10-24", "2026-10-25", 1200, 480, 30, 750, 540, 827},
    {"spring, the whole night", "2027-03-27", "2027-03-28", 1320, 360, 30, 390, 390, 446},
    {"spring, two to five is two hours", "2027-03-28", "2027-03-28", 120, 300, 0, 120, 120, 120},
    {"spring, over before the clock changes", "2027-03-27", "2027-03-28", 1200, 120, 0, 360, 240, 394},
    {"spring, evening to morning", "2027-03-27", "2027-03-28", 1200, 480, 30, 630, 420, 690},
    {"spring 2026, evening to morning", "2026-03-28", "2026-03-29", 1200, 480, 30, 630, 420, 690},
    {"an ordinary night over midnight", "2026-12-16", "2026-12-17", 1200, 240, 30, 450, 360, 501},
    {"over midnight into a holiday", "2026-12-23", "2026-12-24", 1200, 240, 30, 450, 360, 501},
    {"over midnight out of a holiday", "2026-12-26", "2026-12-27", 1200, 240, 30, 450, 360, 501},
    {"over midnight into a moved rest day", "2026-12-27", "2026-12-28", 1200, 240, 30, 450, 360, 501},
    {"a holiday from its midnight", "2026-12-24", "2026-12-24", 0, 480, 30, 450, 360, 501},
    {"up to the midnight of a holiday", "2026-12-23", "2026-12-24", 960, 0, 30, 450, 120, 450},
};

typedef struct norm_case {
    const char *first;
    const char *last;
    int32_t days;
} norm_case;

static const norm_case norm_cases[] = {
    {"2026-01-01", "2026-01-31", 21}, {"2026-04-01", "2026-04-30", 20}, {"2026-05-01", "2026-05-31", 18},
    {"2026-09-01", "2026-09-30", 20}, {"2026-11-01", "2026-11-30", 21}, {"2026-12-01", "2026-12-31", 20},
    {"2027-03-01", "2027-03-31", 22}, {"2027-04-01", "2027-04-30", 21}, {"2027-05-01", "2027-05-31", 17},
    {"2027-12-01", "2027-12-31", 20}, {"2026-12-24", "2026-12-28", 0}, {"2026-12-01", "2027-01-31", 40},
};

static int64_t table_at(const char *day, int32_t minute) {
    return eutime_local_to_utc(contracts_bench_day(day), minute * 60, CONTRACTS_UTC_OFFSET_S);
}

static bool shift_holds(const shift_case *row) {
    contracts_minutes found;
    if (!contracts_shift_minutes(table_at(row->start_day, row->start_minute), table_at(row->end_day, row->end_minute),
                                 row->break_minutes, &found)) {
        return false;
    }
    return found.worked == row->worked && found.night == row->night && found.converted == row->converted;
}

static void t_shift_minutes_over_clock_changes_and_holidays(ctest_t *test) {
    for (size_t index = 0; index < sizeof shift_cases / sizeof shift_cases[0]; index++) {
        const shift_case *row = &shift_cases[index];
        CHECK_EQ_STR(test, shift_holds(row) ? row->name : "other minutes", row->name);
    }
}

static void t_the_norm_of_a_month_leaves_out_its_holidays(ctest_t *test) {
    staff_contract part = {.kind = STAFF_KIND_PART_TIME, .start_day = contracts_bench_day("2025-12-01"), .daily_minutes = 240};
    staff_contract full = {.kind = STAFF_KIND_FULL_TIME, .start_day = contracts_bench_day("2025-12-01"), .daily_minutes = 480};
    for (size_t index = 0; index < sizeof norm_cases / sizeof norm_cases[0]; index++) {
        const norm_case *row = &norm_cases[index];
        int32_t first = contracts_bench_day(row->first), last = contracts_bench_day(row->last);
        CHECK_EQ_I64(test, contracts_norm_minutes(&part, first, last), (int64_t)row->days * 240);
        CHECK_EQ_I64(test, contracts_norm_minutes(&full, first, last), (int64_t)row->days * 480);
    }
}

CTEST_SUITE("contracts_table",
    {"shift_minutes_over_clock_changes_and_holidays", t_shift_minutes_over_clock_changes_and_holidays},
    {"the_norm_of_a_month_leaves_out_its_holidays", t_the_norm_of_a_month_leaves_out_its_holidays})
