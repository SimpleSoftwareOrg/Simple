#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/facelist/face_list.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenweight/screenweight.h"

enum {
    DOC_BUF = 16384,
    DOC_FEED = 32768,
    DOC_SHAPE = 1,
    DOC_CELL_LEN = 56,
    DOC_ROWS_FULL = 40,
    DOC_ARENA = 524288,
    DOC_PARTS_CAP = 25
};

static const rows_field doc_notices_fields[] = {
    {.name = "id", .shape = DOC_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "subject", .shape = DOC_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "status", .shape = DOC_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "open", .shape = DOC_SHAPE, .key = 4, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table doc_notices_table = {.columns = doc_notices_fields, .shape = DOC_SHAPE, .column_count = 4};

static const rows_field doc_articles_fields[] = {
    {.name = "id", .shape = DOC_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "headline", .shape = DOC_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Headline"},
    {.name = "state", .shape = DOC_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "published", .shape = DOC_SHAPE, .key = 4, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Published"},
    {.name = "day", .shape = DOC_SHAPE, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "price", .shape = DOC_SHAPE, .key = 6, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_MONEY, .label = "SecretPrice"},
    {.name = "open", .shape = DOC_SHAPE, .key = 7, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table doc_articles_table = {.columns = doc_articles_fields, .shape = DOC_SHAPE, .column_count = 7};

static const rows_field doc_single_fields[] = {
    {.name = "title", .shape = DOC_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
};
static const rows_table doc_single_table = {.columns = doc_single_fields, .shape = DOC_SHAPE, .column_count = 1};

static const screendoc_argument doc_days_arg[] = {{.name = "days", .least = 1, .most = 30}};
static const screendoc_read doc_reads[] = {
    {.name = "desk.notices", .table = &doc_notices_table, .says = "subject", .arguments = doc_days_arg, .argument_count = 1},
    {.name = "desk.articles", .table = &doc_articles_table, .says = "headline"},
    {.name = "desk.single", .table = &doc_single_table, .says = "title"},
};
static const screendoc_rules doc_rules = {.reads = doc_reads, .read_count = 3, .moves = true};

static char doc_room[DOC_BUF];
static char doc_copy[DOC_BUF];
static char doc_feed_room[DOC_FEED];
static char doc_reasons[SCREENDOC_REASONS_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char doc_arena[DOC_ARENA];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char doc_feed_arena[DOC_ARENA];
static screendoc doc_parsed;

static face_list_ask doc_make_ask(const rows_table *table, const char *name, const char *read, uint32_t room) {
    return (face_list_ask){
        .table = table,
        .name = core_str_from_cstr(name),
        .read = core_str_from_cstr(read),
        .title = core_str_from_cstr("Notices"),
        .icon = core_str_from_cstr("info"),
        .room = room,
        .rows = 10,
    };
}

static bool doc_check(core_str_t text, core_str_t screen) {
    core_arena_t arena;
    core_buf_t reasons;
    screendoc_input input = {.text = text, .screen = screen, .rules = &doc_rules, .arena = &arena};
    if (!core_arena_init(&arena, doc_arena, sizeof doc_arena) || !core_buf_init(&reasons, doc_reasons, sizeof doc_reasons)) return false;
    return screendoc_check(&doc_parsed, &input, &reasons);
}

static screendoc_feed doc_make_feed(const char *name, uint32_t count, const char *cell) {
    core_buf_t buf;
    core_arena_t arena;
    screendoc_feed feed = {0};
    if (!core_buf_init(&buf, doc_feed_room, sizeof doc_feed_room)) return feed;
    core_buf_put_str(&buf, core_str_from_cstr("{\""));
    core_buf_put_str(&buf, core_str_from_cstr(name));
    core_buf_put_str(&buf, core_str_from_cstr("\":{\"rows\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(&buf, ',');
        core_buf_put_str(&buf, core_str_from_cstr("{\"subject\":\""));
        core_buf_put_str(&buf, core_str_from_cstr(cell));
        core_buf_put_str(&buf, core_str_from_cstr("\",\"headline\":\""));
        core_buf_put_str(&buf, core_str_from_cstr(cell));
        core_buf_put_str(&buf, core_str_from_cstr("\",\"title\":\""));
        core_buf_put_str(&buf, core_str_from_cstr(cell));
        core_buf_put_str(&buf, core_str_from_cstr("\",\"status\":\"open\",\"state\":\"open\",\"day\":\"Mon\",\"published\":\"now\",\"price\":\"10\"}"));
    }
    core_buf_put_str(&buf, core_str_from_cstr("],\"none\":"));
    core_buf_put_str(&buf, core_str_from_cstr(count == 0 ? "[{\"text\":\"Nothing here yet.\"}]" : "[]"));
    core_buf_put_str(&buf, core_str_from_cstr("}}"));
    if (!core_arena_init(&arena, doc_feed_arena, sizeof doc_feed_arena)) return feed;
    if (json_parse(&arena, core_buf_str(&buf), NULL, (json_output_t){&feed.data, NULL}) != JSON_OK) return feed;
    feed.rows[0] = (uint8_t)count;
    return feed;
}

static screenweight doc_weight(ctest_t *test) {
    screenweight weight = {0};
    for (uint32_t index = 0; index < doc_parsed.part_count; index++) {
        CHECK(test, screenweight_add(&weight, doc_parsed.parts[index].value));
    }
    return weight;
}

static void doc_check_feeds(ctest_t *test, const face_list_ask *ask) {
    screendoc_feed empty = doc_make_feed(ask->name.ptr, 0, "");
    screendoc_feed one = doc_make_feed(ask->name.ptr, 1, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    screendoc_feed forty = doc_make_feed(ask->name.ptr, DOC_ROWS_FULL, "row");
    CHECK(test, screendoc_drawn(&doc_parsed, &empty) <= SCREENDOC_DRAWN_MAX);
    CHECK(test, screendoc_stored(&doc_parsed, &empty) <= SCREENDOC_STORED_MAX);
    CHECK(test, screendoc_drawn(&doc_parsed, &one) <= SCREENDOC_DRAWN_MAX);
    CHECK(test, screendoc_stored(&doc_parsed, &one) <= SCREENDOC_STORED_MAX);
    CHECK(test, screendoc_stored(&doc_parsed, &forty) <= SCREENDOC_STORED_MAX);
    if (ask->opens == NULL) CHECK(test, screendoc_drawn(&doc_parsed, &forty) <= SCREENDOC_DRAWN_MAX);
}

static void doc_verify_case(ctest_t *test, const face_list_ask *ask) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(ask, &out), FACE_LIST_MADE);
    CHECK(test, doc_check(core_buf_str(&out), ask->name));
    CHECK(test, doc_parsed.part_count <= DOC_PARTS_CAP);
    screenweight weight = doc_weight(test);
    CHECK(test, weight.kept <= FACE_LIST_KEPT_MAX);
    CHECK(test, weight.sent <= SCREENDOC_SENT_MAX);
    doc_check_feeds(test, ask);
}

static void t_face_list_documents_at_three_rooms(ctest_t *test) {
    static const uint32_t rooms[] = {358, 768, 1184};
    for (uint32_t index = 0; index < 3; index++) {
        face_list_ask notices = doc_make_ask(&doc_notices_table, "notices", "desk.notices", rooms[index]);
        face_list_ask articles = doc_make_ask(&doc_articles_table, "articles", "desk.articles", rooms[index]);
        face_list_ask single = doc_make_ask(&doc_single_table, "single", "desk.single", rooms[index]);
        doc_verify_case(test, &notices);
        notices.opens = "open";
        doc_verify_case(test, &notices);
        doc_verify_case(test, &articles);
        articles.opens = "open";
        doc_verify_case(test, &articles);
        doc_verify_case(test, &single);
    }
}

static void t_face_list_single_row_fifty_six_letters_forty_rows(ctest_t *test) {
    char fifty_six[DOC_CELL_LEN + 1];
    memset(fifty_six, 'm', DOC_CELL_LEN);
    fifty_six[DOC_CELL_LEN] = '\0';
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_single_table, "single", "desk.single", 768);
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    screendoc_feed forty = doc_make_feed("single", DOC_ROWS_FULL, fifty_six);
    CHECK(test, screendoc_drawn(&doc_parsed, &forty) <= SCREENDOC_DRAWN_MAX);
    CHECK(test, screendoc_stored(&doc_parsed, &forty) <= SCREENDOC_STORED_MAX);
    CHECK(test, doc_weight(test).kept <= 1500);
}

static void t_face_list_phone_document_literal(ctest_t *test) {
    static const char expected[] =
        "{\"surfaceId\":\"notices\","
        "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
        "\"metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Notices\",\"icon\":\"info\","
        "\"sources\":{\"notices\":{\"read\":\"desk.notices\",\"rows\":10}}}}},"
        "\"components\":["
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"rows\"]},"
        "{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/notices/none\",\"componentId\":\"calm_t\"}},"
        "{\"id\":\"calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
        "{\"id\":\"rows\",\"component\":\"Column\",\"children\":{\"path\":\"/notices/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Row\",\"justify\":\"spaceBetween\",\"children\":[\"row_l\"]},"
        "{\"id\":\"row_l\",\"component\":\"Column\",\"weight\":1,\"children\":[\"c0\",\"c2\"]},"
        "{\"id\":\"c0\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"subject\"}},"
        "{\"id\":\"c2\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"status\"},\"variant\":\"caption\"}"
        "]}";
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_notices_table, "notices", "desk.notices", 358);
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK_EQ_STR(test, core_buf_cstr(&out), expected);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "\"c1\"") == NULL);
}

static const char doc_wide_expected[] =
    "{\"surfaceId\":\"notices\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\","
    "\"metadata\":{\"extensions\":{\"simple_screen\":{\"title\":\"Notices\",\"icon\":\"info\","
    "\"sources\":{\"notices\":{\"read\":\"desk.notices\",\"rows\":10,\"args\":{\"days\":7}}}}}},"
    "\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"calm\",\"head\",\"rows\"]},"
    "{\"id\":\"calm\",\"component\":\"Column\",\"children\":{\"path\":\"/notices/none\",\"componentId\":\"calm_t\"}},"
    "{\"id\":\"calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}},"
    "{\"id\":\"head\",\"component\":\"Row\",\"children\":[\"h0\",\"h1\",\"h_go\"]},"
    "{\"id\":\"h0\",\"component\":\"Text\",\"text\":\"Subject\",\"variant\":\"caption\",\"weight\":9},"
    "{\"id\":\"h1\",\"component\":\"Text\",\"text\":\"State\",\"variant\":\"caption\",\"weight\":7},"
    "{\"id\":\"h_go\",\"component\":\"Text\",\"text\":\"Open\",\"variant\":\"caption\",\"weight\":2},"
    "{\"id\":\"rows\",\"component\":\"Column\",\"children\":{\"path\":\"/notices/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Button\",\"variant\":\"borderless\","
    "\"action\":{\"event\":{\"name\":\"_go\",\"context\":{\"to\":{\"@path\":\"open\"}}}},\"child\":\"row_r\"},"
    "{\"id\":\"row_r\",\"component\":\"Row\",\"children\":[\"c0\",\"c1\",\"row_go\"]},"
    "{\"id\":\"row_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"weight\":2},"
    "{\"id\":\"c0\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"subject\"},\"weight\":9},"
    "{\"id\":\"c1\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"status\"},\"weight\":7}"
    "]}";

static void t_face_list_wide_document_literal(ctest_t *test) {
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_notices_table, "notices", "desk.notices", 768);
    ask.opens = "open";
    ask.arguments = core_str_from_cstr("{\"days\":7}");
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK_EQ_STR(test, core_buf_cstr(&out), doc_wide_expected);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
}

static void t_face_list_phone_same(ctest_t *test) {
    t_face_list_phone_document_literal(test);
}

static const char doc_arrow_head[] =
    "{\"id\":\"head\",\"component\":\"Row\",\"children\":[\"h0\",\"h1\",\"h_go\"]},"
    "{\"id\":\"h0\",\"component\":\"Text\",\"text\":\"Subject\",\"variant\":\"caption\",\"weight\":9},"
    "{\"id\":\"h1\",\"component\":\"Text\",\"text\":\"State\",\"variant\":\"caption\",\"weight\":7},"
    "{\"id\":\"h_go\",\"component\":\"Text\",\"text\":\"Open\",\"variant\":\"caption\",\"weight\":2},";
static const char doc_arrow_row[] =
    "{\"id\":\"row_r\",\"component\":\"Row\",\"children\":[\"c0\",\"c1\",\"row_go\"]},"
    "{\"id\":\"row_go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"weight\":2},";

static void t_face_list_arrow_in_row(ctest_t *test) {
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_notices_table, "notices", "desk.notices", 768);
    ask.opens = "open";
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), doc_arrow_head) != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), doc_arrow_row) != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "row_in") == NULL);
    ask.opens = NULL;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), "row_go") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "h_go") == NULL);
}

static void t_face_list_rows_41_and_buffer_rollback(ctest_t *test) {
    core_buf_t out;
    core_buf_t copy;
    face_list_ask ask = doc_make_ask(&doc_notices_table, "notices", "desk.notices", 358);
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK(test, core_buf_init(&copy, doc_copy, sizeof doc_copy));
    ask.rows = 41;
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    ask.rows = 10;
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK_EQ_U64(test, face_list_write(&ask, &copy), FACE_LIST_MADE);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), core_buf_str(&copy).ptr, core_buf_len(&copy));
    size_t needed = core_buf_len(&out);
    CHECK(test, core_buf_init(&out, doc_room, needed));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    CHECK(test, core_buf_init(&out, doc_room, needed + 5));
    core_buf_put_str(&out, core_str_from_cstr("keep:"));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&out), 5);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "keep:");
}

static void t_face_list_quotes_and_bad_utf8(ctest_t *test) {
    static const rows_field quoted_fields[] = {
        {.name = "title", .shape = DOC_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Say \"hi\""},
    };
    rows_table quoted = {.columns = quoted_fields, .shape = DOC_SHAPE, .column_count = 1};
    core_buf_t out;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    face_list_ask ask = doc_make_ask(&quoted, "single", "desk.single", 768);
    ask.title = core_str_from_cstr("List \"A\"");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), "\\\"A\\\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\\\"hi\\\"") != NULL);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    ask.name = core_str_from_cstr("bad\"name");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("bad\xff");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
}

static void t_face_list_bad_utf8_title_and_label(ctest_t *test) {
    static const rows_field bad_label_fields[] = {
        {.name = "title", .shape = DOC_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "bad\xff"},
    };
    rows_table bad_label = {.columns = bad_label_fields, .shape = DOC_SHAPE, .column_count = 1};
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_single_table, "single", "desk.single", 768);
    ask.title = core_str_from_cstr("bad\xff");
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    ask.title = core_str_from_cstr("Ok");
    ask.table = &bad_label;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    face_list_fault label_fault = face_list_write(&ask, &out);
    CHECK(test, label_fault == FACE_LIST_WRONG_ASK || label_fault == FACE_LIST_UNTOLD);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void t_face_list_bad_arguments_refused(ctest_t *test) {
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_notices_table, "notices", "desk.notices", 768);
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    ask.name = core_str_from_cstr("answers");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("notices");
    ask.arguments = core_str_from_cstr("[1,2]");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    ask.arguments = core_str_from_cstr("{\"days\":");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
    ask.arguments = core_str_from_cstr("{\"days\":\"bad\xff\"}");
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0);
}

static void t_face_list_left_out_class_leaves_no_trace(ctest_t *test) {
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_articles_table, "articles", "desk.articles", 1184);
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_MONEY;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    CHECK(test, strstr(core_buf_cstr(&out), "price") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "SecretPrice") == NULL);
}

static void t_face_list_shown_columns_match_bound(ctest_t *test) {
    core_buf_t out;
    face_list_ask ask = doc_make_ask(&doc_articles_table, "articles", "desk.articles", 1184);
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_MONEY;
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    rows_bound bound = {.rows = 1, .classes_left_out = ask.classes_left_out};
    for (uint32_t index = 0; index < doc_articles_table.column_count; index++) {
        if (screendoc_shows_column(&doc_parsed.sources[0], index)) bound.columns[0] |= UINT64_C(1) << index;
    }
    CHECK(test, !rows_bound_misses(&doc_articles_table, &bound));
    CHECK_EQ_U64(test, bound.columns[0], (UINT64_C(1) << 1) | (UINT64_C(1) << 2) | (UINT64_C(1) << 3) | (UINT64_C(1) << 4));
    ask.opens = "open";
    CHECK(test, core_buf_init(&out, doc_room, sizeof doc_room));
    CHECK_EQ_U64(test, face_list_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, doc_check(core_buf_str(&out), ask.name));
    uint64_t with_link = 0;
    for (uint32_t index = 0; index < doc_articles_table.column_count; index++) {
        if (screendoc_shows_column(&doc_parsed.sources[0], index)) with_link |= UINT64_C(1) << index;
    }
    CHECK_EQ_U64(test, with_link, bound.columns[0] | (UINT64_C(1) << 6));
}

CTEST_SUITE("face_list_document",
            {"documents_at_three_rooms", t_face_list_documents_at_three_rooms},
            {"single_row_fifty_six_letters_forty_rows", t_face_list_single_row_fifty_six_letters_forty_rows},
            {"phone_document_literal", t_face_list_phone_document_literal},
            {"phone_same", t_face_list_phone_same},
            {"wide_document_literal", t_face_list_wide_document_literal},
            {"arrow_in_row", t_face_list_arrow_in_row},
            {"rows_41_and_buffer_rollback", t_face_list_rows_41_and_buffer_rollback},
            {"quotes_and_bad_utf8", t_face_list_quotes_and_bad_utf8},
            {"bad_utf8_title_and_label", t_face_list_bad_utf8_title_and_label},
            {"bad_arguments_refused", t_face_list_bad_arguments_refused},
            {"left_out_class_leaves_no_trace", t_face_list_left_out_class_leaves_no_trace},
            {"shown_columns_match_bound", t_face_list_shown_columns_match_bound})
