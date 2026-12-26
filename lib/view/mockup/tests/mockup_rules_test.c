#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockup/mockup_places.h"
#include "lib/view/mockup/tests/mockup_kit.h"

enum { RULES_TEXT = 512, RULES_VALUE = 256, RULES_NAV = 9, RULES_NAV_BYTES = 136 };

typedef struct rules_place {
    const char *component;
    const char *key;
    uint32_t catalog;
    uint8_t reserved[4];
} rules_place;

typedef struct rules_pair {
    const char *given;
    const char *expected;
} rules_pair;

static const char rules_tap[] = "{\"event\":{\"name\":\"mock.tap\",\"context\":{\"screen\":\"cart\",\"part\":\"m1_pay\"}}}";

static const rules_place rules_actions[] = {
    {"Button", "action", 0, {0}},
    {"DiffView", "action", 2, {0}},
    {"DiffView", "foldAction", 2, {0}},
    {"Tree", "action", 3, {0}},
    {"Dock", "action", 4, {0}},
    {"AutoComplete", "action", 6, {0}},
    {"Calendar", "action", 6, {0}},
    {"MarkLayer", "action", 8, {0}},
    {"NavItem", "action", 9, {0}},
    {"Toast", "action", 10, {0}},
    {"MenuItem", "action", 10, {0}},
    {"Keypad", "action", 11, {0}},
    {"ProductTile", "action", 11, {0}},
    {"CartLine", "action", 11, {0}},
    {"DataGrid", "action", 12, {0}},
    {"DataPager", "action", 12, {0}},
    {"Spans", "action", 13, {0}},
    {"StepMap", "action", 13, {0}},
    {"StepMap", "toggleAction", 13, {0}},
    {"StateRow", "action", 14, {0}},
    {"TreeList", "action", 14, {0}},
    {"TreeList", "toggleAction", 14, {0}},
    {"Palette", "action", 14, {0}},
    {"Palette", "queryAction", 14, {0}},
    {"MoveList", "action", 14, {0}},
};

static const char *rules_part(const rules_place *place, const char *value) {
    static char bytes[RULES_TEXT];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "";
    core_buf_put_str(&text, core_str_from_cstr("{\"id\":\"pay\",\"component\":\""));
    core_buf_put_str(&text, core_str_from_cstr(place->component));
    core_buf_put_str(&text, core_str_from_cstr("\",\"@catalogId\":\""));
    core_buf_put_str(&text, core_str_from_cstr(mockup_catalogs[place->catalog]));
    core_buf_put_str(&text, core_str_from_cstr("\",\""));
    core_buf_put_str(&text, core_str_from_cstr(place->key));
    core_buf_put_str(&text, core_str_from_cstr("\":"));
    core_buf_put_str(&text, core_str_from_cstr(value));
    core_buf_put_char(&text, '}');
    return core_buf_cstr(&text);
}

static void rules_refused(ctest_t *test, const rules_pair *rows, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, !mockup_kit_part(rows[index].given));
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].expected);
    }
}

static void t_r1_no_other_action_leaves(ctest_t *test) {
    uint32_t known = 0;
    for (uint32_t row = 0; row < mockup_place_count; row++) known += mockup_places[row].kind == MOCKUP_ACTION ? 1 : 0;
    CHECK_EQ_U64(test, known, sizeof rules_actions / sizeof *rules_actions);
    for (uint32_t index = 0; index < sizeof rules_actions / sizeof *rules_actions; index++) {
        CHECK(test, mockup_kit_part(rules_part(&rules_actions[index], "{\"event\":{\"name\":\"order.pay\",\"context\":{\"sum\":12}}}")));
        CHECK_EQ_STR(test, mockup_kit_fault(), "");
        CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
        CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", rules_actions[index].key), rules_tap);
        CHECK(test, strstr(mockup_kit_sent(), "order.pay") == NULL);
    }
}

static void t_a_function_as_an_action(ctest_t *test) {
    static const rules_place button = {.component = "Button", .key = "action"};
    static const char *const good[] = {"openUrl", "navigate", "back", "undo", "exportCsv", "required"};
    for (uint32_t index = 0; index < sizeof good / sizeof *good; index++) {
        char value[RULES_VALUE];
        core_buf_t text;
        CHECK(test, core_buf_init(&text, value, sizeof value));
        core_buf_put_str(&text, core_str_from_cstr("{\"functionCall\":{\"@call\":\""));
        core_buf_put_str(&text, core_str_from_cstr(good[index]));
        core_buf_put_str(&text, core_str_from_cstr("\",\"args\":{\"url\":\"https://example.com/\"}}}"));
        CHECK(test, mockup_kit_part(rules_part(&button, value)));
        CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
        CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", "action"), rules_tap);
    }
}

static void t_a_bad_action_is_refused(ctest_t *test) {
    static const rules_pair rows[] = {
        {"{\"id\":\"pay\",\"component\":\"Button\",\"action\":{\"functionCall\":{\"@call\":\"askServer\"}}}",
         "1/cart.jsonl: pay: askServer is a function that a mockup cannot have"},
        {"{\"id\":\"pay\",\"component\":\"Button\",\"action\":{\"event\":{\"name\":\"a\"},\"functionCall\":{\"@call\":\"back\"}}}",
         "1/cart.jsonl: pay: action must be one event with a name or one functionCall"},
        {"{\"id\":\"pay\",\"component\":\"Button\",\"action\":{\"event\":{}}}", "1/cart.jsonl: pay: action must be one event with a name or one functionCall"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"a\"}}}",
         "1/cart.jsonl: pay: openUrl is not a function that only computes"},
    };
    rules_refused(test, rows, sizeof rows / sizeof *rows);
}

static void t_an_action_in_an_unknown_place_is_refused(ctest_t *test) {
    static const rules_pair rows[] = {
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"Pay\",\"action\":{\"event\":{\"name\":\"order.pay\"}}}",
         "1/cart.jsonl: pay: action is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Button\",\"onPress\":{\"event\":{\"name\":\"order.pay\"}}}", "1/cart.jsonl: pay: onPress is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Tabs\",\"tabs\":[{\"title\":\"One\",\"action\":{\"event\":{\"name\":\"order.pay\"}}}]}",
         "1/cart.jsonl: pay: tabs[].action is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"Pay\",\"@metadata\":{\"next\":1}}", "1/cart.jsonl: pay: @metadata is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@event\":\"order.pay\"}}", "1/cart.jsonl: pay: @event is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"Pay\",\"@accessibility.label\":\"Pay now\"}",
         "1/cart.jsonl: pay: @accessibility.label is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Tabs\",\"tabs[].title\":{\"event\":{\"name\":\"order.pay\"}}}",
         "1/cart.jsonl: pay: tabs[].title is not known here"},
        {"{\"id\":\"pay\",\"component\":\"Tabs\",\"tabs[]\":{\"title\":\"One\"}}", "1/cart.jsonl: pay: tabs[] is not known here"},
        {"{\"id\":\"pay\",\"component\":\"PayButton\"}", "1/cart.jsonl: pay: PayButton is not a known component"},
    };
    rules_refused(test, rows, sizeof rows / sizeof *rows);
}

static void t_nothing_comes_from_outside(ctest_t *test) {
    static const rules_pair rows[] = {
        {"{\"id\":\"pay\",\"component\":\"Image\",\"url\":\"https://example.com/a.png\"}",
         "1/cart.jsonl: pay: url must be written out as pattern:NAME, nothing is loaded from outside"},
        {"{\"id\":\"pay\",\"component\":\"Image\",\"url\":{\"@path\":\"/picture\"}}",
         "1/cart.jsonl: pay: url must be written out as pattern:NAME, nothing is loaded from outside"},
        {"{\"id\":\"pay\",\"component\":\"Video\",\"url\":\"pattern:sea\",\"posterUrl\":\"/a.png\"}",
         "1/cart.jsonl: pay: posterUrl must be written out as pattern:NAME, nothing is loaded from outside"},
        {"{\"id\":\"pay\",\"component\":\"TextField\",\"variant\":\"obscured\"}", "1/cart.jsonl: pay: variant is a field for a secret"},
        {"{\"id\":\"pay\",\"component\":\"NavHost\"}", "1/cart.jsonl: pay: NavHost acts outside of its page: draw one screen for each state"},
        {"{\"id\":\"pay\",\"component\":\"HistoryButton\"}", "1/cart.jsonl: pay: HistoryButton acts outside of its page: draw one screen for each state"},
        {"{\"id\":\"pay\",\"component\":\"NavItem\"}", "1/cart.jsonl: pay: NavItem needs the @catalogId of its catalog"},
    };
    rules_refused(test, rows, sizeof rows / sizeof *rows);
    CHECK(test, mockup_kit_part("{\"id\":\"pay\",\"component\":\"Image\",\"url\":\"pattern:sea\"}"));
}

static void t_every_address_in_the_table_is_looked_at(ctest_t *test) {
    uint32_t count = 0;
    for (uint32_t row = 0; row < mockup_place_count; row++) {
        const char *name = mockup_places[row].name;
        size_t size = strlen(name);
        bool address = strcmp(name, "url") == 0 || strcmp(name, "posterUrl") == 0;
        CHECK(test, address || size < 3 || (strcmp(name + size - 3, "Url") != 0 && strcmp(name + size - 3, "url") != 0));
        CHECK(test, strstr(name, "href") == NULL && strstr(name, "src") == NULL);
        count += address ? 1 : 0;
    }
    CHECK_EQ_U64(test, count, 5);
}

static void t_a_press_on_a_nav_item_changes_no_route(ctest_t *test) {
    static const rules_place routed = {.component = "NavItem", .key = "route", .catalog = RULES_NAV};
    static const rules_place plain = {.component = "NavItem", .key = "label", .catalog = RULES_NAV};
    CHECK(test, mockup_kit_part(rules_part(&routed, "\"home\"")));
    CHECK_EQ_U64(test, mockup_kit_set()->bytes[0][0], strlen(mockup_catalogs[RULES_NAV]) + RULES_NAV_BYTES);
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", "route"), "\"\"");
    CHECK(test, mockup_kit_part(rules_part(&plain, "\"Home\"")));
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", "route"), "\"\"");
}

static void t_a_text_that_computes_reads_its_own_data(ctest_t *test) {
    static const rules_place text = {.component = "Text", .key = "text"};
    static const rules_pair rows[] = {
        {"a ${/sum} b", "a ${/m1/sum} b"},
        {"${sum}", "${/m1/sum}"},
        {"\\\\${/sum} $/sum", "\\\\${/sum} $/sum"},
        {"${formatNumber(value: /sum, decimals: 2)}", "${formatNumber(value: /m1/sum, decimals: 2)}"},
        {"${formatNumber(value: ${/sum})}", "${formatNumber(value: ${/m1/sum})}"},
        {"${pluralize(value: /sum, one: '/sum }', other: true)}", "${pluralize(value: /m1/sum, one: '/sum }', other: true)}"},
        {"${/}", "${/m1}"},
    };
    static const char *const bad[] = {"${openUrl(url: 'a')}", "${/sum", "${'a}", "${formatString(value: 'a')}", "${/a@b}", "${1/a}", "${/a;}"};
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows + sizeof bad / sizeof *bad; index++) {
        uint32_t good = sizeof rows / sizeof *rows;
        char value[RULES_VALUE];
        core_buf_t line;
        CHECK(test, core_buf_init(&line, value, sizeof value));
        core_buf_put_str(&line, core_str_from_cstr("{\"@call\":\"formatString\",\"args\":{\"value\":\""));
        core_buf_put_str(&line, core_str_from_cstr(index < good ? rows[index].given : bad[index - good]));
        core_buf_put_str(&line, core_str_from_cstr("\"}}"));
        CHECK_EQ_I64(test, mockup_kit_part(rules_part(&text, value)), index < good);
        if (index < good) CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
        if (index < good) CHECK(test, strstr(mockup_kit_prop("m1_pay", "text"), rows[index].expected) != NULL);
        if (index >= good) CHECK(test, strstr(mockup_kit_fault(), "formatString has a ${") != NULL);
    }
}

static void t_r2_the_line_stays(ctest_t *test) {
    CHECK(test, mockup_kit_one("{\"id\":\"root\",\"component\":\"Column\",\"weight\":3,\"children\":[\"pay\"]},"
                               "{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"pay\"}", "\"word\":\"pay /sum\""));
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_prop("m1Page", "children"), "[\"m1Line\",\"m1_root\"]");
    CHECK_EQ_STR(test, mockup_kit_prop("m1Page", "weight"), "1");
    CHECK_EQ_STR(test, mockup_kit_prop("m1Line", "text"), "\"Mockup, invented data\"");
    CHECK_EQ_STR(test, mockup_kit_prop("m1_root", "children"), "[\"m1_pay\"]");
    CHECK_EQ_STR(test, mockup_kit_prop("m1_root", "weight"), "1");
}

static void t_a_label_that_reads_like_an_id_stays(ctest_t *test) {
    CHECK(test, mockup_kit_one("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"pay\"]},"
                               "{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"pay\",\"@accessibility\":{\"label\":\"root\"}}", "\"word\":\"/word\""));
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", "text"), "\"pay\"");
    CHECK_EQ_STR(test, mockup_kit_prop("m1_pay", "@accessibility"), "{\"label\":\"root\"}");
    CHECK_EQ_STR(test, mockup_kit_data("/m1/word"), "\"/word\"");
}

CTEST_SUITE("mockup_rules", {"r1_no_other_action_leaves", t_r1_no_other_action_leaves},
            {"a_function_as_an_action", t_a_function_as_an_action},
            {"a_bad_action_is_refused", t_a_bad_action_is_refused},
            {"an_action_in_an_unknown_place_is_refused", t_an_action_in_an_unknown_place_is_refused},
            {"nothing_comes_from_outside", t_nothing_comes_from_outside},
            {"every_address_in_the_table_is_looked_at", t_every_address_in_the_table_is_looked_at},
            {"a_press_on_a_nav_item_changes_no_route", t_a_press_on_a_nav_item_changes_no_route},
            {"a_text_that_computes_reads_its_own_data", t_a_text_that_computes_reads_its_own_data},
            {"r2_the_line_stays", t_r2_the_line_stays},
            {"a_label_that_reads_like_an_id_stays", t_a_label_that_reads_like_an_id_stays})
