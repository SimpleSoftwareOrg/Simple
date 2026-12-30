#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "ctest/ctest.h"

enum { RIGHTS_WORDS_BYTES = 512, RIGHTS_BAR = 1, RIGHTS_DOOR = 2, RIGHTS_CELLAR = 3, RIGHTS_ROOF = 4, RIGHTS_GONE = 9 };

static const may_area rights_rows[] = {
    {.number = RIGHTS_BAR, .armed = 1, .name = "bar"},
    {.number = RIGHTS_DOOR, .armed = 1, .name = "door"},
    {.number = RIGHTS_CELLAR, .armed = 0, .name = "cellar"},
    {.number = RIGHTS_ROOF, .armed = 0, .name = "roof"},
};
static const may_areas rights_areas = {.rows = rights_rows, .count = sizeof rights_rows / sizeof rights_rows[0]};

static const char *rights_said(uint8_t rule, uint16_t first, uint16_t second) {
    static char bytes[RIGHTS_WORDS_BYTES];
    core_buf_t words;
    const screenblock_need need = {.kind = SCREENBLOCK_AREA, .rule = rule, .term_count = second == 0 ? 1 : 2,
                                   .terms = {{.area = first, .level = SCREENBLOCK_SEE}, {.area = second, .level = SCREENBLOCK_CHANGE}}};
    CORE_BUF_START(&words, bytes);
    return press_form_say_rights(&words, &rights_areas, &need) ? core_buf_cstr(&words) : "refused";
}

static void t_rights_in_use_are_named(ctest_t *test) {
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ALL, RIGHTS_BAR, 0), "\nWhoever has the right to see bar may open it and sees it so at once.");
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ALL, RIGHTS_BAR, RIGHTS_DOOR),
                 "\nWhoever has the right to see bar and to change door may open it and sees it so at once.");
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ANY, RIGHTS_BAR, RIGHTS_DOOR),
                 "\nWhoever has the right to see bar or to change door may open it and sees it so at once.");
}

static void t_a_right_not_in_use_opens_a_page_to_nobody(ctest_t *test) {
    static const char cellar[] = "\nNobody can open it yet, not even an owner: the right to see cellar is not in use.";
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ALL, RIGHTS_CELLAR, 0), cellar);
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ANY, RIGHTS_CELLAR, 0), cellar);
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ALL, RIGHTS_CELLAR, RIGHTS_DOOR), cellar);
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ANY, RIGHTS_CELLAR, RIGHTS_ROOF),
                 "\nNobody can open it yet, not even an owner: the right to see cellar or to change roof is not in use.");
}

static void t_of_two_ways_in_only_the_open_one_is_named(ctest_t *test) {
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ANY, RIGHTS_CELLAR, RIGHTS_DOOR),
                 "\nWhoever has the right to change door may open it and sees it so at once.");
}

static void t_an_unknown_right_opens_no_question(ctest_t *test) {
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ALL, RIGHTS_BAR, RIGHTS_GONE), "refused");
    CHECK_EQ_STR(test, rights_said(SCREENBLOCK_ANY, RIGHTS_GONE, 0), "refused");
}

CTEST_SUITE("press_form_rights", {"rights_in_use_are_named", t_rights_in_use_are_named},
            {"a_right_not_in_use_opens_a_page_to_nobody", t_a_right_not_in_use_opens_a_page_to_nobody},
            {"of_two_ways_in_only_the_open_one_is_named", t_of_two_ways_in_only_the_open_one_is_named},
            {"an_unknown_right_opens_no_question", t_an_unknown_right_opens_no_question})
