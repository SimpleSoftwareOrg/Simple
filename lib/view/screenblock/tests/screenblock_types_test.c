#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/screenblock.h"

_Static_assert(sizeof(screenblock_term) == 4, "screenblock_term size");
_Static_assert(sizeof(screenblock_need) == 16, "screenblock_need size");
_Static_assert(sizeof(screenblock_weight) == 8, "screenblock_weight size");
_Static_assert(sizeof(screenblock_setting) == 64, "screenblock_setting size");
_Static_assert(sizeof(screenblock_row) == 104, "screenblock_row size");
_Static_assert(sizeof(screenblock_page) == 48, "screenblock_page size");
_Static_assert(sizeof(screenblock_rename) == 24, "screenblock_rename size");
_Static_assert(sizeof(screenblock_gone) == 16, "screenblock_gone size");
_Static_assert(sizeof(screenblock_table) == 80, "screenblock_table size");

static const char *const invented_pages[] = {"shelf", "front"};
static const char *const invented_choices[] = {"always", "line"};

static const screenblock_setting invented_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "books", .first = "8", .least = 3, .most = 40, .step = 1,
     .kind = SCREENBLOCK_NUMBER},
    {.key = "show", .title = "Show", .first = "always", .choices = invented_choices, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
    {.key = "shelf", .title = "Which shelf", .first = "1", .read = "library.shelves", .kind = SCREENBLOCK_FROM_READ},
};

static const screenblock_row invented_rows[] = {
    {.name = "returns", .title = "Books due back", .says = "What has to come back first.", .pages = invented_pages,
     .settings = invented_settings, .need = {SCREENBLOCK_AREA, SCREENBLOCK_ALL, 1, 0, {{2, SCREENBLOCK_SEE, 0}}},
     .weight = {25, 1472, 40, 0}, .number = 1, .since = 1, .reads = 1, .page_count = 2, .setting_count = 3},
    {.name = "note", .title = "Note", .says = "A note.", .needs_place = "place", .need = {SCREENBLOCK_BASIC, SCREENBLOCK_ALL, 0, 0, {{0, 0, 0}}},
     .number = 2, .since = 1, .self_titled = true, .quiet = true},
};

static const screenblock_page invented_front = {.name = "front", .title = "Front", .sheet = "order returns note", .since = 1,
                                                .most = SCREENBLOCK_PAGE_MOST,
                                                .need = {SCREENBLOCK_BASIC, SCREENBLOCK_ALL, 0, 0, {{0, 0, 0}}}};
static const screenblock_rename invented_renames[] = {{.old_name = "late", .new_name = "returns", .since = 2}};
static const screenblock_gone invented_gone[] = {{.name = "old_box", .title = "Old box"}};

static const screenblock_table invented_table = {
    .rows = invented_rows, .pages = &invented_front, .renames = invented_renames, .gone = invented_gone,
    .row_count = 2, .page_count = 1, .rename_count = 1, .gone_count = 1,
    .most = {480, 24576, 380, 0}, .frame = {20, 6000, 30, 0},
};

static void t_the_numbers_of_the_types_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, SCREENBLOCK_TERMS, 3);
    CHECK_EQ_U64(test, SCREENBLOCK_SAYS_BYTES, 80);
    CHECK_EQ_U64(test, SCREENBLOCK_LEADS_BYTES, 60);
    CHECK_EQ_U64(test, SCREENBLOCK_PAGE_MOST, 12);
    CHECK_EQ_U64(test, SCREENBLOCK_MENU_MOST, 40);
    CHECK_EQ_U64(test, SCREENBLOCK_BASIC, 1);
    CHECK_EQ_U64(test, SCREENBLOCK_OWN, 2);
    CHECK_EQ_U64(test, SCREENBLOCK_OWNER, 3);
    CHECK_EQ_U64(test, SCREENBLOCK_AREA, 4);
    CHECK_EQ_U64(test, SCREENBLOCK_ANY, 2);
    CHECK_EQ_U64(test, SCREENBLOCK_CHANGE, 2);
    CHECK_EQ_U64(test, SCREENBLOCK_NUMBER, 1);
    CHECK_EQ_U64(test, SCREENBLOCK_CHOICE, 2);
    CHECK_EQ_U64(test, SCREENBLOCK_FROM_READ, 3);
}

static void t_a_table_of_an_invented_library_compiles(ctest_t *test) {
    CHECK_EQ_U64(test, invented_table.row_count, 2);
    CHECK_EQ_U64(test, invented_table.rows[0].settings[0].most, 40);
    CHECK_EQ_U64(test, invented_table.rows[0].need.terms[0].area, 2);
    CHECK_EQ_U64(test, invented_table.most.kept, 24576);
    CHECK_EQ_STR(test, invented_table.renames[0].new_name, "returns");
    CHECK(test, invented_table.rows[1].quiet);
}

CTEST_SUITE("screenblock_types",
    { "the_numbers_of_the_types_are_fixed", t_the_numbers_of_the_types_are_fixed },
    { "a_table_of_an_invented_library_compiles", t_a_table_of_an_invented_library_compiles })
