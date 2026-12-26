#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"
#include "lib/rt/evgraft/tests/evgraft_kit.h"

enum { LABEL_COUNT = 9, LABEL_BYTES = 16 };

static evgraft_kit_buf rows_buf;
static evgraft_twin_grown grown;
static const ev_system *const sys = &rows_buf.system;

static bool graft_grown(void) {
    evgraft_report report;
    evgraft_twin_grow(&grown);
    return evgraft_kit_graft(&rows_buf, &grown.base.kiosk, &report) == EVGRAFT_OK;
}

static uint64_t rows_to(const void *base, size_t bytes) {
    evgraft_range range = {.base = base, .bytes = bytes};
    evgraft_drop_report report;
    evgraft_rc want;
    evgraft_rc have = evgraft_drop(sys, &range, &report);
    want = report.table_hits > 0 ? EVGRAFT_IN_USE : EVGRAFT_OK;
    if (have != want || report.result != want || report.state_hits != 0) return UINT64_MAX;
    return report.table_hits;
}

static uint64_t rows_at(const void *table) {
    return table == NULL ? UINT64_MAX : rows_to(table, 1);
}

static void t_every_row_of_the_system_is_found(ctest_t *test) {
    CHECK(test, graft_grown());
    CHECK_EQ_U64(test, rows_at(sys), 1);
    CHECK_EQ_U64(test, rows_at(sys->subsystems), 1);
    CHECK_EQ_U64(test, rows_at(sys->subsystems[0].instances), 1);
    CHECK_EQ_U64(test, rows_at(sys->shared), 1);
    CHECK_EQ_U64(test, rows_at(sys->inputs), 1);
    CHECK_EQ_U64(test, rows_at(sys->outlets), 1);
}

static void t_every_row_of_the_catalogs_is_found(ctest_t *test) {
    CHECK(test, graft_grown());
    const ev_catalog *desk = sys->subsystems[0].catalog;
    CHECK_EQ_U64(test, rows_at(desk), 1);
    CHECK_EQ_U64(test, rows_at(desk->entries), 1);
    CHECK_EQ_U64(test, rows_at(desk->libraries), 1);
    CHECK_EQ_U64(test, rows_at(desk->libraries[0]), 1);
    CHECK_EQ_U64(test, rows_at(desk->libraries[0]->entries), 1);
    CHECK_EQ_U64(test, rows_at(sys->foreign), 1);
    CHECK_EQ_U64(test, rows_at(sys->foreign->entries), 1);
}

static void t_every_row_of_the_instances_is_found(ctest_t *test) {
    CHECK(test, graft_grown());
    const ev_instance *instances = sys->subsystems[0].instances;
    CHECK_EQ_U64(test, rows_at(instances[0].state), 1);
    CHECK_EQ_U64(test, rows_at(instances[1].state), 1);
    CHECK_EQ_U64(test, rows_at(instances[1].initial), 1);
    CHECK_EQ_U64(test, rows_at(instances[1].binds), 1);
    CHECK_EQ_U64(test, rows_at(sys->shared[0].state), 1);
}

static void t_every_row_of_the_modules_is_found(ctest_t *test) {
    CHECK(test, graft_grown());
    const ev_module *desk = sys->subsystems[0].instances[0].module;
    const ev_module *book = sys->shared[0].module;
    CHECK_EQ_U64(test, rows_at(desk), 1);
    CHECK_EQ_U64(test, rows_at(desk->handlers), 1);
    CHECK_EQ_U64(test, rows_at(desk->handlers[0].emits), 1);
    CHECK_EQ_U64(test, rows_at(desk->handlers[1].emits), 1);
    CHECK_EQ_U64(test, rows_at(desk->reads), 1);
    CHECK_EQ_U64(test, rows_at(desk->selectors), 1);
    CHECK_EQ_U64(test, rows_at(desk->selectors[0].folds), 1);
    CHECK_EQ_U64(test, rows_at(desk->slots), 1);
    CHECK_EQ_U64(test, rows_at(book), 1);
    CHECK_EQ_U64(test, rows_at(book->selectors), 1);
    CHECK_EQ_U64(test, rows_at(book->selectors[0].folds), 1);
}

static void t_every_row_that_names_an_entry_is_found(ctest_t *test) {
    static const struct {
        const ev_entry *entry;
        uint64_t rows;
    } cases[] = {
        {&evgraft_app_ask_entry, 5},   {&evgraft_app_waiting_entry, 4}, {&evgraft_app_answer_entry, 4},
        {&evgraft_app_roll_entry, 5},  {&evgraft_app_add_entry, 3},     {&evgraft_app_added_entry, 5},
        {&evgraft_app_refused_entry, 3},
    };
    CHECK(test, graft_grown());
    for (size_t idx = 0; idx < sizeof cases / sizeof cases[0]; idx++) {
        CHECK_EQ_U64(test, rows_at(cases[idx].entry), cases[idx].rows);
        CHECK_EQ_U64(test, rows_at(cases[idx].entry->fields), cases[idx].rows);
    }
}

static void t_every_row_of_a_copied_entry_is_found(ctest_t *test) {
    CHECK(test, graft_grown());
    const ev_entry *copied = sys->subsystems[0].catalog->entries[4];
    CHECK_EQ_U64(test, rows_at(copied), 1);
    CHECK_EQ_U64(test, rows_at(copied->fields), 1);
    CHECK_EQ_U64(test, rows_at(copied->tail_fields), 1);
}

static void t_a_row_beside_the_range_is_not_counted(ctest_t *test) {
    CHECK(test, graft_grown());
    const unsigned char *row = (const unsigned char *)sys->outlets;
    CHECK_EQ_U64(test, rows_to(row - 7, 8), 1);
    CHECK_EQ_U64(test, rows_to(row - 8, 8), 0);
    CHECK_EQ_U64(test, rows_to(row + 1, 8), 0);
}

static void name_grown(char labels[LABEL_COUNT][LABEL_BYTES]) {
    static const char *const words[LABEL_COUNT] = {"kiosk", "desk", "kiosk.desk", "desk.clerk", "desk.book",
                                                   "desk.book", "desk.extra", "mark", "value"};
    for (size_t idx = 0; idx < LABEL_COUNT; idx++) {
        memset(labels[idx], 0, LABEL_BYTES);
        memcpy(labels[idx], words[idx], strlen(words[idx]));
    }
    grown.base.kiosk.name = labels[0];
    grown.base.kiosk_subs[0].name = labels[1];
    grown.base.desk_catalog.name = labels[2];
    grown.base.desk_module.name = labels[3];
    grown.base.desk_selectors[0].name = labels[4];
    grown.base.desk_reads[0].selector = labels[5];
    grown.extra_entry.name = labels[6];
    grown.extra_fields[0].name = labels[7];
    grown.extra_tail_fields[0].name = labels[8];
}

static void t_text_of_the_foreign_system_is_counted_and_is_no_refusal(ctest_t *test) {
    static char labels[LABEL_COUNT][LABEL_BYTES];
    evgraft_report greport;
    evgraft_drop_report report;
    evgraft_twin_grow(&grown);
    name_grown(labels);
    CHECK_EQ_I64(test, evgraft_kit_graft(&rows_buf, &grown.base.kiosk, &greport), EVGRAFT_OK);
    for (size_t idx = 0; idx < LABEL_COUNT; idx++) {
        evgraft_range range = {.base = labels[idx], .bytes = LABEL_BYTES};
        CHECK_EQ_I64(test, evgraft_drop(sys, &range, &report), EVGRAFT_OK);
        CHECK_EQ_U64(test, report.table_hits, 0);
        CHECK_EQ_U64(test, report.text_hits, 1);
    }
}

CTEST_SUITE("evgraft_rows",
            {"every_row_of_the_system_is_found", t_every_row_of_the_system_is_found},
            {"every_row_of_the_catalogs_is_found", t_every_row_of_the_catalogs_is_found},
            {"every_row_of_the_instances_is_found", t_every_row_of_the_instances_is_found},
            {"every_row_of_the_modules_is_found", t_every_row_of_the_modules_is_found},
            {"every_row_that_names_an_entry_is_found", t_every_row_that_names_an_entry_is_found},
            {"every_row_of_a_copied_entry_is_found", t_every_row_of_a_copied_entry_is_found},
            {"a_row_beside_the_range_is_not_counted", t_a_row_beside_the_range_is_not_counted},
            {"text_of_the_foreign_system_is_counted_and_is_no_refusal",
             t_text_of_the_foreign_system_is_counted_and_is_no_refusal})
