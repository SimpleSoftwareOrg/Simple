#include "ctest/ctest.h"
#include "lib/fmt/issuetext/tests/issuetext_kit.h"

static void t_what_is_a_reference(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "- after #4294967295\n"
                                          "- after demo/my.gate-1#12\n"
                                          "- AFTER #16\n"
                                          "- after  #17\n"),
                 "after:#4294967295 after:demo/my.gate-1#12 after:#16 after:#17");
}

static void t_what_is_no_reference(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "- after #0\n"
                                          "- after #07\n"
                                          "- after #4294967296\n"
                                          "- after #12a\n"
                                          "- after x#12\n"
                                          "- after a/b/c#12\n"
                                          "- after /b#12\n"
                                          "- after a/#12\n"
                                          "- before #13\n"
                                          "- #14\n"
                                          "- afterwards #15\n"
                                          "- after #99999999999999999999999\n"),
                 "");
    CHECK_EQ_U64(test, fmtissue_kit_parts()->number_count, 0);
}

static void t_lists_and_remarks(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "- after #1 and #2, and #3\n"
                                          "- after #4 #5\n"
                                          "- after #6 (a (b) #7), #8\n"
                                          "- after #9 (open, #10\n"
                                          "- after #11,#12\n"),
                 "after:#1 after:#2 after:#3 after:#4 after:#6 after:#8 after:#9 after:#11 after:#12");
}

static void t_which_boxes_count(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Done when\n"
                                          "- [ ] one\n"
                                          "  - [x] two \n"
                                          "\t* [X] three\n"
                                          "1. [ ] four\n"
                                          "- [ ]\n"
                                          "- []\n"
                                          "- [ ]six\n"
                                          "[ ] seven\n"
                                          "- [-] eight\n"
                                          "- [ ] nine\v\n"),
                 "-[one] +[two] +[three] -[four] -[] -[nine]");
}

static void t_a_box_elsewhere_is_a_child(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Checks\n"
                                         "- [ ] #12\n"
                                         "- [x] see #13\n"),
                 "other[## Checks/- [ ] #12/- [x] see #13] child:#12");
}

static void t_the_first_parent_counts(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("The hard part of #5.\n"
                                         "Part of  #6. Part of #7.\n"
                                         "part of demo/gate#8\n"
                                         "- Part of #9\n"),
                 "other[The hard part of #5./Part of  #6. Part of #7./part of demo/gate#8/- Part of #9] parent:#6");
    CHECK_EQ_U64(test, fmtissue_kit_parts()->parents, 4);
}

static void t_a_quote_is_skipped(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("> It rains. Part of #3.\n"
                                         "  > It snows. Part of #4.\n"),
                 "other[> It rains. Part of #3./  > It snows. Part of #4.]");
}

static void t_a_quote_in_a_list_is_skipped(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("- > It rains. Part of #3.\n"
                                         "  1. - > It snows. Part of #4.\n"),
                 "other[- > It rains. Part of #3./  1. - > It snows. Part of #4.]");
}

static void t_code_in_a_line_is_skipped(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("Text `a. Part of #1. ` b. Part of #2.\n"),
                 "other[Text `a. Part of #1. ` b. Part of #2.] parent:#2");
}

static void t_code_without_an_end_is_text(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("Text ``a. Part of #1. ` b.\n"),
                 "other[Text ``a. Part of #1. ` b.] parent:#1");
}

CTEST_SUITE("issuetext_number", {"what_is_a_reference", t_what_is_a_reference},
            {"what_is_no_reference", t_what_is_no_reference},
            {"lists_and_remarks", t_lists_and_remarks},
            {"which_boxes_count", t_which_boxes_count},
            {"a_box_elsewhere_is_a_child", t_a_box_elsewhere_is_a_child},
            {"the_first_parent_counts", t_the_first_parent_counts},
            {"a_quote_is_skipped", t_a_quote_is_skipped},
            {"a_quote_in_a_list_is_skipped", t_a_quote_in_a_list_is_skipped},
            {"code_in_a_line_is_skipped", t_code_in_a_line_is_skipped},
            {"code_without_an_end_is_text", t_code_without_an_end_is_text})
