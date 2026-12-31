#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/free_entrances_form.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/face/pages.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screendoc/screendoc.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/trade/mix/mix_free/mix_free.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

enum { FREE_TEXT_BYTES = 16384, FREE_NIGHT_DAY = 20831, FREE_FIELDS = 3 };

typedef struct free_field {
    const char *path;
    const char *json;
} free_field;

static const char FREE_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=sales\n";
static const char FREE_HEAD[] =
    "{\"surfaceId\":\"free_entrances\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Free\",\"icon\":\"edit\",\"sources\":{\"night\":"
    "{\"read\":\"calendar.night\",\"args\":{\"night\":{\"param\":\"night\"}},\"rows\":1}}}}},\"components\":";

static const free_field free_twelve[FREE_FIELDS] = {
    {"night_day", "\"2027-01-13\""}, {"/form/people", "\"12\""}, {"/form/reason", "\"Band guests\""}};
static const free_field free_zero[FREE_FIELDS] = {
    {"night_day", "\"2027-01-13\""}, {"/form/people", "\"0\""}, {"/form/reason", "\"\""}};
static const free_field free_too_many[FREE_FIELDS] = {
    {"night_day", "\"2027-01-13\""}, {"/form/people", "2001"}, {"/form/reason", "\"Crowd\""}};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char free_arena[SCREENDOC_ARENA_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char free_check_arena[PAGEBLOCKS_ARENA_BYTES];
static char free_text[FREE_TEXT_BYTES];
static char free_body[PAGE_ASK_BODY_MAX];
static screendoc free_doc;
static pageblocks_bound free_bound;

static const json_value_t *free_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static const json_value_t *free_root(void) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    CORE_ARENA_START(&arena, free_arena);
    return json_parse(&arena, core_str_from_cstr((const char *)free_entrances_form), NULL,
                      (json_output_t){&root, NULL}) == JSON_OK ? root : NULL;
}

static const char *free_build_document(void) {
    core_buf_t text;
    CORE_BUF_START(&text, free_text);
    core_buf_put_str(&text, core_str_from_cstr(FREE_HEAD));
    if (!json_write(&text, free_get(free_root(), "document"))) return "";
    core_buf_put_char(&text, '}');
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

static const char *free_judged(const char *document) {
    static char reasons[SCREENDOC_REASONS_BYTES];
    core_buf_t said;
    core_arena_t arena;
    CORE_BUF_START(&said, reasons);
    CORE_ARENA_START(&arena, free_check_arena);
    const screendoc_input input = {.text = core_str_from_cstr(document), .screen = core_str_from_cstr("free_entrances"),
                                   .rules = &club_documents, .arena = &arena};
    return screendoc_check(&free_doc, &input, &said) ? "" : core_buf_cstr(&said);
}

static uint32_t free_read_index(const char *name) {
    uint32_t index = 0;
    while (index < club_documents.read_count && strcmp(club_documents.reads[index].name, name) != 0) index++;
    return index;
}

static bool free_bind(const char *document) {
    static const face_argument face_args[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};
    static const pageblocks_words words[] = {{.name = "Night", .area = "the calendar", .calm = "No event."}};
    const face_look look = {.read = "calendar.night", .thing = &calendar_view_night_table, .arguments = face_args,
                            .argument_count = 1, .way = FACE_COLLECT, .class = FACE_QUIET};
    const face_source source = {.name = "night", .look = &look};
    const screenblock_drawn drawn = {.name = "free_entrances", .document = document, .sources = &source,
                                     .number = 1, .source_count = 1};
    const pageblocks_part part = {.drawn = &drawn, .words = words};
    uint32_t index = free_read_index("calendar.night");
    if (index == club_documents.read_count) return false;
    screendoc_read read = club_documents.reads[index];
    screendoc_rules rules = club_documents;
    rules.reads = &read;
    rules.read_count = 1;
    core_arena_t arena;
    CORE_ARENA_START(&arena, free_check_arena);
    return pageblocks_bind(&free_bound, &part, &rules, &arena);
}

static const char *free_value_of(const free_field *fields, core_str_t path) {
    for (uint32_t index = 0; index < FREE_FIELDS; index++) {
        if (core_str_eq(core_str_from_cstr(fields[index].path), path)) return fields[index].json;
    }
    return "null";
}

static const json_value_t *free_event(void) {
    const json_value_t *parts = free_get(free_root(), "document");
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *event = free_get(free_get(json_at(parts, index), "action"), "event");
        if (event != NULL) return event;
    }
    return NULL;
}

static bool free_put_fields(core_buf_t *body, const json_value_t *context, const free_field *fields) {
    core_str_t text = {0};
    for (size_t index = 0; index < json_len(context); index++) {
        if (index > 0) core_buf_put_char(body, ',');
        core_buf_put_char(body, '"');
        core_buf_put_str(body, json_key_at(context, index));
        core_buf_put_str(body, core_str_from_cstr("\":"));
        if (!json_get_str(free_get(json_at(context, index), "@path"), &text)) return false;
        core_buf_put_str(body, core_str_from_cstr(free_value_of(fields, text)));
    }
    return true;
}

static const char *free_press(const free_field *fields, const char *number) {
    const json_value_t *event = free_event();
    const json_value_t *context = free_get(event, "context");
    core_str_t text = {0};
    core_buf_t body;
    CORE_BUF_START(&body, free_body);
    if (!json_get_str(free_get(event, "name"), &text)) return "";
    core_buf_put_str(&body, core_str_from_cstr("{\"tap\":\""));
    core_buf_put_str(&body, text);
    core_buf_put_str(&body, core_str_from_cstr("\",\"fields\":{"));
    if (!free_put_fields(&body, context, fields)) return "";
    core_buf_put_str(&body, core_str_from_cstr("},\"number\":\""));
    core_buf_put_str(&body, core_str_from_cstr(number));
    core_buf_put_str(&body, core_str_from_cstr("\"}"));
    return core_buf_overflow(&body) ? "" : core_buf_cstr(&body);
}

static const mix_free_book *free_book(void) {
    uint32_t bytes = 0;
    const mix_free_book *book = hostsim_state(&clubd_kit_sim, CLUB_TRADE, "mix.free", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static void free_save(ctest_t *test, const free_field *fields, const char *number) {
    CHECK_EQ_U64(test, page_ask_send(free_press(fields, number), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_kit_says("\"title\":\"Save the free entrances?\""));
    CHECK(test, page_ask_read_number(page_ask_number));
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
}

static void t_free_entrances_form_is_checked_and_bound(ctest_t *test) {
    const char *document = free_build_document();
    CHECK_EQ_STR(test, free_judged(document), "");
    CHECK(test, free_bind(document));
    CHECK(test, !free_bound.sources[0].pressed);
}

static void t_free_entrances_is_asked_saved_and_taken_back(ctest_t *test) {
    const mix_free_night *kept;
    CHECK(test, page_ask_start(FREE_ON));
    free_save(test, free_twelve, "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee");
    kept = mix_free_night_of(free_book(), FREE_NIGHT_DAY);
    CHECK(test, kept != NULL && kept->people == 12 && strcmp(kept->reason, "Band guests") == 0);
    free_save(test, free_zero, "ffffffffffffffffffffffffffffffff");
    CHECK_EQ_U64(test, mix_free_people_on(free_book(), FREE_NIGHT_DAY), 0);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 2);
}

static void t_two_thousand_and_one_is_refused_naming_people(ctest_t *test) {
    CHECK(test, page_ask_start(FREE_ON));
    CHECK_EQ_U64(test, page_ask_send(free_press(free_too_many, "11111111111111111111111111111111"), "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"faults\":{\"people\":\""));
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_person_without_right_is_refused(ctest_t *test) {
    CHECK(test, page_ask_start(FREE_ON));
    CHECK_EQ_U64(test, page_ask_send(free_press(free_twelve, "22222222222222222222222222222222"), "page02"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"not_done\"") && page_kit_says("Refused:"));
    CHECK_EQ_U64(test, page_ask_send(free_press(free_twelve, "22222222222222222222222222222222"), NULL), 401);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

CTEST_SUITE("page_press_free",
            {"free_entrances_form_is_checked_and_bound", t_free_entrances_form_is_checked_and_bound},
            {"free_entrances_is_asked_saved_and_taken_back", t_free_entrances_is_asked_saved_and_taken_back},
            {"two_thousand_and_one_is_refused_naming_people", t_two_thousand_and_one_is_refused_naming_people},
            {"person_without_right_is_refused", t_person_without_right_is_refused})
