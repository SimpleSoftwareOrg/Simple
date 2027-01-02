#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pressfields/pressfields.h"

static const char schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\"},\"amount\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1000},"
    "\"guests\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":500},\"paid\":{\"type\":\"string\",\"enum\":[\"cash\",\"bank\"]},"
    "\"note\":{\"type\":\"string\",\"minLength\":3,\"maxLength\":10},\"sure\":{\"type\":\"boolean\"},\"share\":{\"type\":\"number\"},"
    "\"confirm\":{\"type\":\"boolean\"},\"start\":{\"type\":\"string\"},\"month\":{\"type\":\"string\"},\"list\":{\"type\":\"array\"}},"
    "\"required\":[\"date\",\"amount\"],\"additionalProperties\":false}";

static const pressfields_hint hints[] = {{.argument = "date", .kind = PRESSFIELDS_DAY},
                                         {.argument = "amount", .kind = PRESSFIELDS_MONEY},
                                         {.argument = "confirm", .filled = PRESSFIELDS_SERVER},
                                         {.argument = "start", .kind = PRESSFIELDS_CLOCK},
                                         {.argument = "month", .kind = PRESSFIELDS_MONTH}};

static const pressfields_action action = {.schema = schema, .hints = hints, .hint_count = sizeof hints / sizeof hints[0]};

static unsigned char arena_bytes[PRESSFIELDS_ARENA_BYTES];
static char argument_bytes[1024];
static pressfields fields;
static pressfields_faults faults;

static bool described(const pressfields_action *wanted, core_arena_t *arena) {
    return core_arena_init(arena, arena_bytes, sizeof arena_bytes) && pressfields_describe(&fields, wanted, arena);
}

static pressfields_rc read_text(const pressfields_action *wanted, const char *sent, const char *thing, core_buf_t *arguments) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    core_buf_start(arguments, argument_bytes, sizeof argument_bytes);
    if (!described(wanted, &arena) || json_parse(&arena, core_str_from_cstr(sent), NULL, (json_output_t){&root, NULL}) != JSON_OK) return PRESSFIELDS_STRANGE;
    const pressfields_given given = {.fields = root, .thing = core_str_from_cstr(thing), .seen = core_str_from_cstr("4")};
    return pressfields_read(&fields, &given, arguments, &faults);
}

static void reads(ctest_t *test, const char *sent, const char *wanted) {
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&action, sent, "", &arguments), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&arguments), wanted);
}

static void faults_at(ctest_t *test, const char *sent, const char *name, const char *said) {
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&action, sent, "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, faults.count, 1);
    CHECK(test, core_str_eq(faults.rows[0].name, core_str_from_cstr(name)));
    CHECK_EQ_STR(test, faults.rows[0].said.text, said);
}

static void describes_the_limits_of_an_amount(ctest_t *test) {
    core_arena_t arena;
    CHECK(test, described(&action, &arena));
    CHECK_EQ_U64(test, fields.count, 11);
    CHECK_EQ_STR(test, pressfields_kind_word(PRESSFIELDS_MONEY), "money");
    const pressfields_field *amount = pressfields_named(&fields, core_str_from_cstr("amount"));
    CHECK(test, amount != NULL && amount->required && amount->kind == PRESSFIELDS_MONEY && amount->low == 0 && amount->high == 100000);
}

static void describes_choices_and_lengths(ctest_t *test) {
    core_arena_t arena;
    CHECK(test, described(&action, &arena));
    const pressfields_field *paid = pressfields_named(&fields, core_str_from_cstr("paid"));
    CHECK(test, paid != NULL && !paid->required && paid->kind == PRESSFIELDS_CHOICE && json_len(paid->choices) == 2);
    const pressfields_field *note = pressfields_named(&fields, core_str_from_cstr("note"));
    CHECK(test, note != NULL && note->byte_least == 3 && note->byte_limit == 10);
}

static void a_list_cannot_be_given_by_a_page(ctest_t *test) {
    core_arena_t arena;
    CHECK(test, described(&action, &arena));
    const pressfields_field *list = pressfields_named(&fields, core_str_from_cstr("list"));
    CHECK(test, list != NULL && list->kind == PRESSFIELDS_NOT_HERE);
}

static void a_wrong_description_is_refused(ctest_t *test) {
    static const pressfields_hint unknown[] = {{.argument = "nobody"}};
    static const pressfields_hint another_kind[] = {{.argument = "date", .kind = PRESSFIELDS_MONEY}};
    static const char needs_list[] = "{\"type\":\"object\",\"properties\":{\"all\":{\"type\":\"array\"}},\"required\":[\"all\"]}";
    core_arena_t arena;
    CHECK(test, !described(&(pressfields_action){.schema = schema, .hints = unknown, .hint_count = 1}, &arena));
    CHECK(test, !described(&(pressfields_action){.schema = schema, .hints = another_kind, .hint_count = 1}, &arena));
    CHECK(test, !described(&(pressfields_action){.schema = needs_list}, &arena));
    CHECK(test, !described(&(pressfields_action){.schema = "[]"}, &arena));
    CHECK(test, !described(&(pressfields_action){.schema = NULL}, &arena));
}

static void typed_text_and_bound_values_are_read(ctest_t *test) {
    reads(test, "{\"date\":\"2030-03-09\",\"amount\":\"12,50\"}", "{\"date\":\"2030-03-09\",\"amount\":12.50}");
    reads(test, "{\"amount\":1250,\"date\":\"2030-03-09\",\"paid\":[\"bank\"],\"sure\":true,\"guests\":7}",
          "{\"date\":\"2030-03-09\",\"amount\":12.50,\"guests\":7,\"paid\":\"bank\",\"sure\":true}");
    reads(test, "{\"date\":\"2030-03-09\",\"amount\":0,\"note\":\" a \\\"b\\\" \",\"paid\":[],\"guests\":null,\"start\":\"7:05\",\"month\":\"2030-03\"}",
          "{\"date\":\"2030-03-09\",\"amount\":0.00,\"note\":\"a \\\"b\\\"\",\"start\":\"07:05\",\"month\":\"2030-03\"}");
}

static void a_fault_stands_at_its_field(ctest_t *test) {
    faults_at(test, "{\"date\":\"2030-03-09\"}", "amount", "Please fill this in.");
    faults_at(test, "{\"amount\":100,\"date\":\"\"}", "date", "Please fill this in.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"guests\":\"501\"}", "guests", "Between 1 and 500.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"paid\":\"gold\"}", "paid", "Please choose again.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"note\":\"ab\"}", "note", "Too short.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"guests\":{\"a\":1}}", "guests", "This cannot stand here.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"guests\":true}", "guests", "This cannot stand here.");
    faults_at(test, "{\"date\":\"2030-03-09\",\"amount\":100,\"month\":\"2030-13\"}", "month", "Write a month as 2026-12.");
}

static void an_amount_outside_its_limits_is_a_fault(ctest_t *test) {
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":100001}", "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":-1}", "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"x\",\"amount\":\"y\"}", "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, faults.count, 2);
}

static void strange_fields_are_refused_whole(ctest_t *test) {
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":1,\"owner\":true}", "", &arguments), PRESSFIELDS_STRANGE);
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":1,\"confirm\":true}", "", &arguments), PRESSFIELDS_STRANGE);
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":1,\"list\":[]}", "", &arguments), PRESSFIELDS_STRANGE);
    CHECK_EQ_U64(test, read_text(&action, "[1]", "", &arguments), PRESSFIELDS_STRANGE);
    CHECK_EQ_U64(test, core_buf_len(&arguments), 0);
}

static void a_tapped_row_gives_its_thing_and_what_was_seen(ctest_t *test) {
    static const char row_schema[] = "{\"type\":\"object\",\"properties\":{\"article\":{\"type\":\"integer\"},\"version\":{\"type\":\"integer\"}},"
                                     "\"required\":[\"article\"]}";
    static const pressfields_hint row_hints[] = {{.argument = "article", .filled = PRESSFIELDS_THING}, {.argument = "version", .filled = PRESSFIELDS_SEEN}};
    static const pressfields_action row_action = {.schema = row_schema, .hints = row_hints, .hint_count = 2};
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&row_action, "{}", "12", &arguments), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&arguments), "{\"article\":12,\"version\":4}");
    CHECK_EQ_U64(test, read_text(&row_action, "{}", "x", &arguments), PRESSFIELDS_FAULTS);
}

static void top_level_keeps_number_for_words_and_refuses_singleton_list(ctest_t *test) {
    core_buf_t arguments;
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":100,\"note\":123}", "", &arguments), PRESSFIELDS_READ);
    CHECK_EQ_STR(test, core_buf_cstr(&arguments), "{\"date\":\"2030-03-09\",\"amount\":1.00,\"note\":\"123\"}");
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":100,\"note\":[\"abc\"]}", "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&arguments), 0);
    CHECK_EQ_U64(test, read_text(&action, "{\"date\":\"2030-03-09\",\"amount\":[100]}", "", &arguments), PRESSFIELDS_FAULTS);
    CHECK_EQ_U64(test, core_buf_len(&arguments), 0);
}

CTEST_SUITE("pressfields",
            {"describes_the_limits_of_an_amount", describes_the_limits_of_an_amount},
            {"describes_choices_and_lengths", describes_choices_and_lengths},
            {"a_list_cannot_be_given_by_a_page", a_list_cannot_be_given_by_a_page},
            {"a_wrong_description_is_refused", a_wrong_description_is_refused},
            {"typed_text_and_bound_values_are_read", typed_text_and_bound_values_are_read},
            {"a_fault_stands_at_its_field", a_fault_stands_at_its_field},
            {"an_amount_outside_its_limits_is_a_fault", an_amount_outside_its_limits_is_a_fault},
            {"strange_fields_are_refused_whole", strange_fields_are_refused_whole},
            {"a_tapped_row_gives_its_thing_and_what_was_seen", a_tapped_row_gives_its_thing_and_what_was_seen},
            {"top_level_keeps_number_for_words_and_refuses_singleton_list", top_level_keeps_number_for_words_and_refuses_singleton_list})
