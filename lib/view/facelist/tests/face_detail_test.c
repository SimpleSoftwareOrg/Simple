#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/facelist/face_detail.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenweight/screenweight.h"

enum {
    DETAIL_BUF = 16384,
    DETAIL_FEED = 16384,
    DETAIL_ARENA = 524288,
    DETAIL_SHAPE = 1,
    DETAIL_PARTS_SHAPE = 2,
    DETAIL_PEOPLE_SHAPE = 3
};

static const rows_field detail_small_fields[] = {
    {.name = "id", .shape = DETAIL_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "subject", .shape = DETAIL_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "status", .shape = DETAIL_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "open", .shape = DETAIL_SHAPE, .key = 4, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "flag", .shape = DETAIL_SHAPE, .key = 5, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Flag"},
    {.name = "photo", .shape = DETAIL_SHAPE, .key = 6, .kind = ROWS_COLUMN_PICTURE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Photo"},
};
static const rows_table detail_small_table = {.columns = detail_small_fields, .shape = DETAIL_SHAPE, .column_count = 6};

static const rows_field detail_share_fields[] = {
    {.name = "subject", .shape = DETAIL_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "used", .shape = DETAIL_SHAPE, .key = 2, .kind = ROWS_COLUMN_SHARE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Used"},
};
static const rows_table detail_share_table = {.columns = detail_share_fields, .shape = DETAIL_SHAPE, .column_count = 2};

static const rows_field detail_rich_fields[] = {
    {.name = "id", .shape = DETAIL_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "heading", .shape = DETAIL_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_STAFF, .label = "Heading"},
    {.name = "note_three", .shape = DETAIL_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Note"},
    {.name = "day_two", .shape = DETAIL_SHAPE, .key = 4, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "qty_one", .shape = DETAIL_SHAPE, .key = 5, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Count"},
    {.name = "fee_three", .shape = DETAIL_SHAPE, .key = 6, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .label = "Fee"},
    {.name = "state_one", .shape = DETAIL_SHAPE, .key = 7, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "when_two", .shape = DETAIL_SHAPE, .key = 8, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "When"},
    {.name = "time_one", .shape = DETAIL_SHAPE, .key = 9, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Time"},
    {.name = "code_two", .shape = DETAIL_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Code"},
    {.name = "room_three", .shape = DETAIL_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Room"},
    {.name = "id", .shape = DETAIL_PARTS_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "part_name", .shape = DETAIL_PARTS_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Part"},
    {.name = "part_cost", .shape = DETAIL_PARTS_SHAPE, .key = 3, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Cost"},
    {.name = "part_state", .shape = DETAIL_PARTS_SHAPE, .key = 4, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "part_link", .shape = DETAIL_PARTS_SHAPE, .key = 5, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "id", .shape = DETAIL_PEOPLE_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "person_name", .shape = DETAIL_PEOPLE_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_GUEST, .label = "Guest"},
};
static const rows_list detail_rich_lists[] = {
    {.name = "parts", .shape = DETAIL_PARTS_SHAPE, .parent = DETAIL_SHAPE},
    {.name = "people", .shape = DETAIL_PEOPLE_SHAPE, .parent = DETAIL_SHAPE},
};
static const rows_table detail_rich_table = {
    .columns = detail_rich_fields, .lists = detail_rich_lists, .shape = DETAIL_SHAPE, .column_count = 18, .list_count = 2};

static const rows_field detail_many_fields[] = {
    {.name = "f_one", .shape = DETAIL_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "A"},
    {.name = "f_two", .shape = DETAIL_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "B"},
    {.name = "f_three", .shape = DETAIL_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "C"},
    {.name = "f_four", .shape = DETAIL_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "D"},
    {.name = "f_five", .shape = DETAIL_SHAPE, .key = 5, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "E"},
    {.name = "f_six", .shape = DETAIL_SHAPE, .key = 6, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "F"},
    {.name = "f_seven", .shape = DETAIL_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "G"},
    {.name = "f_eight", .shape = DETAIL_SHAPE, .key = 8, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "H"},
    {.name = "f_nine", .shape = DETAIL_SHAPE, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "I"},
    {.name = "f_ten", .shape = DETAIL_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "J"},
    {.name = "f_eleven", .shape = DETAIL_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "K"},
    {.name = "f_twelve", .shape = DETAIL_SHAPE, .key = 12, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "L"},
    {.name = "f_extra", .shape = DETAIL_SHAPE, .key = 13, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "M"},
    {.name = "col_a", .shape = 2, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "A"},
    {.name = "col_b", .shape = 3, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "B"},
    {.name = "col_c", .shape = 4, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "C"},
    {.name = "col_d", .shape = 5, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "D"},
};
static const rows_list detail_many_lists[] = {
    {.name = "list_one", .shape = 2, .parent = DETAIL_SHAPE},
    {.name = "list_two", .shape = 3, .parent = DETAIL_SHAPE},
    {.name = "list_three", .shape = 4, .parent = DETAIL_SHAPE},
    {.name = "list_four", .shape = 5, .parent = DETAIL_SHAPE},
};
static const rows_table detail_twelve_table = {.columns = detail_many_fields, .shape = DETAIL_SHAPE, .column_count = 12};
static const rows_table detail_thirteen_table = {
    .columns = detail_many_fields, .lists = detail_many_lists, .shape = DETAIL_SHAPE, .column_count = 17, .list_count = 4};

static const screendoc_read detail_reads[] = {
    {.name = "desk.small", .table = &detail_small_table, .says = "subject"},
    {.name = "desk.rich", .table = &detail_rich_table, .says = "heading"},
};
static const screendoc_rules detail_rules = {.reads = detail_reads, .read_count = 2, .moves = true};

static char detail_room[DETAIL_BUF];
static char detail_reasons[SCREENDOC_REASONS_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char detail_arena[DETAIL_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char detail_feed_arena[DETAIL_ARENA];
static screendoc detail_parsed;

static face_detail_ask detail_base_ask(const rows_table *table, const char *read) {
    return (face_detail_ask){
        .table = table,
        .name = core_str_from_cstr("item"),
        .read = core_str_from_cstr(read),
        .title = core_str_from_cstr("Item"),
        .icon = core_str_from_cstr("info"),
    };
}

static bool detail_doc_check(core_str_t text, core_str_t screen) {
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = text, .screen = screen, .rules = &detail_rules, .arena = &arena};
    if (!core_arena_init(&arena, detail_arena, sizeof detail_arena)) return false;
    if (!core_buf_init(&reasons, detail_reasons, sizeof detail_reasons)) return false;
    return screendoc_check(&detail_parsed, &input, &reasons);
}

static screendoc_feed detail_make_feed(const char *json_text, uint8_t rows_count) {
    core_arena_t arena;
    screendoc_feed feed = {0};
    if (!core_arena_init(&arena, detail_feed_arena, sizeof detail_feed_arena)) return feed;
    if (json_parse(&arena, core_str_from_cstr(json_text), NULL, &feed.data, NULL) != JSON_OK) return feed;
    feed.rows[0] = rows_count;
    return feed;
}

static screenweight detail_weight(ctest_t *test) {
    screenweight weight = {0};
    for (uint32_t index = 0; index < detail_parsed.part_count; index++) {
        CHECK(test, screenweight_add(&weight, detail_parsed.parts[index].value));
    }
    return weight;
}

static const char detail_small_expected[] =
    "{\"surfaceId\":\"item\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Item\",\"icon\":\"info\","
    "\"sources\":{\"item\":{\"read\":\"desk.small\",\"rows\":1}}}}},"
    "\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"rows\"]},"
    "{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/item/none\",\"componentId\":\"calm_t\"}},"
    "{\"id\":\"calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"rows\",\"component\":\"Column\",\"children\":{\"path\":\"/item/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"f0\",\"f1\"]},"
    "{\"id\":\"f0\",\"component\":\"Row\",\"children\":[\"k0\",\"v0\"]},"
    "{\"id\":\"k0\",\"component\":\"Text\",\"text\":\"Subject\",\"variant\":\"caption\",\"weight\":1},"
    "{\"id\":\"v0\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"subject\"},\"weight\":2},"
    "{\"id\":\"f1\",\"component\":\"Row\",\"children\":[\"k1\",\"v1\"]},"
    "{\"id\":\"k1\",\"component\":\"Text\",\"text\":\"State\",\"variant\":\"caption\",\"weight\":1},"
    "{\"id\":\"v1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"status\"},\"weight\":2}"
    "]}";

static void t_face_detail_two_facts_literal(ctest_t *test) {
    core_buf_t out;
    face_detail_ask ask = detail_base_ask(&detail_small_table, "desk.small");
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK_EQ_STR(test, core_buf_cstr(&out), detail_small_expected);
    CHECK(test, detail_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "\"rows\":1") != NULL);
}

static void t_face_detail_headline_nine_facts_and_list(ctest_t *test) {
    static const char *const want_names[9] = {
        "qty_one", "state_one", "time_one", "day_two", "when_two", "code_two", "note_three", "fee_three", "room_three"};
    face_detail_list list_spec = {.name = "parts", .title = core_str_from_cstr("Parts"), .opens = "part_link"};
    face_detail_ask ask = detail_base_ask(&detail_rich_table, "desk.rich");
    ask.headline = "heading";
    ask.lists = &list_spec;
    ask.list_count = 1;
    face_detail_plan plan;
    core_buf_t out;
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 9);
    CHECK_EQ_U64(test, plan.dropped, 0);
    for (uint32_t index = 0; index < 9; index++) CHECK_EQ_STR(test, plan.facts[index]->name, want_names[index]);
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, detail_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, detail_weight(test).kept <= FACE_DETAIL_KEPT_MAX);
}

static void t_face_detail_twelve_and_thirteen_facts(ctest_t *test) {
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&detail_twelve_table, "desk.twelve");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 12);
    CHECK_EQ_U64(test, plan.dropped, 0);
    ask.table = &detail_thirteen_table;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 12);
    CHECK_EQ_U64(test, plan.dropped, 1);
}

static void t_face_detail_a_share_is_no_fact(ctest_t *test) {
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&detail_share_table, "desk.share");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 1);
    CHECK_EQ_STR(test, plan.facts[0]->name, "subject");
}

static void t_face_detail_a_share_hides_no_words_of_a_figure(ctest_t *test) {
    static const rows_field fields[] = {
        {.name = "subject", .shape = DETAIL_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
        {.name = "used", .shape = DETAIL_SHAPE, .key = 2, .kind = ROWS_COLUMN_SHARE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Used",
         .words_of = 3},
        {.name = "fee", .shape = DETAIL_SHAPE, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Fee"},
        {.name = "fee_words", .shape = DETAIL_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Fee",
         .words_of = 3},
    };
    static const rows_table table = {.columns = fields, .shape = DETAIL_SHAPE, .column_count = 4};
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&table, "desk.share");
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 2);
    CHECK_EQ_STR(test, plan.count > 1 ? plan.facts[1]->name : "no second fact", "fee_words");
}

static void t_face_detail_three_and_four_lists(ctest_t *test) {
    static const face_detail_list specs[4] = {
        {.name = "list_one", .title = {.ptr = "One", .len = 3}},
        {.name = "list_two", .title = {.ptr = "Two", .len = 3}},
        {.name = "list_three", .title = {.ptr = "Three", .len = 5}},
        {.name = "list_four", .title = {.ptr = "Four", .len = 4}},
    };
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&detail_thirteen_table, "desk.thirteen");
    ask.lists = specs;
    ask.list_count = 3;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    ask.list_count = 4;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
}

static void t_face_detail_left_out_fact_and_headline(ctest_t *test) {
    core_buf_t out;
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&detail_rich_table, "desk.rich");
    ask.headline = "heading";
    ask.classes_left_out = (UINT32_C(1) << ROWS_CLASS_MONEY) | (UINT32_C(1) << ROWS_CLASS_STAFF);
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 8);
    CHECK_EQ_U64(test, plan.dropped, 0);
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, detail_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "heading") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "fee_three") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"Heading\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"Fee\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "not shown") == NULL);
}

static void t_face_detail_left_out_list_col_and_whole_list(ctest_t *test) {
    static const face_detail_list specs[2] = {
        {.name = "parts", .title = {.ptr = "Parts", .len = 5}, .opens = "part_link"},
        {.name = "people", .title = {.ptr = "People", .len = 6}},
    };
    core_buf_t out;
    face_detail_ask ask = detail_base_ask(&detail_rich_table, "desk.rich");
    ask.lists = specs;
    ask.list_count = 2;
    ask.classes_left_out = (UINT32_C(1) << ROWS_CLASS_PAY) | (UINT32_C(1) << ROWS_CLASS_GUEST);
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, detail_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "part_cost") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "part_name") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "people") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "person_name") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"People\"") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "not shown") == NULL);
}

static void t_face_detail_every_class_left_out(ctest_t *test) {
    static const face_detail_list spec = {.name = "parts", .title = {.ptr = "Parts", .len = 5}, .opens = "part_link"};
    core_buf_t out;
    face_detail_plan plan;
    face_detail_ask ask = detail_base_ask(&detail_rich_table, "desk.rich");
    ask.lists = &spec;
    ask.list_count = 1;
    ask.classes_left_out = UINT32_MAX;
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_NO_COLUMN);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void t_face_detail_removed_thing_draws_sentence(ctest_t *test) {
    core_buf_t out;
    face_detail_ask ask = detail_base_ask(&detail_small_table, "desk.small");
    CHECK(test, core_buf_init(&out, detail_room, sizeof detail_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, detail_doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "\"/item/none\"") != NULL);
    screendoc_feed gone = detail_make_feed("{\"item\":{\"rows\":[],\"none\":[{\"text\":\"No item found.\"}]}}", 0);
    CHECK_EQ_U64(test, screendoc_drawn(&detail_parsed, &gone), 4);
    screendoc_feed here = detail_make_feed("{\"item\":{\"rows\":[{\"subject\":\"Room\",\"status\":\"open\"}],\"none\":[]}}", 1);
    CHECK_EQ_U64(test, screendoc_drawn(&detail_parsed, &here), 10);
}

CTEST_SUITE("face_detail",
            {"a_share_is_no_fact", t_face_detail_a_share_is_no_fact},
            {"a_share_hides_no_words_of_a_figure", t_face_detail_a_share_hides_no_words_of_a_figure},
            {"two_facts_literal", t_face_detail_two_facts_literal},
            {"headline_nine_facts_and_list", t_face_detail_headline_nine_facts_and_list},
            {"twelve_and_thirteen_facts", t_face_detail_twelve_and_thirteen_facts},
            {"three_and_four_lists", t_face_detail_three_and_four_lists},
            {"left_out_fact_and_headline", t_face_detail_left_out_fact_and_headline},
            {"left_out_list_col_and_whole_list", t_face_detail_left_out_list_col_and_whole_list},
            {"every_class_left_out", t_face_detail_every_class_left_out},
            {"removed_thing_draws_sentence", t_face_detail_removed_thing_draws_sentence})
