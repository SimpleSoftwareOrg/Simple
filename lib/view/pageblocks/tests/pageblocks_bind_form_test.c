#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum {
    FORM_SHAPE = 1,
    FORM_LINE_SHAPE = 2,
    FORM_COLUMNS = 11,
    FORM_DAYS_BIT = 1 << 1,
    FORM_MONEY_BIT = 1 << 2,
    FORM_FIELDS_MAX = 32,
    FORM_LAST_FIELD = 31,
    FORM_AREA = 1,
    FORM_NOW = 1766750400,
    FORM_DAY = 20831,
    FORM_STEPS_MAX = 40,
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
    {.name = "amount_col", .shape = FORM_SHAPE, .key = 9, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Amount", .fact = "An amount"},
    {.name = "count_col", .shape = FORM_SHAPE, .key = 10, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Count", .fact = "A count"},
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

static const char *const form_full_takes[FORM_FIELDS_MAX] = {
    "f00", "f01", "f02", "f03", "f04", "f05", "f06", "f07", "f08", "f09", "f10", "f11", "f12", "f13", "f14", "f15",
    "f16", "f17", "f18", "f19", "f20", "f21", "f22", "f23", "f24", "f25", "f26", "f27", "f28", "f29", "line", "date",
};

static bool form_bind_document(const char *document) {
    core_arena_t arena;
    form_drawn.document = document;
    return core_arena_init(&arena, form_arena, sizeof form_arena) && pageblocks_bind(&form_bound, &form_part, &form_rules, &arena);
}

static bool form_bind_rights(uint8_t need_kind) {
    static const screenblock_read_need reads[] = {{.read = "desk.costs", .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL}}};
    static screenblock_need classes[SCREENBLOCK_CLASSES];
    static char reasons[SCREENDOC_REASONS_BYTES];
    const screenblock_rights rights = {.reads = reads, .classes = classes, .read_count = 1, .class_count = SCREENBLOCK_CLASSES};
    const screenblock_need need = {.kind = need_kind, .rule = SCREENBLOCK_ALL};
    core_arena_t arena;
    core_buf_t why;
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    classes[ROWS_CLASS_PAY - 1] = (screenblock_need){.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL};
    CORE_BUF_START(&why, reasons);
    const pageblocks_binding binding = {.documents = &form_rules, .rights = &rights, .arena = &arena, .why = &why};
    return core_arena_init(&arena, form_arena, sizeof form_arena) && pageblocks_bind_why(&form_bound, &form_part, &need, &binding);
}

static void t_money_number_signin_and_overlap_are_refused(ctest_t *test) {
    screendoc_press presses[1];
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"amount_col\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"count_col\"},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare(form_valid_event);
    form_columns[1].class = ROWS_CLASS_SIGNIN;
    CHECK(test, !form_bind());
    form_columns[1].class = ROWS_CLASS_PAY;
    presses[0] = form_presses[0];
    presses[0].money |= FORM_DAYS_BIT;
    form_rules.presses = presses;
    form_rules.press_count = 1;
    CHECK(test, !form_bind());
}

static void t_bind_why_checks_rights_for_the_day_column(ctest_t *test) {
    form_prepare(form_valid_event);
    CHECK(test, !form_bind_rights(SCREENBLOCK_BASIC));
    CHECK(test, form_bind_rights(SCREENBLOCK_OWNER));
}

typedef struct form_run_state {
    pageblocks look;
    pageblocks_ask ask;
    may_asking asking;
    may_person person;
    uint32_t calls;
    char lines[PAGEBLOCKS_LINES_BYTES];
    unsigned char arena[PAGEBLOCKS_ARENA_BYTES];
} form_run_state;

static form_run_state form_run;
static screenblock_need form_run_classes[SCREENBLOCK_CLASSES];

static void form_fill_row(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, FORM_SHAPE);
    rows_text(builder, 1, core_str_from_cstr("2027-01-13"));
    rows_signed(builder, 2, FORM_DAY);
}

static bool form_run_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    form_run_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = FORM_NOW, .person = state->person};
    return true;
}

static pageblocks_found form_run_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    (void)context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Costs"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &form_bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Costs")};
    plan->values[0] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = core_str_from_cstr("2027-01-13")};
    plan->block_count = 1;
    plan->value_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state form_run_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    form_run_state *state = context;
    rows_reply reply = {.fill = form_fill_row, .table = source->look->thing, .classes_left_out = source->classes_left_out};
    (void)ask;
    state->calls++;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes) ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_turn form_run_loop(const pageblocks_asks *asks, bool with_pay) {
    core_buf_t out;
    form_run.person = (may_person){.person = 1, .flags = MAY_IS_ACTIVE, .count = with_pay ? 1 : 0, .rights = {{.area = FORM_AREA, .level = MAY_SEE}}};
    form_run.asking = (may_asking){.person = &form_run.person, .now_s = FORM_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    form_run.ask = (pageblocks_ask){.asking = &form_run.asking, .address = core_str_from_cstr("/night/2027-01-13"), .now_utc = FORM_NOW};
    form_run.calls = 0;
    CORE_BUF_START(&out, form_run.lines);
    if (!pageblocks_open(&form_run.look, form_run.arena, sizeof form_run.arena) || !pageblocks_begin(&form_run.look, &form_run.ask, asks)) {
        return PAGEBLOCKS_BROKEN;
    }
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; step < FORM_STEPS_MAX && (turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS); step++) {
        turn = pageblocks_step(&form_run.look, &out);
    }
    return turn;
}

static const pageaddress_row form_run_addresses[] = {
    {.name = "/night/{night}", .pattern = "/night/{night}", .title = "Costs", .thing = "costs"},
};
static const may_area form_run_areas[] = {
    {.number = FORM_AREA, .armed = 1, .name = "pay", .says = "Pay", .no_see = "no", .no_change = "no"},
};
static const may_areas form_run_area_list = {.rows = form_run_areas, .count = 1};
static const may_need form_run_need_rows[] = {{.action = "desk.costs", .kind = MAY_BASIC, .rule = MAY_ALL}};
static const may_need *const form_run_need_parts[] = {form_run_need_rows};
static const size_t form_run_need_counts[] = {1};
static const may_argument_row form_run_arguments[] = {{.action = "desk.costs", .argument = "night"}};
static const may_needs form_run_needs = {.parts = form_run_need_parts, .part_counts = form_run_need_counts, .part_count = 1,
                                         .areas = &form_run_area_list, .arguments = form_run_arguments, .argument_count = 1};
static const char *const form_run_class_words[SCREENBLOCK_CLASSES] = {
    "this", "team", "pay", "money", "guests", "contact", "notes", "accounts", "keys",
};

static pageblocks_turn form_execute(bool with_pay) {
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) {
        form_run_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    form_run_classes[ROWS_CLASS_PAY - 1] = (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL, .term_count = 1,
                                                              .terms = {{.area = FORM_AREA, .level = SCREENBLOCK_SEE}}};
    const pageblocks_rules rules = {.addresses = form_run_addresses, .address_count = 1, .documents = &form_rules, .needs = &form_run_needs,
                                    .classes = form_run_classes, .class_words = form_run_class_words};
    static const pageblocks_asks_ops ops = {.now = form_run_now, .plan = form_run_plan, .read = form_run_read};
    const pageblocks_asks asks = {.context = &form_run, .ops = &ops, .rules = &rules};
    return form_run_loop(&asks, with_pay);
}

static void t_closed_day_column_denies_the_source_and_hides_the_button(ctest_t *test) {
    form_prepare(form_valid_event);
    CHECK(test, form_bind());
    CHECK(test, (form_bound.sources[0].classes & (UINT32_C(1) << ROWS_CLASS_PAY)) != 0);
    CHECK_EQ_U64(test, form_execute(false), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, form_run.calls, 0);
    CHECK(test, strstr(form_run.lines, "You do not have access to the money.") != NULL && strstr(form_run.lines, "Save the cost") == NULL);
    CHECK_EQ_U64(test, form_execute(true), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, form_run.calls, 1);
    CHECK(test, strstr(form_run.lines, "Save the cost") != NULL);
}

static const char *form_build(const char *sources, const char *rows_part) {
    static const char head[] =
        "{\"surfaceId\":\"costs_form\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":"
        "{\"simple_screen\":{\"title\":\"Costs\",\"icon\":\"edit\",\"sources\":{";
    static const char middle[] =
        "}}}},\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"list\"]},"
        "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"line\"]},"
        "{\"id\":\"line\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Line\","
        "\"error\":{\"@path\":\"/form/faults/line\"},\"child\":\"line_in\"},"
        "{\"id\":\"line_in\",\"component\":\"TextField\",\"label\":\"Line\",\"value\":{\"@path\":\"/form/line\"}},";
    core_buf_t out;
    CORE_BUF_START(&out, form_text);
    core_buf_put_str(&out, core_str_from_cstr(head));
    core_buf_put_str(&out, core_str_from_cstr(sources));
    core_buf_put_str(&out, core_str_from_cstr(middle));
    core_buf_put_str(&out, core_str_from_cstr(rows_part));
    core_buf_put_str(&out, core_str_from_cstr("]}"));
    return core_buf_cstr(&out);
}

static const char form_one_src[] = "\"costs\":{\"read\":\"desk.costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}";
static const char form_two_src[] =
    "\"costs\":{\"read\":\"desk.costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1},"
    "\"more\":{\"read\":\"desk.costs\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}";

static void t_bad_context_entries_and_inner_button_are_refused(ctest_t *test) {
    static const char inner[] =
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"lines\"]},"
        "{\"id\":\"lines\",\"component\":\"Column\",\"children\":{\"path\":\"lines\",\"componentId\":\"line_t\"}},"
        "{\"id\":\"line_t\",\"component\":\"Column\",\"children\":[\"save\"]},"
        "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
        "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
        "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save the cost\"}";
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":{\"@path\":\"night_day\",\"extra\":1},\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"date\":[\"night_day\"],\"line\":{\"@path\":\"/form/line\"}}}");
    CHECK(test, !form_bind());
    form_prepare(form_valid_event);
    CHECK(test, !form_bind_document(form_build(form_one_src, inner)));
}

static void t_field_index_31_works_only_for_always_day(ctest_t *test) {
    screendoc_press press = {.name = "desk.set_cost", .takes = form_full_takes, .word = "Save the cost", .take_count = 1,
                             .may_count = FORM_LAST_FIELD, .days = UINT32_C(1) << FORM_LAST_FIELD, .fields = true};
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"f00\":\"a\",\"date\":{\"@path\":\"night_day\"}}}");
    form_rules.presses = &press;
    form_rules.press_count = 1;
    CHECK(test, form_bind() && !form_bound.sources[0].pressed);
    press.days = 0;
    CHECK(test, !form_bind());
    press.days = UINT32_C(1) << FORM_LAST_FIELD;
    form_prepare("{\"name\":\"desk.set_cost\",\"context\":{\"f00\":\"a\",\"date\":{\"@path\":\"opt_day\"}}}");
    form_rules.presses = &press;
    form_rules.press_count = 1;
    CHECK(test, !form_bind());
}

static void form_dummy_join(rows *builder, const void *subject) {
    (void)builder;
    (void)subject;
}

static const char form_two_lists_good[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"one\",\"two\"]},"
    "{\"id\":\"one\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"t_a\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_a\",\"component\":\"Text\",\"text\":\"Save the cost\"},"
    "{\"id\":\"two\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row_b\"}},"
    "{\"id\":\"row_b\",\"component\":\"Button\",\"child\":\"t_b\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_b\",\"component\":\"Text\",\"text\":\"Save the cost\"}";
static const char form_two_lists_bad[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"one\",\"two\"]},"
    "{\"id\":\"one\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"t_a\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_a\",\"component\":\"Text\",\"text\":\"Save the cost\"},"
    "{\"id\":\"two\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row_b\"}},"
    "{\"id\":\"row_b\",\"component\":\"Button\",\"child\":\"t_b\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"opt_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_b\",\"component\":\"Text\",\"text\":\"Save the cost\"}";
static const char form_two_sources_good[] =
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":[\"one\",\"two\"]},"
    "{\"id\":\"one\",\"component\":\"Column\",\"children\":{\"path\":\"/costs/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"t_a\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_a\",\"component\":\"Text\",\"text\":\"Save the cost\"},"
    "{\"id\":\"two\",\"component\":\"Column\",\"children\":{\"path\":\"/more/rows\",\"componentId\":\"row_b\"}},"
    "{\"id\":\"row_b\",\"component\":\"Button\",\"child\":\"t_b\",\"action\":{\"event\":{\"name\":\"desk.set_cost\","
    "\"context\":{\"date\":{\"@path\":\"night_day\"},\"line\":{\"@path\":\"/form/line\"}}}}},"
    "{\"id\":\"t_b\",\"component\":\"Text\",\"text\":\"Save the cost\"}";
static const face_given form_join_given[] = {{.argument = "night", .parameter = "night"}};
static const pageblocks_words form_words_two[] = {
    {.name = "Costs", .area = "the money", .calm = "No costs."},
    {.name = "More", .area = "the money", .calm = "No more."},
};

static void t_two_lists_in_one_block_are_both_checked(ctest_t *test) {
    form_prepare(form_valid_event);
    CHECK(test, form_bind_document(form_build(form_one_src, form_two_lists_good)) && !form_bound.sources[0].pressed);
    CHECK(test, !form_bind_document(form_build(form_one_src, form_two_lists_bad)));
}

static void t_two_sources_and_joined_block(ctest_t *test) {
    face_source sources[2];
    form_prepare(form_valid_event);
    sources[0] = (face_source){.name = "costs", .look = &form_look};
    sources[1] = (face_source){.name = "more", .look = &form_look};
    form_drawn.sources = sources;
    form_drawn.source_count = 2;
    form_part.words = form_words_two;
    CHECK(test, form_bind_document(form_build(form_two_src, form_two_sources_good)) && !form_bound.sources[0].pressed && !form_bound.sources[1].pressed);
    form_prepare(form_valid_event);
    sources[0] = (face_source){.name = "costs", .look = &form_look, .given = form_join_given, .given_count = 1};
    form_drawn.sources = sources;
    form_drawn.join = form_dummy_join;
    form_drawn.joined = &form_table;
    CHECK(test, form_bind() && !form_bound.sources[0].pressed);
}

CTEST_SUITE("pageblocks_bind_form",
            {"an_asked_form_in_a_row_takes_an_always_day", t_an_asked_form_in_a_row_takes_an_always_day},
            {"a_column_that_may_be_empty_is_still_refused", t_a_column_that_may_be_empty_is_still_refused},
            {"a_wrong_kind_or_page_fact_is_still_refused", t_a_wrong_kind_or_page_fact_is_still_refused},
            {"at_once_and_plain_actions_are_still_refused", t_at_once_and_plain_actions_are_still_refused},
            {"money_number_signin_and_overlap_are_refused", t_money_number_signin_and_overlap_are_refused},
            {"bind_why_checks_rights_for_the_day_column", t_bind_why_checks_rights_for_the_day_column},
            {"closed_day_column_denies_the_source_and_hides_the_button", t_closed_day_column_denies_the_source_and_hides_the_button},
            {"bad_context_entries_and_inner_button_are_refused", t_bad_context_entries_and_inner_button_are_refused},
            {"field_index_31_works_only_for_always_day", t_field_index_31_works_only_for_always_day},
            {"two_lists_in_one_block_are_both_checked", t_two_lists_in_one_block_are_both_checked},
            {"two_sources_and_joined_block", t_two_sources_and_joined_block})
