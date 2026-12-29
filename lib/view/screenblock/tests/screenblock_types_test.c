#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/screenblock.h"

_Static_assert(sizeof(screenblock_term) == 4, "screenblock_term size");
_Static_assert(sizeof(screenblock_need) == 16, "screenblock_need size");
_Static_assert(sizeof(screenblock_setting) == 64, "screenblock_setting size");
_Static_assert(sizeof(screenblock_row) == 80, "screenblock_row size");

static const char *const invented_choices[] = {"always", "line"};

static const screenblock_setting invented_settings[] = {
    {.key = "rows", .title = "How many", .counting_word = "books", .first = "8", .least = 3, .most = 40, .step = 1,
     .kind = SCREENBLOCK_NUMBER},
    {.key = "show", .title = "Show", .first = "always", .choices = invented_choices, .choice_count = 2, .kind = SCREENBLOCK_CHOICE},
    {.key = "shelf", .title = "Which shelf", .first = "1", .read = "library.shelves", .kind = SCREENBLOCK_FROM_READ},
};

static const screenblock_row invented_rows[] = {
    {.name = "returns", .title = "Books due back", .says = "What has to come back first.",
     .settings = invented_settings, .need = {SCREENBLOCK_AREA, SCREENBLOCK_ALL, 1, 0, {{2, SCREENBLOCK_SEE, 0}}},
     .number = 1, .reads = 1, .setting_count = 3},
    {.name = "note", .title = "Note", .says = "A note.", .need = {SCREENBLOCK_BASIC, SCREENBLOCK_ALL, 0, 0, {{0, 0, 0}}},
     .number = 2, .self_titled = true, .quiet = true},
};

static void t_the_numbers_of_the_types_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, SCREENBLOCK_TERMS, 3);
    CHECK_EQ_U64(test, SCREENBLOCK_SAYS_BYTES, 80);
    CHECK_EQ_U64(test, SCREENBLOCK_LEADS_BYTES, 60);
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

static void t_blocks_of_an_invented_library_compile(ctest_t *test) {
    CHECK_EQ_U64(test, invented_rows[0].settings[0].most, 40);
    CHECK_EQ_U64(test, invented_rows[0].need.terms[0].area, 2);
    CHECK(test, invented_rows[1].quiet);
}

CTEST_SUITE("screenblock_types",
    { "the_numbers_of_the_types_are_fixed", t_the_numbers_of_the_types_are_fixed },
    { "blocks_of_an_invented_library_compile", t_blocks_of_an_invented_library_compile })
