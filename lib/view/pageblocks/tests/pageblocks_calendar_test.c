#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum {
    CAL_NOW = 1800037200,
    CAL_AREA = 1,
    CAL_SHAPE_OUTER = 1,
    CAL_SHAPE_ENTRY = 2,
    CAL_SHAPE_SOURCE = 3,
    CAL_KEY_ID = 1,
    CAL_KEY_CHOSEN,
    CAL_KEY_TODAY,
    CAL_KEY_EMPTY,
    CAL_KEY_DAY,
    CAL_KEY_TEXT,
    CAL_KEY_TIME,
    CAL_KEY_STATE,
    CAL_KEY_TO,
    CAL_STEPS_MAX = 64
};

static const rows_field cal_source_columns[] = {
    {.name = "id", .shape = CAL_SHAPE_SOURCE, .key = CAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "text", .shape = CAL_SHAPE_SOURCE, .key = CAL_KEY_TEXT, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Event"},
};
static const rows_table cal_source_table = {.columns = cal_source_columns, .shape = CAL_SHAPE_SOURCE, .column_count = 2};

static const rows_field cal_columns[] = {
    {.name = "id", .shape = CAL_SHAPE_OUTER, .key = CAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Month"},
    {.name = "chosen", .shape = CAL_SHAPE_OUTER, .key = CAL_KEY_CHOSEN, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN,
     .label = "Chosen"},
    {.name = "today", .shape = CAL_SHAPE_OUTER, .key = CAL_KEY_TODAY, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN,
     .label = "Today"},
    {.name = "empty_words", .shape = CAL_SHAPE_OUTER, .key = CAL_KEY_EMPTY, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN,
     .label = "Empty"},
    {.name = "id", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Entry"},
    {.name = "day", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_DAY, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "text", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_TEXT, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Event"},
    {.name = "time", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_TIME, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Time"},
    {.name = "state", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_STATE, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = ROWS_CLASS_OPEN,
     .label = "State"},
    {.name = "to", .shape = CAL_SHAPE_ENTRY, .key = CAL_KEY_TO, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = ROWS_CLASS_OPEN, .label = "Open",
     .thing = "night"},
};
static const rows_list cal_lists[] = {{.name = "entries", .shape = CAL_SHAPE_ENTRY, .parent = CAL_SHAPE_OUTER}};
static const rows_table cal_table = {
    .columns = cal_columns, .lists = cal_lists, .shape = CAL_SHAPE_OUTER, .column_count = 10, .list_count = 1};

static const face_look cal_look = {.read = "test.nights", .thing = &cal_source_table, .way = FACE_COLLECT, .class = FACE_QUIET};
static const screendoc_read cal_reads[] = {{.name = "test.month", .table = &cal_table, .says = "chosen"}};
static const screendoc_rules cal_docs = {.reads = cal_reads, .read_count = 1, .moves = true};

static const char cal_document[] =
    "{\"surfaceId\":\"month\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Month\",\"icon\":\"calendarToday\",\"sources\":{\"month\":{\"read\":\"test.month\",\"rows\":1}}}}},"
    "\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/month/rows\",\"componentId\":\"grid\"}},"
    "{\"id\":\"grid\",\"component\":\"Calendar\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"value\":{\"@path\":\"chosen\"},\"today\":{\"@path\":\"today\"},\"emptyText\":{\"@path\":\"empty_words\"},"
    "\"children\":{\"path\":\"entries\",\"componentId\":\"entry\"}},"
    "{\"id\":\"entry\",\"component\":\"CalendarEntry\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"day\":{\"@path\":\"day\"},\"text\":{\"@path\":\"text\"},\"time\":{\"@path\":\"time\"},\"state\":{\"@path\":\"state\"},"
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"to\"}}}}}]}";

static int64_t cal_seen_now;
static uint32_t cal_join_calls;
static uint32_t cal_more_rows;
static bool cal_seen_cut;
static pageblocks cal_look_state;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char cal_arena[PAGEBLOCKS_ARENA_BYTES];
static char cal_lines[PAGEBLOCKS_LINES_BYTES];

static void cal_fill_source(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CAL_SHAPE_SOURCE);
    rows_text_data(builder, CAL_KEY_ID, core_str_from_cstr("ev-1"));
    rows_text_data(builder, CAL_KEY_TEXT, core_str_from_cstr("Harbour Sound"));
    if (cal_more_rows > 0) rows_rest(builder, CAL_SHAPE_SOURCE, cal_more_rows);
}

typedef struct cal_entry_spec {
    const char *entry_id;
    const char *day;
    const char *title;
    const char *link;
} cal_entry_spec;

static void cal_add_entry(rows *builder, const cal_entry_spec *spec) {
    rows_begin(builder, CAL_SHAPE_ENTRY);
    rows_text_data(builder, CAL_KEY_ID, core_str_from_cstr(spec->entry_id));
    rows_text_data(builder, CAL_KEY_DAY, core_str_from_cstr(spec->day));
    rows_text_data(builder, CAL_KEY_TEXT, core_str_from_cstr(spec->title));
    rows_text_data(builder, CAL_KEY_TIME, core_str_from_cstr("22:00"));
    rows_text_data(builder, CAL_KEY_STATE, core_str_from_cstr(""));
    rows_text_data(builder, CAL_KEY_TO, core_str_from_cstr(spec->link));
}

static void cal_fill_join(rows *builder, const void *subject) {
    static const cal_entry_spec items[3] = {
        {.entry_id = "e1", .day = "2027-01-16", .title = "Harbour Sound", .link = "night:2027-01-16"},
        {.entry_id = "e2", .day = "2027-01-17", .title = "Cedar Night", .link = "night:2027-01-17"},
        {.entry_id = "e3", .day = "2027-01-22", .title = "Lantern Room", .link = "night:2027-01-22"},
    };
    const screenblock_joining *joining = subject;
    cal_seen_now = joining->now_utc;
    cal_seen_cut = joining->cut[0];
    cal_join_calls++;
    rows_begin(builder, CAL_SHAPE_OUTER);
    rows_text_data(builder, CAL_KEY_ID, core_str_from_cstr("month"));
    rows_text_data(builder, CAL_KEY_CHOSEN, core_str_from_cstr("2027-01-16"));
    rows_text_data(builder, CAL_KEY_TODAY, core_str_from_cstr("2027-01-16"));
    rows_text_data(builder, CAL_KEY_EMPTY, core_str_from_cstr("No event on this day."));
    for (uint32_t index = 0; index < 3; index++) cal_add_entry(builder, &items[index]);
}

static const face_source cal_sources[] = {{.name = "nights", .look = &cal_look}};
static const screenblock_drawn cal_drawn = {
    .name = "month", .document = cal_document, .sources = cal_sources, .join = cal_fill_join, .joined = &cal_table, .number = 1, .source_count = 1};
static const pageblocks_words cal_words[] = {{.name = "Month", .area = "the calendar", .calm = "No nights."}};
static const pageblocks_part cal_part = {.drawn = &cal_drawn, .words = cal_words};

static const pageaddress_row cal_addresses[] = {
    {.name = "/", .pattern = "/", .title = "Nights", .thing = "nights"},
    {.name = "/night/{night}", .pattern = "/night/{night}", .parent = "/", .title = "Night", .thing = "night"},
};
static const may_area cal_areas[] = {{.number = CAL_AREA, .armed = 1, .name = "cal", .says = "Cal", .no_see = "no", .no_change = "no"}};
static const may_areas cal_area_list = {.rows = cal_areas, .count = 1};
static const may_need cal_need_rows[] = {{.action = "test.nights", .kind = MAY_BASIC, .rule = MAY_ALL}};
static const may_need *const cal_need_parts[] = {cal_need_rows};
static const size_t cal_need_counts[] = {1};
static const may_needs cal_needs = {.parts = cal_need_parts, .part_counts = cal_need_counts, .part_count = 1, .areas = &cal_area_list};
static screenblock_need cal_classes[9];
static const char *const cal_class_words[9] = {"this", "team", "pay", "money", "guests", "contacts", "notes", "accounts", "keys"};

typedef struct cal_ctx {
    pageblocks_bound bound;
    pageblocks_rules rules;
    may_person person;
    may_asking asking;
} cal_ctx;

static pageblocks_found cal_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    cal_ctx *ctx = context;
    (void)address;
    (void)ask;
    plan->page = (blockpage_page){.title = core_str_from_cstr("Nights"), .person = core_str_from_cstr("Ash"), .owners = core_str_from_cstr("Linden")};
    plan->blocks[0] = (pageblocks_block){.bound = &ctx->bound, .key = core_str_from_cstr("b1"), .title = core_str_from_cstr("Month")};
    plan->block_count = 1;
    return PAGEBLOCKS_PAGE;
}

static pageblocks_state cal_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    rows_reply reply = {.fill = cal_fill_source, .subject = NULL};
    (void)context;
    (void)ask;
    (void)source;
    return rows_collect(&reply, answer->place, answer->capacity, &answer->bytes) ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static bool cal_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    cal_ctx *ctx = context;
    (void)ask;
    *moment = (pageblocks_moment){.person = ctx->person, .store = 1, .now_ms = 1, .now_s = CAL_NOW};
    return true;
}

static bool cal_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    (void)context;
    (void)ask;
    (void)page;
    return true;
}

static const pageblocks_asks_ops cal_asks_ops = {.plan = cal_plan, .read = cal_read, .now = cal_now, .leads = cal_leads};

static bool cal_run(cal_ctx *ctx, int64_t now_utc, core_buf_t *lines) {
    core_arena_t arena;
    cal_seen_now = 0;
    cal_join_calls = 0;
    memset(cal_lines, 0, sizeof cal_lines);
    if (!core_arena_init(&arena, cal_arena, sizeof cal_arena)) return false;
    for (uint32_t index = 0; index < 9; index++) cal_classes[index] = (screenblock_need){.kind = SCREENBLOCK_BASIC, .rule = SCREENBLOCK_ALL};
    ctx->rules = (pageblocks_rules){.addresses = cal_addresses, .address_count = 2, .needs = &cal_needs, .documents = &cal_docs,
                                    .classes = cal_classes, .class_words = cal_class_words};
    if (!pageblocks_bind(&ctx->bound, &cal_part, &cal_docs, &arena)) return false;
    ctx->person = (may_person){.person = 7, .flags = MAY_IS_ACTIVE};
    ctx->asking = (may_asking){.person = &ctx->person, .now_s = now_utc, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pageblocks_ask ask = {.asking = &ctx->asking, .address = core_str_from_cstr("/"), .now_utc = now_utc, .wide = 900};
    pageblocks_asks asks = {.context = ctx, .ops = &cal_asks_ops, .rules = &ctx->rules};
    if (!core_buf_init(lines, cal_lines, sizeof cal_lines)) return false;
    if (!pageblocks_open(&cal_look_state, cal_arena, sizeof cal_arena) || !pageblocks_begin(&cal_look_state, &ask, &asks)) return false;
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    for (uint32_t step = 0; step < CAL_STEPS_MAX && turn == PAGEBLOCKS_MORE; step++) turn = pageblocks_step(&cal_look_state, lines);
    return turn == PAGEBLOCKS_DONE;
}

static bool cal_holds(const char *text, const char *needle) {
    return strstr(text, needle) != NULL;
}

static void t_a_calendar_block_binds_draws_and_leads_where_the_row_says(ctest_t *test) {
    static const char *const expected[10] = {
        "\"component\":\"Calendar\"", "\"component\":\"CalendarEntry\"", "io.github.simplesoftwareorg.jui.form.v1",
        "Harbour Sound", "Cedar Night", "Lantern Room",
        "\"to\":\"/night/2027-01-16\"", "\"to\":\"/night/2027-01-17\"", "\"to\":\"/night/2027-01-22\"", "\"weight\":[",
    };
    static cal_ctx ctx;
    core_buf_t lines;
    CHECK(test, cal_run(&ctx, CAL_NOW, &lines));
    const char *text = core_buf_cstr(&lines);
    for (uint32_t index = 0; index < 10; index++) CHECK(test, cal_holds(text, expected[index]));
}

static void t_a_join_is_told_the_time_of_the_page(ctest_t *test) {
    static cal_ctx ctx;
    core_buf_t lines;
    CHECK(test, cal_run(&ctx, CAL_NOW, &lines));
    CHECK_EQ_U64(test, cal_join_calls, 2);
    CHECK_EQ_I64(test, cal_seen_now, CAL_NOW);
}

static void t_a_join_is_told_that_its_read_had_more_rows(ctest_t *test) {
    static cal_ctx ctx;
    core_buf_t lines;
    cal_more_rows = 0;
    CHECK(test, cal_run(&ctx, CAL_NOW, &lines) && !cal_seen_cut);
    cal_more_rows = 1;
    CHECK(test, cal_run(&ctx, CAL_NOW, &lines) && cal_seen_cut);
    cal_more_rows = 0;
}

CTEST_SUITE("pageblocks_calendar",
            {"a_calendar_block_binds_draws_and_leads_where_the_row_says", t_a_calendar_block_binds_draws_and_leads_where_the_row_says},
            {"a_join_is_told_the_time_of_the_page", t_a_join_is_told_the_time_of_the_page},
            {"a_join_is_told_that_its_read_had_more_rows", t_a_join_is_told_that_its_read_had_more_rows})
