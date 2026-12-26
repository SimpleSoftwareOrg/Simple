#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/measure/parts/demo_counts.h"
#include "tools/measure/parts/tests/measureparts_kit.h"

enum { REVERSE_BYTES = 8192, LONGEST_BYTES = MEASUREPARTS_LINE_MOST + 2, ARENA_TRIES = 20000 };

static const char expected_example[] =
    "names 1\n"
    "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"
    "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n"
    "counts\t59ffbb85\tplus_label\t114c3354\tText\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\troot\t20fd0e45\tColumn\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trow\t440e1d7b\tCard\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\trows\t2a37b398\tList\tno\tsystems/demo_tally\n"
    "counts\t59ffbb85\ttotal\t04d092fd\tText\tyes\tsystems/demo_tally\n";

static const char expected_two_screens[] =
    "names 1\n"
    "door\t21f5b729\tplus\tc4adc675\tText\tno\tapps/one\n"
    "door\t21f5b729\troot\t20fd0e45\tText\tno\tapps/one\n"
    "shop\ta847e0a9\tminus\tf7fa3daf\tText\tno\tapps/two\n"
    "shop\ta847e0a9\troot\t20fd0e45\tText\tno\tapps/two\n";

static char reverse_bytes[REVERSE_BYTES];
static char line_two_bytes[REVERSE_BYTES];
static char longest_bytes[LONGEST_BYTES];

static void the_example_gives_its_list(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer = measureparts_kit_screens(list, "systems/demo_tally", (const char *)demo_counts);
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, answer.line, 0);
    CHECK_EQ_U64(test, list->refusal_count, 0);
    CHECK_EQ_U64(test, strlen(expected_example), 425);
    CHECK_EQ_STR(test, measureparts_kit_written(list), expected_example);
}

static size_t split_example(core_str_t *lines, size_t most) {
    core_str_t rest = core_str_from_cstr((const char *)demo_counts);
    size_t count = 0;
    while (rest.len != 0 && count < most) {
        core_str_t line = rest;
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        lines[count++] = line;
    }
    return count;
}

static void another_order_gives_the_same_list(ctest_t *test) {
    core_str_t lines[8];
    size_t count = split_example(lines, 8);
    core_buf_t reversed;
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer;
    CHECK_EQ_U64(test, count, 5);
    CHECK(test, core_buf_init(&reversed, reverse_bytes, sizeof reverse_bytes));
    while (count > 0) {
        core_buf_put_str(&reversed, lines[--count]);
        core_buf_put_char(&reversed, '\n');
    }
    CHECK(test, !core_buf_overflow(&reversed));
    answer = measureparts_kit_screens(list, "systems/demo_tally", core_buf_cstr(&reversed));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_written(list), expected_example);
}

static bool taken(measureparts_list *list, const char *folder, const char *screen, const char *element) {
    return measureparts_kit_screens(list, folder, measureparts_kit_line(screen, element, "Text")).fault == MEASUREPARTS_GOOD;
}

static void two_screens_in_another_order_give_the_same_list(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    CHECK(test, taken(list, "apps/one", "door", "plus"));
    CHECK(test, taken(list, "apps/one", "door", "root"));
    CHECK(test, taken(list, "apps/two", "shop", "minus"));
    CHECK(test, taken(list, "apps/two", "shop", "root"));
    CHECK_EQ_STR(test, measureparts_kit_written(list), expected_two_screens);
    list = measureparts_kit_list(0);
    CHECK(test, taken(list, "apps/two", "shop", "root"));
    CHECK(test, taken(list, "apps/one", "door", "root"));
    CHECK(test, taken(list, "apps/two", "shop", "minus"));
    CHECK(test, taken(list, "apps/one", "door", "plus"));
    CHECK_EQ_STR(test, measureparts_kit_written(list), expected_two_screens);
}

static void the_same_lines_twice_count_once(ctest_t *test) {
    core_str_t lines[8];
    core_buf_t line_two;
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer;
    CHECK_EQ_U64(test, split_example(lines, 8), 5);
    CHECK(test, core_buf_init(&line_two, line_two_bytes, sizeof line_two_bytes));
    core_buf_put_str(&line_two, lines[1]);
    CHECK(test, !core_buf_overflow(&line_two));
    answer = measureparts_kit_screens(list, "systems/demo_tally", (const char *)demo_counts);
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    answer = measureparts_kit_screens(list, "systems/demo_tally", (const char *)demo_counts);
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, list->row_count, 7);
    CHECK_EQ_STR(test, measureparts_kit_written(list), expected_example);
    for (uint32_t round = 0; round < ARENA_TRIES; round++) {
        answer = measureparts_kit_screens(list, "systems/demo_tally", core_buf_cstr(&line_two));
        CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    }
    CHECK_EQ_U64(test, list->row_count, 7);
}

static void no_label_is_in_the_output(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    const char *extra =
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"counts\","
        "\"components\":[{\"id\":\"plus1\",\"component\":\"Text\",\"text\":\"marker_label_five\"}]}}\n";
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "systems/demo_tally", (const char *)demo_counts).fault, MEASUREPARTS_GOOD);
    CHECK(test, strstr(measureparts_kit_written(list), "marker") == NULL);
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "systems/demo_tally", extra).fault, MEASUREPARTS_GOOD);
    CHECK(test, list->refusal_count > 0);
    CHECK(test, strstr(measureparts_kit_refused(list), "marker") == NULL);
    CHECK(test, measureparts_kit_refused(list)[0] != '\0');
}

static void a_press_is_known_from_action_or_type(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    static const char input[] =
        "{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":["
        "{\"id\":\"aa\",\"component\":\"Text\"},"
        "{\"id\":\"bb\",\"component\":\"Text\",\"action\":{}},"
        "{\"id\":\"cc\",\"component\":\"Text\",\"action\":null},"
        "{\"id\":\"dd\",\"component\":\"Slider\"},"
        "{\"id\":\"ee\",\"component\":\"List\"},"
        "{\"id\":\"ff\",\"component\":\"Text\"},"
        "{\"id\":\"gg\",\"component\":\"List\",\"juiSelection\":{\"@path\":\"/chosen\"}},"
        "{\"id\":\"hh\",\"component\":\"HeatMap\"},"
        "{\"id\":\"ii\",\"component\":\"Kpi\"},"
        "{\"id\":\"jj\",\"component\":\"Dock\"}]}}\n"
        "{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[{\"id\":\"ff\",\"component\":\"Text\",\"action\":{}}]}}\n";
    static const char wanted[] = "0101011101";
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", input).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, list->row_count, 10);
    for (uint32_t place = 0; place < 10; place++) {
        bool pressed = list->rows[list->order[place]].pressed;
        CHECK_EQ_U64(test, pressed ? 1 : 0, wanted[place] == '1' ? 1 : 0);
    }
}

static void components_of_a_new_surface_count(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    static const char input[] = "{\"createSurface\":{\"surfaceId\":\"door\",\"components\":[{\"id\":\"plus\",\"component\":\"Button\"}]}}\n";
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", input).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, list->row_count, 1);
    CHECK(test, list->rows[0].pressed);
}

static void other_messages_are_passed_over(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    static const char input[] = "{}\n\n{\"action\":{\"name\":\"x\"}}\n{\"updateComponents\":{}}";
    measureparts_answer answer = measureparts_kit_screens(list, "apps/one", input);
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, answer.line, 0);
    CHECK_EQ_U64(test, list->row_count, 0);
    CHECK_EQ_STR(test, measureparts_kit_written(list), "names 1\n");
}

static void a_line_of_another_shape_is_refused(ctest_t *test) {
    static const char *const bad[] = {
        "{}\n[]\n",
        "{}\n7\n",
        "{}\n{\"updateComponents\":3}\n",
        "{}\n{\"updateComponents\":{\"components\":{}}}\n",
        "{}\n{\"updateComponents\":{\"components\":[]}}\n",
        "{}\n{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[{\"component\":\"Text\"}]}}\n",
        "{}\n{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[{\"id\":7,\"component\":\"Text\"}]}}\n",
        "{}\n{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[{\"id\":\"plus\"}]}}\n",
        "{}\n{\"updateComponents\":{\"surfaceId\":\"door\",\"components\":[3]}}\n",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        measureparts_list *list = measureparts_kit_list(0);
        measureparts_answer answer = measureparts_kit_screens(list, "apps/one", bad[index]);
        CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_SHAPE);
        CHECK_EQ_U64(test, answer.line, 2);
    }
}

static void a_broken_line_is_refused(ctest_t *test) {
    static const char *const bad[] = {
        "{}\n{\n",
        "{}\n{\"a\":1,\"a\":2}\n",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        measureparts_list *list = measureparts_kit_list(0);
        measureparts_answer answer = measureparts_kit_screens(list, "apps/one", bad[index]);
        CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_JSON);
        CHECK_EQ_U64(test, answer.line, 2);
    }
}

static const char *make_long_line(size_t total) {
    size_t fill = total - 8;
    memcpy(longest_bytes, "{\"x\":\"", 6);
    memset(longest_bytes + 6, 'b', fill);
    memcpy(longest_bytes + 6 + fill, "\"}", 3);
    return longest_bytes;
}

static void the_longest_line_fits(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer = measureparts_kit_screens(list, "apps/one", make_long_line(MEASUREPARTS_LINE_MOST));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
    answer = measureparts_kit_screens(list, "apps/one", make_long_line(MEASUREPARTS_LINE_MOST + 1));
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_LONG);
    CHECK_EQ_U64(test, answer.line, 1);
}

CTEST_SUITE("measureparts_screens",
            {"the_example_gives_its_list", the_example_gives_its_list},
            {"another_order_gives_the_same_list", another_order_gives_the_same_list},
            {"two_screens_in_another_order_give_the_same_list", two_screens_in_another_order_give_the_same_list},
            {"the_same_lines_twice_count_once", the_same_lines_twice_count_once},
            {"no_label_is_in_the_output", no_label_is_in_the_output},
            {"a_press_is_known_from_action_or_type", a_press_is_known_from_action_or_type},
            {"components_of_a_new_surface_count", components_of_a_new_surface_count},
            {"other_messages_are_passed_over", other_messages_are_passed_over},
            {"a_line_of_another_shape_is_refused", a_line_of_another_shape_is_refused},
            {"a_broken_line_is_refused", a_broken_line_is_refused},
            {"the_longest_line_fits", the_longest_line_fits})
