#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

enum { PERSON_AL = 6, NIGHT_HOUR = 22, NIGHT_LONG = 480, FITTING = 10, TOO_MANY = 20, HARMLESS = 18, ROOM = 4096, CROWD = 8, FIRST_OF_CROWD = 10 };

static contracts_finding everything[ROOM];

static bool full_event(unsigned number, uint8_t flags) {
    char identity[37];
    char date[11];
    rb_event_spec event = {identity, date, NIGHT_HOUR, 0, NIGHT_LONG, "Crowded", NULL, 0};
    (void)snprintf(identity, sizeof identity, "5%07x-0000-4000-8000-000000000000", number);
    (void)snprintf(date, sizeof date, "2026-12-%02u", number % 28u + 1u);
    if (!rb_event(&event)) return false;
    for (unsigned slot = 1; slot <= SHIFTS_PER_EVENT; slot++) {
        rb_row_spec row = {identity, RB_BARMAN, (uint8_t)slot, flags, FIRST_OF_CROWD + slot % CROWD};
        if (!rb_row(&row)) return false;
    }
    return true;
}

static bool crowd_breaks_rules(unsigned events) {
    if (!rb_scene()) return false;
    for (uint32_t person = FIRST_OF_CROWD; person < FIRST_OF_CROWD + CROWD; person++) {
        staff_contract part = rb_contract_of(person, STAFF_KIND_PART_TIME, "2026-11-01", 240);
        part.register_day = 0;
        part.medical_day = 0;
        rb_person(person, "Al", "al@example.com", true);
        if (!rb_contract(&part)) return false;
    }
    for (unsigned event = 0; event < events; event++) {
        if (!full_event(event, STAFF_ROW_TIMES_FIXED)) return false;
    }
    return rb_publish();
}

static size_t all_breaks(void) {
    shifts_reader reader = {.roster = rb_roster(), .calendar = rb_calendar()};
    contracts_world world = {.book = rb_book(), .reader = &reader};
    worktime_range range = {rb_day("2026-12-01"), rb_day("2026-12-31")};
    contracts_found found = {.items = everything, .cap = ROOM};
    size_t count = contracts_findings(&world, &range, &found);
    size_t breaks = 0;
    for (size_t index = 0; index < count; index++) breaks += contracts_blocking(everything[index].rule) ? 1u : 0u;
    return found.matched == count ? breaks : 0;
}

static size_t parts_in(const char *text, const char *part) {
    size_t count = 0;
    for (const char *next = strstr(text, part); next != NULL; next = strstr(next + 1, part)) count++;
    return count;
}

static const char *refusal(void) {
    staff_answered_records answered = rb_answered(STAFF_TOOL_APPROVE_SCHEDULE, STAFF_OUTCOME_REFUSED);
    bool is_error = false;
    const char *text;
    answered.month_day = rb_day("2026-12-01");
    if (rb_deliver(&answered, "", rb_local("2026-12-01", 12, 0), false) != EVTEST_OK) return "(not delivered)";
    text = rb_text(&is_error);
    return text != NULL && is_error ? text : "(no reply)";
}

static void t_a_refusal_lists_more_than_512_breaks(ctest_t *test) {
    const char *text;
    size_t breaks;
    CHECK(test, crowd_breaks_rules(FITTING));
    breaks = all_breaks();
    text = refusal();
    CHECK(test, breaks > 512);
    CHECK_EQ_U64(test, parts_in(text, "\n- "), breaks);
    CHECK_EQ_U64(test, parts_in(text, "not shown"), 0);
    CHECK(test, strstr(text, "- NOT_REGISTERED Al (17) Thu 2026-12-10 (rule 9)\n") != NULL);
}

static void t_a_refusal_that_is_too_long_tells_how_many_breaks_are_not_shown(ctest_t *test) {
    char last[96];
    const char *text;
    const char *end;
    size_t breaks;
    size_t lines;
    CHECK(test, crowd_breaks_rules(TOO_MANY));
    breaks = all_breaks();
    text = refusal();
    lines = parts_in(text, "\n- ");
    CHECK(test, lines > 512 && lines < breaks);
    (void)snprintf(last, sizeof last, "\nMore not shown: %zu breaks; get_labour_report with a person shows them.\n", breaks - lines);
    end = strstr(text, last);
    CHECK(test, end != NULL && end[strlen(last)] == '\0');
}

static bool one_late_break(uint8_t reference_months) {
    staff_contract part = rb_contract_of(PERSON_AL, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    part.reference_months = reference_months;
    if (reference_months != 0) part.period_start_day = rb_day("2026-12-01");
    part.register_day = rb_day("2026-12-31");
    if (!rb_scene() || !rb_contract(&part)) return false;
    rb_person(PERSON_AL, "Al", "al@example.com", true);
    for (unsigned event = 0; event < HARMLESS; event++) {
        if (!full_event(event, 0)) return false;
    }
    return true;
}

static bool late_shift(void) {
    rb_event_spec event = {"60000000-0000-4000-8000-000000000001", "2026-12-28", 18, 0, 240, "Late", NULL, 0};
    rb_row_spec row = {event.event, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, PERSON_AL};
    return rb_event(&event) && rb_row(&row) && rb_publish();
}

static void t_a_break_behind_512_other_findings_is_named(ctest_t *test) {
    CHECK(test, one_late_break(0) && late_shift());
    CHECK_EQ_STR(test, refusal(), "Refused: the schedule of 2026-12 breaks 1 rule; nothing approved.\n"
                                  "- NOT_REGISTERED Al (6) Mon 2026-12-28 (rule 9)\n");
}

static void t_the_hours_name_the_rules_of_the_last_nights(ctest_t *test) {
    staff_answered_records answered = rb_export_answer(STAFF_PART_HOURS, "2026-12-01", 0);
    bool is_error = false;
    CHECK(test, one_late_break(1) && late_shift());
    CHECK(test, rb_deliver(&answered, "", rb_local("2027-01-04", 12, 0), false) == EVTEST_OK);
    CHECK(test, strstr(rb_text(&is_error), ";BELOW_NORM NOT_REGISTERED\n") != NULL);
}

CTEST_SUITE("view_records_many",
            {"a_refusal_lists_more_than_512_breaks", t_a_refusal_lists_more_than_512_breaks},
            {"a_refusal_that_is_too_long_tells_how_many_breaks_are_not_shown",
             t_a_refusal_that_is_too_long_tells_how_many_breaks_are_not_shown},
            {"a_break_behind_512_other_findings_is_named", t_a_break_behind_512_other_findings_is_named},
            {"the_hours_name_the_rules_of_the_last_nights", t_the_hours_name_the_rules_of_the_last_nights})
