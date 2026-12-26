#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct sheet_case {
    sheet_kit_page page;
    const char *shown;
} sheet_case;

static const sheet_case sheet_cases[] = {
    {{"a b c d", "", NULL, ""}, "a b c d"},
    {{"a b c d", "", "order d a b c", ""}, "d a b c"},
    {{"a b c d", "", "closed b", ""}, "a c d"},
    {{"a b c d", "", "order d a c;closed b", ""}, "d a c"},
    {{"a b x c d", "", "order d c b a", ""}, "d c b x* a"},
    {{"x a b c d", "", "order d c b a", ""}, "x* d c b a"},
    {{"a x y c d", "", "order d c a", ""}, "d c a x* y*"},
    {{"a b x c d", "", "order d c a;closed b", ""}, "d c a x*"},
    {{"a b x c d", "", "closed d", ""}, "a b x c"},
    {{"a b d", "", "order d c b a", ""}, "d b a"},
    {{"a b d", "", "order d c b a;added c", ""}, "d c b a"},
    {{"a b c d", "", "order c a b d;added c", ""}, "c a b d"},
    {{"b a c d", "", "closed b", ""}, "a c d"},
    {{"a b c d", "", "order d q a b;added q", "q"}, "d a b c*"},
    {{"a b", "", "added x", ""}, "a b x"},
    {{"a b c d", "order d c b a", NULL, ""}, "d c b a"},
    {{"a b c d", "closed a", NULL, ""}, "b c d"},
    {{"a b c d", "closed a", "order c a b d", ""}, "c b d"},
    {{"a b c d", "closed a", "order c a b d;added a", ""}, "c a b d"},
    {{"a b x c d", "order d c b a", NULL, ""}, "d c b x a"},
    {{"a b x c d", "order d c b a", "order a b c d", ""}, "a b x* c d"},
    {{"a b c d", "order a x b c d;added x", "order d c b a", ""}, "d c b a x*"},
    {{"a b c d", "", "order d c b a", "b"}, "d c a"},
    {{NULL, NULL, "order x a", ""}, "x a"},
    {{NULL, NULL, "order x a", "x"}, "a"},
    {{"a b", "", "closed a b", ""}, ""},
    {{NULL, "order x a;added a x", "order a x", ""}, "a x"},
    {{NULL, "order x a b;added a b x", "order a x", ""}, "a b* x"},
};

static void t_the_28_written_cases_are_laid_as_written(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof sheet_cases / sizeof sheet_cases[0], 28);
    for (size_t index = 0; index < sizeof sheet_cases / sizeof sheet_cases[0]; index++) {
        CHECK_EQ_STR(test, sheet_kit_shown(&sheet_cases[index].page), sheet_cases[index].shown);
    }
}

static void t_a_block_an_owner_took_off_a_page_without_standard_goes(ctest_t *test) {
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){NULL, "order x;added x", "order a x", ""}), "x");
}

static void t_a_copy_is_in_the_program_with_its_block(ctest_t *test) {
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"a b", "", "order a_2 b a;added a_2", ""}), "a_2 b a");
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"a b", "", "order a_2 b a;added a_2", "a"}), "b");
}

static void t_a_menu_with_36_entries_is_laid(ctest_t *test) {
    static const char menu[] = "n00 n01 n02 n03 n04 n05 n06 n07 n08 n09 n10 n11 n12 n13 n14 n15 n16 n17 "
                               "n18 n19 n20 n21 n22 n23 n24 n25 n26 n27 n28 n29 n30 n31 n32 n33 n34 n35";
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){menu, "", NULL, ""}), menu);
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"n00 n01 n02", "", "order n02 n00", ""}), "n02 n00 n01*");
}

CTEST_SUITE("screensheet_cases",
    { "the_28_written_cases_are_laid_as_written", t_the_28_written_cases_are_laid_as_written },
    { "a_block_an_owner_took_off_a_page_without_standard_goes", t_a_block_an_owner_took_off_a_page_without_standard_goes },
    { "a_copy_is_in_the_program_with_its_block", t_a_copy_is_in_the_program_with_its_block },
    { "a_menu_with_36_entries_is_laid", t_a_menu_with_36_entries_is_laid })
