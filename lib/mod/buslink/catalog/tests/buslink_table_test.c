#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/catalog/buslink_ways.h"

enum { HERE = EV_SCOPE_KINDS, FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS, FIXED = 16, TAIL = 80, RECORD = 8 };

static ev_entry entry;
static ev_bind bind;
static ev_bind both[2];
static buslink_ways table;

static const ev_entry *const entries[] = {&entry};
static const ev_catalog catalog = {.name = "shop.item", .scope = 1, .entries = entries, .entry_count = 1};
static const ev_catalog foreign = {.name = "shop.foreign", .scope = EV_SCOPE_FOREIGN, .entries = entries, .entry_count = 1};
static ev_module module;
static ev_instance instance;
static const ev_subsystem subsystem = {.name = "item", .catalog = &catalog, .instances = &instance, .instance_count = 1};
static const ev_system empty = {.name = "front"};
static const ev_system shop = {.name = "shop", .subsystems = &subsystem, .subsystem_count = 1, .foreign = &foreign};
static const ev_system *const systems[] = {&empty, &shop};
static const ev_application application = {.name = "shop", .systems = systems, .system_count = 2};

static void begin(void) {
    entry = (ev_entry){.name = "item.list", .fixed_bytes = FIXED, .tail_max_bytes = TAIL, .tail_record_bytes = RECORD};
    bind = (ev_bind){.slot = BUSLINK_FIRST_SLOT, .kind = HERE};
    memset(&table, 0, sizeof table);
    table.rows[1] = (buslink_row){.list = 1, .system = 1, .kind = 7, .fixed_bytes = FIXED, .tail_bytes = TAIL, .record_bytes = RECORD, .into = HERE};
    module.name = "buslink.take";
    instance = (ev_instance){.module = &module, .initial = &table, .binds = &bind, .bind_count = 1};
}

static buslink_report checked(void) {
    return buslink_table_check(&application);
}

static bool row_is(buslink_fault fault, uint16_t row) {
    const buslink_report report = checked();
    return report.fault == fault && report.system == 1 && report.row == row;
}

static void t_a_good_table_passes(ctest_t *test) {
    begin();
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    table.rows[1].into = FOREIGN;
    bind.kind = FOREIGN;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
}

static void t_a_largest_event_that_does_not_fit_is_an_error(ctest_t *test) {
    begin();
    entry.tail_max_bytes = BUSLINK_EVENT_MOST - FIXED;
    table.rows[1].tail_bytes = entry.tail_max_bytes;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    entry.tail_max_bytes += RECORD;
    table.rows[1].tail_bytes = entry.tail_max_bytes;
    CHECK(test, row_is(BUSLINK_ROW_TOO_LARGE, 1));
}

static void t_a_row_has_the_sizes_of_its_entry(ctest_t *test) {
    begin();
    table.rows[1].fixed_bytes--;
    CHECK(test, row_is(BUSLINK_ROW_OTHER_SIZE, 1));
    begin();
    table.rows[1].tail_bytes++;
    CHECK(test, row_is(BUSLINK_ROW_OTHER_SIZE, 1));
    begin();
    table.rows[1].record_bytes = 0;
    CHECK(test, row_is(BUSLINK_ROW_OTHER_SIZE, 1));
}

static void t_a_row_names_a_kind_that_an_open_slot_has(ctest_t *test) {
    begin();
    table.rows[1].into++;
    CHECK(test, row_is(BUSLINK_ROW_NOT_BOUND, 1));
    bind.kind++;
    CHECK(test, row_is(BUSLINK_ROW_NOT_BOUND, 1));
    begin();
    bind.slot = BUSLINK_FIRST_SLOT - 1;
    CHECK(test, row_is(BUSLINK_ROW_NOT_BOUND, 1));
    bind.slot = BUSLINK_FIRST_SLOT + BUSLINK_SLOTS;
    CHECK(test, row_is(BUSLINK_ROW_NOT_BOUND, 1));
    bind.slot = BUSLINK_FIRST_SLOT + BUSLINK_SLOTS - 1;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    table.rows[1].into = 0;
    CHECK(test, row_is(BUSLINK_ROW_HALF_EMPTY, 1));
}

static void t_a_second_kind_on_an_open_slot_is_not_bound(ctest_t *test) {
    begin();
    both[0] = bind;
    both[1] = (ev_bind){.slot = BUSLINK_FIRST_SLOT, .kind = FOREIGN};
    instance.binds = both;
    instance.bind_count = 2;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    table.rows[2] = table.rows[1];
    table.rows[2].kind++;
    table.rows[2].into = FOREIGN;
    CHECK(test, row_is(BUSLINK_ROW_NOT_BOUND, 2));
    both[1].slot++;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
}

static void t_a_kind_of_a_way_has_one_row(ctest_t *test) {
    begin();
    table.rows[BUSLINK_ROWS - 1] = table.rows[1];
    CHECK(test, row_is(BUSLINK_ROW_TWICE, BUSLINK_ROWS - 1));
    table.rows[BUSLINK_ROWS - 1].kind++;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
}

static void t_a_table_has_at_most_32_ways(ctest_t *test) {
    begin();
    for (uint16_t row = 2; row <= BUSLINK_WAYS; row++) {
        table.rows[row] = table.rows[1];
        table.rows[row].system = row;
    }
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    table.rows[BUSLINK_WAYS + 1] = table.rows[1];
    table.rows[BUSLINK_WAYS + 1].kind++;
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
    table.rows[BUSLINK_WAYS + 1].list++;
    CHECK(test, row_is(BUSLINK_TABLE_TOO_MANY_WAYS, BUSLINK_WAYS + 1));
}

static void t_an_instance_brings_a_table_without_numbers(ctest_t *test) {
    begin();
    table.ways[BUSLINK_WAYS - 1].used = 1;
    CHECK(test, row_is(BUSLINK_TABLE_NOT_FRESH, 0));
    instance.initial = NULL;
    CHECK(test, row_is(BUSLINK_TABLE_MISSING, 0));
    module.name = "item.book";
    CHECK_EQ_I64(test, checked().fault, BUSLINK_TABLE_GOOD);
}

CTEST_SUITE("buslink_table", {"a_good_table_passes", t_a_good_table_passes},
            {"a_largest_event_that_does_not_fit_is_an_error", t_a_largest_event_that_does_not_fit_is_an_error},
            {"a_row_has_the_sizes_of_its_entry", t_a_row_has_the_sizes_of_its_entry},
            {"a_row_names_a_kind_that_an_open_slot_has", t_a_row_names_a_kind_that_an_open_slot_has},
            {"a_second_kind_on_an_open_slot_is_not_bound", t_a_second_kind_on_an_open_slot_is_not_bound},
            {"a_kind_of_a_way_has_one_row", t_a_kind_of_a_way_has_one_row},
            {"a_table_has_at_most_32_ways", t_a_table_has_at_most_32_ways},
            {"an_instance_brings_a_table_without_numbers", t_an_instance_brings_a_table_without_numbers})
