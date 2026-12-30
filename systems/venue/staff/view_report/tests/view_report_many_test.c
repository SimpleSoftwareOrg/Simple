#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_report/tests/view_report_bench.h"

enum { NIGHTS = 28, AT_ONCE = 4, CROWD = 8, FIRST_OF_CROWD = 10, ROOM = 4096, PAGES_MOST = 64, LATE_EVENT = 300 };

static contracts_finding everything[ROOM];

static bool crowd(unsigned events, unsigned shifts, uint32_t first_person, uint32_t people) {
    char date[11];
    for (unsigned event = 0; event < events; event++) {
        (void)snprintf(date, sizeof date, "2026-12-%02u", event % NIGHTS + 1u);
        for (unsigned shift = 0; shift < shifts; shift++) {
            vr_shift_spec spec = {event + 1u, date, event < NIGHTS ? 22 : 13, 0, 480, VR_DOOR, first_person + shift % people, false};
            if (!vr_shift(&spec)) return false;
        }
    }
    return true;
}

static bool december(bool registered) {
    staff_contract contract = vr_contract(VR_BAR_A, STAFF_KIND_PART_TIME, "2026-10-01", 240);
    if (!registered) contract.register_day = contract.medical_day = 0;
    return vr_scene(vr_local("2027-01-03", 12, 0)) && vr_person(VR_ANA, "Ana Sample") && vr_person(VR_BAR_A, "Bar A") && vr_put(&contract);
}

static bool crowded_by_others(void) {
    vr_shift_spec late = {LATE_EVENT, "2026-12-28", 20, 0, 480, VR_BAR, VR_BAR_A, true};
    return december(true) && crowd(NIGHTS, SHIFTS_PER_EVENT, FIRST_OF_CROWD, CROWD) && vr_shift(&late) && vr_publish();
}

static bool crowded_by_one(void) {
    return december(false) && crowd(2 * NIGHTS, AT_ONCE, VR_BAR_A, 1) && vr_publish();
}

static size_t parts_in(const char *text, const char *part) {
    size_t count = 0;
    for (const char *next = strstr(text, part); next != NULL; next = strstr(next + 1, part)) count++;
    return count;
}

static size_t findings_of(uint32_t person) {
    contracts_world world = vr_world();
    worktime_range range = {vr_day("2026-12-01"), vr_day("2026-12-31")};
    contracts_found found = {.items = everything, .cap = ROOM};
    size_t count = contracts_findings(&world, &range, &found);
    size_t total = 0;
    for (size_t index = 0; index < count; index++) total += everything[index].person == person || everything[index].person == 0 ? 1u : 0u;
    return found.matched == count ? total : 0;
}

static void t_a_break_behind_512_findings_of_others_is_shown(ctest_t *test) {
    staff_answered_report report = vr_report("2026-12", NULL, 0);
    const char *text;
    CHECK(test, crowded_by_others());
    text = vr_text(&report);
    CHECK(test, strstr(text, "\nFindings: SHIFT_TOO_LONG Mon 2026-12-28 (rule 1).\n") != NULL);
}

typedef struct read_through {
    size_t findings;
    size_t pages;
    size_t continued;
    size_t cut;
    size_t closed;
    bool ended;
} read_through;

static read_through read_all(uint32_t person) {
    staff_answered_report report = vr_report("2026-12", NULL, person);
    read_through all = {.ended = false};
    while (!all.ended && all.pages < PAGES_MOST) {
        const char *text = vr_text(&report);
        size_t next = vr_number_after(text, "call again with offset ");
        all.findings += parts_in(text, " (rule ");
        all.continued += parts_in(text, "\nFindings, continued: ");
        all.cut += parts_in(text, "),\n");
        all.closed += parts_in(text, ").\n");
        all.pages++;
        all.ended = next == 0;
        if (next != 0 && next <= report.offset) return all;
        report.offset = (uint32_t)next;
    }
    return all;
}

static void t_all_the_findings_of_one_person_can_be_read(ctest_t *test) {
    read_through all;
    size_t total;
    CHECK(test, crowded_by_one());
    total = findings_of(VR_BAR_A);
    all = read_all(VR_BAR_A);
    CHECK(test, total > 512);
    CHECK(test, all.ended);
    CHECK(test, all.pages > 1 && all.continued > 0);
    CHECK_EQ_U64(test, all.cut, all.continued);
    CHECK_EQ_U64(test, all.closed, 1);
    CHECK_EQ_U64(test, all.findings, total);
}

static void t_the_team_report_reads_through_a_crowded_person_too(ctest_t *test) {
    read_through all;
    CHECK(test, crowded_by_one());
    all = read_all(0);
    CHECK(test, all.ended);
    CHECK_EQ_U64(test, all.findings, findings_of(VR_BAR_A) - 1u);
}

CTEST_SUITE("view_report_many",
            {"a_break_behind_512_findings_of_others_is_shown", t_a_break_behind_512_findings_of_others_is_shown},
            {"all_the_findings_of_one_person_can_be_read", t_all_the_findings_of_one_person_can_be_read},
            {"the_team_report_reads_through_a_crowded_person_too", t_the_team_report_reads_through_a_crowded_person_too})
