#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

static char words_extra[16384];

static void check_text_pair(ctest_t *test, const char *left, const char *right) {
    static const char data[] = "{\"sum\":\"12\",\"who\":\"Ann\",\"a\":\"x,y\",\"b\":\"z\",\"t\":true}";
    core_buf_t one;
    core_buf_t two;
    static char left_parts[2048];
    static char right_parts[2048];
    (void)core_buf_init(&one, left_parts, sizeof left_parts);
    core_buf_put_str(&one, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\""));
    core_buf_put_str(&one, core_str_from_cstr(left));
    core_buf_put_str(&one, core_str_from_cstr("\"}}}"));
    (void)core_buf_init(&two, right_parts, sizeof right_parts);
    core_buf_put_str(&two, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Text\",\"text\":\""));
    core_buf_put_str(&two, core_str_from_cstr(right));
    core_buf_put_str(&two, core_str_from_cstr("\"}"));
    CHECK_EQ_STR(test,
                 pagediff_kit_said(pagediff_kit_page(0, core_buf_cstr(&one), data),
                                   pagediff_kit_page(1, core_buf_cstr(&two), data)),
                 "");
}

static void t_words_from_the_data_are_compared_after_filling_in(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"12.00\"", "\"13.00\""), "words pay_words.text");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"Cake\"", "\"Pie\""), "words line.text");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"table\":4", "\"table\":5"), "action pay.action");
}

static void t_the_same_words_by_another_way_are_the_same(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"sum\":\"12.00\"", "\"sum\":12.00"), "");
    CHECK_EQ_STR(test, pagediff_kit_changed("{\"@call\":\"formatString\",\"args\":{\"value\":\"Pay ${/sum}\"}}", "\"Pay 12.00\""), "");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"sum\":", "\"other\":1,\"sum\":"), "");
}

static void t_another_number_of_rows_is_found(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed(",{\"name\":\"Cake\"}", ""), "words lines.children");
}

static void t_a_list_in_a_list_is_filled_in(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
        "{\"id\":\"list\",\"component\":\"List\",\"children\":{\"path\":\"/r\",\"componentId\":\"inner\"}},"
        "{\"id\":\"inner\",\"component\":\"List\",\"children\":{\"path\":\"s\",\"componentId\":\"word\"}},"
        "{\"id\":\"word\",\"component\":\"Text\",\"text\":{\"@path\":\"n\"}}";
    static const char data_base[] = "{\"r\":[{\"s\":[]},{\"s\":[{\"n\":\"S\"},{\"n\":\"L\"}]},{\"s\":[{\"n\":\"M\"}]}]}";
    static const char data_word[] = "{\"r\":[{\"s\":[]},{\"s\":[{\"n\":\"S\"},{\"n\":\"L\"}]},{\"s\":[{\"n\":\"X\"}]}]}";
    static const char data_drop[] = "{\"r\":[{\"s\":[]},{\"s\":[{\"n\":\"S\"},{\"n\":\"L\"}]},{\"s\":[]}]}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, parts, data_base), pagediff_kit_page(1, parts, data_base)), "");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, parts, data_base), pagediff_kit_page(1, parts, data_word)), "words word.text");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, parts, data_base), pagediff_kit_page(1, parts, data_drop)), "words inner.children");
}

static void t_a_later_line_changes_the_data(ctest_t *test) {
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t base = pagediff_kit_page(1, pagediff_kit_parts, pagediff_kit_data);
    core_buf_t out;
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    (void)core_buf_init(&out, words_extra, sizeof words_extra);
    core_buf_put_str(&out, base);
    core_buf_put_str(&out,
                     core_str_from_cstr("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/lines/1/name\",\"value\":\"Pie\"}}\n"));
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, core_buf_str(&out)), "words line.text");
    (void)core_buf_init(&out, words_extra, sizeof words_extra);
    core_buf_put_str(&out, base);
    core_buf_put_str(&out,
                     core_str_from_cstr("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\","
                                        "\"path\":\"/lines/2\",\"value\":{\"name\":\"Pie\"}}}\n"));
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, core_buf_str(&out)), "words lines.children");
}

static void t_what_stands_in_a_text_is_filled_in(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    check_text_pair(test, "Pay ${/sum}", "Pay 12");
    check_text_pair(test, "\\\\${/sum}", "${/sum}");
    check_text_pair(test, "${who}!", "Ann!");
    check_text_pair(test, "${f(/a,/b)}", "${f(3:x,y,1:z)}");
    check_text_pair(test, "${ who }", "${ 3:Ann }");
    check_text_pair(test, "${f('${who}', x: /b)}", "${f('${who}', x: 1:z)}");
    check_text_pair(test, "${@index()}. ${/none}|", "${@index()}. |");
    check_text_pair(test, "${who", "${3:Ann");
    check_text_pair(test, "${1}", "${1}");
    check_text_pair(test, "${t}", "true");
}

static void t_values_do_not_run_into_each_other(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${f(/a,/b)}\"}}}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test,
                 pagediff_kit_said(pagediff_kit_page(0, parts, "{\"a\":\"x,y\",\"b\":\"z\"}"),
                                   pagediff_kit_page(1, parts, "{\"a\":\"x\",\"b\":\"y,z\"}")),
                 "words root.text");
}

static void t_what_comes_from_the_data_is_no_binding(ctest_t *test) {
    static const char parts[] = "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@path\":\"/box\"}}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test,
                 pagediff_kit_said(pagediff_kit_page(0, parts, "{\"box\":[{\"@path\":\"/x\"}],\"x\":1}"),
                                   pagediff_kit_page(1, parts, "{\"box\":[{\"@path\":\"/x\"}],\"x\":2}")),
                 "");
}

static void t_names_of_parts_are_no_words(ctest_t *test) {
    static const char left[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"One\",\"child\":\"aaa\"},{\"title\":\"Two\",\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"},{\"id\":\"ccc\",\"component\":\"Divider\"}";
    static const char right[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"One\",\"child\":\"ccc\"},{\"title\":\"Two\",\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"},{\"id\":\"ccc\",\"component\":\"Divider\"}";
    static const char changed[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"One\",\"child\":\"aaa\"},{\"title\":\"Three\",\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"},{\"id\":\"ccc\",\"component\":\"Divider\"}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, left, "{}"), pagediff_kit_page(1, right, "{}")), "");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, left, "{}"), pagediff_kit_page(1, changed, "{}")), "words tabs.tabs");
}

static void t_two_format_strings_in_one_property(ctest_t *test) {
    static const char fmt_tabs[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":["
        "{\"title\":{\"@call\":\"formatString\",\"args\":{\"value\":\"One\"}},\"child\":\"aaa\"},"
        "{\"title\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Two\"}},\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"}";
    static const char plain_tabs[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":["
        "{\"title\":\"One\",\"child\":\"aaa\"},"
        "{\"title\":\"Two\",\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"}";
    static const char concat_tabs[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"tabs\"]},"
        "{\"id\":\"tabs\",\"component\":\"Tabs\",\"tabs\":["
        "{\"title\":\"One\",\"child\":\"aaa\"},"
        "{\"title\":\"OneTwo\",\"child\":\"bbb\"}]},"
        "{\"id\":\"aaa\",\"component\":\"Divider\"},{\"id\":\"bbb\",\"component\":\"Divider\"}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, fmt_tabs, "{}"), pagediff_kit_page(1, plain_tabs, "{}")), "");
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, fmt_tabs, "{}"), pagediff_kit_page(1, concat_tabs, "{}")), "words tabs.tabs");
}

static void t_two_format_strings_in_action_context(ctest_t *test) {
    static const char fmt_btn[] =
        "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"go\",\"context\":{"
        "\"a\":{\"@call\":\"formatString\",\"args\":{\"value\":\"One\"}},"
        "\"b\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Two\"}}}}}},"
        "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Go\"}";
    static const char plain_btn[] =
        "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"lbl\",\"action\":{\"event\":{\"name\":\"go\",\"context\":{"
        "\"a\":\"One\",\"b\":\"Two\"}}}},"
        "{\"id\":\"lbl\",\"component\":\"Text\",\"text\":\"Go\"}";
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_said(pagediff_kit_page(0, fmt_btn, "{}"), pagediff_kit_page(1, plain_btn, "{}")), "");
}

CTEST_SUITE("pagediff_words",
            {"words_from_the_data_are_compared_after_filling_in", t_words_from_the_data_are_compared_after_filling_in},
            {"the_same_words_by_another_way_are_the_same", t_the_same_words_by_another_way_are_the_same},
            {"another_number_of_rows_is_found", t_another_number_of_rows_is_found},
            {"a_list_in_a_list_is_filled_in", t_a_list_in_a_list_is_filled_in},
            {"a_later_line_changes_the_data", t_a_later_line_changes_the_data},
            {"what_stands_in_a_text_is_filled_in", t_what_stands_in_a_text_is_filled_in},
            {"values_do_not_run_into_each_other", t_values_do_not_run_into_each_other},
            {"what_comes_from_the_data_is_no_binding", t_what_comes_from_the_data_is_no_binding},
            {"names_of_parts_are_no_words", t_names_of_parts_are_no_words},
            {"two_format_strings_in_one_property", t_two_format_strings_in_one_property},
            {"two_format_strings_in_action_context", t_two_format_strings_in_action_context})
