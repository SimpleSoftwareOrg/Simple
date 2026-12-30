#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"
#include "systems/factory_crew/work/catalog/crew_work_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= crew_work_lock_len; position++) {
        bool starts_line = position == 0 || crew_work_lock[position - 1] == '\n';
        if (starts_line && memcmp(crew_work_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_crew_work_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&crew_work_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_crew_work_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&crew_work_catalog, crew_work_lock, crew_work_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_crew_work_lock_names_each_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, crew_work_catalog.entry_count, 39);
    CHECK_EQ_U64(test, count_lines("lock 1 crew.work 1\n"), 1);
    for (uint16_t index = 0; index < crew_work_catalog.entry_count; index++) {
        CHECK(test, snprintf(line, sizeof line, "%u %s ", index, crew_work_catalog.entries[index]->name) > 0);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 39 "), 1);
}

typedef struct lock_kind {
    uint16_t kind;
    const ev_entry *entry;
} lock_kind;

static const lock_kind kinds[] = {
    {CREW_KIND_ASKED, &crew_asked_entry},
    {CREW_KIND_ANSWERED, &crew_answered_entry},
    {CREW_KIND_ACCOUNT_ADDED, &crew_account_added_entry},
    {CREW_KIND_ACCOUNT_CHANGED, &crew_account_changed_entry},
    {CREW_KIND_ACCOUNT_LENT, &crew_account_lent_entry},
    {CREW_KIND_ACCOUNT_BOUND, &crew_account_bound_entry},
    {CREW_KIND_VENDOR_RULE, &crew_vendor_rule_entry},
    {CREW_KIND_LIMIT_SEEN, &crew_limit_seen_entry},
    {CREW_KIND_PACE_CHANGED, &crew_pace_changed_entry},
    {CREW_KIND_RESET_HELD, &crew_reset_held_entry},
    {CREW_KIND_PURSE_SET, &crew_purse_set_entry},
    {CREW_KIND_PURSE_USED, &crew_purse_used_entry},
    {CREW_KIND_PURSE_SHUT, &crew_purse_shut_entry},
    {CREW_KIND_ROLE_SET, &crew_role_set_entry},
    {CREW_KIND_SEAT_ASKED, &crew_seat_asked_entry},
    {CREW_KIND_SEAT_GIVEN, &crew_seat_given_entry},
    {CREW_KIND_SEAT_WAITS, &crew_seat_waits_entry},
    {CREW_KIND_SEAT_STILL, &crew_seat_still_entry},
    {CREW_KIND_SEAT_ENDED, &crew_seat_ended_entry},
    {CREW_KIND_SEAT_COST, &crew_seat_cost_entry},
    {CREW_KIND_GOAL_PRICED, &crew_goal_priced_entry},
    {CREW_KIND_GOAL_OVER, &crew_goal_over_entry},
    {CREW_KIND_WORK_JUDGED, &crew_work_judged_entry},
    {CREW_KIND_EXAM_DONE, &crew_exam_done_entry},
    {CREW_KIND_BRIEF_GIVEN, &crew_brief_given_entry},
    {CREW_KIND_PROC_START_WANTED, &proc_start_wanted_entry},
    {CREW_KIND_PROC_STARTED, &proc_started_entry},
    {CREW_KIND_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {CREW_KIND_PROC_EXITED, &proc_exited_entry},
    {CREW_KIND_PROC_KILL_WANTED, &proc_kill_wanted_entry},
    {CREW_KIND_PROC_KILLED, &proc_killed_entry},
    {CREW_KIND_PROC_TIMED_OUT, &proc_timed_out_entry},
    {CREW_KIND_PROC_UNKNOWN, &proc_unknown_entry},
    {CREW_KIND_PROC_START_REFUSED, &proc_start_refused_entry},
    {CREW_KIND_IO_BLOB_PART, &io_blob_part_entry},
    {CREW_KIND_IO_BLOB_CLOSE, &io_blob_close_entry},
    {CREW_KIND_IO_BLOB_STORED, &io_blob_stored_entry},
    {CREW_KIND_CLOCK_TICK, &clock_tick_entry},
    {CREW_KIND_CLOCK_WAKE, &clock_wake_entry},
};

static void t_kinds_are_the_places_in_the_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof kinds / sizeof kinds[0], crew_work_catalog.entry_count);
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        const ev_entry *found = evcat_entry(&crew_work_catalog, kinds[index].kind);
        CHECK(test, found != NULL);
        if (found != NULL) CHECK_EQ_STR(test, found->name, kinds[index].entry->name);
        CHECK(test, found == kinds[index].entry);
    }
}

CTEST_SUITE("crew_work_lock",
            {"crew_work_catalog_layout_holds", t_crew_work_catalog_layout_holds},
            {"crew_work_lock_matches_catalog", t_crew_work_lock_matches_catalog},
            {"crew_work_lock_names_each_entry_once", t_crew_work_lock_names_each_entry_once},
            {"kinds_are_the_places_in_the_catalog", t_kinds_are_the_places_in_the_catalog})
