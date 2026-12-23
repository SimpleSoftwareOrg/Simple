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
    CHECK_EQ_STR(test, rows_closed_why(NULL, 0, core_str_from_cstr("guests.list")), NULL);
}

static rows_sources_rc closed_check(const rows_source *sources, uint32_t count, uint32_t *place) {
    const rows_sources all = {.closed = closed_reads, .closed_count = 2, .sources = sources, .source_count = count};
    *place = 99;
    return rows_sources_check(&all, place);
}

static void t_a_closed_read_with_columns_is_the_fault(ctest_t *test) {
    const rows_source sources[] = {{.read = "posting.week", .table = &closed_table}, {.read = "guests.list", .table = &closed_table}};
    uint32_t place = 0;
    CHECK_EQ_U64(test, closed_check(sources, 2, &place), ROWS_SOURCES_SOURCE);
    CHECK_EQ_U64(test, place, 1);
    CHECK_EQ_U64(test, closed_check(sources, 1, &place), ROWS_SOURCES_SOUND);
}

static void t_a_source_that_is_not_sound_or_named_twice_is_a_fault(ctest_t *test) {
    const rows_source bad[] = {
        {.read = "posting.week", .table = &closed_broken_table}, {.read = "posting.week", .table = NULL}, {.read = NULL, .table = &closed_table},
        {.read = "", .table = &closed_table}, {.read = "Guests.list", .table = &closed_table}, {.read = "guests .list", .table = &closed_table},
        {.read = ".list", .table = &closed_table}, {.read = "posting.", .table = &closed_table}, {.read = "posting..week", .table = &closed_table}};
    const rows_source twice[] = {{.read = "posting.week", .table = &closed_table}, {.read = "posting.week", .table = &closed_table}};
    uint32_t place = 0;
    for (uint32_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        CHECK_EQ_U64(test, closed_check(&bad[index], 1, &place), ROWS_SOURCES_SOURCE);
        CHECK_EQ_U64(test, place, 0);
    }
    CHECK_EQ_U64(test, closed_check(twice, 2, &place), ROWS_SOURCES_SOURCE);
    CHECK_EQ_U64(test, place, 1);
    CHECK_EQ_U64(test, closed_check(NULL, 0, &place), ROWS_SOURCES_SOUND);
    CHECK_EQ_U64(test, closed_check(NULL, 1, &place), ROWS_SOURCES_SOURCE);
    CHECK_EQ_U64(test, rows_sources_check(NULL, &place), ROWS_SOURCES_CLOSED_LIST);
    CHECK_EQ_U64(test, rows_sources_check(&(rows_sources){0}, NULL), ROWS_SOURCES_CLOSED_LIST);
}

static void t_a_broken_list_closes_every_read(ctest_t *test) {
    const rows_closed good = {.tool = "bank", .why = "never"};
    const rows_closed bad[] = {
        {.tool = "bank"}, {.tool = "bank", .why = ""}, {.why = "never"}, {.tool = "", .why = "never"}, {.tool = "bank.", .why = "never"},
        {.tool = "Bank", .why = "never"}, {.tool = "bank.list", .why = "never"}, {.tool = " bank", .why = "never"},
        {.tool = "bank", .except = "", .why = "never"}, {.tool = "bank", .except = "bank", .why = "never"},
        {.tool = "bank", .except = "cash.list", .why = "never"}, {.tool = "bank", .except = "banks.list", .why = "never"},
        {.tool = "bank", .except = "bank.List", .why = "never"}};
    const rows_source source = {.read = "posting.week", .table = &closed_table};
    uint32_t place = 0;
    for (uint32_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        const rows_closed list[] = {good, bad[index]};
        const rows_sources all = {.closed = list, .closed_count = 2, .sources = &source, .source_count = 1};
        CHECK_EQ_U64(test, rows_sources_check(&all, &place), ROWS_SOURCES_CLOSED_LIST);
        CHECK_EQ_U64(test, place, 1);
        CHECK(test, rows_closed_why(list, 2, core_str_from_cstr("posting.week")) != NULL);
        CHECK(test, rows_closed_why(list, 2, core_str_from_cstr("bank.list")) != NULL);
    }
}

static void t_a_list_that_is_missing_closes_every_read(ctest_t *test) {
    const rows_source source = {.read = "posting.week", .table = &closed_table};
    const rows_sources all = {.closed_count = 1, .sources = &source, .source_count = 1};
    uint32_t place = 99;
    CHECK_EQ_U64(test, rows_sources_check(&all, &place), ROWS_SOURCES_CLOSED_LIST);
    CHECK_EQ_U64(test, place, 0);
    CHECK(test, rows_closed_why(NULL, 1, core_str_from_cstr("posting.week")) != NULL);
}

CTEST_SUITE("rows_closed", {"a_closed_tool_closes_every_read_of_it", t_a_closed_tool_closes_every_read_of_it},
            {"one_read_of_a_closed_tool_can_stay_open", t_one_read_of_a_closed_tool_can_stay_open},
            {"a_tool_whose_name_only_begins_the_same_is_not_closed", t_a_tool_whose_name_only_begins_the_same_is_not_closed},
            {"a_closed_read_with_columns_is_the_fault", t_a_closed_read_with_columns_is_the_fault},
            {"a_source_that_is_not_sound_or_named_twice_is_a_fault", t_a_source_that_is_not_sound_or_named_twice_is_a_fault},
            {"a_broken_list_closes_every_read", t_a_broken_list_closes_every_read},
            {"a_list_that_is_missing_closes_every_read", t_a_list_that_is_missing_closes_every_read})
