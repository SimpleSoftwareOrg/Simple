#include <string.h>

#include "ctest/ctest.h"
#include "tools/mockupplaces/tests/mockupplaces_kit.h"

enum { STOP_BYTES = 16384 };

static char stop_schema[STOP_BYTES];

static void stop_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static const char *stop_many(uint32_t places) {
    core_buf_t text;
    if (!core_buf_init(&text, stop_schema, sizeof stop_schema)) return "";
    stop_put(&text, "{\"type\":\"object\",\"properties\":{");
    for (uint32_t index = 0; index < places; index++) {
        stop_put(&text, index == 0 ? "\"p" : ",\"p");
        core_buf_put_u64(&text, index);
        stop_put(&text, "\":{\"type\":\"string\"}");
    }
    stop_put(&text, "}}");
    return core_buf_cstr(&text);
}

static const char *stop_long(uint32_t signs) {
    core_buf_t text;
    if (!core_buf_init(&text, stop_schema, sizeof stop_schema)) return "";
    stop_put(&text, "{\"type\":\"object\",\"properties\":{\"");
    for (uint32_t index = 0; index < signs; index++) core_buf_put_char(&text, 'x');
    stop_put(&text, "\":{\"type\":\"string\"}}}");
    return core_buf_cstr(&text);
}

static const char *stop_prop(const char *schema) {
    return mockupplaces_kit_written(mockupplaces_kit_one(mockupplaces_kit_prop(schema, ""), "{}"));
}

static void t_an_unknown_type_stops_the_program(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"$ref\":\"common_types.json#/$defs/DynamicColour\"}",
         "One.it: common_types.json#/$defs/DynamicColour is a type the program does not know\n"},
        {"{\"$ref\":\"#/$defs/Colour\"}", "One.it: #/$defs/Colour is a type the program does not know\n"},
        {"{\"$ref\":\"other.json#/$defs/Child\"}", "One.it: other.json#/$defs/Child is a type the program does not know\n"},
        {"{}", "One.it: has no type the program knows\n"},
        {"7", "One.it: has no type the program knows\n"},
        {"{\"oneOf\":[]}", "One.it: has no type the program knows\n"},
        {"{\"type\":\"object\"}", "One.it: has no type the program knows\n"},
        {"{\"type\":\"object\",\"properties\":{}}", "One.it: has no type the program knows\n"},
        {"{\"type\":\"colour\"}", "One.it: has no type the program knows\n"},
        {"{\"type\":\"array\"}", "One.it: has no type the program knows\n"},
        {"{\"type\":[\"string\",\"object\"]}", "One.it: has no type the program knows\n"},
        {"{\"type\":\"array\",\"items\":{\"type\":\"colour\"}}", "One.it[]: has no type the program knows\n"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) CHECK_EQ_STR(test, stop_prop(cases[index][0]), cases[index][1]);
}

static void t_a_schema_with_two_meanings_stops_the_program(ctest_t *test) {
    static const char mixed[] = "One.it: mixes two ways to give a type\n";
    static const char kinds[] = "One.it: can hold two kinds that the table cannot tell apart\n";
    CHECK_EQ_STR(test, stop_prop("{\"$ref\":\"common_types.json#/$defs/Child\",\"enum\":[\"a\"]}"), mixed);
    CHECK_EQ_STR(test, stop_prop("{\"properties\":{\"a\":{\"type\":\"string\"}},\"additionalProperties\":{\"$ref\":\"common_types.json#/$defs/Child\"}}"),
                 mixed);
    CHECK_EQ_STR(test, stop_prop("{\"oneOf\":[{\"$ref\":\"common_types.json#/$defs/Child\"},{\"type\":\"string\"}]}"), kinds);
    CHECK_EQ_STR(test, stop_prop("{\"oneOf\":[{\"$ref\":\"common_types.json#/$defs/DynamicString\"},{\"$ref\":\"common_types.json#/$defs/Action\"}]}"), kinds);
}

static void t_a_circle_stops_the_program(ctest_t *test) {
    const char *more = ",\"$defs\":{\"Loop\":{\"$ref\":\"#/$defs/Loop\"}}";
    const char *catalog = mockupplaces_kit_prop("{\"$ref\":\"#/$defs/Loop\"}", more);
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one(catalog, "{}")), "One.it: goes round in circles or too deep\n");
}

static void t_a_function_without_a_mark_stops_the_program(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{}", "send: is a function without a mark\n"},
        {"{\"example.one\":{\"send\":\"sends\"}}", "send: has a mark that is not computes, opens or asks\n"},
        {"{\"example.one\":{\"send\":\"computes\"}}", "send: gives nothing back, so it does not only compute\n"},
        {"{\"example.one\":{\"send\":\"opens\",\"stay\":\"opens\"}}", "stay: has a mark, but no schema has this function\n"},
        {"{\"example.one\":{\"send\":\"opens\"},\"example.two\":{}}", "example.two: has marks, but no schema\n"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        const char *catalog = mockupplaces_kit_prop("{\"type\":\"string\"}", ",\"functions\":{\"send\":{\"returnType\":\"void\"}}");
        CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one(catalog, cases[index][0])), cases[index][1]);
    }
}

static void t_a_name_the_table_cannot_hold_stops_the_program(ctest_t *test) {
    CHECK_EQ_STR(test, stop_prop("{\"properties\":{\"a.b\":{\"type\":\"string\"}}}"), "One.a.b: has a name the table cannot hold\n");
    CHECK_EQ_STR(test, stop_prop("{\"properties\":{\"\":{\"type\":\"string\"}}}"), "One: has a name the table cannot hold\n");
    CHECK_EQ_STR(test, stop_prop("{\"properties\":{\"a\\\"b\":{\"type\":\"string\"}}}"), "One.a\"b: has a name the table cannot hold\n");
    CHECK(test, strstr(stop_prop(stop_long(61)), "xxx: has a name the table cannot hold\n") != NULL);
    CHECK(test, strstr(stop_prop(stop_long(60)), "{.name = \"it.xxx") != NULL);
}

static void t_a_catalog_is_whole_and_there_once(ctest_t *test) {
    static mockupplaces_input twice;
    static core_str_t both[2];
    twice = mockupplaces_kit_one("{\"catalogId\":\"example.one\",\"components\":{\"One\":{\"type\":\"string\"}}}", "{}");
    both[0] = *twice.catalogs;
    both[1] = *twice.catalogs;
    twice.catalogs = both;
    twice.catalog_count = 2;
    CHECK_EQ_STR(test, mockupplaces_kit_written(twice), "example.one: is there twice\n");
    twice.catalog_count = 1;
    twice.extensions = core_str_from_cstr("{\"Two\":{}}");
    CHECK_EQ_STR(test, mockupplaces_kit_written(twice), "Two: has more properties, but no schema has this component\n");
    twice.catalog_count = 0;
    CHECK_EQ_STR(test, mockupplaces_kit_written(twice), "catalogs: are none, or too many\n");
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one("{\"catalogId\":\"example.one\"}", "{}")), "example.one: has no component\n");
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one("[]", "{}")), "catalog: is no JSON object, or is too long\n");
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one("{\"catalogId\":\"example one\",\"components\":{\"One\":{}}}", "{}")),
                 "example one: has a name the table cannot hold\n");
    CHECK_EQ_STR(test, mockupplaces_kit_written(mockupplaces_kit_one(
                           "{\"catalogId\":\"example.one\",\"components\":{\"One\":{\"properties\":{\"component\":{}}}}}", "{}")),
                 "One: has no place at all\n");
}

static void t_limits_hold_exactly(ctest_t *test) {
    CHECK(test, strstr(stop_prop(stop_many(64)), "const uint32_t mockup_place_count = 70;\n") != NULL);
    CHECK_EQ_STR(test, stop_prop(stop_many(65)), "One.it.p64: is one place too many\n");
    CHECK_EQ_STR(test, mockupplaces_kit_in_room(mockupplaces_kit_real(), 31971, 8388608) + 31962, "t = 22;\n");
    CHECK_EQ_STR(test, mockupplaces_kit_in_room(mockupplaces_kit_real(), 31970, 8388608), "table: is longer than the room for it\n");
    CHECK_EQ_STR(test, mockupplaces_kit_in_room(mockupplaces_kit_real(), 65536, 64), "arena: is too small\n");
}

CTEST_SUITE("mockupplaces_stop",
            {"an_unknown_type_stops_the_program", t_an_unknown_type_stops_the_program},
            {"a_schema_with_two_meanings_stops_the_program", t_a_schema_with_two_meanings_stops_the_program},
            {"a_circle_stops_the_program", t_a_circle_stops_the_program},
            {"a_function_without_a_mark_stops_the_program", t_a_function_without_a_mark_stops_the_program},
            {"a_name_the_table_cannot_hold_stops_the_program", t_a_name_the_table_cannot_hold_stops_the_program},
            {"a_catalog_is_whole_and_there_once", t_a_catalog_is_whole_and_there_once},
            {"limits_hold_exactly", t_limits_hold_exactly})
