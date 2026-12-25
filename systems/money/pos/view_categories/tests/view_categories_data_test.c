#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "systems/money/pos/view_categories/tests/view_categories_data_kit.h"

enum {
    DATA_JSON_BYTES = 2048,
    DATA_ARENA_BYTES = 8192,
    DATA_FIRST_GROUP = 100,
    DATA_STAND_MARK = 987654,
    DATA_TAX_MARK = 4242,
    DATA_UNIT_MARK = 3131,
    DATA_DELETED_COUNT = 7,
    DATA_IDS_CAP = 64,
    DATA_ID_BYTES = 24
};

typedef struct vc_data_expect {
    const char *item_id;
    const char *field;
    const char *value;
} vc_data_expect;

typedef struct vc_data_sync_expect {
    const char *item_id;
    const char *sync_word;
    const char *why_word;
} vc_data_sync_expect;

static const char view_categories_data_cyrillic_56[] =
    "\xD0\x90\xD0\x91\xD0\x92\xD0\x93\xD0\x94\xD0\x95\xD0\x96\xD0\x97"
    "\xD0\x98\xD0\x99\xD0\x9A\xD0\x9B\xD0\x9C\xD0\x9D\xD0\x9E\xD0\x9F"
    "\xD0\xA0\xD0\xA1\xD0\xA2\xD0\xA3\xD0\xA4\xD0\xA5\xD0\xA6\xD0\xA7"
    "\xD0\xA8\xD0\xA9\xD0\xAA\xD0\xAC";

static void view_categories_data_check_column(ctest_t *test, const rows_field *column, const rows_field *expected) {
    CHECK_EQ_STR(test, column->name, expected->name);
    CHECK_EQ_U64(test, column->shape, expected->shape);
    CHECK_EQ_U64(test, column->key, expected->key);
    CHECK_EQ_U64(test, column->kind, expected->kind);
    CHECK_EQ_U64(test, column->rank, expected->rank);
    CHECK_EQ_U64(test, column->class, expected->class);
    CHECK_EQ_STR(test, column->label, expected->label);
    CHECK_EQ_U64(test, column->words_of, expected->words_of);
}

static void view_categories_data_table_spec(ctest_t *test) {
    static const rows_field expected[9] = {
        {.name = "id", .shape = 4, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = 3, .class = 1, .label = "Number"},
        {.name = "open", .shape = 4, .key = 2, .kind = ROWS_COLUMN_LINK, .rank = 1, .class = 1, .label = "Open"},
        {.name = "name", .shape = 4, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = 1, .class = 1, .label = "Category"},
        {.name = "on_sale", .shape = 4, .key = 4, .kind = ROWS_COLUMN_NUMBER, .rank = 1, .class = 1, .label = "On sale"},
        {.name = "retired", .shape = 4, .key = 5, .kind = ROWS_COLUMN_NUMBER, .rank = 2, .class = 1, .label = "Not on sale"},
        {.name = "order", .shape = 4, .key = 6, .kind = ROWS_COLUMN_NUMBER, .rank = 3, .class = 1, .label = "Order"},
        {.name = "sync", .shape = 4, .key = 7, .kind = ROWS_COLUMN_STATE, .rank = 2, .class = 1, .label = "Till"},
        {.name = "sync_words", .shape = 4, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = 2, .class = 1, .label = "Till",
         .words_of = 7},
        {.name = "why", .shape = 4, .key = 8, .kind = ROWS_COLUMN_WORDS, .rank = 3, .class = 1, .label = "What the till said"},
    };
    CHECK(test, rows_table_sound(&view_categories_list_table));
    CHECK(test, rows_table_told(&view_categories_list_table));
    CHECK(test, rows_table_ids(&view_categories_list_table, VIEW_CATEGORIES_SHAPE_CATEGORY));
    CHECK_EQ_U64(test, view_categories_list_table.shape, 4);
    CHECK_EQ_U64(test, view_categories_list_table.column_count, 9);
    CHECK_EQ_U64(test, view_categories_list_table.list_count, 0);
    CHECK_EQ_U64(test, view_categories_list_table.left_count, 0);
    for (uint32_t index = 0; index < 9u; index++) {
        view_categories_data_check_column(test, &view_categories_list_table.columns[index], &expected[index]);
    }
}

static bool view_categories_data_seed_sync(void) {
    vc_category_spec refused_why = {.change = 3, .rev = 1, .group = VC_HOT, .order = 4, .kind = POS_CHANGE_UPDATE,
                                    .mask = POS_CATEGORY_FIELD_ORDER};
    vc_category_spec refused_bare = {.change = 4, .rev = 1, .group = VC_SOFT, .order = 5, .kind = POS_CHANGE_UPDATE,
                                     .mask = POS_CATEGORY_FIELD_ORDER};
    return vc_listed_menu() && vc_group(20, "Plain") &&
           vc_local_category(1, 2, "Patio") &&
           vc_local_category(2, 3, "Rooftop") && vc_category_held(2, "Till timed out") &&
           vc_category_update(&refused_why) && vc_category_failed(3, "Duplicate label") &&
           vc_category_update(&refused_bare) && vc_category_failed(4, "");
}

static void view_categories_data_check_full_row(ctest_t *test, const rows_data *data) {
    rows_place place = {0};
    CHECK(test, vc_data_find_id(data, "5", &place));
    CHECK(test, vc_data_cell_eq(data, place, "id", "5"));
    CHECK(test, vc_data_cell_eq(data, place, "open", "group:5"));
    CHECK(test, vc_data_cell_eq(data, place, "name", "Cocktails"));
    CHECK(test, vc_data_cell_eq(data, place, "on_sale", "2"));
    CHECK(test, vc_data_cell_eq(data, place, "retired", "0"));
    CHECK(test, vc_data_cell_eq(data, place, "order", "3"));
    CHECK(test, vc_data_cell_eq(data, place, "sync", "in_the_till"));
    CHECK(test, !vc_data_has_cell(data, place, "why"));
}

static void view_categories_data_check_sync_row(ctest_t *test, const rows_data *data, const vc_data_sync_expect *row) {
    rows_place place = {0};
    CHECK(test, vc_data_find_id(data, row->item_id, &place));
    if (row->sync_word == NULL) {
        CHECK(test, !vc_data_has_cell(data, place, "sync"));
    } else {
        CHECK(test, vc_data_cell_eq(data, place, "sync", row->sync_word));
    }
    if (row->why_word == NULL) {
        CHECK(test, !vc_data_has_cell(data, place, "why"));
    } else {
        CHECK(test, vc_data_cell_eq(data, place, "why", row->why_word));
    }
}

static void view_categories_data_full_row_and_sync_words(ctest_t *test) {
    static vc_data_reply reply;
    static const vc_data_sync_expect rows[] = {
        {"7", "refused", "Duplicate label"},
        {"9", "refused", "no reason given"},
        {"new-2", "not_yet", NULL},
        {"new-3", "not_yet", NULL},
        {"20", NULL, NULL},
    };
    rows_place local = {0};
    CHECK(test, view_categories_data_seed_sync());
    CHECK(test, vc_data_open_list(&reply));
    CHECK_EQ_U64(test, vc_data_row_count(&reply.data), 8);
    view_categories_data_check_full_row(test, &reply.data);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        view_categories_data_check_sync_row(test, &reply.data, &rows[index]);
    }
    CHECK(test, vc_data_find_id(&reply.data, "new-2", &local));
    CHECK(test, vc_data_cell_eq(&reply.data, local, "open", "group:new-2"));
}

static bool view_categories_data_seed_orders(void) {
    if (!vc_reset()) return false;
    if (!vc_group(20, "") || !vc_group(21, "Minus") || !vc_category_listed(21, -5)) return false;
    return vc_group(22, "Plain") && vc_group(23, "Zero") && vc_category_listed(23, 0);
}

static void view_categories_data_check_order(ctest_t *test, const rows_data *data, const char *item_id, const char *want) {
    rows_place place = {0};
    CHECK(test, vc_data_find_id(data, item_id, &place));
    if (want == NULL) {
        CHECK(test, !vc_data_has_cell(data, place, "order"));
        return;
    }
    CHECK(test, vc_data_cell_eq(data, place, "order", want));
}

static void view_categories_data_empty_unnamed_and_orders(ctest_t *test) {
    static vc_data_reply reply;
    rows_place place = {0};
    CHECK(test, view_categories_data_seed_orders());
    CHECK(test, vc_data_open_list(&reply));
    CHECK(test, vc_data_find_id(&reply.data, "20", &place));
    CHECK(test, vc_data_cell_eq(&reply.data, place, "name", "(no name)"));
    CHECK(test, vc_data_cell_eq(&reply.data, place, "on_sale", "0"));
    CHECK(test, vc_data_cell_eq(&reply.data, place, "retired", "0"));
    view_categories_data_check_order(test, &reply.data, "20", NULL);
    view_categories_data_check_order(test, &reply.data, "21", "-5");
    view_categories_data_check_order(test, &reply.data, "22", NULL);
    view_categories_data_check_order(test, &reply.data, "23", "0");
}

static bool view_categories_data_seed_many(uint32_t count) {
    char name[4] = "C00";
    if (!vc_reset()) return false;
    for (uint32_t index = 0; index < count; index++) {
        name[1] = (char)('0' + index / 10u);
        name[2] = (char)('0' + index % 10u);
        if (!vc_group(DATA_FIRST_GROUP + index, name)) return false;
        if (!vc_category_listed(DATA_FIRST_GROUP + index, (int32_t)index)) return false;
    }
    return true;
}

static void view_categories_data_check_limit(ctest_t *test, uint32_t seeded, uint32_t shown, uint32_t rest) {
    static vc_data_reply reply;
    rows_place whole;
    CHECK(test, view_categories_data_seed_many(seeded));
    CHECK(test, vc_data_open_list(&reply));
    CHECK_EQ_U64(test, vc_data_row_count(&reply.data), shown);
    whole = (rows_place){0, reply.data.bytes};
    CHECK_EQ_U64(test, rows_data_rest(&reply.data, whole, 4), rest);
    if (seeded == 0u) CHECK_EQ_U64(test, reply.fixed.bytes, 0);
}

static void view_categories_data_row_limits(ctest_t *test) {
    view_categories_data_check_limit(test, 0u, 0u, 0u);
    view_categories_data_check_limit(test, 1u, 1u, 0u);
    view_categories_data_check_limit(test, 40u, 40u, 0u);
    view_categories_data_check_limit(test, 41u, 40u, 1u);
    view_categories_data_check_limit(test, 64u, 40u, 24u);
}

static size_t view_categories_data_skip_line(core_str_t text, size_t offset) {
    while (offset < text.len && text.ptr[offset] != '\n') offset++;
    return offset;
}

static size_t view_categories_data_next_id(core_str_t text, size_t offset, char target[DATA_ID_BYTES]) {
    size_t start = offset + 1u;
    size_t end = start;
    while (end < text.len && text.ptr[end] != ' ' && text.ptr[end] != '\n') end++;
    if (end == start || end - start >= DATA_ID_BYTES) return 0u;
    memcpy(target, text.ptr + start, end - start);
    target[end - start] = '\0';
    return view_categories_data_skip_line(text, end);
}

static size_t view_categories_data_parse_text_ids(core_str_t text, char ids[DATA_IDS_CAP][DATA_ID_BYTES]) {
    size_t count = 0;
    size_t offset = view_categories_data_skip_line(text, 0u);
    while (offset < text.len && count < DATA_IDS_CAP) {
        offset = view_categories_data_next_id(text, offset, ids[count]);
        if (offset == 0u) break;
        count++;
    }
    return count;
}

static void view_categories_data_compare_ids(ctest_t *test, core_str_t shown, const rows_data *data) {
    static char text_ids[DATA_IDS_CAP][DATA_ID_BYTES];
    size_t count = view_categories_data_parse_text_ids(shown, text_ids);
    rows_place place = {0};
    CHECK_EQ_U64(test, count, 8);
    for (size_t index = 0; index < count; index++) {
        CHECK(test, rows_data_next(data, &place));
        CHECK(test, vc_data_cell_eq(data, place, "id", text_ids[index]));
    }
    CHECK(test, !rows_data_next(data, &place));
}

static void view_categories_data_text_and_data_same_order(ctest_t *test) {
    static vc_data_reply text_reply;
    static vc_data_reply data_reply;
    static char text_bytes[ROWS_TEXT_MAX];
    pos_answered_categories text_ask = vc_data_answered(POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_READ, VC_TEXT_CONN);
    core_buf_t buffer;
    CHECK(test, rows_looked(VC_PAGE_CONN));
    CHECK(test, !rows_looked(VC_TEXT_CONN));
    CHECK(test, !rows_looked(7u));
    CHECK(test, view_categories_data_seed_sync());
    CHECK(test, core_buf_init(&buffer, text_bytes, sizeof text_bytes));
    CHECK(test, vc_data_call(&text_ask, NULL, &text_reply));
    CHECK_EQ_U64(test, text_reply.fixed.conn, VC_TEXT_CONN);
    CHECK_EQ_U64(test, text_reply.fixed.is_error, 0);
    CHECK_EQ_U64(test, text_reply.fixed.overflow, 0);
    CHECK(test, rows_render(text_reply.tail, text_reply.fixed.bytes, &buffer) == ROWS_RENDERED);
    CHECK(test, vc_data_open_list(&data_reply));
    view_categories_data_compare_ids(test, core_buf_str(&buffer), &data_reply.data);
}

static void view_categories_data_check_sale(ctest_t *test, const rows_data *data, const char *item_id, const char *want) {
    rows_place place = {0};
    CHECK(test, vc_data_find_id(data, item_id, &place));
    CHECK(test, vc_data_cell_eq(data, place, "on_sale", want));
}

static void view_categories_data_check_absent(ctest_t *test, const char *item_id) {
    static vc_data_reply reply;
    rows_place place = {0};
    CHECK(test, vc_data_open_list(&reply));
    CHECK(test, !vc_data_find_id(&reply.data, item_id, &place));
}

static void view_categories_data_move_and_missing_parent(ctest_t *test) {
    static vc_data_reply reply;
    pos_group_id gone = {.group = 99};
    CHECK(test, vc_listed_menu());
    CHECK(test, vc_item(51, 300, 99, "Orphan"));
    view_categories_data_check_absent(test, "99");
    CHECK(test, vc_item(17, 650, VC_SPECIALS, "Gin tonic"));
    CHECK(test, vc_data_open_list(&reply));
    view_categories_data_check_sale(test, &reply.data, "5", "1");
    view_categories_data_check_sale(test, &reply.data, "15", "1");
    CHECK(test, vc_group(99, "Late"));
    CHECK(test, vc_category_listed(99, 10));
    CHECK(test, vc_data_open_list(&reply));
    view_categories_data_check_sale(test, &reply.data, "99", "1");
    CHECK(test, vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone));
    view_categories_data_check_absent(test, "99");
}

static bool view_categories_data_seed_hostile_reasons(void) {
    vc_category_spec bad_why = {.change = 1, .rev = 1, .group = 13, .order = 3, .kind = POS_CHANGE_UPDATE,
                                .mask = POS_CATEGORY_FIELD_ORDER};
    vc_category_spec ok_why = {.change = 2, .rev = 1, .group = 14, .order = 4, .kind = POS_CHANGE_UPDATE,
                               .mask = POS_CATEGORY_FIELD_ORDER};
    if (!vc_group(13, "Zeta") || !vc_category_listed(13, 3)) return false;
    if (!vc_category_update(&bad_why) || !vc_category_failed(1, "Why\x01\"\\{\n\xff!")) return false;
    if (!vc_group(14, "Omega") || !vc_category_listed(14, 4)) return false;
    return vc_category_update(&ok_why) && vc_category_failed(2, "Quote\"Slash\\Brace{\nLine");
}

static bool view_categories_data_seed_hostile(void) {
    pos_group bad_group = {.group = 11};
    vc_copy(bad_group.name, sizeof bad_group.name, "Bad\x01\x1f\x7f\"\\{\n\xff" "End");
    if (!vc_reset()) return false;
    if (!vc_group(10, "Alpha") || !vc_category_listed(10, 0)) return false;
    if (!vc_fold(POS_GROUP_SET, &bad_group, sizeof bad_group) || !vc_category_listed(11, 1)) return false;
    if (!vc_group(12, view_categories_data_cyrillic_56) || !vc_category_listed(12, 2)) return false;
    return view_categories_data_seed_hostile_reasons();
}

static void view_categories_data_check_json_field(ctest_t *test, const vc_data_reply *reply, const vc_data_expect *expect) {
    static char json_bytes[DATA_JSON_BYTES];
    static unsigned char arena_bytes[DATA_ARENA_BYTES];
    core_buf_t buffer;
    core_arena_t arena;
    core_str_t value;
    const json_value_t *root = NULL;
    rows_place place = {0};
    CHECK(test, core_buf_init(&buffer, json_bytes, sizeof json_bytes));
    CHECK(test, core_arena_init(&arena, arena_bytes, sizeof arena_bytes));
    CHECK(test, vc_data_find_id(&reply->data, expect->item_id, &place));
    CHECK(test, vc_data_write_row_json(&reply->data, place, &buffer));
    CHECK(test, vc_data_parse_json(core_buf_str(&buffer), &arena, &root));
    CHECK(test, json_get_str(json_obj_get(root, core_str_from_cstr(expect->field)), &value));
    CHECK(test, core_str_eq(value, core_str_from_cstr(expect->value)));
}

static void view_categories_data_hostile_text_and_json(ctest_t *test) {
    static vc_data_reply reply;
    static const vc_data_expect checks[] = {
        {"10", "name", "Alpha"},
        {"11", "name", "BROKEN"},
        {"12", "name", view_categories_data_cyrillic_56},
        {"13", "name", "Zeta"},
        {"13", "why", "BROKEN"},
        {"14", "why", "Quote\"Slash\\Brace{ Line"},
    };
    CHECK(test, view_categories_data_seed_hostile());
    CHECK(test, vc_data_open_list(&reply));
    CHECK_EQ_U64(test, vc_data_row_count(&reply.data), 5);
    for (size_t index = 0; index < sizeof checks / sizeof checks[0]; index++) {
        view_categories_data_check_json_field(test, &reply, &checks[index]);
    }
}

static bool view_categories_data_seed_marks(void) {
    pos_put_item sale = vc_put_of(1, 500, 50);
    pos_category_set listed = {.group = 50, .order = 77, .stand = DATA_STAND_MARK,
                               .flags = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT};
    vc_copy(listed.stand_name, sizeof listed.stand_name, "MARK_STAND");
    sale.tax_group = DATA_TAX_MARK;
    sale.unit = DATA_UNIT_MARK;
    if (!vc_reset() || !vc_group(50, "Marked long category name that exceeds the limit here ok")) return false;
    if (!vc_fold(POS_CATEGORY_SET, &listed, sizeof listed) || !vc_put(&sale, "Sale item")) return false;
    for (uint32_t offset = 0; offset < DATA_DELETED_COUNT; offset++) {
        pos_put_item deleted = vc_put_of(100u + offset, 100, 50);
        deleted.status = POS_STATUS_DELETED;
        if (!vc_put(&deleted, "Old item")) return false;
    }
    return vc_local_category(10, 1, "Waiting") && vc_category_held(10, "MARK_HELD_REASON");
}

static void view_categories_data_check_text_has_marks(ctest_t *test) {
    static const char *const seeded[] = {"MARK_STAND", "MARK_HELD_REASON", "deleted"};
    core_str_t text = {0};
    bool is_error = true;
    CHECK(test, vc_listed_text(&text, &is_error));
    CHECK(test, !is_error);
    for (size_t index = 0; index < sizeof seeded / sizeof seeded[0]; index++) {
        CHECK(test, vc_data_has_bytes((const unsigned char *)text.ptr, (uint32_t)text.len, seeded[index]));
    }
}

static void view_categories_data_holds_nothing_else(ctest_t *test) {
    static vc_data_reply reply;
    static const char *const forbidden[] = {
        "MARK_STAND", "MARK_HELD_REASON", "987654", "4242", "3131", "deleted", "shortened",
    };
    static const uint32_t forbidden_u32[] = {DATA_STAND_MARK, DATA_TAX_MARK, DATA_UNIT_MARK};
    CHECK(test, view_categories_data_seed_marks());
    view_categories_data_check_text_has_marks(test);
    CHECK(test, vc_data_open_list(&reply));
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, !vc_data_has_bytes(reply.tail, reply.fixed.bytes, forbidden[index]));
    }
    for (size_t index = 0; index < sizeof forbidden_u32 / sizeof forbidden_u32[0]; index++) {
        CHECK(test, !vc_data_has_u32_le(reply.tail, reply.fixed.bytes, forbidden_u32[index]));
    }
}

static void view_categories_data_check_page_error(ctest_t *test, uint16_t tool, uint8_t outcome, const char *tail) {
    static vc_data_reply reply;
    pos_answered_categories ask = vc_data_answered(tool, outcome, VC_PAGE_CONN);
    if (outcome == POS_OUTCOME_REFUSED) ask.reason = POS_REJECT_BAD_NAME;
    CHECK(test, vc_data_call(&ask, tail, &reply));
    CHECK_EQ_U64(test, reply.fixed.is_error, 1);
    CHECK_EQ_U64(test, reply.fixed.bytes, 0);
    CHECK(test, rows_look_why(&reply.fixed) == NULL);
}

static void view_categories_data_check_not_on_page(ctest_t *test, uint16_t tool, uint8_t outcome) {
    static vc_data_reply reply;
    pos_answered_categories ask = vc_data_answered(tool, outcome, VC_PAGE_CONN);
    CHECK(test, vc_data_call(&ask, NULL, &reply));
    CHECK_EQ_U64(test, reply.fixed.is_error, 1);
    CHECK_EQ_STR(test, rows_look_why(&reply.fixed), "not on a page yet");
}

static void view_categories_data_errors_and_unread_page_reads(ctest_t *test) {
    CHECK(test, vc_listed_menu());
    view_categories_data_check_page_error(test, POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_BAD_ARGUMENTS, "bad arg");
    view_categories_data_check_page_error(test, POS_TOOL_LIST_CATEGORIES, POS_OUTCOME_BROKEN, "failed");
    view_categories_data_check_page_error(test, POS_TOOL_ADD_CATEGORY, POS_OUTCOME_REFUSED, NULL);
    view_categories_data_check_not_on_page(test, POS_TOOL_ADD_CATEGORY, POS_OUTCOME_CHANGED);
    view_categories_data_check_not_on_page(test, POS_TOOL_UPDATE_CATEGORY, POS_OUTCOME_UNCHANGED);
    view_categories_data_check_not_on_page(test, POS_TOOL_REMOVE_CATEGORY, POS_OUTCOME_DROPPED);
}

CTEST_SUITE("view_categories_data",
            {"table_spec", view_categories_data_table_spec},
            {"full_row_and_sync_words", view_categories_data_full_row_and_sync_words},
            {"empty_unnamed_and_orders", view_categories_data_empty_unnamed_and_orders},
            {"row_limits", view_categories_data_row_limits},
            {"text_and_data_same_order", view_categories_data_text_and_data_same_order},
            {"move_and_missing_parent", view_categories_data_move_and_missing_parent},
            {"hostile_text_and_json", view_categories_data_hostile_text_and_json},
            {"holds_nothing_else", view_categories_data_holds_nothing_else},
            {"errors_and_unread_page_reads", view_categories_data_errors_and_unread_page_reads})
