#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pressfields/pressfields.h"

enum { TEST_ARENA_BYTES = 262144, TEST_OUT_BYTES = 32768, TEST_BIG_BYTES = 32768 };

static const char rows_schema[] =
    "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\","
    "\"properties\":{\"id\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":64},"
    "\"note\":{\"type\":\"string\",\"maxLength\":20},"
    "\"amount\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"cash\",\"card\"]},"
    "\"paid\":{\"type\":\"boolean\"},"
    "\"count\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":99}},"
    "\"required\":[\"id\",\"amount\"],\"additionalProperties\":false}}},\"required\":[\"rows\"]}";

static const pressfields_hint rows_hints[] = {
    {.argument = "rows", .kind = PRESSFIELDS_ROWS},
    {.argument = "rows", .cell = "amount", .kind = PRESSFIELDS_MONEY},
};
static const pressfields_action rows_action = {.schema = rows_schema, .hints = rows_hints, .hint_count = 2};

static const char full_schema[] =
    "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\","
    "\"properties\":{\"id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1000},"
    "\"c0\":{\"type\":\"boolean\"},\"c1\":{\"type\":\"boolean\"},\"c2\":{\"type\":\"boolean\"},\"c3\":{\"type\":\"boolean\"},"
    "\"c4\":{\"type\":\"boolean\"},\"c5\":{\"type\":\"boolean\"},\"c6\":{\"type\":\"boolean\"},\"c7\":{\"type\":\"boolean\"},"
    "\"c8\":{\"type\":\"boolean\"},\"c9\":{\"type\":\"boolean\"},\"c10\":{\"type\":\"boolean\"},\"c11\":{\"type\":\"boolean\"}},"
    "\"required\":[\"id\"]}}},\"required\":[\"rows\"]}";

static const pressfields_hint full_hints[] = {{.argument = "rows", .kind = PRESSFIELDS_ROWS}};
static const pressfields_action full_action = {.schema = full_schema, .hints = full_hints, .hint_count = 1};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char test_arena[TEST_ARENA_BYTES];
static char test_args[TEST_OUT_BYTES];
static char test_sent[TEST_BIG_BYTES];
static pressfields test_fields;
static pressfields_faults test_faults;

static bool rows_desc(const pressfields_action *action, core_arena_t *arena) {
    return core_arena_init(arena, test_arena, sizeof test_arena) && pressfields_describe(&test_fields, action, arena);
}

static pressfields_rc rows_run(const pressfields_action *action, const char *sent, const char *baseline, core_buf_t *out) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *base = NULL;
    core_buf_start(out, test_args, sizeof test_args);
    if (!rows_desc(action, &arena)) return PRESSFIELDS_STRANGE;
    if (json_parse(&arena, core_str_from_cstr(sent), NULL, (json_output_t){&root, NULL}) != JSON_OK) return PRESSFIELDS_STRANGE;
    if (baseline != NULL && json_parse(&arena, core_str_from_cstr(baseline), NULL, (json_output_t){&base, NULL}) != JSON_OK) {
        return PRESSFIELDS_STRANGE;
    }
    return pressfields_read(&test_fields, &(pressfields_given){.fields = root, .sent = base}, out, &test_faults);
}

static void t_describe_checks_row_and_cell_limits(ctest_t *test) {
    static const char over_rows[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":65,\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"}}}}}}";
    static const char zero_rows[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":0,\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"}}}}}}";
    static const char no_id[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"items\":{\"type\":\"object\","
        "\"properties\":{\"note\":{\"type\":\"string\"}}}}}}";
    static const char thirteen[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"},\"c0\":{\"type\":\"boolean\"},\"c1\":{\"type\":\"boolean\"},\"c2\":{\"type\":\"boolean\"},"
        "\"c3\":{\"type\":\"boolean\"},\"c4\":{\"type\":\"boolean\"},\"c5\":{\"type\":\"boolean\"},\"c6\":{\"type\":\"boolean\"},"
        "\"c7\":{\"type\":\"boolean\"},\"c8\":{\"type\":\"boolean\"},\"c9\":{\"type\":\"boolean\"},\"c10\":{\"type\":\"boolean\"},"
        "\"c11\":{\"type\":\"boolean\"},\"c12\":{\"type\":\"boolean\"}}}}}}";
    static const char nested[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"},\"sub\":{\"type\":\"array\",\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"}}}}}}}}}";
    static const pressfields_hint nested_hints[] = {
        {.argument = "rows", .kind = PRESSFIELDS_ROWS},
        {.argument = "rows", .cell = "sub", .kind = PRESSFIELDS_ROWS},
    };
    static const pressfields_hint bad_cell_hints[] = {
        {.argument = "rows", .kind = PRESSFIELDS_ROWS},
        {.argument = "rows", .cell = "missing", .kind = PRESSFIELDS_MONEY},
    };
    static const pressfields_hint server_cell_hints[] = {
        {.argument = "rows", .kind = PRESSFIELDS_ROWS},
        {.argument = "rows", .cell = "note", .filled = PRESSFIELDS_SERVER},
    };
    core_arena_t arena;
    CHECK(test, rows_desc(&rows_action, &arena));
    CHECK_EQ_STR(test, pressfields_kind_word(PRESSFIELDS_ROWS), "rows");
    CHECK(test, !rows_desc(&(pressfields_action){.schema = over_rows, .hints = full_hints, .hint_count = 1}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = zero_rows, .hints = full_hints, .hint_count = 1}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = no_id, .hints = full_hints, .hint_count = 1}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = thirteen, .hints = full_hints, .hint_count = 1}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = nested, .hints = nested_hints, .hint_count = 2}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = rows_schema, .hints = bad_cell_hints, .hint_count = 2}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = rows_schema, .hints = server_cell_hints, .hint_count = 2}, &arena));
    CHECK(test, !rows_desc(&(pressfields_action){.schema = rows_schema, .hints = NULL, .hint_count = 0}, &arena));
}

static void t_changed_cells_are_kept_and_sent_values_are_not_given(ctest_t *test) {
    static const char base[] =
        "{\"rows\":[{\"id\":\"a1\",\"note\":\"old\",\"amount\":500,\"kind\":\"cash\",\"paid\":false,\"count\":2},"
        "{\"id\":\"a2\",\"note\":\"keep\",\"amount\":900,\"kind\":\"card\",\"paid\":true,\"count\":1}]}";
    static const char sent[] =
        "{\"rows\":[{\"id\":\"a1\",\"note\":\"new\",\"amount\":\"5,00\",\"kind\":\"cash\",\"paid\":false,\"count\":2},"
        "{\"id\":\"a2\",\"note\":\"keep\",\"amount\":900,\"kind\":\"card\",\"paid\":true,\"count\":1}]}";
    static const char none_changed[] =
        "{\"rows\":[{\"id\":\"a1\",\"note\":\"old\",\"amount\":500,\"kind\":\"cash\",\"paid\":false,\"count\":2},"
        "{\"id\":\"a2\",\"note\":\"keep\",\"amount\":900,\"kind\":\"card\",\"paid\":true,\"count\":1}]}";
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&rows_action, sent, base, &out), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"rows\":[{\"id\":\"a1\",\"note\":\"new\"}]}");
    CHECK_EQ_U64(test, rows_run(&rows_action, none_changed, base, &out), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"rows\":[]}");
    CHECK_EQ_U64(test, rows_run(&rows_action, "{\"rows\":[{\"id\":\"a1\",\"note\":\"   \",\"amount\":500}]}", NULL, &out), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"rows\":[{\"id\":\"a1\",\"amount\":5.00}]}");
}

static void t_unknown_cell_is_strange_and_faults_name_row_and_cell(ctest_t *test) {
    static const char strange[] = "{\"rows\":[{\"id\":\"a1\",\"amount\":100,\"extra\":true}]}";
    static const char bad[] =
        "{\"rows\":[{\"id\":\"a1\",\"amount\":100001,\"count\":100},"
        "{\"id\":\"a1\",\"amount\":100},"
        "{\"id\":\"a3\",\"kind\":\"gold\",\"amount\":\"\"},"
        "123]}";
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&rows_action, strange, NULL, &out), PRESSFIELDS_STRANGE);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK_EQ_U64(test, rows_run(&rows_action, bad, NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, test_faults.count, 6);
    CHECK(test, test_faults.rows[0].has_row && test_faults.rows[0].row == 0 && core_str_eq(test_faults.rows[0].cell, core_str_from_cstr("amount")));
    CHECK(test, test_faults.rows[1].has_row && test_faults.rows[1].row == 0 && core_str_eq(test_faults.rows[1].cell, core_str_from_cstr("count")));
    CHECK(test, test_faults.rows[2].has_row && test_faults.rows[2].row == 1 && core_str_eq(test_faults.rows[2].cell, core_str_from_cstr("id")));
    CHECK(test, test_faults.rows[3].has_row && test_faults.rows[3].row == 2 && core_str_eq(test_faults.rows[3].cell, core_str_from_cstr("amount")));
    CHECK(test, test_faults.rows[4].has_row && test_faults.rows[4].row == 2 && core_str_eq(test_faults.rows[4].cell, core_str_from_cstr("kind")));
    CHECK(test, test_faults.rows[5].has_row && test_faults.rows[5].row == 3 && test_faults.rows[5].cell.len == 0);
}

static void build_grid(core_buf_t *out, uint32_t row_count, bool val) {
    core_buf_start(out, test_sent, sizeof test_sent);
    core_buf_put_str(out, core_str_from_cstr("{\"rows\":["));
    for (uint32_t row = 0; row < row_count; row++) {
        if (row > 0) core_buf_put_char(out, ',');
        core_buf_put_str(out, core_str_from_cstr("{\"id\":"));
        core_buf_put_u64(out, row + 1);
        for (uint32_t cell = 0; cell < PRESSFIELDS_CELLS_MAX; cell++) {
            core_buf_put_str(out, core_str_from_cstr(",\"c"));
            core_buf_put_u64(out, cell);
            core_buf_put_str(out, core_str_from_cstr(val ? "\":true" : "\":false"));
        }
        core_buf_put_char(out, '}');
    }
    core_buf_put_str(out, core_str_from_cstr("]}"));
}

static void t_sixty_four_rows_by_twelve_cells_and_sixty_five_refused(ctest_t *test) {
    core_buf_t grid;
    core_buf_t out;
    build_grid(&grid, PRESSFIELDS_ROWS_MAX, true);
    CHECK(test, !core_buf_overflow(&grid));
    CHECK(test, core_buf_len(&grid) <= PRESSFIELDS_PAYLOAD_MAX);
    CHECK_EQ_U64(test, rows_run(&full_action, core_buf_cstr(&grid), NULL, &out), PRESSFIELDS_READ);
    CHECK_EQ_U64(test, core_buf_len(&out), core_buf_len(&grid));
    build_grid(&grid, PRESSFIELDS_ROWS_MAX + 1, false);
    CHECK_EQ_U64(test, rows_run(&full_action, core_buf_cstr(&grid), NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, test_faults.count, 1);
    CHECK(test, !test_faults.rows[0].has_row);
    CHECK_EQ_STR(test, test_faults.rows[0].said.text, "Too many rows.");
    CHECK_EQ_U64(test, rows_run(&rows_action, "{\"rows\":\"bad\"}", NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, rows_run(&rows_action, "{\"rows\":[]}", NULL, &out), PRESSFIELDS_FAULTS);
}

static void t_row_id_mapping_display_cells_and_blank_rows(ctest_t *test) {
    static const char map_schema[] =
        "{\"type\":\"object\",\"properties\":{\"month\":{\"type\":\"string\"},"
        "\"answers\":{\"type\":\"array\",\"minItems\":1,\"maxItems\":8,\"items\":{\"type\":\"object\","
        "\"properties\":{\"place\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":8},"
        "\"number\":{\"type\":\"number\",\"minimum\":0},\"amount\":{\"type\":\"number\"}},"
        "\"required\":[\"place\"],\"additionalProperties\":false}}},\"required\":[\"month\"]}";
    static const pressfields_hint map_hints[] = {
        {.argument = "month", .kind = PRESSFIELDS_MONTH},
        {.argument = "answers", .kind = PRESSFIELDS_ROWS},
        {.argument = "answers", .cell = "place", .flags = PRESSFIELDS_HINT_ROW_ID},
        {.argument = "answers", .cell = "amount", .kind = PRESSFIELDS_MONEY},
        {.argument = "answers", .cell = "label", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
        {.argument = "answers", .cell = "unit", .kind = PRESSFIELDS_NOT_HERE, .flags = PRESSFIELDS_HINT_DISPLAY},
    };
    static const pressfields_action map_action = {.schema = map_schema, .hints = map_hints, .hint_count = 6};
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&map_action,
                                "{\"month\":\"2027-06-01\",\"answers\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"number\":[\"2\"],\"amount\":null},"
                                "{\"id\":2,\"label\":\"Door\",\"unit\":\"people\",\"number\":[],\"amount\":null}]}",
                                NULL, &out),
                 PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"month\":\"2027-06\",\"answers\":[{\"place\":1,\"number\":2.00}]}");
    CHECK_EQ_U64(test, rows_run(&map_action,
                                "{\"month\":\"2027-06-01\",\"answers\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"number\":[\"\"],\"amount\":null}]}",
                                NULL, &out),
                 PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, rows_run(&map_action,
                                "{\"month\":\"2027-06-01\",\"answers\":[{\"id\":1,\"extra\":true,\"number\":[\"2\"]}]}",
                                NULL, &out),
                 PRESSFIELDS_STRANGE);
}

static void rows_fill_repeated(core_buf_t *out, const char *head, const char *piece, uint32_t count) {
    core_buf_start(out, test_sent, sizeof test_sent);
    core_buf_put_str(out, core_str_from_cstr(head));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(out, core_str_from_cstr(piece));
}

static void t_oversized_values_have_words_and_name_row_place(ctest_t *test) {
    static const char long_schema[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"},\"note\":{\"type\":\"string\",\"maxLength\":600}},\"required\":[\"id\"]}}},\"required\":[\"rows\"]}";
    static const pressfields_action long_action = {.schema = long_schema, .hints = full_hints, .hint_count = 1};
    core_buf_t input;
    core_buf_t out;
    rows_fill_repeated(&input, "{\"rows\":[{\"id\":\"", "\\\"", 64);
    core_buf_put_str(&input, core_str_from_cstr("\",\"note\":\"hi\"}]}"));
    CHECK_EQ_U64(test, core_buf_len(&input), 160);
    CHECK_EQ_U64(test, rows_run(&rows_action, core_buf_cstr(&input), NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK(test, test_faults.count == 1 && test_faults.rows[0].said.text[0] != '\0');
    CHECK(test, strstr(test_faults.rows[0].said.text, "row 1") != NULL);
    rows_fill_repeated(&input, "{\"rows\":[{\"id\":\"a1\"},{\"id\":\"a2\"},{\"id\":\"", "a", 70);
    core_buf_put_str(&input, core_str_from_cstr("\",\"note\":\"hi\"}]}"));
    CHECK_EQ_U64(test, rows_run(&long_action, core_buf_cstr(&input), NULL, &out), PRESSFIELDS_FAULTS);
    CHECK(test, test_faults.count == 1 && strstr(test_faults.rows[0].said.text, "row 3") != NULL);
    rows_fill_repeated(&input, "{\"rows\":[{\"id\":\"a1\",\"note\":\"", "\\\"", 600);
    core_buf_put_str(&input, core_str_from_cstr("\"}]}"));
    CHECK_EQ_U64(test, rows_run(&long_action, core_buf_cstr(&input), NULL, &out), PRESSFIELDS_FAULTS);
    CHECK(test, test_faults.count == 1 && test_faults.rows[0].said.text[0] != '\0');
    CHECK(test, strstr(test_faults.rows[0].said.text, "row 1") != NULL);
}

static void t_faults_and_overflow_leave_arguments_empty(ctest_t *test) {
    static const char two_schema[] =
        "{\"type\":\"object\",\"properties\":{\"head\":{\"type\":\"string\",\"maxLength\":5},"
        "\"rows\":{\"type\":\"array\",\"maxItems\":64,\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"},\"note\":{\"type\":\"string\",\"maxLength\":20}},\"required\":[\"id\"]}}},"
        "\"required\":[\"head\",\"rows\"]}";
    static const pressfields_action two_action = {.schema = two_schema, .hints = full_hints, .hint_count = 1};
    core_arena_t arena;
    const json_value_t *root = NULL;
    char small[20];
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&two_action, "{\"head\":\"toolong\",\"rows\":[{\"id\":\"a1\",\"note\":\"ok\"}]}", NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK_EQ_U64(test, rows_run(&rows_action, "{\"rows\":[{\"id\":\"a1\",\"amount\":100},{\"id\":\"a1\",\"amount\":100}]}", NULL, &out),
                 PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK(test, rows_desc(&rows_action, &arena));
    CHECK_EQ_U64(test, json_parse(&arena, core_str_from_cstr("{\"rows\":[{\"id\":\"a1\",\"amount\":100},{\"id\":\"a2\",\"amount\":-1}]}"), NULL,
                                  (json_output_t){&root, NULL}),
                 JSON_OK);
    core_buf_start(&out, small, sizeof small);
    CHECK_EQ_U64(test, pressfields_read(&test_fields, &(pressfields_given){.fields = root}, &out, &test_faults), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void t_unsent_row_id_with_baseline_is_fault(ctest_t *test) {
    static const char base[] = "{\"rows\":[{\"id\":\"a1\",\"note\":\"real\",\"amount\":500}]}";
    static const char sent[] = "{\"rows\":[{\"id\":\"a1\",\"note\":\"ok\",\"amount\":500},{\"id\":\"ghost\",\"note\":\"x\",\"amount\":100}]}";
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&rows_action, sent, base, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK_EQ_U64(test, test_faults.count, 1);
    CHECK(test, test_faults.rows[0].has_row && test_faults.rows[0].row == 1);
    CHECK_EQ_STR(test, test_faults.rows[0].said.text, "This row is not on the page any more.");
}

static void t_singleton_lists_and_numbers_for_words_are_refused(ctest_t *test) {
    static const char *const bad_inputs[] = {
        "{\"rows\":[{\"id\":\"a1\",\"note\":[\"hello\"],\"amount\":100}]}",
        "{\"rows\":[{\"id\":\"a1\",\"note\":[\"\"],\"amount\":100}]}",
        "{\"rows\":[{\"id\":[\"a1\"],\"note\":\"hi\",\"amount\":100}]}",
        "{\"rows\":[{\"id\":\"a1\",\"amount\":[500]}]}",
        "{\"rows\":[{\"id\":\"a1\",\"paid\":[true],\"amount\":100}]}",
        "{\"rows\":[{\"id\":\"a1\",\"count\":[7],\"amount\":100}]}",
        "{\"rows\":[{\"id\":\"a1\",\"note\":1e400,\"amount\":100}]}",
        "{\"rows\":[{\"id\":1e400,\"note\":\"x\",\"amount\":100}]}",
        "{\"rows\":[{\"id\":\"a1\",\"kind\":123,\"amount\":100}]}",
    };
    core_buf_t out;
    for (size_t index = 0; index < sizeof bad_inputs / sizeof bad_inputs[0]; index++) {
        CHECK_EQ_U64(test, rows_run(&rows_action, bad_inputs[index], NULL, &out), PRESSFIELDS_FAULTS);
        CHECK_EQ_U64(test, core_buf_len(&out), 0);
    }
    CHECK_EQ_U64(test, rows_run(&rows_action, "{\"rows\":[{\"id\":\"a1\",\"kind\":[\"cash\"],\"amount\":100}]}", NULL, &out), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{\"rows\":[{\"id\":\"a1\",\"amount\":1.00,\"kind\":\"cash\"}]}");
}

static void t_optional_rows_enforce_min_items_when_given(ctest_t *test) {
    static const char opt_schema[] =
        "{\"type\":\"object\",\"properties\":{\"rows\":{\"type\":\"array\",\"minItems\":2,\"maxItems\":4,\"items\":{\"type\":\"object\","
        "\"properties\":{\"id\":{\"type\":\"string\"},\"n\":{\"type\":\"integer\"}}}}}}";
    static const pressfields_action opt_action = {.schema = opt_schema, .hints = full_hints, .hint_count = 1};
    core_buf_t out;
    CHECK_EQ_U64(test, rows_run(&opt_action, "{}", NULL, &out), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "{}");
    CHECK_EQ_U64(test, rows_run(&opt_action, "{\"rows\":[]}", NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK_EQ_STR(test, test_faults.rows[0].said.text, "Too few rows.");
    CHECK_EQ_U64(test, rows_run(&opt_action, "{\"rows\":[{\"id\":\"a1\",\"n\":1}]}", NULL, &out), PRESSFIELDS_FAULTS);
    CHECK_EQ_STR(test, test_faults.rows[0].said.text, "Too few rows.");
    CHECK_EQ_U64(test, rows_run(&opt_action, "{\"rows\":[{\"id\":\"a1\",\"n\":1},{\"id\":\"a2\",\"n\":2}]}", NULL, &out), PRESSFIELDS_READ);
}

CTEST_SUITE("pressfields_rows",
            {"describe_checks_row_and_cell_limits", t_describe_checks_row_and_cell_limits},
            {"changed_cells_are_kept_and_sent_values_are_not_given", t_changed_cells_are_kept_and_sent_values_are_not_given},
            {"unknown_cell_is_strange_and_faults_name_row_and_cell", t_unknown_cell_is_strange_and_faults_name_row_and_cell},
            {"sixty_four_rows_by_twelve_cells_and_sixty_five_refused", t_sixty_four_rows_by_twelve_cells_and_sixty_five_refused},
            {"row_id_mapping_display_cells_and_blank_rows", t_row_id_mapping_display_cells_and_blank_rows},
            {"oversized_values_have_words_and_name_row_place", t_oversized_values_have_words_and_name_row_place},
            {"faults_and_overflow_leave_arguments_empty", t_faults_and_overflow_leave_arguments_empty},
            {"unsent_row_id_with_baseline_is_fault", t_unsent_row_id_with_baseline_is_fault},
            {"singleton_lists_and_numbers_for_words_are_refused", t_singleton_lists_and_numbers_for_words_are_refused},
            {"optional_rows_enforce_min_items_when_given", t_optional_rows_enforce_min_items_when_given})
