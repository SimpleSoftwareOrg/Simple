#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

enum { DATA_ROOM = 16384, DATA_ROWS = 12 };

static const char data_rows[] =
    "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}}";

static const char data_button[] =
    "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"word\",\"action\":"
    "{\"event\":{\"name\":\"go\",\"context\":{\"box\":{\"@path\":\"/box\"}}}}},"
    "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Go\"}";

static char data_bytes[DATA_ROOM];
static core_buf_t data_out;

static void data_begin(const char *parts, const char *data) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    (void)core_buf_init(&data_out, data_bytes, sizeof data_bytes);
    core_buf_put_str(&data_out, pagediff_kit_page(1, parts, data));
}

static void data_line(const char *path, const char *value) {
    core_buf_put_str(&data_out, core_str_from_cstr("{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\""));
    core_buf_put_str(&data_out, core_str_from_cstr(path));
    core_buf_put_str(&data_out, core_str_from_cstr("\",\"value\":"));
    core_buf_put_str(&data_out, core_str_from_cstr(value));
    core_buf_put_str(&data_out, core_str_from_cstr("}}\n"));
}

static const char *data_said(const char *parts, const char *data) {
    return pagediff_kit_said(pagediff_kit_page(0, parts, data), core_buf_str(&data_out));
}

static const char *data_changed(const char *parts, const char *with, const char *data) {
    data_begin(with, data);
    return data_said(parts, data);
}

static void t_a_null_takes_a_member_away(ctest_t *test) {
    data_begin(data_button, "{\"box\":{\"a\":1,\"b\":2,\"c\":3}}");
    data_line("/box/b", "null");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":{\"a\":1,\"c\":3}}"), "");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":{\"a\":1,\"b\":2,\"c\":3}}"), "action root.action");
    data_begin(data_rows, "{\"lines\":{\"a\":{\"name\":\"Tea\"},\"b\":{\"name\":\"Pie\"}}}");
    data_line("/lines/a", "null");
    CHECK_EQ_STR(test, data_said(data_rows, "{\"lines\":[{\"name\":\"Pie\"}]}"), "");
}

static void t_a_null_where_nothing_is_changes_nothing(ctest_t *test) {
    static const char two_rows[] = "{\"lines\":[{\"name\":\"Tea\"},{\"name\":\"Pie\"}]}";
    data_begin(data_rows, two_rows);
    data_line("/lines/2", "null");
    data_line("/lines/2/name", "null");
    CHECK_EQ_STR(test, data_said(data_rows, two_rows), "");
    data_begin(data_button, "{}");
    data_line("/box/a", "null");
    data_line("/box/0/a", "null");
    CHECK_EQ_STR(test, data_said(data_button, "{}"), "");
    data_begin(data_button, "{\"box\":{\"a\":1}}");
    data_line("/box/b", "null");
    data_line("/box/a/b", "null");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":{\"a\":1}}"), "");
}

static void t_a_null_in_a_list_keeps_the_place(ctest_t *test) {
    data_begin(data_rows, "{\"lines\":[{\"name\":\"Tea\"},{\"name\":\"Pie\"}]}");
    data_line("/lines/0", "null");
    CHECK_EQ_STR(test, data_said(data_rows, "{\"lines\":[null,{\"name\":\"Pie\"}]}"), "");
    CHECK_EQ_STR(test, data_said(data_rows, "{\"lines\":[{\"name\":\"Pie\"}]}"), "words root.children; words row.text");
    CHECK_EQ_STR(test, data_said(data_rows, "{\"lines\":[null,{\"name\":\"Cake\"}]}"), "words row.text");
}

static void t_rows_that_come_one_by_one_are_one_list(ctest_t *test) {
    static char whole_bytes[DATA_ROOM];
    core_buf_t whole;
    (void)core_buf_init(&whole, whole_bytes, sizeof whole_bytes);
    core_buf_put_str(&whole, core_str_from_cstr("{\"lines\":["));
    data_begin(data_rows, "{}");
    for (uint32_t index = 0; index < DATA_ROWS; index++) {
        char path_bytes[32];
        char row_bytes[32];
        core_buf_t path;
        core_buf_t row;
        (void)core_buf_init(&path, path_bytes, sizeof path_bytes);
        core_buf_put_str(&path, core_str_from_cstr("/lines/"));
        core_buf_put_u64(&path, index);
        (void)core_buf_init(&row, row_bytes, sizeof row_bytes);
        core_buf_put_str(&row, core_str_from_cstr("{\"name\":"));
        core_buf_put_u64(&row, index);
        core_buf_put_char(&row, '}');
        data_line(core_buf_cstr(&path), core_buf_cstr(&row));
        if (index > 0) core_buf_put_char(&whole, ',');
        core_buf_put_str(&whole, core_buf_str(&row));
    }
    core_buf_put_str(&whole, core_str_from_cstr("]}"));
    CHECK_EQ_STR(test, data_said(data_rows, core_buf_cstr(&whole)), "");
}

static void t_a_number_makes_a_list_only_where_nothing_was(ctest_t *test) {
    data_begin(data_button, "{}");
    data_line("/box/0/0", "1");
    data_line("/box/0/1", "2");
    data_line("/box/1/a", "3");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":[[1,2],{\"a\":3}]}"), "");
    data_begin(data_button, "{\"box\":{}}");
    data_line("/box/0", "1");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":{\"0\":1}}"), "");
    data_begin(data_button, "null");
    data_line("/0/a", "1");
    data_line("/box", "1");
    CHECK_EQ_STR(test, data_said(data_button, "{\"box\":1}"), "");
    data_begin(data_button, "{}");
    data_line("/box/1", "1");
    CHECK_EQ_STR(test, data_said(data_button, "{}"), "finished not a page 4");
}

static void t_a_list_without_rows_hides_nothing(ctest_t *test) {
    static const char pay[] =
        "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"MenuItem\",\"label\":\"Pay\",\"action\":{\"event\":{\"name\":\"order.pay\"}}}";
    static const char drop[] =
        "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"MenuItem\",\"label\":\"Drop\",\"action\":{\"event\":{\"name\":\"order.drop\"}}}";
    CHECK_EQ_STR(test, data_changed(pay, drop, "{\"lines\":[]}"), "action row.action; words row.label");
    CHECK_EQ_STR(test, data_changed(pay, drop, "{}"), "action row.action; words row.label");
    CHECK_EQ_STR(test, data_changed(pay, pay, "{\"lines\":[]}"), "");
    data_begin(drop, "{\"lines\":[]}");
    pagediff_kit_loose("root");
    CHECK_EQ_STR(test, data_said(pay, "{\"lines\":[1]}"), "action row.action; words row.label");
}

static void t_without_a_row_a_place_in_the_row_has_no_value(ctest_t *test) {
    static const char empty[] =
        "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Text\",\"text\":\"\"}";
    static const char plain[] =
        "{\"id\":\"root\",\"component\":\"List\",\"children\":[\"row\"]},"
        "{\"id\":\"row\",\"component\":\"Text\",\"text\":{\"@path\":\"name\"}}";
    static const char written[] =
        "{\"id\":\"root\",\"component\":\"List\",\"children\":{\"path\":\"/lines\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Text\",\"text\":\"Tea\"}";
    CHECK_EQ_STR(test, data_changed(data_rows, empty, "{\"name\":\"Tea\",\"lines\":[]}"), "");
    CHECK_EQ_STR(test, data_changed(empty, data_rows, "{\"name\":\"Tea\",\"lines\":[]}"), "");
    CHECK_EQ_STR(test, data_changed(plain, written, "{\"name\":\"Tea\",\"lines\":[]}"), "words root.children");
    CHECK_EQ_STR(test, data_changed(written, plain, "{\"name\":\"Tea\",\"lines\":[]}"), "words root.children");
    data_begin(data_rows, "{\"lines\":[]}");
    CHECK_EQ_STR(test, data_said(data_rows, "{\"lines\":[{\"name\":\"Tea\"}]}"), "words root.children");
}

static void t_a_binding_is_the_value_it_has_now(ctest_t *test) {
    static const char other[] =
        "{\"id\":\"root\",\"component\":\"Button\",\"child\":\"word\",\"action\":"
        "{\"event\":{\"name\":\"go\",\"context\":{\"box\":{\"@path\":\"/other\"}}}}},"
        "{\"id\":\"word\",\"component\":\"Text\",\"text\":\"Go\"}";
    CHECK_EQ_STR(test, data_changed(data_button, other, "{}"), "");
    CHECK_EQ_STR(test, data_changed(data_button, other, "{\"box\":1,\"other\":1}"), "");
    CHECK_EQ_STR(test, data_changed(data_button, other, "{\"box\":1,\"other\":2}"), "action root.action");
}

CTEST_SUITE("pagediff_data",
            {"a_null_takes_a_member_away", t_a_null_takes_a_member_away},
            {"a_null_where_nothing_is_changes_nothing", t_a_null_where_nothing_is_changes_nothing},
            {"a_null_in_a_list_keeps_the_place", t_a_null_in_a_list_keeps_the_place},
            {"rows_that_come_one_by_one_are_one_list", t_rows_that_come_one_by_one_are_one_list},
            {"a_number_makes_a_list_only_where_nothing_was", t_a_number_makes_a_list_only_where_nothing_was},
            {"a_list_without_rows_hides_nothing", t_a_list_without_rows_hides_nothing},
            {"without_a_row_a_place_in_the_row_has_no_value", t_without_a_row_a_place_in_the_row_has_no_value},
            {"a_binding_is_the_value_it_has_now", t_a_binding_is_the_value_it_has_now})
