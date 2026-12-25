#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/measure/parts/tests/measureparts_kit.h"

static const char example_list[] =
    "names 1\n"
    "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"
    "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n"
    "counts\t59ffbb85\tplus_label\t114c3354\tText\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\troot\t20fd0e45\tColumn\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trow\t440e1d7b\tCard\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trows\t2a37b398\tList\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\ttotal\t04d092fd\tText\tyes\tsystems/demo_tally\n";

static const char rest_lines[] =
    "counts\t59ffbb85\tplus_label\t114c3354\tText\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\troot\t20fd0e45\tColumn\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trow\t440e1d7b\tCard\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trows\t2a37b398\tList\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\ttotal\t04d092fd\tText\tyes\tsystems/demo_tally\n";

static char changed_list[1024];

typedef struct bad_form_case {
    const char *text;
    uint32_t line;
} bad_form_case;

static void a_list_is_read_back(ctest_t *test) {
    measureparts_list *first = measureparts_kit_list(0);
    measureparts_list *second = measureparts_kit_list(1);
    measureparts_answer answer = measureparts_read_list(first, core_str_from_cstr(example_list));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    answer = measureparts_read_list(second, core_str_from_cstr(measureparts_kit_written(first)));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_written(second), example_list);
}

static const char *replace_once(const char *old_part, const char *new_part) {
    const char *place = strstr(example_list, old_part);
    core_buf_t buf;
    measureparts_kit_require(place != NULL && core_buf_init(&buf, changed_list, sizeof changed_list));
    core_buf_put(&buf, example_list, (size_t)(place - example_list));
    core_buf_put_str(&buf, core_str_from_cstr(new_part));
    core_buf_put_str(&buf, core_str_from_cstr(place + strlen(old_part)));
    measureparts_kit_require(!core_buf_overflow(&buf));
    return core_buf_cstr(&buf);
}

static const char *with_prefix(const char *head, const char *body) {
    core_buf_t buf;
    measureparts_kit_require(core_buf_init(&buf, changed_list, sizeof changed_list));
    core_buf_put_str(&buf, core_str_from_cstr(head));
    core_buf_put_str(&buf, core_str_from_cstr(body));
    core_buf_put_str(&buf, core_str_from_cstr(rest_lines));
    measureparts_kit_require(!core_buf_overflow(&buf));
    return core_buf_cstr(&buf);
}

static const char *without_last_feed(void) {
    size_t length = strlen(example_list);
    memcpy(changed_list, example_list, length - 1);
    changed_list[length - 1] = '\0';
    return changed_list;
}

static void check_bad_form(ctest_t *test, const char *text, uint32_t line) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer = measureparts_read_list(list, core_str_from_cstr(text));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_FORM);
    CHECK_EQ_U64(test, answer.line, line);
}

static void a_list_of_another_form_is_refused(ctest_t *test) {
    static const bad_form_case replaced[] = {
        {"names 2", 1},
        {"59ffbb86", 2},
        {"59FFBB85", 2},
        {"c4adc676", 3},
        {"maybe", 2},
        {"systems/demo_tally\textra\n", 2},
        {"\tsystems/demo_tally\n", 2},
        {"/x", 2},
    };
    static const char *const old_parts[] = {
        "names 1", "59ffbb85", "59ffbb85", "c4adc675", "yes", "systems/demo_tally\n", "\tyes\tsystems/demo_tally\n", "systems/demo_tally",
    };
    check_bad_form(test, "", 1);
    check_bad_form(test, without_last_feed(), 8);
    for (size_t index = 0; index < sizeof replaced / sizeof replaced[0]; index++) {
        check_bad_form(test, replace_once(old_parts[index], replaced[index].text), replaced[index].line);
    }
    check_bad_form(test, with_prefix("names 1\n", "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n"
                                                  "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"), 3);
    check_bad_form(test, with_prefix("names 1\n", "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"
                                                  "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"), 3);
    check_bad_form(test, replace_once("total\t04d092fd\tText\tyes\tsystems/demo_tally\n",
                                      "total\t04d092fd\tText\tyes\tsystems/demo_tally\n\n"), 9);
}

static void a_list_without_elements_is_good(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer = measureparts_read_list(list, core_str_from_cstr("names 1\n"));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, list->row_count, 0);
}

static void came_went_and_changed(ctest_t *test) {
    measureparts_list *before = measureparts_kit_list(0);
    measureparts_list *after = measureparts_kit_list(1);
    CHECK_EQ_U64(test, measureparts_kit_screens(before, "apps/one", measureparts_kit_line("door", "aa", "Text")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(before, "apps/one", measureparts_kit_line("door", "bb", "Text")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(before, "apps/one", measureparts_kit_line("door", "dd", "Button")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(after, "apps/one", measureparts_kit_line("door", "bb", "Card")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(after, "apps/one", measureparts_kit_line("door", "cc", "Text")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(after, "apps/one", measureparts_kit_line("door", "dd", "Button")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_changed(before, after),
                 "went\tdoor\taa\tText\n"
                 "type\tdoor\tbb\tText\tCard\n"
                 "came\tdoor\tcc\tText\n");
}

static void equal_lists_say_nothing(ctest_t *test) {
    measureparts_list *before = measureparts_kit_list(0);
    measureparts_list *after = measureparts_kit_list(1);
    CHECK_EQ_U64(test, measureparts_read_list(before, core_str_from_cstr(example_list)).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_changed(before, before), "");
    before = measureparts_kit_list(0);
    CHECK_EQ_STR(test, measureparts_kit_changed(before, after), "");
}

static void one_empty_side(ctest_t *test) {
    measureparts_list *empty = measureparts_kit_list(0);
    measureparts_list *filled = measureparts_kit_list(1);
    CHECK_EQ_U64(test, measureparts_kit_screens(filled, "apps/one", measureparts_kit_line("door", "aa", "Text")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_changed(empty, filled), "came\tdoor\taa\tText\n");
    CHECK_EQ_STR(test, measureparts_kit_changed(filled, empty), "went\tdoor\taa\tText\n");
}

static void a_press_or_a_folder_is_no_change(ctest_t *test) {
    measureparts_list *before = measureparts_kit_list(0);
    measureparts_list *after = measureparts_kit_list(1);
    const char *pressed = "{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[{\"id\":\"aa\",\"component\":\"Text\",\"action\":{}}]}}\n";
    CHECK_EQ_U64(test, measureparts_kit_screens(before, "apps/one", measureparts_kit_line("door", "aa", "Text")).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(after, "apps/two", pressed).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_changed(before, after), "");
}

static void a_broken_output_is_told(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_list *empty = measureparts_kit_list(1);
    measureparts_out out;
    CHECK_EQ_U64(test, measureparts_read_list(list, core_str_from_cstr(example_list)).fault, MEASUREPARTS_GOOD);
    out = measureparts_kit_out(1);
    CHECK(test, !measureparts_write(list, &out));
    out = measureparts_kit_out(2);
    CHECK(test, !measureparts_write(list, &out));
    out = measureparts_kit_out(8);
    CHECK(test, !measureparts_write(list, &out));
    out = measureparts_kit_out(1);
    CHECK(test, !measureparts_write_changes(empty, list, &out));
    list = measureparts_kit_list(0);
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", measureparts_kit_line("door", "row7", "Text")).fault, MEASUREPARTS_GOOD);
    out = measureparts_kit_out(1);
    CHECK(test, !measureparts_write_refusals(list, &out));
}

CTEST_SUITE("measureparts_text",
            {"a_list_is_read_back", a_list_is_read_back},
            {"a_list_of_another_form_is_refused", a_list_of_another_form_is_refused},
            {"a_list_without_elements_is_good", a_list_without_elements_is_good},
            {"came_went_and_changed", came_went_and_changed},
            {"equal_lists_say_nothing", equal_lists_say_nothing},
            {"one_empty_side", one_empty_side},
            {"a_press_or_a_folder_is_no_change", a_press_or_a_folder_is_no_change},
            {"a_broken_output_is_told", a_broken_output_is_told})
