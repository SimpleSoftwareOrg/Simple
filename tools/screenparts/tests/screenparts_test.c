#include <string.h>

#include "ctest/ctest.h"
#include "tools/screenparts/basic_small.h"
#include "tools/screenparts/chart_small.h"
#include "tools/screenparts/form_small.h"
#include "tools/screenparts/screenparts.h"
#include "tools/screenparts/table_small.h"

enum { SCREENPARTS_ARENA_BYTES = 262144, SCREENPARTS_TEXT_BYTES = 8192 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char screenparts_arena[SCREENPARTS_ARENA_BYTES];
static char screenparts_source[SCREENPARTS_TEXT_BYTES];
static char screenparts_fault[SCREENPARTS_TEXT_BYTES];

static const char *screenparts_from_all(const char *basic, const char *form, const char *selection) {
    core_arena_t arena;
    core_buf_t source;
    core_buf_t fault;
    if (!core_arena_init(&arena, screenparts_arena, sizeof screenparts_arena)) return "no room";
    if (!core_buf_init(&source, screenparts_source, sizeof screenparts_source)) return "no room";
    if (!core_buf_init(&fault, screenparts_fault, sizeof screenparts_fault)) return "no room";
    screenparts_input input = {
        .basic = core_str_from_cstr(basic),
        .extra = core_str_from_cstr((const char *)table_small),
        .form = core_str_from_cstr(form),
        .chart = core_str_from_cstr((const char *)chart_small),
        .selection = core_str_from_cstr(selection),
        .arena = &arena,
    };
    return screenparts_write(&input, &source, &fault) ? core_buf_cstr(&source) : core_buf_cstr(&fault);
}

static const char *screenparts_from(const char *basic, const char *selection) {
    return screenparts_from_all(basic, (const char *)form_small, selection);
}

static const char *screenparts_of(const char *selection) {
    return screenparts_from((const char *)basic_small, selection);
}

static void t_the_table_holds_what_was_chosen_with_the_schema_s_types(ctest_t *test) {
    const char *source = screenparts_of(
        "{\"parts\":{\"Label\":{\"words\":true,\"look\":[\"large\",\"small\"],\"weight\":9},\"Press\":{\"child\":true,\"action\":true},"
        "\"FactList\":{\"children\":true,\"columns\":4},\"DayGrid\":{\"value\":true,\"children\":true}},"
        "\"needed\":{\"Label\":[\"look\"]},\"icons\":[\"moon\"]}");
    CHECK_EQ_STR(test, source,
                 "#include \"lib/view/screendoc/kinds/screendoc_kinds.h\"\n\n"
                 "const char screendoc_catalog[] = \"https://example.invalid/basic.json\";\n\n"
                 "const char *const screendoc_icons[] = {\n    \"moon\",\n};\nconst uint32_t screendoc_icon_count = 1;\n\n"
                 "static const char *const label_look[] = {\"large\", \"small\"};\n"
                 "static const screendoc_setting label_settings[] = {\n"
                 "    {.name = \"words\", .kind = SCREENDOC_WORDS, .needed = true},\n"
                 "    {.name = \"look\", .kind = SCREENDOC_CHOICE, .choices = label_look, .choice_count = 2, .needed = true},\n"
                 "    {.name = \"weight\", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},\n};\n\n"
                 "static const screendoc_setting press_settings[] = {\n"
                 "    {.name = \"child\", .kind = SCREENDOC_CHILD, .needed = true},\n"
                 "    {.name = \"action\", .kind = SCREENDOC_PRESS, .needed = true},\n};\n\n"
                 "static const screendoc_setting fact_list_settings[] = {\n"
                 "    {.name = \"children\", .kind = SCREENDOC_CHILDREN, .needed = true},\n"
                 "    {.name = \"columns\", .kind = SCREENDOC_NUMBER, .least = 2, .most = 4},\n};\n\n"
                 "static const screendoc_setting day_grid_settings[] = {\n"
                 "    {.name = \"value\", .kind = SCREENDOC_WORDS, .needed = true},\n"
                 "    {.name = \"children\", .kind = SCREENDOC_CHILDREN},\n};\n\n"
                 "const screendoc_kind screendoc_kinds[] = {\n"
                 "    {.name = \"Label\", .settings = label_settings, .setting_count = 3},\n"
                 "    {.name = \"Press\", .settings = press_settings, .setting_count = 2},\n"
                 "    {.name = \"FactList\", .catalog = \"example.table\", .settings = fact_list_settings, .setting_count = 2},\n"
                 "    {.name = \"DayGrid\", .catalog = \"example.form\", .settings = day_grid_settings, .setting_count = 2},\n"
                 "};\nconst uint32_t screendoc_kind_count = 4;\n");
}

static void t_a_choice_the_schemas_do_not_carry_stops_the_tool(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"parts\":{\"Lable\":{}},\"icons\":[\"moon\"]}", "Lable: no schema has this part\n"},
        {"{\"parts\":{\"Photo\":{\"url\":true}},\"icons\":[\"moon\"]}", "Photo: more than one schema has this part\n"},
        {"{\"parts\":{\"Twin\":{}},\"icons\":[\"moon\"]}", "Twin: more than one schema has this part\n"},
        {"{\"parts\":{\"Label\":7},\"icons\":[\"moon\"]}", "Label: the selection is no object\n"},
        {"{\"parts\":{\"Label\":{\"word\":true}},\"icons\":[\"moon\"]}", "Label.word: the schema has no such setting\n"},
        {"{\"parts\":{\"Label\":{\"words\":false}},\"icons\":[\"moon\"]}", "Label.words: is chosen with true\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"look\":[\"tiny\"]}},\"icons\":[\"moon\"]}", "Label.look: the schema does not have all of these choices\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"look\":true}},\"icons\":[\"moon\"]}", "Label.look: needs the list of allowed choices\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"weight\":true}},\"icons\":[\"moon\"]}", "Label.weight: needs the highest number, 1 to 255\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"colour\":true}},\"icons\":[\"moon\"]}",
         "Label.colour: the schema gives this setting a type the check does not know\n"},
        {"{\"parts\":{\"Label\":{\"weight\":9}},\"icons\":[\"moon\"]}", "Label.words: is needed, but the selection leaves it out\n"},
        {"{\"parts\":{\"Press\":{\"child\":true}},\"icons\":[\"moon\"]}", "Press.action: is needed, but the selection leaves it out\n"},
        {"{\"parts\":{\"Label\":{\"words\":true}},\"needed\":{\"Label\":[\"look\"]},\"icons\":[\"moon\"]}",
         "Label.look: is needed, but the selection leaves it out\n"},
        {"{\"parts\":{\"Other\":{\"words\":true}},\"icons\":[\"moon\"]}",
         "Other.common_types.json#/$defs/Unheard: stands on a schema the tool does not know\n"},
        {"{\"parts\":{},\"icons\":[\"sun\"]}", "icons.sun: the schema has no such icon\n"},
        {"{\"parts\":{}}", "icons: the selection has none\n"},
        {"[]", "selection: is no JSON object, or is too long\n"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) CHECK_EQ_STR(test, screenparts_of(cases[index][0]), cases[index][1]);
    CHECK_EQ_STR(test, screenparts_from("{", "{}"), "basic schema: is no JSON object, or is too long\n");
    CHECK_EQ_STR(test, screenparts_from_all((const char *)basic_small, "{", "{}"), "form schema: is no JSON object, or is too long\n");
}

static void t_an_own_setting_that_does_not_fit_stops_the_tool(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"parts\":{\"Label\":{\"words\":true}},\"own\":{\"Label\":{\"words\":{\"type\":\"boolean\"}}},\"icons\":[\"moon\"]}",
         "Label.words: stands in the schema and in \"own\"\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"strong\":false}},\"own\":{\"Label\":{\"strong\":{\"type\":\"boolean\"}}},\"icons\":[\"moon\"]}",
         "Label.strong: is chosen with true\n"},
        {"{\"parts\":{\"Label\":{\"words\":true,\"tone\":[\"loud\"]}},\"own\":{\"Label\":{\"tone\":{\"enum\":[\"calm\"]}}},\"icons\":[\"moon\"]}",
         "Label.tone: the schema does not have all of these choices\n"},
        {"{\"parts\":{\"Press\":{\"child\":true,\"action\":true,\"tone\":[\"calm\"]}},"
         "\"own\":{\"Label\":{\"tone\":{\"enum\":[\"calm\"]}}},\"icons\":[\"moon\"]}",
         "Press.tone: the schema has no such setting\n"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) CHECK_EQ_STR(test, screenparts_of(cases[index][0]), cases[index][1]);
}

static void t_the_renderer_s_own_settings_stand_beside_the_schema_s(ctest_t *test) {
    const char *source = screenparts_of(
        "{\"parts\":{\"Label\":{\"words\":true,\"tone\":[\"calm\"],\"strong\":true}},\"own\":{\"Label\":{\"tone\":{\"enum\":[\"calm\",\"loud\"]},"
        "\"strong\":{\"type\":\"boolean\"}}},\"icons\":[\"moon\"]}");
    CHECK_EQ_STR(test, source,
                 "#include \"lib/view/screendoc/kinds/screendoc_kinds.h\"\n\n"
                 "const char screendoc_catalog[] = \"https://example.invalid/basic.json\";\n\n"
                 "const char *const screendoc_icons[] = {\n    \"moon\",\n};\nconst uint32_t screendoc_icon_count = 1;\n\n"
                 "static const char *const label_tone[] = {\"calm\"};\n"
                 "static const screendoc_setting label_settings[] = {\n"
                 "    {.name = \"words\", .kind = SCREENDOC_WORDS, .needed = true},\n"
                 "    {.name = \"tone\", .kind = SCREENDOC_CHOICE, .choices = label_tone, .choice_count = 1},\n"
                 "    {.name = \"strong\", .kind = SCREENDOC_FLAG},\n};\n\n"
                 "const screendoc_kind screendoc_kinds[] = {\n"
                 "    {.name = \"Label\", .settings = label_settings, .setting_count = 3},\n"
                 "};\nconst uint32_t screendoc_kind_count = 1;\n");
}

static void t_a_day_a_yes_or_no_and_a_computed_choice_have_their_own_kind(ctest_t *test) {
    const char *source = screenparts_of(
        "{\"parts\":{\"DayGrid\":{\"value\":true,\"day\":true,\"open\":true,\"tone\":[\"calm\"]}},\"icons\":[\"moon\"]}");
    CHECK_EQ_STR(test, source,
                 "#include \"lib/view/screendoc/kinds/screendoc_kinds.h\"\n\n"
                 "const char screendoc_catalog[] = \"https://example.invalid/basic.json\";\n\n"
                 "const char *const screendoc_icons[] = {\n    \"moon\",\n};\nconst uint32_t screendoc_icon_count = 1;\n\n"
                 "static const char *const day_grid_tone[] = {\"calm\"};\n"
                 "static const screendoc_setting day_grid_settings[] = {\n"
                 "    {.name = \"value\", .kind = SCREENDOC_WORDS, .needed = true},\n"
                 "    {.name = \"day\", .kind = SCREENDOC_DAY},\n"
                 "    {.name = \"open\", .kind = SCREENDOC_SHOWN},\n"
                 "    {.name = \"tone\", .kind = SCREENDOC_CHOICE, .choices = day_grid_tone, .choice_count = 1, .computed = true, .bound = true},\n};\n\n"
                 "const screendoc_kind screendoc_kinds[] = {\n"
                 "    {.name = \"DayGrid\", .catalog = \"example.form\", .settings = day_grid_settings, .setting_count = 4},\n"
                 "};\nconst uint32_t screendoc_kind_count = 1;\n");
}

static void t_an_input_has_a_field_a_fault_and_written_words(ctest_t *test) {
    const char *source = screenparts_of("{\"parts\":{\"Entry\":{\"value\":\"field\",\"wrong\":\"fault\","
                                        "\"code\":[\"AAA\"],\"word\":\"written\"}},\"icons\":[\"moon\"]}");
    CHECK(test, strstr(source, "static const char *const entry_code[] = {\"AAA\"};\n"
                               "static const screendoc_setting entry_settings[] = {\n"
                               "    {.name = \"value\", .kind = SCREENDOC_FIELD, .needed = true},\n"
                               "    {.name = \"wrong\", .kind = SCREENDOC_FAULT},\n"
                               "    {.name = \"code\", .kind = SCREENDOC_CHOICE, .choices = entry_code, .choice_count = 1},\n"
                               "    {.name = \"word\", .kind = SCREENDOC_WRITTEN},\n};\n") != NULL);
    CHECK_EQ_STR(test, screenparts_of("{\"parts\":{\"Entry\":{\"value\":\"field\",\"many\":\"field\"}},\"icons\":[\"moon\"]}"),
                 "Entry.many: the schema gives this setting a type the check does not know\n");
}

static void t_what_the_server_writes_is_not_asked_of_a_document(ctest_t *test) {
    static const char own[] = "\"own\":{\"Dots\":{\"rows\":{\"$ref\":\"common_types.json#/$defs/DynamicStringList\"},"
                              "\"name\":{\"$ref\":\"common_types.json#/$defs/DynamicString\"},"
                              "\"size\":{\"$ref\":\"common_types.json#/$defs/DynamicNumber\"}}},\"icons\":[\"moon\"]}";
    static char selection[512];
    core_buf_t text;
    CORE_BUF_START(&text, selection);
    core_buf_put_str(&text, core_str_from_cstr("{\"parts\":{\"Dots\":{\"rows\":\"rows\",\"name\":\"point\",\"size\":\"amount\"}},"));
    size_t begun = core_buf_len(&text);
    core_buf_put_str(&text, core_str_from_cstr(own));
    CHECK_EQ_STR(test, screenparts_of(core_buf_cstr(&text)), "Dots.values: is needed, but the selection leaves it out\n");
    core_buf_truncate(&text, begun);
    core_buf_put_str(&text, core_str_from_cstr("\"served\":{\"Dots\":[\"values\"]},"));
    core_buf_put_str(&text, core_str_from_cstr(own));
    const char *source = screenparts_of(core_buf_cstr(&text));
    CHECK(test, strstr(source, "    {.name = \"rows\", .kind = SCREENDOC_ROWS},\n"
                               "    {.name = \"name\", .kind = SCREENDOC_POINT},\n"
                               "    {.name = \"size\", .kind = SCREENDOC_AMOUNT},\n") != NULL);
    CHECK(test, strstr(source, "{.name = \"Dots\", .catalog = \"example.chart\"") != NULL);
}

CTEST_SUITE("screenparts",
            {"what_the_server_writes_is_not_asked_of_a_document", t_what_the_server_writes_is_not_asked_of_a_document},
            {"a_day_a_yes_or_no_and_a_computed_choice_have_their_own_kind", t_a_day_a_yes_or_no_and_a_computed_choice_have_their_own_kind},
            {"an_input_has_a_field_a_fault_and_written_words", t_an_input_has_a_field_a_fault_and_written_words},
            {"the_renderer_s_own_settings_stand_beside_the_schema_s", t_the_renderer_s_own_settings_stand_beside_the_schema_s},
            {"the_table_holds_what_was_chosen_with_the_schema_s_types", t_the_table_holds_what_was_chosen_with_the_schema_s_types},
            {"an_own_setting_that_does_not_fit_stops_the_tool", t_an_own_setting_that_does_not_fit_stops_the_tool},
            {"a_choice_the_schemas_do_not_carry_stops_the_tool", t_a_choice_the_schemas_do_not_carry_stops_the_tool})
