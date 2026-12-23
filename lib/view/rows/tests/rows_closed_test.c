#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"

static const rows_closed closed_reads[] = {
    {.tool = "guests", .except = NULL, .why = "the owners have not decided yet"},
    {.tool = "shifts", .except = "shifts.mine", .why = "only your own shifts"},
};
static const rows_field closed_columns[] = {{.name = "title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS}};
static const rows_field closed_broken[] = {{.name = "Title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS}};
static const rows_table closed_table = {.columns = closed_columns, .shape = 1, .column_count = 1};
static const rows_table closed_broken_table = {.columns = closed_broken, .shape = 1, .column_count = 1};

static const char *closed_reason(const char *read) {
    return rows_closed_why(closed_reads, 2, core_str_from_cstr(read));
}

static void t_a_closed_tool_closes_every_read_of_it(ctest_t *test) {
    CHECK_EQ_STR(test, closed_reason("guests.list"), "the owners have not decided yet");
    CHECK_EQ_STR(test, closed_reason("guests.any_later_read"), "the owners have not decided yet");
    CHECK_EQ_STR(test, closed_reason("guests"), "the owners have not decided yet");
    CHECK_EQ_STR(test, closed_reason("shifts.list"), "only your own shifts");
}

static void t_one_read_of_a_closed_tool_can_stay_open(ctest_t *test) {
    CHECK_EQ_STR(test, closed_reason("shifts.mine"), NULL);
    CHECK_EQ_STR(test, closed_reason("shifts.mine_and_yours"), "only your own shifts");
    CHECK_EQ_STR(test, closed_reason("shifts.min"), "only your own shifts");
}

static void t_a_tool_whose_name_only_begins_the_same_is_not_closed(ctest_t *test) {
    CHECK_EQ_STR(test, closed_reason("guestsbook.list"), NULL);
    CHECK_EQ_STR(test, closed_reason("posting.week"), NULL);
    CHECK_EQ_STR(test, closed_reason(""), NULL);
    CHECK_EQ_STR(test, rows_closed_why(NULL, 2, core_str_from_cstr("guests.list")), NULL);
}

static void t_a_closed_read_with_columns_is_the_fault(ctest_t *test) {
    const rows_source sources[] = {{.read = "posting.week", .table = &closed_table}, {.read = "guests.list", .table = &closed_table}};
    CHECK(test, rows_sources_fault(closed_reads, 2, sources, 2) == &sources[1]);
    CHECK(test, rows_sources_fault(closed_reads, 2, sources, 1) == NULL);
}

static void t_a_table_that_is_not_sound_or_a_read_named_twice_is_a_fault(ctest_t *test) {
    const rows_source broken[] = {{.read = "posting.week", .table = &closed_broken_table}};
    const rows_source without[] = {{.read = "posting.week", .table = NULL}};
    const rows_source nameless[] = {{.read = NULL, .table = &closed_table}};
    const rows_source twice[] = {{.read = "posting.week", .table = &closed_table}, {.read = "posting.week", .table = &closed_table}};
    CHECK(test, rows_sources_fault(closed_reads, 2, broken, 1) == &broken[0]);
    CHECK(test, rows_sources_fault(closed_reads, 2, without, 1) == &without[0]);
    CHECK(test, rows_sources_fault(closed_reads, 2, nameless, 1) == &nameless[0]);
    CHECK(test, rows_sources_fault(closed_reads, 2, twice, 2) == &twice[1]);
    CHECK(test, rows_sources_fault(closed_reads, 2, NULL, 0) == NULL);
}

CTEST_SUITE("rows_closed", {"a_closed_tool_closes_every_read_of_it", t_a_closed_tool_closes_every_read_of_it},
            {"one_read_of_a_closed_tool_can_stay_open", t_one_read_of_a_closed_tool_can_stay_open},
            {"a_tool_whose_name_only_begins_the_same_is_not_closed", t_a_tool_whose_name_only_begins_the_same_is_not_closed},
            {"a_closed_read_with_columns_is_the_fault", t_a_closed_read_with_columns_is_the_fault},
            {"a_table_that_is_not_sound_or_a_read_named_twice_is_a_fault",
             t_a_table_that_is_not_sound_or_a_read_named_twice_is_a_fault})
