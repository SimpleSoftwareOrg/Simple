#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum {
    FORM_SHAPE = 1,
    FORM_LINE_SHAPE = 2,
    FORM_COLUMNS = 9,
    FORM_DAYS_BIT = 1 << 1,
    FORM_MONEY_BIT = 1 << 2,
    FORM_DOC_BYTES = 8192
};

static const rows_field form_base_columns[FORM_COLUMNS] = {
    {.name = "id", .shape = FORM_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY,
     .label = "Night", .fact = "The night"},
    {.name = "night_day", .shape = FORM_SHAPE, .key = 2, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Day", .fact = "The day"},
    {.name = "opt_day", .shape = FORM_SHAPE, .key = 3, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_PAY,
     .label = "Other day", .fact = "Another day"},
    {.name = "income", .shape = FORM_SHAPE, .key = 4, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Income", .states = "none known", .fact = "The income"},
    {.name = "tap", .shape = FORM_SHAPE, .key = 5, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Tap", .fact = "The tap"},
    {.name = "thing", .shape = FORM_SHAPE, .key = 6, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Thing", .fact = "The thing"},
    {.name = "seen", .shape = FORM_SHAPE, .key = 7, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Seen", .fact = "The seen"},
    {.name = "state", .shape = FORM_SHAPE, .key = 8, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "State", .states = "new done", .fact = "The state"},
    {.name = "words", .shape = FORM_LINE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Words", .fact = "The words"},
};

static const rows_list form_lists[] = {{.name = "lines", .shape = FORM_LINE_SHAPE, .parent = FORM_SHAPE}};
static const char *const form_cost_takes[] = {"line", "date", "amount", "reason"};
static const char *const form_once_takes[] = {"thing", "seen"};
static const char *const form_open_takes[] = {"id"};
static const screendoc_at_once form_once = {
    .read = "desk.costs", .list = "lines", .words = "words", .state = "state", .done = "done", .done_word = "Done"};
static const screendoc_press form_presses[] = {
    {.name = "desk.set_cost", .takes = form_cost_takes, .word = "Save the cost", .take_count = 1, .may_count = 3,
     .money = FORM_MONEY_BIT, .days = FORM_DAYS_BIT, .fields = true},
    {.name = "desk.mark", .takes = form_once_takes, .word = "Mark it", .at_once = &form_once, .take_count = 2, .fields = true},
    {.name = "desk.open", .takes = form_open_takes, .take_count = 1},
};
static const screendoc_parameter form_parameters[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const face_argument form_face_args[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
static const screendoc_argument form_doc_args[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const pageblocks_words form_words[] = {{.name = "Costs", .area = "the money", .calm = "No costs."}};

static const char form_doc_head[] =
    "{\"surfaceId\":\"costs_form\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Costs\",\"icon\":\"edit\",\"sources\":{\"costs\":{\"read\":\"desk.costs\","
    "\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"list\"]},"
    "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"line\",\"amount\",\"reason\"]},"
    "{\"id\":\"line\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Line\","
    "\"error\":{\"@path\":\"/form/faults/line\"},\"child\":\"line_in\"},"
    "{\"id\":\"line_in\",\"component\":\"TextField\",\"label\":\"Line\",\"value\":{\"@path\":\"/form/line\"}},"
    "{\"id\":\"amount\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Amount\","
    "\"error\":{\"@path\":\"/form/faults/amount\"},\"child\":\"amount_in\"},"
    "{\"id\":\"amount_in\",\"component\":\"MoneyInput\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"currency\":\"EUR\","
    "\"value\":{\"@path\":\"/form/amount\"}},"
    "{\"id\":\"reason\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Reason\","
    "\"error\":{\"@path\":\"/form/faults/reason\"},\"child\":\"reason_in\"},"
    "{\"id\":\"reason_in\",\"component\":\"TextField\",\"label\":\"Reason\",\"value\":{\"@path\":\"/form/reason\"}},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"lines\",\"save\"]},"
    "{\"id\":\"lines\",\"component\":\"Column\",\"children\":{\"path\":\"lines\",\"componentId\":\"line_t\"}},"
    "{\"id\":\"line_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":";

static const char form_doc_tail[] = "}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save the cost\"}]}";

static const char form_valid_event[] =
    "{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"},"
    "\"amount\":{\"@path\":\"/form/amount\"},\"reason\":{\"@path\":\"/form/reason\"}}}";

static rows_field form_columns[FORM_COLUMNS];
static rows_table form_table;
static face_look form_look;
static face_source form_source;
static screenblock_drawn form_drawn;
static pageblocks_part form_part;
static screendoc_read form_read;
static screendoc_rules form_rules;
static pageblocks_bound form_bound;
static char form_text[FORM_DOC_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char form_arena[PAGEBLOCKS_ARENA_BYTES];

static void form_prepare(const char *event) {
    core_buf_t out;
    memcpy(form_columns, form_base_columns, sizeof form_columns);
    form_table = (rows_table){.columns = form_columns, .lists = form_lists, .shape = FORM_SHAPE, .column_count = FORM_COLUMNS, .list_count = 1};
    form_look = (face_look){.read = "desk.costs", .thing = &form_table, .arguments = form_face_args, .argument_count = 1,
                            .way = FACE_COLLECT, .class = FACE_QUIET};
    form_source = (face_source){.name = "costs", .look = &form_look};
    CORE_BUF_START(&out, form_text);
    core_buf_put_str(&out, core_str_from_cstr(form_doc_head));
    core_buf_put_str(&out, core_str_from_cstr(event));
    core_buf_put_str(&out, core_str_from_cstr(form_doc_tail));
    form_drawn = (screenblock_drawn){.name = "costs_form", .document = core_buf_cstr(&out), .sources = &form_source, .number = 1, .source_count = 1};
    form_part = (pageblocks_part){.drawn = &form_drawn, .words = form_words};
    form_read = (screendoc_read){.name = "desk.costs", .table = &form_table, .says = "night_day", .arguments = form_doc_args, .argument_count = 1};
    form_rules = (screendoc_rules){.reads = &form_read, .presses = form_presses, .parameters = form_parameters,
                                   .read_count = 1, .press_count = 3, .parameter_count = 1, .moves = true};
}

static bool form_bind(void) {
    core_arena_t arena;
    if (!core_arena_init(&arena, form_arena, sizeof form_arena)) return false;
    bool good = pageblocks_bind(&form_bound, &form_part, &form_rules, &arena);
    return good && core_arena_used(&arena) == 0;
}

static void t_an_asked_form_in_a_row_takes_an_always_day(ctest_t *test) {
    form_prepare(form_valid_event);
    CHECK(test, form_bind() && !form_bound.sources[0].pressed);
    form_columns[0].class = ROWS_CLASS_OPEN;
    CHECK(test, form_bind() && !form_bound.sources[0].pressed);
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":\"2027-01-13\",\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, form_bind() && !form_bound.sources[0].pressed);
}

static void t_a_column_that_may_be_empty_is_still_refused(ctest_t *test) {
    form_prepare(form_valid_event);
    form_columns[1].rank = ROWS_RANK_WIDE;
    CHECK(test, !form_bind());
    form_columns[1].rank = ROWS_RANK_THING;
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"opt_day\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"id\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
}

static void t_a_wrong_kind_or_page_fact_is_still_refused(ctest_t *test) {
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"income\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"},"
                 "\"reason\":{\"@path\":\"night_day\"}}}");
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"/page/today\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
}

static void t_at_once_and_plain_actions_are_still_refused(ctest_t *test) {
    static const char press_event[] =
        "{\"name\":\"_press\",\"context\":{\"tap\":{\"@path\":\"tap\"},\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"}}}";
    form_prepare("{\"name\":\"desk.mark\",\"context\":{\"thing\":{\"@path\":\"thing\"},\"seen\":{\"@path\":\"seen\"}}}");
    CHECK(test, !form_bind());
    form_prepare(press_event);
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.open\",\"context\":{\"id\":{\"@path\":\"id\"}}}");
    CHECK(test, !form_bind());
}

CTEST_SUITE("pageblocks_bind_form",
            {"an_asked_form_in_a_row_takes_an_always_day", t_an_asked_form_in_a_row_takes_an_always_day},
            {"a_column_that_may_be_empty_is_still_refused", t_a_column_that_may_be_empty_is_still_refused},
            {"a_wrong_kind_or_page_fact_is_still_refused", t_a_wrong_kind_or_page_fact_is_still_refused},
            {"at_once_and_plain_actions_are_still_refused", t_at_once_and_plain_actions_are_still_refused})
