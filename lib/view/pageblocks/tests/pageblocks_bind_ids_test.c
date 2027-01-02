#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum {
    IDS_SHAPE = 1,
    IDS_OTHER_SHAPE = 2,
    IDS_COLUMNS = 12,
    IDS_BIT = 1 << 0,
    IDS_DAYS_BIT = 1 << 1,
    IDS_MONEY_BIT = 1 << 2,
    IDS_FIELDS_MAX = 32,
    IDS_LAST_FIELD = 31,
    IDS_AREA = 1,
    IDS_NOW = 1766750400,
    IDS_STEPS_MAX = 40,
    IDS_DOC_BYTES = 8192
};

static const rows_field ids_base_columns[IDS_COLUMNS] = {
    {.name = "id", .shape = IDS_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .label = "Item", .fact = "The item id"},
    {.name = "key_text", .shape = IDS_SHAPE, .key = 2, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Key", .fact = "The server key"},
    {.name = "wide_id", .shape = IDS_SHAPE, .key = 3, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .label = "Wide"},
    {.name = "thing_id", .shape = IDS_SHAPE, .key = 4, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .label = "Thing"},
    {.name = "signin_id", .shape = IDS_SHAPE, .key = 5, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_SIGNIN,
     .label = "Sign in"},
    {.name = "night_day", .shape = IDS_SHAPE, .key = 6, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Day", .fact = "The day"},
    {.name = "title", .shape = IDS_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Title"},
    {.name = "state", .shape = IDS_SHAPE, .key = 8, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "State", .states = "open done", .fact = "The state"},
    {.name = "amount", .shape = IDS_SHAPE, .key = 9, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Amount", .fact = "An amount"},
    {.name = "count", .shape = IDS_SHAPE, .key = 10, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Count", .fact = "A count"},
    {.name = "flag", .shape = IDS_SHAPE, .key = 11, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Flag"},
    {.name = "child_id", .shape = IDS_OTHER_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Child"},
};

static const rows_list ids_lists[] = {{.name = "sub", .shape = IDS_OTHER_SHAPE, .parent = IDS_SHAPE}};
static const char *const ids_takes[] = {"item", "date", "sum", "note"};
static const screendoc_press ids_presses[] = {
    {.name = "shop.update", .takes = ids_takes, .word = "Save item", .take_count = 1, .may_count = 3,
     .ids = IDS_BIT, .days = IDS_DAYS_BIT, .money = IDS_MONEY_BIT, .fields = true},
};
static const screendoc_parameter ids_parameters[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const face_argument ids_face_args[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
static const screendoc_argument ids_doc_args[] = {{.name = "night", .kind = SCREENDOC_ARGUMENT_NIGHT}};
static const pageblocks_words ids_words[] = {{.name = "Items", .area = "the shop", .calm = "No items."}};

static const char ids_doc_head[] =
    "{\"surfaceId\":\"shop_items\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Items\",\"icon\":\"edit\",\"sources\":{\"items\":{\"read\":\"shop.items\","
    "\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"form\",\"list\"]},"
    "{\"id\":\"form\",\"component\":\"Form\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"children\":[\"note\"]},"
    "{\"id\":\"note\",\"component\":\"FormItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Note\","
    "\"error\":{\"@path\":\"/form/faults/note\"},\"child\":\"note_in\"},"
    "{\"id\":\"note_in\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"/form/note\"}},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":";

static const char ids_doc_tail[] = "}},{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save item\"}]}";

static rows_field ids_columns[IDS_COLUMNS];
static rows_table ids_table;
static face_look ids_look;
static face_source ids_source;
static screenblock_drawn ids_drawn;
static pageblocks_part ids_part;
static screendoc_read ids_read;
static screendoc_rules ids_rules;
static pageblocks_bound ids_bound;
static char ids_text[IDS_DOC_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char ids_arena[PAGEBLOCKS_ARENA_BYTES];

static void ids_prepare(const char *event) {
    core_buf_t out;
    memcpy(ids_columns, ids_base_columns, sizeof ids_columns);
    ids_table = (rows_table){.columns = ids_columns, .lists = ids_lists, .shape = IDS_SHAPE, .column_count = IDS_COLUMNS, .list_count = 1};
    ids_look = (face_look){.read = "shop.items", .thing = &ids_table, .arguments = ids_face_args, .argument_count = 1,
                           .way = FACE_COLLECT, .class = FACE_QUIET};
    ids_source = (face_source){.name = "items", .look = &ids_look};
    CORE_BUF_START(&out, ids_text);
    core_buf_put_str(&out, core_str_from_cstr(ids_doc_head));
    core_buf_put_str(&out, core_str_from_cstr(event));
    core_buf_put_str(&out, core_str_from_cstr(ids_doc_tail));
    ids_drawn = (screenblock_drawn){.name = "shop_items", .document = core_buf_cstr(&out), .sources = &ids_source, .number = 1, .source_count = 1};
    ids_part = (pageblocks_part){.drawn = &ids_drawn, .words = ids_words};
    ids_read = (screendoc_read){.name = "shop.items", .table = &ids_table, .says = "title", .arguments = ids_doc_args, .argument_count = 1};
    ids_rules = (screendoc_rules){.reads = &ids_read, .presses = ids_presses, .parameters = ids_parameters,
                                  .read_count = 1, .press_count = 1, .parameter_count = 1, .moves = true};
}

static bool ids_bind(void) {
    core_arena_t arena;
    if (!core_arena_init(&arena, ids_arena, sizeof ids_arena)) return false;
    return pageblocks_bind(&ids_bound, &ids_part, &ids_rules, &arena) && core_arena_used(&arena) == 0;
}

static bool ids_bind_rights(uint8_t need_kind) {
    static const screenblock_read_need reads[] = {{.read = "shop.items", .need = {.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL}}};
    static screenblock_need classes[SCREENBLOCK_CLASSES];
    static char reasons[SCREENDOC_REASONS_BYTES];
    const screenblock_rights rights = {.reads = reads, .classes = classes, .read_count = 1, .class_count = SCREENBLOCK_CLASSES};
    const screenblock_need need = {.kind = need_kind, .rule = SCREENBLOCK_ALL};
    core_arena_t arena;
    core_buf_t why;
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) {
        classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    classes[ROWS_CLASS_PAY - 1] = (screenblock_need){.kind = SCREENBLOCK_OWNER, .rule = SCREENBLOCK_ALL};
    CORE_BUF_START(&why, reasons);
    const pageblocks_binding binding = {.documents = &ids_rules, .rights = &rights, .arena = &arena, .why = &why};
    return core_arena_init(&arena, ids_arena, sizeof ids_arena) && pageblocks_bind_why(&ids_bound, &ids_part, &need, &binding);
}

static void t_always_id_and_key_text_pass(ctest_t *test) {
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}");
    CHECK(test, ids_bind() && !ids_bound.sources[0].pressed);
    CHECK(test, (ids_bound.sources[0].classes & (UINT32_C(1) << ROWS_CLASS_PAY)) != 0);
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"key_text\"},\"note\":{\"@path\":\"/form/note\"}}}");
    CHECK(test, ids_bind() && !ids_bound.sources[0].pressed);
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"id\"},\"date\":{\"@path\":\"night_day\"},"
                "\"note\":{\"@path\":\"/form/note\"}}}");
    CHECK(test, ids_bind() && !ids_bound.sources[0].pressed);
}

static void t_non_always_and_signin_ids_are_refused(ctest_t *test) {
    static const char *const bad_events[] = {
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"wide_id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"thing_id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"signin_id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"child_id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"/page/today\"},\"note\":{\"@path\":\"/form/note\"}}}",
    };
    for (size_t index = 0; index < sizeof bad_events / sizeof *bad_events; index++) {
        ids_prepare(bad_events[index]);
        CHECK(test, !ids_bind());
    }
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}");
    ids_columns[0].class = ROWS_CLASS_SIGNIN;
    CHECK(test, !ids_bind());
}

static void t_wrong_kinds_and_mismatched_masks_are_refused(ctest_t *test) {
    static const char *const bad_events[] = {
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"title\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"state\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"night_day\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"amount\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"count\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"flag\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":\"x\",\"date\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":\"x\",\"sum\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}",
        "{\"name\":\"shop.update\",\"context\":{\"item\":\"x\",\"note\":{\"@path\":\"id\"}}}",
    };
    for (size_t index = 0; index < sizeof bad_events / sizeof *bad_events; index++) {
        ids_prepare(bad_events[index]);
        CHECK(test, !ids_bind());
    }
}

static void t_overlap_and_last_field_bit_are_checked(ctest_t *test) {
    static const char *const full_takes[IDS_FIELDS_MAX] = {
        "f00", "f01", "f02", "f03", "f04", "f05", "f06", "f07", "f08", "f09", "f10", "f11", "f12", "f13", "f14", "f15",
        "f16", "f17", "f18", "f19", "f20", "f21", "f22", "f23", "f24", "f25", "f26", "f27", "f28", "f29", "note", "item",
    };
    screendoc_press press = ids_presses[0];
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}");
    press.days |= IDS_BIT;
    ids_rules.presses = &press;
    CHECK(test, !ids_bind());
    press = ids_presses[0];
    press.money |= IDS_BIT;
    CHECK(test, !ids_bind());
    press = (screendoc_press){.name = "shop.update", .takes = full_takes, .word = "Save item", .take_count = 1,
                              .may_count = IDS_LAST_FIELD, .ids = UINT32_C(1) << IDS_LAST_FIELD, .fields = true};
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"f00\":\"a\",\"item\":{\"@path\":\"id\"}}}");
    ids_rules.presses = &press;
    CHECK(test, ids_bind() && !ids_bound.sources[0].pressed);
}

typedef struct ids_run_state {
    pageblocks look;
    pageblocks_ask ask;
    may_asking asking;
    may_person person;
    uint32_t calls;
    char lines[PAGEBLOCKS_LINES_BYTES];
    unsigned char arena[PAGEBLOCKS_ARENA_BYTES];
} ids_run_state;

static ids_run_state ids_run;
static screenblock_need ids_run_classes[SCREENBLOCK_CLASSES];

static void ids_fill_row(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, IDS_SHAPE);
    rows_text(builder, 1, core_str_from_cstr("item-1"));
    rows_text(builder, 7, core_str_from_cstr("Row one"));
}

static bool ids_run_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    ids_run_state *state = context;
    if (ask->asking == NULL) return false;
    *moment = (pageblocks_moment){.store = 1, .now_ms = 1, .now_s = IDS_NOW, .person = state->person};
    return true;
}

static pageblocks_found ids_run_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    (void)context;
    (void)ask;
    if (address == NULL) return PAGEBLOCKS_NO_PAGE;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Items"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &ids_bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Items")};
    plan->values[0] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = core_str_from_cstr("2027-01-13")};
    plan->block_count = 1;
    plan->value_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state ids_run_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    ids_run_state *state = context;
    rows_reply reply = {.fill = ids_fill_row, .table = source->look->thing, .classes_left_out = source->classes_left_out};
    (void)ask;
    state->calls++;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes) ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static void ids_make_classes(void) {
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) {
        ids_run_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    }
    ids_run_classes[ROWS_CLASS_PAY - 1] = (screenblock_need){.kind = SCREENBLOCK_AREA, .rule = SCREENBLOCK_ALL, .term_count = 1,
                                                             .terms = {{.area = IDS_AREA, .level = SCREENBLOCK_SEE}}};
}

static void ids_make_ask(bool with_pay) {
    ids_run.person = (may_person){.person = 1, .flags = MAY_IS_ACTIVE, .count = with_pay ? 1 : 0, .rights = {{.area = IDS_AREA, .level = MAY_SEE}}};
    ids_run.asking = (may_asking){.person = &ids_run.person, .now_s = IDS_NOW, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    ids_run.ask = (pageblocks_ask){.asking = &ids_run.asking, .address = core_str_from_cstr("/night/2027-01-13"), .now_utc = IDS_NOW};
    ids_run.calls = 0;
}

static pageblocks_turn ids_turns(const pageblocks_asks *asks) {
    core_buf_t out;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    CORE_BUF_START(&out, ids_run.lines);
    if (!pageblocks_open(&ids_run.look, ids_run.arena, sizeof ids_run.arena) || !pageblocks_begin(&ids_run.look, &ids_run.ask, asks)) {
        return PAGEBLOCKS_BROKEN;
    }
    for (uint32_t step = 0; step < IDS_STEPS_MAX && (turn == PAGEBLOCKS_MORE || turn == PAGEBLOCKS_WAITS); step++) {
        turn = pageblocks_step(&ids_run.look, &out);
    }
    return turn;
}

static pageblocks_turn ids_execute(bool with_pay) {
    static const pageaddress_row addresses[] = {{.name = "/night/{night}", .pattern = "/night/{night}", .title = "Items", .thing = "items"}};
    static const may_area areas[] = {{.number = IDS_AREA, .armed = 1, .name = "pay", .says = "Pay", .no_see = "no", .no_change = "no"}};
    static const may_areas area_list = {.rows = areas, .count = 1};
    static const may_need need_rows[] = {{.action = "shop.items", .kind = MAY_BASIC, .rule = MAY_ALL}};
    static const may_need *const need_parts[] = {need_rows};
    static const size_t need_counts[] = {1};
    static const may_argument_row arguments[] = {{.action = "shop.items", .argument = "night"}};
    static const may_needs needs = {.parts = need_parts, .part_counts = need_counts, .part_count = 1,
                                    .areas = &area_list, .arguments = arguments, .argument_count = 1};
    static const char *const words[SCREENBLOCK_CLASSES] = {"this", "team", "pay", "money", "guests", "contact", "notes", "accounts", "keys"};
    static const pageblocks_asks_ops ops = {.now = ids_run_now, .plan = ids_run_plan, .read = ids_run_read};
    const pageblocks_rules rules = {.addresses = addresses, .address_count = 1, .documents = &ids_rules, .needs = &needs,
                                    .classes = ids_run_classes, .class_words = words};
    const pageblocks_asks asks = {.context = &ids_run, .ops = &ops, .rules = &rules};
    ids_make_classes();
    ids_make_ask(with_pay);
    return ids_turns(&asks);
}

static void t_rights_and_runtime_denial_for_pay_id(ctest_t *test) {
    ids_prepare("{\"name\":\"shop.update\",\"context\":{\"item\":{\"@path\":\"id\"},\"note\":{\"@path\":\"/form/note\"}}}");
    CHECK(test, !ids_bind_rights(SCREENBLOCK_BASIC));
    CHECK(test, ids_bind_rights(SCREENBLOCK_OWNER));
    CHECK(test, ids_bind());
    CHECK_EQ_U64(test, ids_execute(false), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, ids_run.calls, 0);
    CHECK(test, strstr(ids_run.lines, "Save item") == NULL);
    CHECK_EQ_U64(test, ids_execute(true), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, ids_run.calls, 1);
    CHECK(test, strstr(ids_run.lines, "Save item") != NULL);
}

CTEST_SUITE("pageblocks_bind_ids",
            {"always_id_and_key_text_pass", t_always_id_and_key_text_pass},
            {"non_always_and_signin_ids_are_refused", t_non_always_and_signin_ids_are_refused},
            {"wrong_kinds_and_mismatched_masks_are_refused", t_wrong_kinds_and_mismatched_masks_are_refused},
            {"overlap_and_last_field_bit_are_checked", t_overlap_and_last_field_bit_are_checked},
            {"rights_and_runtime_denial_for_pay_id", t_rights_and_runtime_denial_for_pay_id})
