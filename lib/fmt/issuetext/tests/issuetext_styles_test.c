#include "ctest/ctest.h"
#include "lib/fmt/issuetext/tests/issuetext_kit.h"

static const char bold_text[] = "**Goal.** A ticket lets one person in.\n"
                                "\n"
                                "**What.** A small package.\n"
                                "- It reads.\n"
                                "\n"
                                "**Not in it.** Printing.\n"
                                "\n"
                                "**Done when**\n"
                                "- [ ] One ticket, one person.\n"
                                "- [x] The README is there.\n"
                                "\n"
                                "**Order**\n"
                                "- after #12\n"
                                "\n"
                                "Part of #7. Plan key: DOOR-1.\n";

static const char hash_text[] = "## Goal\n"
                                "A ticket lets one person in.\n"
                                "\n"
                                "## What\n"
                                "A small package.\n"
                                "- It reads.\n"
                                "\n"
                                "## Not in it\n"
                                "Printing.\n"
                                "\n"
                                "## Done when\n"
                                "- [ ] One ticket, one person.\n"
                                "- [x] The README is there.\n"
                                "\n"
                                "## Order\n"
                                "- after #12\n"
                                "\n"
                                "Part of #7. Plan key: DOOR-1.\n";

static const char either_told[] = "goal[A ticket lets one person in.] what[A small package./- It reads.] not_in_it[Printing.] done_when[- "
                                  "[ ] One ticket, one person./- [x] The README is there.] order[- after #12//Part of #7. Plan key: "
                                  "DOOR-1.] -[One ticket, one person.] +[The README is there.] after:#12 parent:#7";

static void t_both_ways_of_a_heading_read_the_same(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told(bold_text), either_told);
    CHECK_EQ_STR(test, fmtissue_kit_told(hash_text), either_told);
}

static void t_hash_headings_with_other_words(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("# DOOR\n"
                                         "## GOAL:\n"
                                         "Short.\n"
                                         "### Why\n"
                                         "It rains.\n"
                                         "## Scope\n"
                                         "The door.\n"
                                         "## Not in scope\n"
                                         "The roof.\n"
                                         "## Depends on\n"
                                         "#3, #4 and demo/gate#5\n"),
                 "other[# DOOR] goal[Short./### Why/It rains.] what[The door.] not_in_it[The roof.] depends_on[#3, #4 and "
                 "demo/gate#5] needs:#3 needs:#4 needs:demo/gate#5");
}

static void t_an_epic_has_children(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Goal.** The door works.\n"
                                         "\n"
                                         "**In this order**\n"
                                         "1. The book.\n"
                                         "\n"
                                         "**Done when**\n"
                                         "- [ ] #20 is used.\n"
                                         "  - [x] It opens.\n"
                                         "\n"
                                         "## Order\n"
                                         "- [x] #21\n"
                                         "- [ ] demo/screens#22\n"
                                         "- [ ] #23 the scanner\n"
                                         "- [ ] no number\n"),
                 "goal[The door works.] other[**In this order**/1. The book.] done_when[- [ ] #20 is used./  - [x] It "
                 "opens.] order[- [x] #21/- [ ] demo/screens#22/- [ ] #23 the scanner/- [ ] no number] -[#20 is used.] "
                 "+[It opens.] child:#21+ child:demo/screens#22 child:#23");
}

static void t_a_ticked_box_is_told_from_an_open_one(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_found("## Done when\n"
                                          "- [ ] open\n"
                                          "- [x] small\n"
                                          "- [X] large\n"
                                          "    - [ ] open below\n"
                                          "    - [x] ticked below\n"),
                 "-[open] +[small] +[large] -[open below] +[ticked below]");
}

static void t_a_part_with_acceptance(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("## Why\n"
                                         "Nobody looks.\n"
                                         "\n"
                                         "## Acceptance\n"
                                         "- [ ] Red without it.\n"
                                         "\n"
                                         "## Depends on\n"
                                         "- #31 (Events, see #99)\n"
                                         "- #32\n"
                                         "\n"
                                         "Part of #30 (Doors). Roadmap: #6.\n"),
                 "other[## Why/Nobody looks.] done_when[- [ ] Red without it.] depends_on[- #31 (Events, see #99)/- "
                 "#32//Part of #30 (Doors). Roadmap: #6.] -[Red without it.] needs:#31 needs:#32 parent:#30");
}

static void t_epic_and_needs_first_in_bold(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Epic:** #41, small\n"
                                         "**Needs first:** #42, #43\n"
                                         "\n"
                                         "## Summary\n"
                                         "Text.\n"
                                         "\n"
                                         "## Out of scope\n"
                                         "Nothing.\n"),
                 "epic[#41, small] depends_on[#42, #43] other[## Summary/Text.] not_in_it[Nothing.] needs:#42 needs:#43 "
                 "parent:#41");
}

static void t_stages_in_bold(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("Part of the roadmap #6.\n"
                                         "\n"
                                         "**8 checks**, by stage.\n"
                                         "\n"
                                         "## Checks\n"
                                         "**Stage one**\n"
                                         "- [ ] #51\n"
                                         "\n"
                                         "**Stage two**\n"
                                         "- [X] #52\n"),
                 "other[Part of the roadmap #6.//**8 checks**, by stage.] other[## Checks/**Stage one**/- [ ] #51//**Stage "
                 "two**/- [X] #52] child:#51 child:#52+");
}

static void t_a_number_in_code_is_no_order(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Order**\n"
                                         "- after #12\n"
                                         "- see `- after #13`\n"
                                         "> - after #14\n"
                                         "```\n"
                                         "- after #15\n"
                                         "## Goal\n"
                                         "```\n"
                                         "- after #16, `#17`, #18\n"),
                 "order[- after #12/- see `- after #13`/> - after #14/```/- after #15/## Goal/```/- after #16, `#17`, #18] "
                 "after:#12 after:#16");
}

static void t_a_number_of_another_project_keeps_its_name(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("**Order.** After #61 (door, #60), demo/gate#62 and #63, beside #64. Part of #65.\n"),
                 "order[After #61 (door, #60), demo/gate#62 and #63, beside #64. Part of #65.] after:#61 "
                 "after:demo/gate#62 after:#63 parent:#65");
    const fmtissue *parts = fmtissue_kit_parts();
    CHECK_EQ_U64(test, parts->numbers[0].project.length, 0);
    CHECK_EQ_STR(test, fmtissue_kit_at(parts->numbers[1].project), "demo/gate");
    CHECK_EQ_STR(test, fmtissue_kit_at(parts->numbers[1].place), "demo/gate#62");
}

static void t_a_text_without_a_goal_says_so(ctest_t *test) {
    CHECK_EQ_STR(test, fmtissue_kit_told("Just an idea.\n"
                                         "\n"
                                         "## Goal\n"
                                         "\n"
                                         "## What\n"
                                         "Something.\n"),
                 "other[Just an idea.] goal[] what[Something.]");
    CHECK(test, fmtissue_piece_of(fmtissue_kit_parts(), FMTISSUE_GOAL) == NULL);
    const fmtissue_piece *what = fmtissue_piece_of(fmtissue_kit_parts(), FMTISSUE_WHAT);
    CHECK(test, what != NULL && what->section == FMTISSUE_WHAT);
}

CTEST_SUITE("issuetext_styles", {"both_ways_of_a_heading_read_the_same", t_both_ways_of_a_heading_read_the_same},
            {"hash_headings_with_other_words", t_hash_headings_with_other_words},
            {"an_epic_has_children", t_an_epic_has_children},
            {"a_ticked_box_is_told_from_an_open_one", t_a_ticked_box_is_told_from_an_open_one},
            {"a_part_with_acceptance", t_a_part_with_acceptance},
            {"epic_and_needs_first_in_bold", t_epic_and_needs_first_in_bold},
            {"stages_in_bold", t_stages_in_bold},
            {"a_number_in_code_is_no_order", t_a_number_in_code_is_no_order},
            {"a_number_of_another_project_keeps_its_name", t_a_number_of_another_project_keeps_its_name},
            {"a_text_without_a_goal_says_so", t_a_text_without_a_goal_says_so})
