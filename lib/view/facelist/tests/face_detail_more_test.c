#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/facelist/face_detail.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenweight/screenweight.h"

enum {
    MORE_BUF = 16384,
    MORE_FEED = 16384,
    MORE_ARENA = 524288,
    MORE_SHAPE = 1,
    MORE_LIST_A = 2,
    MORE_LIST_B = 3,
    MORE_LIST_C = 4,
    MORE_GRAND = 5,
    MORE_ROWS = 40
};

static const rows_field more_big_fields[] = {
    {.name = "id", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "title_txt", .shape = MORE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
    {.name = "f_one", .shape = MORE_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "One"},
    {.name = "f_two", .shape = MORE_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Two"},
    {.name = "f_three", .shape = MORE_SHAPE, .key = 5, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Three"},
    {.name = "f_four", .shape = MORE_SHAPE, .key = 6, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Four"},
    {.name = "f_five", .shape = MORE_SHAPE, .key = 7, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Five"},
    {.name = "f_six", .shape = MORE_SHAPE, .key = 8, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Six"},
    {.name = "f_seven", .shape = MORE_SHAPE, .key = 9, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Seven"},
    {.name = "f_eight", .shape = MORE_SHAPE, .key = 10, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Eight"},
    {.name = "f_nine", .shape = MORE_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Nine"},
    {.name = "f_ten", .shape = MORE_SHAPE, .key = 12, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Ten"},
    {.name = "f_eleven", .shape = MORE_SHAPE, .key = 13, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Eleven"},
    {.name = "f_twelve", .shape = MORE_SHAPE, .key = 14, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Twelve"},
    {.name = "f_extra", .shape = MORE_SHAPE, .key = 15, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Extra"},
    {.name = "id", .shape = MORE_LIST_A, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "a_state", .shape = MORE_LIST_A, .key = 2, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "a_name", .shape = MORE_LIST_A, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "a_qty", .shape = MORE_LIST_A, .key = 4, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Qty"},
    {.name = "a_day", .shape = MORE_LIST_A, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "a_go", .shape = MORE_LIST_A, .key = 6, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_STAFF, .label = "Go"},
    {.name = "id", .shape = MORE_LIST_B, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "b_name", .shape = MORE_LIST_B, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "b_qty", .shape = MORE_LIST_B, .key = 3, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Qty"},
    {.name = "b_state", .shape = MORE_LIST_B, .key = 4, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "b_day", .shape = MORE_LIST_B, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "b_go", .shape = MORE_LIST_B, .key = 6, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Go"},
    {.name = "id", .shape = MORE_LIST_C, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "c_name", .shape = MORE_LIST_C, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "c_qty", .shape = MORE_LIST_C, .key = 3, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Qty"},
    {.name = "c_state", .shape = MORE_LIST_C, .key = 4, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "c_day", .shape = MORE_LIST_C, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "c_go", .shape = MORE_LIST_C, .key = 6, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Go"},
    {.name = "g_name", .shape = MORE_GRAND, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Grand"},
};
static const rows_list more_big_lists[] = {
    {.name = "list_a", .shape = MORE_LIST_A, .parent = MORE_SHAPE},
    {.name = "list_b", .shape = MORE_LIST_B, .parent = MORE_SHAPE},
    {.name = "list_c", .shape = MORE_LIST_C, .parent = MORE_SHAPE},
    {.name = "grand", .shape = MORE_GRAND, .parent = MORE_LIST_A},
};
static const rows_table more_big_table = {
    .columns = more_big_fields, .lists = more_big_lists, .shape = MORE_SHAPE, .column_count = 34, .list_count = 4};

static const rows_field more_noid_fields[] = {
    {.name = "title_txt", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
    {.name = "sub_txt", .shape = MORE_LIST_A, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Sub"},
    {.name = "sub_go", .shape = MORE_LIST_A, .key = 2, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Go"},
};
static const rows_list more_noid_lists[] = {{.name = "items", .shape = MORE_LIST_A, .parent = MORE_SHAPE}};
static const rows_table more_noid_table = {
    .columns = more_noid_fields, .lists = more_noid_lists, .shape = MORE_SHAPE, .column_count = 3, .list_count = 1};

static const rows_field more_empty_fields[] = {
    {.name = "id", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
};
static const rows_table more_empty_table = {.columns = more_empty_fields, .shape = MORE_SHAPE, .column_count = 1};

static const screendoc_argument more_args_spec[] = {{.name = "tag", .kind = SCREENDOC_ARGUMENT_WORDS, .least = 1, .most = 64}};
static const screendoc_read more_reads[] = {
    {.name = "desk.big", .table = &more_big_table, .says = "title_txt", .arguments = more_args_spec, .argument_count = 1},
};
static const screendoc_rules more_rules = {.reads = more_reads, .read_count = 1, .moves = true};

static char more_room[MORE_BUF];
static char more_feed_room[MORE_FEED];
static char more_reasons[SCREENDOC_REASONS_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char more_arena[MORE_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char more_feed_arena[MORE_ARENA];
static screendoc more_parsed;

static face_detail_ask more_base_ask(const rows_table *table) {
    return (face_detail_ask){
        .table = table,
        .name = core_str_from_cstr("item"),
        .read = core_str_from_cstr("desk.big"),
        .title = core_str_from_cstr("Item"),
        .icon = core_str_from_cstr("info"),
    };
}

static bool more_doc_check(core_str_t text, core_str_t screen) {
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = text, .screen = screen, .rules = &more_rules, .arena = &arena};
    if (!core_arena_init(&arena, more_arena, sizeof more_arena)) return false;
    if (!core_buf_init(&reasons, more_reasons, sizeof more_reasons)) return false;
    return screendoc_check(&more_parsed, &input, &reasons);
}

static screenweight more_weight(ctest_t *test) {
    screenweight weight = {0};
    for (uint32_t index = 0; index < more_parsed.part_count; index++) {
        CHECK(test, screenweight_add(&weight, more_parsed.parts[index].value));
    }
    return weight;
}

static screendoc_feed more_make_list_feed(uint32_t count) {
    core_buf_t buf;
    core_arena_t arena;
    screendoc_feed feed = {0};
    if (!core_buf_init(&buf, more_feed_room, sizeof more_feed_room)) return feed;
    core_buf_put_str(&buf, core_str_from_cstr("{\"item\":{\"rows\":[{\"title_txt\":\"T\",\"list_a\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&buf, ',');
        core_buf_put_str(&buf, core_str_from_cstr("{\"a_name\":\"p\",\"a_qty\":1,\"a_state\":\"ok\",\"a_day\":\"Mon\"}"));
    }
    core_buf_put_str(&buf, core_str_from_cstr("]}],\"none\":[]}}"));
    if (!core_arena_init(&arena, more_feed_arena, sizeof more_feed_arena)) return feed;
    if (json_parse(&arena, core_buf_str(&buf), NULL, (json_output_t){&feed.data, NULL}) != JSON_OK) return feed;
    feed.rows[0] = 1;
    return feed;
}

static void t_face_detail_list_empty_and_forty_rows(ctest_t *test) {
    static const face_detail_list spec = {.name = "list_a", .title = {.ptr = "Items", .len = 5}};
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.headline = "title_txt";
    ask.lists = &spec;
    ask.list_count = 1;
    core_buf_t out;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, more_doc_check(core_buf_str(&out), ask.name));
    screendoc_feed empty = more_make_list_feed(0);
    size_t drawn_empty = screendoc_drawn(&more_parsed, &empty);
    screendoc_feed forty = more_make_list_feed(MORE_ROWS);
    size_t drawn_forty = screendoc_drawn(&more_parsed, &forty);
    CHECK_EQ_U64(test, drawn_empty, 42);
    CHECK_EQ_U64(test, drawn_forty - drawn_empty, MORE_ROWS * 6);
}

static void more_check_null_asks(ctest_t *test, const face_detail_ask *ask, core_buf_t *out) {
    face_detail_plan plan;
    CHECK_EQ_U64(test, face_detail_planned(NULL, &plan), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, face_detail_planned(ask, NULL), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, face_detail_write(NULL, out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, face_detail_write(ask, NULL), FACE_LIST_WRONG_ASK);
}

static void t_face_detail_faults_ask_and_null(ctest_t *test) {
    face_detail_plan plan;
    core_buf_t out;
    face_detail_ask ask = more_base_ask(&more_big_table);
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    more_check_null_asks(test, &ask, &out);
    ask.name = core_str_from_cstr("answers");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("Bad");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("item");
    ask.read = core_str_from_cstr("");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.read = core_str_from_cstr("desk.big");
    ask.title = core_str_from_cstr("");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.title = core_str_from_cstr("Item");
    ask.list_count = 1;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
}

static void t_face_detail_faults_table_and_class_zero(ctest_t *test) {
    static const rows_field zero_fields[] = {
        {.name = "name", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = 0, .label = "Name"},
    };
    static const rows_field high_fields[] = {
        {.name = "name", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = 32, .label = "Name"},
    };
    rows_table zero_table = {.columns = zero_fields, .shape = MORE_SHAPE, .column_count = 1};
    rows_table high_table = {.columns = high_fields, .shape = MORE_SHAPE, .column_count = 1};
    face_detail_plan plan;
    face_detail_ask ask = more_base_ask(&more_empty_table);
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
    ask.table = NULL;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_UNTOLD);
    ask.table = &zero_table;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_UNTOLD);
    ask.table = &high_table;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_UNTOLD);
}

static void more_check_list_faults(ctest_t *test, face_detail_ask *ask) {
    static const face_detail_list bad_parent = {.name = "grand", .title = {.ptr = "G", .len = 1}};
    static const face_detail_list bad_title = {.name = "list_a", .title = {.ptr = "", .len = 0}};
    static const face_detail_list missing = {.name = "nope", .title = {.ptr = "N", .len = 1}};
    static const face_detail_list dupes[2] = {{.name = "list_a", .title = {.ptr = "A", .len = 1}}, {.name = "list_a", .title = {.ptr = "B", .len = 1}}};
    face_detail_plan plan;
    ask->lists = &bad_parent;
    ask->list_count = 1;
    CHECK_EQ_U64(test, face_detail_planned(ask, &plan), FACE_LIST_WRONG_ASK);
    ask->lists = &bad_title;
    CHECK_EQ_U64(test, face_detail_planned(ask, &plan), FACE_LIST_WRONG_ASK);
    ask->lists = &missing;
    CHECK_EQ_U64(test, face_detail_planned(ask, &plan), FACE_LIST_WRONG_ASK);
    ask->lists = dupes;
    ask->list_count = 2;
    CHECK_EQ_U64(test, face_detail_planned(ask, &plan), FACE_LIST_WRONG_ASK);
}

static void t_face_detail_faults_headline_and_lists(ctest_t *test) {
    face_detail_plan plan;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.headline = "missing";
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.headline = "id";
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.headline = "f_three";
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.headline = NULL;
    more_check_list_faults(test, &ask);
}

static void t_face_detail_faults_link_and_id(ctest_t *test) {
    static const face_detail_list bad_link = {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "a_name"};
    static const face_detail_list no_link = {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "missing"};
    static const face_detail_list no_id = {.name = "items", .title = {.ptr = "I", .len = 1}, .opens = "sub_go"};
    face_detail_plan plan;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.lists = &bad_link;
    ask.list_count = 1;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_LINK);
    ask.lists = &no_link;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_LINK);
    ask.table = &more_noid_table;
    ask.lists = &no_id;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_ID);
}

static void more_check_list_title(ctest_t *test, const json_value_t *root, core_str_t want) {
    const json_value_t *parts = json_obj_get(root, core_str_from_cstr("components"));
    core_str_t got = {0};
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *part = json_at(parts, index);
        core_str_t part_id = {0};
        if (!json_get_str(json_obj_get(part, core_str_from_cstr("id")), &part_id)) continue;
        if (!core_str_eq(part_id, core_str_from_cstr("t0"))) continue;
        CHECK(test, json_get_str(json_obj_get(part, core_str_from_cstr("text")), &got));
        CHECK(test, core_str_eq(got, want));
        return;
    }
    CHECK(test, false);
}

static void more_check_hostile_meta(ctest_t *test, const json_value_t *root, core_str_t title) {
    const json_value_t *meta = json_obj_get(root, core_str_from_cstr("metadata"));
    const json_value_t *screen = json_obj_get(json_obj_get(meta, core_str_from_cstr("extensions")), core_str_from_cstr("simple_screen"));
    const json_value_t *sources = json_obj_get(screen, core_str_from_cstr("sources"));
    const json_value_t *args = json_obj_get(json_obj_get(sources, core_str_from_cstr("item")), core_str_from_cstr("args"));
    core_str_t got_title = {0};
    core_str_t got_arg = {0};
    CHECK(test, json_get_str(json_obj_get(screen, core_str_from_cstr("title")), &got_title));
    CHECK(test, core_str_eq(got_title, title));
    CHECK(test, json_get_str(json_obj_get(args, core_str_from_cstr("tag")), &got_arg));
    CHECK_EQ_MEM(test, got_arg.ptr, got_arg.len, "v\"\\1\n2", 6);
}

static void t_face_detail_hostile_words_and_bad_args(ctest_t *test) {
    static const face_detail_list spec = {.name = "list_a", .title = {.ptr = "L\"\\x\ny", .len = 6}};
    core_buf_t out;
    core_arena_t arena;
    const json_value_t *root = NULL;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.title = core_str_from_cstr("T\"\\a\nb");
    ask.arguments = core_str_from_cstr("{\"tag\":\"v\\\"\\\\1\\n2\"}");
    ask.lists = &spec;
    ask.list_count = 1;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, core_arena_init(&arena, more_arena, sizeof more_arena));
    CHECK_EQ_U64(test, json_parse(&arena, core_buf_str(&out), NULL, (json_output_t){&root, NULL}), JSON_OK);
    more_check_hostile_meta(test, root, ask.title);
    more_check_list_title(test, root, spec.title);
}

static void t_face_detail_broken_args_and_buffer_rollback(ctest_t *test) {
    core_buf_t out;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.arguments = core_str_from_cstr("{\"tag\":");
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    core_buf_put_str(&out, core_str_from_cstr("keep:"));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, core_buf_len(&out), 5);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep:");
    ask.arguments = (core_str_t){0};
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    size_t full_len = core_buf_len(&out);
    CHECK(test, core_buf_init(&out, more_room, full_len));
    core_buf_put_str(&out, core_str_from_cstr("keep:"));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&out), 5);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep:");
    CHECK(test, core_buf_init(&out, more_room, full_len - 4));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK_EQ_U64(test, core_buf_len(&out), full_len - 5);
}

static void t_face_detail_largest_within_ceilings(ctest_t *test) {
    static const face_detail_list specs[3] = {
        {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "a_go"},
        {.name = "list_b", .title = {.ptr = "B", .len = 1}, .opens = "b_go"},
        {.name = "list_c", .title = {.ptr = "C", .len = 1}, .opens = "c_go"},
    };
    core_buf_t out;
    face_detail_plan plan;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.headline = "title_txt";
    ask.lists = specs;
    ask.list_count = 3;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 12);
    CHECK_EQ_U64(test, plan.dropped, 1);
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, more_doc_check(core_buf_str(&out), ask.name));
    CHECK_EQ_U64(test, more_parsed.part_count, 74);
    CHECK_EQ_U64(test, more_weight(test).kept, 4664);
    CHECK(test, more_parsed.part_count <= 80);
    CHECK(test, more_weight(test).kept <= 9000);
    CHECK(test, strstr(core_buf_cstr(&out), "\"a_name\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"a_state\",\"variant\":\"caption\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"text\":{\"@path\":\"a_state\"},\"variant\":\"caption\"") != NULL);
}

static void t_face_detail_closed_fact_not_counted_dropped(ctest_t *test) {
    static const rows_field closed_fields[] = {
        {.name = "closed_txt", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_STAFF, .label = "H"},
        {.name = "c_one", .shape = MORE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "1"},
        {.name = "c_two", .shape = MORE_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "2"},
        {.name = "c_three", .shape = MORE_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "3"},
        {.name = "c_four", .shape = MORE_SHAPE, .key = 5, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "4"},
        {.name = "c_five", .shape = MORE_SHAPE, .key = 6, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "5"},
        {.name = "c_six", .shape = MORE_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "6"},
        {.name = "c_seven", .shape = MORE_SHAPE, .key = 8, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "7"},
        {.name = "c_eight", .shape = MORE_SHAPE, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "8"},
        {.name = "c_nine", .shape = MORE_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "9"},
        {.name = "c_ten", .shape = MORE_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "10"},
        {.name = "c_eleven", .shape = MORE_SHAPE, .key = 12, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "11"},
        {.name = "c_twelve", .shape = MORE_SHAPE, .key = 13, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "12"},
    };
    rows_table table = {.columns = closed_fields, .shape = MORE_SHAPE, .column_count = 13};
    face_detail_plan plan;
    face_detail_ask ask = more_base_ask(&table);
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_STAFF;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 12);
    CHECK_EQ_U64(test, plan.dropped, 0);
    CHECK_EQ_STR(test, plan.facts[0]->name, "c_one");
}

static void t_face_detail_left_out_opens_link_hidden(ctest_t *test) {
    static const face_detail_list spec = {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "a_go"};
    core_buf_t out;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.lists = &spec;
    ask.list_count = 1;
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_STAFF;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, more_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "a_go") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"Button\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "a_name") != NULL);
}

static const rows_field more_nine_fields[] = {
    {.name = "f_one", .shape = MORE_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "One"},
    {.name = "f_two", .shape = MORE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Two"},
    {.name = "f_three", .shape = MORE_SHAPE, .key = 3, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Three"},
    {.name = "f_four", .shape = MORE_SHAPE, .key = 4, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Four"},
    {.name = "f_five", .shape = MORE_SHAPE, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Five"},
    {.name = "f_six", .shape = MORE_SHAPE, .key = 6, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Six"},
    {.name = "f_seven", .shape = MORE_SHAPE, .key = 7, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Seven"},
    {.name = "f_eight", .shape = MORE_SHAPE, .key = 8, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Eight"},
    {.name = "f_nine", .shape = MORE_SHAPE, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Nine"},
    {.name = "title_txt", .shape = MORE_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
};
static const rows_table more_nine_table = {.columns = more_nine_fields, .shape = MORE_SHAPE, .column_count = 10};
static const screendoc_read more_nine_read = {.name = "desk.nine", .table = &more_nine_table, .says = "title_txt"};
static const screendoc_rules more_nine_rules = {.reads = &more_nine_read, .read_count = 1, .moves = true};

static void t_face_detail_nine_facts_weight(ctest_t *test) {
    core_buf_t out;
    core_arena_t arena;
    core_buf_t reasons;
    face_detail_ask ask = {.table = &more_nine_table, .name = core_str_from_cstr("item"), .read = core_str_from_cstr("desk.nine"),
                           .title = core_str_from_cstr("Item"), .icon = core_str_from_cstr("info"), .headline = "title_txt"};
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    screendoc_input input = {.text = core_buf_str(&out), .screen = ask.name, .rules = &more_nine_rules, .arena = &arena};
    CHECK(test, core_arena_init(&arena, more_arena, sizeof more_arena) && core_buf_init(&reasons, more_reasons, sizeof more_reasons));
    CHECK(test, screendoc_check(&more_parsed, &input, &reasons));
    CHECK_EQ_U64(test, more_parsed.part_count, 32);
    CHECK_EQ_U64(test, more_weight(test).kept, 1976);
}

static void t_face_detail_closed_link_no_button_or_arrow(ctest_t *test) {
    static const face_detail_list spec = {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "a_go"};
    core_buf_t out;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.lists = &spec;
    ask.list_count = 1;
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_STAFF;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, more_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "\"Button\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"arrowForward\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "a_go") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "a_name") != NULL);
}

static screendoc_feed more_make_link_feed(const char *link_value) {
    core_buf_t buf;
    core_arena_t arena;
    screendoc_feed feed = {0};
    if (!core_buf_init(&buf, more_feed_room, sizeof more_feed_room)) return feed;
    core_buf_put_str(&buf, core_str_from_cstr("{\"item\":{\"rows\":[{\"title_txt\":\"T\",\"list_a\":["));
    core_buf_put_str(&buf, core_str_from_cstr("{\"a_name\":\"p\",\"a_qty\":1,\"a_state\":\"ok\",\"a_day\":\"Mon\",\"a_go\":\""));
    core_buf_put_str(&buf, core_str_from_cstr(link_value));
    core_buf_put_str(&buf, core_str_from_cstr("\"},{\"a_name\":\"q\",\"a_qty\":2,\"a_state\":\"no\",\"a_day\":\"Tue\",\"a_go\":\""));
    core_buf_put_str(&buf, core_str_from_cstr(link_value));
    core_buf_put_str(&buf, core_str_from_cstr("\"}]}],\"none\":[]}}"));
    if (!core_arena_init(&arena, more_feed_arena, sizeof more_feed_arena)) return feed;
    if (json_parse(&arena, core_buf_str(&buf), NULL, (json_output_t){&feed.data, NULL}) != JSON_OK) return feed;
    feed.rows[0] = 1;
    return feed;
}

static void t_face_detail_empty_link_keeps_same_document(ctest_t *test) {
    static const face_detail_list spec = {.name = "list_a", .title = {.ptr = "A", .len = 1}, .opens = "a_go"};
    core_buf_t out;
    face_detail_ask ask = more_base_ask(&more_big_table);
    ask.lists = &spec;
    ask.list_count = 1;
    CHECK(test, core_buf_init(&out, more_room, sizeof more_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, more_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "\"Button\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"arrowForward\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "a_go") != NULL);
    screendoc_feed with_link = more_make_link_feed("item.open");
    size_t drawn_with = screendoc_drawn(&more_parsed, &with_link);
    screendoc_feed empty_link = more_make_link_feed("");
    size_t drawn_empty = screendoc_drawn(&more_parsed, &empty_link);
    CHECK_EQ_U64(test, drawn_empty, drawn_with);
}

CTEST_SUITE("face_detail_more",
            {"list_empty_and_forty_rows", t_face_detail_list_empty_and_forty_rows},
            {"faults_ask_and_null", t_face_detail_faults_ask_and_null},
            {"faults_table_and_class_zero", t_face_detail_faults_table_and_class_zero},
            {"faults_headline_and_lists", t_face_detail_faults_headline_and_lists},
            {"faults_link_and_id", t_face_detail_faults_link_and_id},
            {"hostile_words_and_bad_args", t_face_detail_hostile_words_and_bad_args},
            {"broken_args_and_buffer_rollback", t_face_detail_broken_args_and_buffer_rollback},
            {"largest_within_ceilings", t_face_detail_largest_within_ceilings},
            {"closed_fact_not_counted_dropped", t_face_detail_closed_fact_not_counted_dropped},
            {"left_out_opens_link_hidden", t_face_detail_left_out_opens_link_hidden},
            {"nine_facts_weight", t_face_detail_nine_facts_weight},
            {"closed_link_no_button_or_arrow", t_face_detail_closed_link_no_button_or_arrow},
            {"empty_link_keeps_same_document", t_face_detail_empty_link_keeps_same_document})
