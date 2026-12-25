#include "ctest/ctest.h"
#include "lib/fmt/issuetext/tests/issuetext_kit.h"

static void reads(ctest_t *test, const char *text, const char *told) {
    CHECK_EQ_STR(test, fmtissue_kit_told(text), told);
}

static void t_each_way_of_a_heading_is_known(ctest_t *test) {
    reads(test, "## Goal\na", "goal[a]");
    reads(test, "## Goal.\na", "goal[a]");
    reads(test, "### goal:\na", "goal[a]");
    reads(test, "## Goal \r\na", "goal[a]");
    reads(test, "**GOAL**.\na", "goal[a]");
    reads(test, "**Goal.** a", "goal[a]");
    reads(test, "**Goal:** a", "goal[a]");
    reads(test, "**Goal**: a", "goal[a]");
}

static void t_each_word_of_a_heading_is_known(ctest_t *test) {
    reads(test, "## What\na", "what[a]");
    reads(test, "## Scope\na", "what[a]");
    reads(test, "## Not in it\na", "not_in_it[a]");
    reads(test, "## Not in scope\na", "not_in_it[a]");
    reads(test, "## Out of scope\na", "not_in_it[a]");
    reads(test, "## Done when\na", "done_when[a]");
    reads(test, "**Acceptance**\na", "done_when[a]");
    reads(test, "## Order\na", "order[a]");
    reads(test, "## Depends on\na", "depends_on[a]");
    reads(test, "**Needs first:**\na", "depends_on[a]");
    reads(test, "# Epic\na", "epic[a]");
}

static void t_what_is_no_heading(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Goal** b\n"
                                         "#Goal\n"
                                         " ## Goal\n"
                                         "####### Goal\n"
                                         "## Goal of it\n"),
                 "other[**Goal** b/#Goal/ ## Goal/####### Goal] other[## Goal of it]");
}

static void t_a_remark_may_follow_a_bold_name(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Not in it.** The roof.\n"
                                         "\n"
                                         "**Done when** (with a (small) door)\n"
                                         "- [ ] #7 is used.\n"
                                         "- [x] It opens.\n"
                                         "\n"
                                         "**Order**\n"
                                         "- after #12\n"),
                 "not_in_it[The roof.] done_when[(with a (small) door)/- [ ] #7 is used./- [x] It opens.] order[- after #12] "
                 "-[#7 is used.] +[It opens.] after:#12");
    reads(test, "**Done when** (a remark\nof two lines)\n- [ ] a", "done_when[(a remark/of two lines)/- [ ] a] -[a]");
}

static void t_a_remark_makes_no_other_heading(ctest_t *test) {
    reads(test, "**Goal** (short) b", "other[**Goal** (short) b]");
    reads(test, "**Done when**\n- [ ] a\n**Stage two** (later)\n- [ ] b", "done_when[- [ ] a/**Stage two** (later)/- [ ] b] -[a] -[b]");
}

static void t_an_empty_goal_is_a_piece_of_length_0(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Goal\n"),
                 "goal[]");
}

static void t_an_unknown_heading_below_stays_inside(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Done when\n"
                                         "**Stage one**\n"
                                         "- [ ] a\n"
                                         "### More\n"
                                         "- [ ] b\n"
                                         "## Notes\n"
                                         "- [ ] c\n"),
                 "done_when[**Stage one**/- [ ] a/### More/- [ ] b] other[## Notes/- [ ] c] -[a] -[b]");
}

static void t_an_unknown_bold_heading_ends_a_bold_one(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Done when**\n"
                                         "- [ ] a\n"
                                         "**Stage two**\n"
                                         "- [ ] b\n"),
                 "done_when[- [ ] a] other[**Stage two**/- [ ] b] -[a]");
}

static void t_a_fence_ends_with_its_own_length(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "````\n"
                                          "- after #1\n"
                                          "```\n"
                                          "- after #2\n"
                                          "````` x\n"
                                          "- after #3\n"
                                          "````\n"
                                          "- after #4\n"),
                 "after:#4");
}

static void t_a_fence_of_the_other_sign(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "~~~ a`b\n"
                                          "- after #1\n"
                                          "```\n"
                                          "- after #2\n"
                                          "~~~~\n"
                                          "- after #3\n"),
                 "after:#3");
}

static void t_a_fence_without_an_end(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Order\n"
                                         "- after #1\n"
                                         "```\n"
                                         "- after #2\n"),
                 "order[- after #1/```/- after #2] after:#1");
}

static void t_what_is_no_fence(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Order\n"
                                         "```x``` y\n"
                                         "- after #1\n"),
                 "order[```x``` y/- after #1] after:#1");
}

static void t_a_fence_in_a_list(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## What\n"
                                         "1. Run\n"
                                         "2. ```\n"
                                         "   make\n"
                                         "   ```\n"
                                         "\n"
                                         "## Done when\n"
                                         "- [ ] One.\n"),
                 "what[1. Run/2. ```/   make/   ```] done_when[- [ ] One.] -[One.]");
    CHECK_EQ_STR(test, fmtissue_kit_found("## Order\n"
                                          "- ```\n"
                                          "  - after #15\n"
                                          "  ```\n"
                                          "- 1. ~~~\n"
                                          "     - after #16\n"
                                          "     ~~~\n"
                                          "- after #17\n"),
                 "after:#17");
}

CTEST_SUITE("issuetext_heading", {"each_way_of_a_heading_is_known", t_each_way_of_a_heading_is_known},
            {"each_word_of_a_heading_is_known", t_each_word_of_a_heading_is_known},
            {"what_is_no_heading", t_what_is_no_heading},
            {"a_remark_may_follow_a_bold_name", t_a_remark_may_follow_a_bold_name},
            {"a_remark_makes_no_other_heading", t_a_remark_makes_no_other_heading},
            {"an_empty_goal_is_a_piece_of_length_0", t_an_empty_goal_is_a_piece_of_length_0},
            {"an_unknown_heading_below_stays_inside", t_an_unknown_heading_below_stays_inside},
            {"an_unknown_bold_heading_ends_a_bold_one", t_an_unknown_bold_heading_ends_a_bold_one},
            {"a_fence_ends_with_its_own_length", t_a_fence_ends_with_its_own_length},
            {"a_fence_of_the_other_sign", t_a_fence_of_the_other_sign},
            {"a_fence_without_an_end", t_a_fence_without_an_end},
            {"what_is_no_fence", t_what_is_no_fence},
            {"a_fence_in_a_list", t_a_fence_in_a_list})
