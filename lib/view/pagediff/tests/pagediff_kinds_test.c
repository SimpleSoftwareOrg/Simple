#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

static void t_the_same_page_has_no_finding(ctest_t *test) {
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t finished = pagediff_kit_page(1, pagediff_kit_parts, pagediff_kit_data);
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, finished), "");
    CHECK(test, pagediff_kit_answer()->equal);
    CHECK_EQ_U64(test, pagediff_kit_answer()->agreed, PAGEDIFF_READ);
    CHECK_EQ_U64(test, pagediff_kit_answer()->finished, PAGEDIFF_READ);
    CHECK_EQ_U64(test, pagediff_kit_answer()->agreed_line, 0);
    CHECK_EQ_U64(test, pagediff_kit_answer()->finished_line, 0);
}

static void t_the_same_page_in_another_order_of_lines_has_no_finding(ctest_t *test) {
    static char turned[16384];
    core_buf_t out;
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    (void)core_buf_init(&out, turned, sizeof turned);
    core_buf_put_str(&out, core_str_from_cstr("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"value\":"));
    core_buf_put_str(&out, core_str_from_cstr(pagediff_kit_data));
    core_buf_put_str(&out, core_str_from_cstr("}}\n{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":["));
    core_buf_put_str(&out, core_str_from_cstr(pagediff_kit_parts));
    core_buf_put_str(&out, core_str_from_cstr("]}}\n{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n"));
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, core_buf_str(&out)), "");
    CHECK_EQ_STR(test,
                 pagediff_kit_changed("\"id\":\"note\",\"component\":\"Divider\"", "\"component\":\"Divider\",\"id\":\"note\""),
                 "");
    CHECK_EQ_STR(test,
                 pagediff_kit_changed("\"name\":\"order.pay\",\"context\":{\"table\":{\"@path\":\"/table\"}}",
                                      "\"context\":{\"table\":{\"@path\":\"/table\"}},\"name\":\"order.pay\""),
                 "");
}

static void t_a_missing_button_is_a_promise(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE);
    CHECK_EQ_STR(test, pagediff_kit_changed("[\"pay\",\"more\"]", "[\"more\"]"), "missing pay; missing pay_words");
    CHECK(test, !pagediff_kit_answer()->equal);
    CHECK_EQ_U64(test, pagediff_kit_answer()->named, 2);
    CHECK_EQ_U64(test, pagediff_kit_answer()->findings[0].weight, PAGEDIFF_PROMISE);
    CHECK_EQ_U64(test, pagediff_kit_answer()->findings[1].weight, PAGEDIFF_PROMISE);
}

static void t_a_missing_part_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"lines\",\"note\",\"box\"]", "\"lines\",\"box\"]"), "missing note");
}

static void t_a_new_part_is_found(ctest_t *test) {
    const char *empty_box =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"box\"]},"
        "{\"id\":\"extra\",\"component\":\"Divider\"},"
        "{\"id\":\"box\",\"component\":\"Column\"}";
    const char *full_box =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"box\"]},"
        "{\"id\":\"extra\",\"component\":\"Divider\"},"
        "{\"id\":\"box\",\"component\":\"Column\",\"children\":[\"extra\"]}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"note\",\"box\"]", "\"note\",\"box\",\"extra\"]"), "new extra");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, empty_box, "{}"), pagediff_kit_page(1, full_box, "{}")), "new extra");
}

static void t_another_kind_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"id\":\"note\",\"component\":\"Divider\"", "\"id\":\"note\",\"component\":\"Text\""), "kind note");
}

static void t_another_parent_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test,
                 pagediff_kit_changed("\"note\",\"box\"]},{\"id\":\"box\",\"component\":\"Column\",\"children\":[\"pay\",\"more\"]",
                                      "\"box\"]},{\"id\":\"box\",\"component\":\"Column\",\"children\":[\"pay\",\"more\",\"note\"]"),
                 "parent note");
}

static void t_another_order_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("[\"title\",\"lines\"", "[\"lines\",\"title\""), "order title lines");
}

static void t_other_words_are_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"Cart\"", "\"Basket\""), "words title.text");
}

static void t_another_action_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("order.pay", "order.drop"), "action pay.action");
}

static void t_another_setting_is_a_detail(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"primary\"", "\"borderless\""), "setting pay.variant");
    pagediff_kit_weights(PAGEDIFF_PROMISE);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"primary\"", "\"borderless\""), "");
    CHECK(test, pagediff_kit_answer()->equal);
    CHECK_EQ_U64(test, pagediff_kit_answer()->counts[PAGEDIFF_SETTING], 1);
}

static void t_a_property_nobody_knows_is_compared(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"variant\":\"primary\"", "\"variant\":\"primary\",\"glow\":2"), "setting pay.glow");
}

CTEST_SUITE("pagediff_kinds",
            {"the_same_page_has_no_finding", t_the_same_page_has_no_finding},
            {"the_same_page_in_another_order_of_lines_has_no_finding", t_the_same_page_in_another_order_of_lines_has_no_finding},
            {"a_missing_button_is_a_promise", t_a_missing_button_is_a_promise},
            {"a_missing_part_is_found", t_a_missing_part_is_found},
            {"a_new_part_is_found", t_a_new_part_is_found},
            {"another_kind_is_found", t_another_kind_is_found},
            {"another_parent_is_found", t_another_parent_is_found},
            {"another_order_is_found", t_another_order_is_found},
            {"other_words_are_found", t_other_words_are_found},
            {"another_action_is_found", t_another_action_is_found},
            {"another_setting_is_a_detail", t_another_setting_is_a_detail},
            {"a_property_nobody_knows_is_compared", t_a_property_nobody_knows_is_compared})
