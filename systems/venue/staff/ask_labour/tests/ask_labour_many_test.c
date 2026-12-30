#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { EVENTS = 35, FIRST_LATE_EVENT = 100, SHIFT_MINUTES = 480, CROWD_MINUTES = 60, CROWD = 8, FIRST_OF_CROWD = 5 };

static const char k_month[] = "{\"month\":\"2026-11\"}";

static bench_shift_spec crowd[EVENTS * SHIFTS_PER_EVENT];
static char nights[EVENTS][11];

static bool crowded_month(void) {
    staff_contract contract = bench_employed(BENCH_BAR_A, "2026-10-01", "2026-11");
    if (!bench_world("2026-10-28", 18) || !ask_labour_bench_contract(&contract)) return false;
    for (unsigned event = 0; event < EVENTS; event++) {
        unsigned day = event % 20u + 1u;
        memcpy(nights[event], "2026-11-01", sizeof nights[event]);
        nights[event][8] = (char)('0' + day / 10u);
        nights[event][9] = (char)('0' + day % 10u);
        for (unsigned shift = 0; shift < SHIFTS_PER_EVENT; shift++) {
            crowd[event * SHIFTS_PER_EVENT + shift] = (bench_shift_spec){event + 1u, nights[event], 14, CROWD_MINUTES, BENCH_DOOR,
                                                                            FIRST_OF_CROWD + shift % CROWD};
        }
    }
    return bench_shifts(crowd, EVENTS * SHIFTS_PER_EVENT);
}

static bool late_shift(unsigned event, const char *night, int hour, int minutes) {
    bench_shift_spec spec = {FIRST_LATE_EVENT + event, night, hour, minutes, BENCH_BAR, BENCH_BAR_A};
    return ask_labour_bench_shift(&spec);
}

static void t_a_break_behind_512_other_findings_still_refuses(ctest_t *test) {
    staff_answered_records refused = {.outcome = STAFF_OUTCOME_REFUSED, .month_day = ask_labour_bench_month("2026-11"),
                                      .shifts = 1, .minutes = 1};
    CHECK(test, crowded_month());
    CHECK(test, late_shift(1, "2026-11-27", 22, SHIFT_MINUTES) && late_shift(2, "2026-11-28", 14, 240));
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_APPROVE_SCHEDULE, k_month, &refused));
}

static void t_a_sound_month_behind_512_other_findings_is_approved(ctest_t *test) {
    staff_schedule_row row = labour_bench_row(FIRST_LATE_EVENT + 1, "2026-11-27", 22, SHIFT_MINUTES);
    staff_approve request = {.month_day = ask_labour_bench_month("2026-11"), .shifts = 1, .minutes = SHIFT_MINUTES - BENCH_BREAK,
                             .row_count = 1};
    row.person = BENCH_BAR_A;
    request.hash = ask_labour_bench_hash(&row, 1);
    CHECK(test, crowded_month() && late_shift(1, "2026-11-27", 22, SHIFT_MINUTES));
    CHECK(test, bench_approve_is(k_month, &request, &row));
}

static bool ill_prepared_month(void) {
    if (!crowded_month()) return false;
    for (uint32_t person = FIRST_OF_CROWD; person < FIRST_OF_CROWD + CROWD; person++) {
        staff_contract contract = bench_contract_of(person, STAFF_KIND_PART_TIME, "2026-10-01", BENCH_PART_DAILY);
        contract.end_day = ask_labour_bench_day("2026-10-31");
        if (!ask_labour_bench_contract(&contract)) return false;
    }
    return true;
}

static void t_all_the_breaks_are_counted(ctest_t *test) {
    staff_answered_records refused = {.outcome = STAFF_OUTCOME_REFUSED, .month_day = ask_labour_bench_month("2026-11"),
                                      .shifts = EVENTS * SHIFTS_PER_EVENT, .minutes = 1};
    CHECK(test, ill_prepared_month());
    CHECK(test, ask_labour_bench_records(STAFF_TOOL_APPROVE_SCHEDULE, k_month, &refused));
}

CTEST_SUITE("ask_labour_many",
            {"a_break_behind_512_other_findings_still_refuses", t_a_break_behind_512_other_findings_still_refuses},
            {"a_sound_month_behind_512_other_findings_is_approved", t_a_sound_month_behind_512_other_findings_is_approved},
            {"all_the_breaks_are_counted", t_all_the_breaks_are_counted})
