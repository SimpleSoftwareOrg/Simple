#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

static void t_without_equal_names_kind_and_place_decide(ctest_t *test) {
    static const char agreed[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"aaa\",\"bbb\"]},"
        "{\"id\":\"aaa\",\"component\":\"Text\",\"text\":\"x\"},{\"id\":\"bbb\",\"component\":\"Divider\"}";
    static const char same[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"ccc\",\"ddd\"]},"
        "{\"id\":\"ccc\",\"component\":\"Text\",\"text\":\"x\"},{\"id\":\"ddd\",\"component\":\"Divider\"}";
    static const char turned[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"ddd\",\"ccc\"]},"
        "{\"id\":\"ccc\",\"component\":\"Text\",\"text\":\"x\"},{\"id\":\"ddd\",\"component\":\"Divider\"}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, agreed, "{}"), pagediff_kit_page(1, same, "{}")), "");
    CHECK_EQ_STR(test,
                 pagediff_kit_said(pagediff_kit_page(0, agreed, "{}"), pagediff_kit_page(1, turned, "{}")),
                 "missing aaa; missing bbb; new ddd; new ccc");
}

static void t_the_child_of_a_part_without_its_name_is_found_too(ctest_t *test) {
    static const char agreed[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"aaa\"]},"
        "{\"id\":\"aaa\",\"component\":\"Card\",\"child\":\"bbb\"},{\"id\":\"bbb\",\"component\":\"Text\",\"text\":\"x\"}";
    static const char finished[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"ccc\"]},"
        "{\"id\":\"ccc\",\"component\":\"Card\",\"child\":\"ddd\"},{\"id\":\"ddd\",\"component\":\"Text\",\"text\":\"y\"}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, agreed, "{}"), pagediff_kit_page(1, finished, "{}")), "words bbb.text");
    CHECK(test, core_str_eq(pagediff_kit_answer()->findings[0].finished, core_str_from_cstr("ddd")));
}

static void t_a_loose_part_may_have_other_words_and_no_other_action(ctest_t *test) {
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    pagediff_kit_loose(NULL);
    pagediff_kit_loose("more");
    CHECK_EQ_STR(test, pagediff_kit_changed("21:00", "22:00"), "");
    CHECK(test, pagediff_kit_answer()->equal);
    CHECK(test, pagediff_kit_answer()->loose[0].differs);
    CHECK_EQ_STR(test, pagediff_kit_changed("more.open", "more.close"), "action more.action");
    CHECK(test, !pagediff_kit_answer()->loose[0].differs);
    pagediff_kit_loose(NULL);
    CHECK_EQ_STR(test, pagediff_kit_changed("21:00", "22:00"), "words more.label");
}

static void t_a_loose_name_that_is_nowhere_says_so(ctest_t *test) {
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t finished = pagediff_kit_page(1, pagediff_kit_parts, pagediff_kit_data);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    pagediff_kit_loose(NULL);
    pagediff_kit_loose("more");
    pagediff_kit_loose("nobody");
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, finished), "");
    CHECK_EQ_U64(test, pagediff_kit_answer()->loose_count, 2);
    CHECK(test, pagediff_kit_answer()->loose[0].is_there);
    CHECK(test, !pagediff_kit_answer()->loose[1].is_there);
}

CTEST_SUITE("pagediff_match",
            {"without_equal_names_kind_and_place_decide", t_without_equal_names_kind_and_place_decide},
            {"the_child_of_a_part_without_its_name_is_found_too", t_the_child_of_a_part_without_its_name_is_found_too},
            {"a_loose_part_may_have_other_words_and_no_other_action", t_a_loose_part_may_have_other_words_and_no_other_action},
            {"a_loose_name_that_is_nowhere_says_so", t_a_loose_name_that_is_nowhere_says_so})
