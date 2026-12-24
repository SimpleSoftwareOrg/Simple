#include <stdint.h>
#include <string.h>

#include "apps/fleet/app/fleet_app.h"
#include "apps/fleet/list/tests/listkit.h"
#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "systems/fleet/system/fleet_system.h"
#include "systems/fleet/work/catalog/work_catalog.h"

enum { TORN_BYTES = 24, NEWER_ENTRIES = 12 };

static fleetlist list;
static listkit_text first;
static listkit_text second;
static listkit_file before;
static listkit_file after;

static const char whole[] =
    "5 node 2 healthy\n"
    "9 node 3 healthy\n"
    "11 job_wanted pure 5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a\n"
    "13 placed 11 node=2\n"
    "17 node 2 away\n"
    "19 placed 11 node=3\n"
    "22 ended 1-1-19 11 exit 7 counts 7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b\n"
    "26 node 2 healthy\n"
    "29 ended 1-1-13 11 exit 7 extra 7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b7b\n"
    "32 job_wanted exclusive 5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a\n"
    "34 placed 32 node=2\n"
    "37 not_started 1-1-34 32\n"
    "39 placed 32 node=2\n"
    "42 not_started 1-1-39 32\n"
    "44 placed 32 node=2\n"
    "47 not_started 1-1-44 32\n"
    "49 placed 32 node=2\n"
    "52 not_started 1-1-49 32\n"
    "54 placed 32 node=2\n"
    "57 not_started 1-1-54 32\n"
    "59 placed 32 node=2\n"
    "62 not_started 1-1-59 32\n"
    "64 placed 32 node=2\n"
    "67 not_started 1-1-64 32\n"
    "69 placed 32 node=2\n"
    "72 not_started 1-1-69 32\n"
    "74 job_dropped 32\n";

static void t_the_list_names_every_try(ctest_t *test) {
    CHECK(test, listkit_write_log());
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_OK);
    CHECK_EQ_STR(test, first.text, whole);
    CHECK_EQ_U64(test, list.opened.torn_bytes, 0);
}

static void t_listing_changes_nothing(ctest_t *test) {
    uint64_t steps;
    CHECK(test, listkit_write_log());
    CHECK(test, listkit_read(&before));
    steps = listkit_steps();
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_OK);
    CHECK_EQ_I64(test, listkit_list(&list, &second), FLEETLIST_OK);
    CHECK_EQ_U64(test, listkit_steps(), steps);
    CHECK(test, listkit_read(&after));
    CHECK(test, before.length > 0);
    CHECK_EQ_MEM(test, after.bytes, after.length, before.bytes, before.length);
    CHECK_EQ_STR(test, second.text, first.text);
}

static void t_a_missing_or_foreign_file_is_an_error(ctest_t *test) {
    static const ev_system *systems[1];
    static ev_system other;
    ev_application application = fleet_application;
    CHECK(test, listkit_empty());
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_MISSING);
    memset(&after, 0, sizeof after);
    after.length = sizeof whole;
    memcpy(after.bytes, whole, sizeof whole);
    CHECK(test, listkit_put(&after));
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_FOREIGN);
    other = fleet_system;
    other.name = "other";
    systems[0] = &other;
    application.systems = systems;
    CHECK(test, listkit_open(&application) && listkit_join(2));
    listkit_close();
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_FOREIGN);
    CHECK_EQ_STR(test, first.text, "");
}

static const ev_application *newer_application(void) {
    static const ev_entry *entries[NEWER_ENTRIES];
    static ev_entry added;
    static ev_catalog catalog;
    static ev_subsystem subsystem;
    static ev_system system;
    static const ev_system *systems[1] = {&system};
    static ev_application application;
    added = nodework_look_entry;
    added.name = "work.added";
    added.use = EV_RECORDED_ONLY;
    for (uint16_t index = 0; index < fleet_work_catalog.entry_count; index++) entries[index] = fleet_work_catalog.entries[index];
    entries[NEWER_ENTRIES - 1] = &added;
    catalog = fleet_work_catalog;
    catalog.entries = entries;
    catalog.entry_count = NEWER_ENTRIES;
    subsystem = fleet_system.subsystems[0];
    subsystem.catalog = &catalog;
    system = fleet_system;
    system.subsystems = &subsystem;
    application = fleet_application;
    application.systems = systems;
    return &application;
}

static void t_a_log_continued_by_a_newer_head_is_refused(ctest_t *test) {
    CHECK(test, listkit_write_log() && listkit_open_again(&fleet_application));
    listkit_close();
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_OK);
    CHECK_EQ_STR(test, first.text, whole);
    CHECK(test, listkit_open_again(newer_application()));
    listkit_close();
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_FOREIGN);
    CHECK_EQ_STR(test, first.text, whole);
}

static void t_events_before_the_first_start_are_foreign(ctest_t *test) {
    nodework_node_changed changed = {.node = 2, .health = NODEWORK_AWAY};
    CHECK(test, listkit_put_event(WORK_NODE_CHANGED, &changed, sizeof changed));
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_FOREIGN);
    CHECK_EQ_STR(test, first.text, "");
}

static void t_a_torn_end_is_said(ctest_t *test) {
    CHECK(test, listkit_write_log());
    CHECK(test, listkit_read(&before));
    before.length += TORN_BYTES;
    CHECK(test, listkit_put(&before));
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_OK);
    CHECK_EQ_STR(test, first.text, whole);
    CHECK_EQ_U64(test, list.opened.torn_bytes, TORN_BYTES);
}

static void t_damage_in_the_middle_is_an_error_after_the_lines_before_it(ctest_t *test) {
    CHECK(test, listkit_write_log());
    CHECK(test, listkit_read(&before));
    before.bytes[before.length - before.length / 4] ^= 1u;
    CHECK(test, listkit_put(&before));
    CHECK_EQ_I64(test, listkit_list(&list, &first), FLEETLIST_FOREIGN);
    CHECK(test, first.length > 0 && first.length < sizeof whole - 1);
    CHECK_EQ_MEM(test, first.text, first.length, whole, first.length);
}

static void t_a_line_that_cannot_be_written_is_an_error(ctest_t *test) {
    fleetlist_args args;
    CHECK(test, listkit_write_log());
    args = listkit_args(&first);
    first.most = 1;
    CHECK_EQ_I64(test, fleetlist_run(&list, &args), FLEETLIST_OUTPUT);
}

CTEST_SUITE("fleetlist_run",
            {"the_list_names_every_try", t_the_list_names_every_try},
            {"listing_changes_nothing", t_listing_changes_nothing},
            {"a_missing_or_foreign_file_is_an_error", t_a_missing_or_foreign_file_is_an_error},
            {"a_log_continued_by_a_newer_head_is_refused", t_a_log_continued_by_a_newer_head_is_refused},
            {"events_before_the_first_start_are_foreign", t_events_before_the_first_start_are_foreign},
            {"a_torn_end_is_said", t_a_torn_end_is_said},
            {"damage_in_the_middle_is_an_error_after_the_lines_before_it", t_damage_in_the_middle_is_an_error_after_the_lines_before_it},
            {"a_line_that_cannot_be_written_is_an_error", t_a_line_that_cannot_be_written_is_an_error})
