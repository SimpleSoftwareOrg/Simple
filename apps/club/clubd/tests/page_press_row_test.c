#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/night_set_cost_form.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/page_screens_kit.h"
#include "apps/club/face/pages.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screendoc/screendoc.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"

enum { ROW_TEXT_BYTES = 16384, ROW_NIGHT_DAY = 20831, ROW_AMOUNT_CENTS = 6000, ROW_FIELDS = 5, ROW_COLUMNS_MAX = 64 };

typedef struct row_field {
    const char *path;
    const char *json;
} row_field;

static const char ROW_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=screens,knowhow,money\n";
static const char ROW_HEAD[] =
    "{\"surfaceId\":\"night_set_cost\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":"
    "{\"simple_screen\":{\"title\":\"Enter\",\"icon\":\"edit\",\"sources\":{\"costs\":{\"read\":\"money.night_costs\","
    "\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":";
static const char ROW_PAGE[] =
    "{\"name\":\"money_night\",\"title\":\"Night\",\"address\":\"/night/{night}/money\",\"parent\":\"night\",\"thing\":\"money_night\","
    "\"need\":[\"owner\"],\"blocks\":[{\"block\":\"night_set_cost\"}]}";
static const char ROW_LOOK_ADDRESS[] = "/look?at=/night/2027-01-13/money&wide=1280&line=80";

static const row_field row_valid[ROW_FIELDS] = {
    {"night_day", "\"2027-01-13\""},
    {"/form/line", "\"Cleaning\""},
    {"/form/amount", "6000"},
    {"/form/paid", "\"cash\""},
    {"/form/reason", "\"Mop and soap\""},
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char row_arena[SCREENDOC_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char row_check_arena[PAGEBLOCKS_ARENA_BYTES];
static char row_text[ROW_TEXT_BYTES];
static char row_compact[ROW_TEXT_BYTES];
static char row_body[PAGE_ASK_BODY_MAX];
static screendoc row_doc;
static pageblocks_bound row_bound;

static const json_value_t *row_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static const json_value_t *row_root(void) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    CORE_ARENA_START(&arena, row_arena);
    return json_parse(&arena, core_str_from_cstr((const char *)night_set_cost_form), NULL, (json_output_t){&root, NULL}) == JSON_OK ? root : NULL;
}

static const char *row_build_document(const json_value_t *parts) {
    core_buf_t text;
    CORE_BUF_START(&text, row_text);
    core_buf_put_str(&text, core_str_from_cstr(ROW_HEAD));
    if (!json_write(&text, parts)) return "";
    core_buf_put_char(&text, '}');
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

static const char *row_judged(const char *document) {
    static char reasons[SCREENDOC_REASONS_BYTES];
    core_buf_t said;
    core_arena_t arena;
    CORE_BUF_START(&said, reasons);
    CORE_ARENA_START(&arena, row_check_arena);
    const screendoc_input input = {.text = core_str_from_cstr(document), .screen = core_str_from_cstr("night_set_cost"),
                                   .rules = &club_documents, .arena = &arena};
    return screendoc_check(&row_doc, &input, &said) ? "" : core_buf_cstr(&said);
}

static uint32_t row_read_index(const char *name) {
    uint32_t index = 0;
    while (index < club_documents.read_count && strcmp(club_documents.reads[index].name, name) != 0) index++;
    return index;
}

static bool row_bind_table(const char *document, const rows_table *table) {
    static const face_argument face_args[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
    static const pageblocks_words words[] = {{.name = "Costs", .area = "the money", .calm = "No costs."}};
    const face_look look = {.read = "money.night_costs", .thing = table, .arguments = face_args, .argument_count = 1,
                            .way = FACE_COLLECT, .class = FACE_QUIET};
    const face_source source = {.name = "costs", .look = &look};
    const screenblock_drawn drawn = {.name = "night_set_cost", .document = document, .sources = &source, .number = 1, .source_count = 1};
    const pageblocks_part part = {.drawn = &drawn, .words = words};
    uint32_t read_index = row_read_index("money.night_costs");
    if (read_index == club_documents.read_count) return false;
    screendoc_read read = club_documents.reads[read_index];
    read.table = table;
    screendoc_rules rules = club_documents;
    rules.reads = &read;
    rules.read_count = 1;
    core_arena_t arena;
    CORE_ARENA_START(&arena, row_check_arena);
    return pageblocks_bind(&row_bound, &part, &rules, &arena);
}

static const char *row_replaced(const char *document, const char *old, const char *fresh) {
    static char edited[ROW_TEXT_BYTES];
    core_buf_t out;
    core_str_t before = {0};
    core_str_t after = {0};
    CORE_BUF_START(&out, edited);
    if (!core_str_split_once(core_str_from_cstr(document), core_str_from_cstr(old), &before, &after)) return "";
    core_buf_put_str(&out, before);
    core_buf_put_str(&out, core_str_from_cstr(fresh));
    core_buf_put_str(&out, after);
    return core_buf_overflow(&out) ? "" : core_buf_cstr(&out);
}

static const json_value_t *row_event(void) {
    const json_value_t *parts = row_get(row_root(), "document");
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *event = row_get(row_get(json_at(parts, index), "action"), "event");
        if (event != NULL) return event;
    }
    return NULL;
}

static const char *row_value_of(const row_field *fields, core_str_t path) {
    for (uint32_t index = 0; index < ROW_FIELDS; index++) {
        if (core_str_eq(core_str_from_cstr(fields[index].path), path)) return fields[index].json;
    }
    return "null";
}

static bool row_put_field(core_buf_t *body, core_str_t key, const json_value_t *item, const row_field *fields) {
    core_str_t text = {0};
    core_buf_put_char(body, '"');
    core_buf_put_str(body, key);
    core_buf_put_str(body, core_str_from_cstr("\":"));
    if (json_get_str(row_get(item, "@path"), &text)) {
        core_buf_put_str(body, core_str_from_cstr(row_value_of(fields, text)));
        return true;
    }
    return json_write(body, item);
}

static const char *row_press(const row_field *fields) {
    const json_value_t *event = row_event();
    const json_value_t *context = row_get(event, "context");
    core_str_t text = {0};
    core_buf_t body;
    CORE_BUF_START(&body, row_body);
    if (!json_get_str(row_get(event, "name"), &text)) return "";
    core_buf_put_str(&body, core_str_from_cstr("{\"tap\":\""));
    core_buf_put_str(&body, text);
    core_buf_put_str(&body, core_str_from_cstr("\",\"fields\":{"));
    for (size_t index = 0; index < json_len(context); index++) {
        if (index > 0) core_buf_put_char(&body, ',');
        if (!row_put_field(&body, json_key_at(context, index), json_at(context, index), fields)) return "";
    }
    core_buf_put_str(&body, core_str_from_cstr("},\"number\":\"cccccccccccccccccccccccccccccccc\"}"));
    return core_buf_overflow(&body) ? "" : core_buf_cstr(&body);
}

static const costs_book *row_book(void) {
    uint32_t bytes = 0;
    const costs_book *book = hostsim_state(&clubd_kit_sim, CLUB_MONEY, "money.costs", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static bool row_nothing_written(void) {
    const costs_book *book = row_book();
    return book != NULL && book->n_entries == 0 && page_ask_in_log(MCP_PRESS_ASKED) == 0;
}

static bool row_stage(void) {
    core_buf_t out;
    CORE_BUF_START(&out, row_compact);
    if (!json_write(&out, row_root()) || core_buf_overflow(&out)) return false;
    return page_ask_start(ROW_ON) &&
           keys_kit_call("caller01", "money",
                         "\"action\":\"add_cost_line\",\"name\":\"Cleaning\",\"how\":\"per_night\",\"confirm\":true,\"seen\":0") &&
           keys_kit_call("caller01", "money",
                         "\"action\":\"add_cost_line\",\"name\":\"Door lamps\",\"how\":\"per_night\",\"confirm\":true,\"seen\":0") &&
           page_screens_try("block", "night_set_cost", core_buf_cstr(&out)) && page_screens_keep(1) &&
           page_screens_try("page", "money_night", ROW_PAGE) && page_screens_keep(2);
}

static void t_night_set_cost_is_checked_bound_drawn_and_saved(ctest_t *test) {
    const char *document = row_build_document(row_get(row_root(), "document"));
    CHECK_EQ_STR(test, row_judged(document), "");
    CHECK(test, row_bind_table(document, &view_costs_sheet_night_table) && !row_bound.sources[0].pressed);
    CHECK(test, row_stage());
    clubd_kit_sim.client_count = 0;
    CHECK_EQ_U64(test, page_kit_get(ROW_LOOK_ADDRESS, "page01"), 200);
    CHECK(test, page_kit_says("\"name\":\"money.set_cost\"") && page_kit_says("\"date\":{\"@path\":\"night_day\"}"));
    CHECK(test, page_kit_says("/form/line\"") && page_kit_says("\"night_day\":\"2027-01-13\"") && page_kit_says("Save the cost"));
    CHECK_EQ_U64(test, page_ask_send(row_press(row_valid), "page01"), 200);
    CHECK(test, page_kit_says("\"title\":\"Save the cost?\"") && page_kit_says("\"Date: 2027-01-13\""));
    CHECK(test, page_kit_says("\"Line: Cleaning\"") && page_kit_says("\"Amount: 60.00 euro\"") && page_kit_says("\"Paid: cash\""));
    CHECK(test, page_kit_says("\"Reason: Mop and soap\"") && page_kit_says("\"yes\":\"Save the cost\"") && row_nothing_written());
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    const costs_entry *entry = costs_entered(row_book(), &(costs_place){.line = 1, .day = ROW_NIGHT_DAY});
    CHECK(test, entry != NULL && entry->said.amount_cents == ROW_AMOUNT_CENTS && entry->said.paid == MONEY_COSTS_PAID_CASH && entry->said.vat == 0);
    CHECK(test, entry != NULL && core_str_eq((core_str_t){entry->reason, entry->said.reason_bytes}, core_str_from_cstr("Mop and soap")));
}

static void t_missing_amount_or_unknown_line_or_non_owner_changes_nothing(ctest_t *test) {
    static const row_field no_amount[ROW_FIELDS] = {
        {"night_day", "\"2027-01-13\""}, {"/form/line", "\"Cleaning\""}, {"/form/amount", "null"},
        {"/form/paid", "\"cash\""}, {"/form/reason", "\"Mop\""}};
    static const row_field bad_line[ROW_FIELDS] = {
        {"night_day", "\"2027-01-13\""}, {"/form/line", "\"No such line\""}, {"/form/amount", "6000"},
        {"/form/paid", "\"bank\""}, {"/form/reason", "\"Mop\""}};
    CHECK(test, row_stage());
    CHECK_EQ_U64(test, page_ask_send(row_press(no_amount), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"not_done\"") && page_kit_says("give amount"));
    CHECK_EQ_U64(test, page_ask_send(row_press(bad_line), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"not_done\"") && row_nothing_written());
    CHECK_EQ_U64(test, page_ask_send(row_press(row_valid), "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(row_press(row_valid), NULL), 401);
    CHECK(test, row_nothing_written());
}

static void t_a_night_changed_in_the_browser_stays_unchecked_input(ctest_t *test) {
    static const row_field other_night[ROW_FIELDS] = {
        {"night_day", "\"2027-01-14\""}, {"/form/line", "\"Cleaning\""}, {"/form/amount", "6000"},
        {"/form/paid", "\"bank\""}, {"/form/reason", "\"Changed\""}};
    static const row_field bad_night[ROW_FIELDS] = {
        {"night_day", "\"2027-13-01\""}, {"/form/line", "\"Cleaning\""}, {"/form/amount", "6000"},
        {"/form/paid", "\"cash\""}, {"/form/reason", "\"Broken\""}};
    CHECK(test, row_stage());
    CHECK_EQ_U64(test, page_ask_send(row_press(other_night), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_kit_says("\"Date: 2027-01-14\"") && !page_kit_says("\"Date: 2027-01-13\""));
    CHECK(test, page_ask_read_number(page_ask_number) && page_ask_no(page_ask_number, "page01") == 200);
    CHECK_EQ_U64(test, page_ask_send(row_press(bad_night), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"faults\":{\"date\":\""));
    CHECK(test, row_nothing_written());
}

static void t_at_once_or_optional_column_in_same_place_is_refused(ctest_t *test) {
    static rows_field columns[ROW_COLUMNS_MAX];
    const char *document = row_build_document(row_get(row_root(), "document"));
    const char *at_once = row_replaced(document, "\"name\":\"money.set_cost\"", "\"name\":\"knowhow.read\"");
    const char *id_col = row_replaced(document, "\"date\":{\"@path\":\"night_day\"}", "\"date\":{\"@path\":\"id\"}");
    rows_table table = view_costs_sheet_night_table;
    CHECK(test, table.column_count <= ROW_COLUMNS_MAX);
    memcpy(columns, table.columns, table.column_count * sizeof *columns);
    table.columns = columns;
    CHECK(test, row_judged(at_once)[0] != '\0');
    CHECK(test, !row_bind_table(at_once, &view_costs_sheet_night_table));
    CHECK(test, !row_bind_table(id_col, &view_costs_sheet_night_table));
    columns[1].rank = ROWS_RANK_WIDE;
    CHECK(test, !row_bind_table(document, &table));
    columns[1].rank = ROWS_RANK_THING;
    CHECK(test, !row_bind_table(document, &table));
}

CTEST_SUITE("page_press_row",
            {"night_set_cost_is_checked_bound_drawn_and_saved", t_night_set_cost_is_checked_bound_drawn_and_saved},
            {"missing_amount_or_unknown_line_or_non_owner_changes_nothing", t_missing_amount_or_unknown_line_or_non_owner_changes_nothing},
            {"a_night_changed_in_the_browser_stays_unchecked_input", t_a_night_changed_in_the_browser_stays_unchecked_input},
            {"at_once_or_optional_column_in_same_place_is_refused", t_at_once_or_optional_column_in_same_place_is_refused})
