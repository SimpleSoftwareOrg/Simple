#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_list.h"

enum { TEST_ROOM_START = 200, TEST_ROOM_END = 1500, TEST_SHAPE = 1, TEST_INNER = 2 };

typedef struct face_list_expect {
    const char *names[FACE_LIST_COLUMNS_MAX];
    uint32_t pixels[FACE_LIST_COLUMNS_MAX];
    uint8_t weights[FACE_LIST_COLUMNS_MAX];
    uint32_t count;
    uint32_t dropped;
    bool wide;
} face_list_expect;

static const rows_field face_list_notices_fields[] = {
    {.name = "id", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "subject", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "status", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
};
static const rows_table face_list_notices_table = {.columns = face_list_notices_fields, .shape = TEST_SHAPE, .column_count = 3};

static const rows_field face_list_articles_fields[] = {
    {.name = "id", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "headline", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Headline"},
    {.name = "state", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "published", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Published"},
    {.name = "day", .shape = TEST_SHAPE, .key = 5, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "price", .shape = TEST_SHAPE, .key = 6, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_MONEY, .label = "Price"},
    {.name = "open", .shape = TEST_SHAPE, .key = 7, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table face_list_articles_table = {.columns = face_list_articles_fields, .shape = TEST_SHAPE, .column_count = 7};

static const rows_field face_list_catalog_fields[] = {
    {.name = "id", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "flag", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Flag"},
    {.name = "photo", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_PICTURE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Photo"},
    {.name = "open", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
    {.name = "secret", .shape = TEST_SHAPE, .key = 5, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_STAFF, .label = "Secret"},
    {.name = "name", .shape = TEST_SHAPE, .key = 6, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Name"},
    {.name = "status", .shape = TEST_SHAPE, .key = 7, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Status"},
    {.name = "count", .shape = TEST_SHAPE, .key = 8, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Count"},
    {.name = "opens_at", .shape = TEST_SHAPE, .key = 9, .kind = ROWS_COLUMN_CLOCK, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Opens"},
    {.name = "day", .shape = TEST_SHAPE, .key = 10, .kind = ROWS_COLUMN_DAY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Day"},
    {.name = "updated", .shape = TEST_SHAPE, .key = 11, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Updated"},
    {.name = "fee", .shape = TEST_SHAPE, .key = 12, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_PAY, .label = "Fee"},
};
static const rows_table face_list_catalog_table = {.columns = face_list_catalog_fields, .shape = TEST_SHAPE, .column_count = 12};

static const rows_field face_list_share_fields[] = {
    {.name = "subject", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
    {.name = "used", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_SHARE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Used"},
};
static const rows_table face_list_share_table = {.columns = face_list_share_fields, .shape = TEST_SHAPE, .column_count = 2};

static face_list_ask face_list_base_ask(const rows_table *table, uint32_t room) {
    return (face_list_ask){
        .table = table,
        .name = core_str_from_cstr("items"),
        .read = core_str_from_cstr("desk.items"),
        .title = core_str_from_cstr("Items"),
        .icon = core_str_from_cstr("event"),
        .room = room,
        .rows = 10,
    };
}

static uint32_t face_list_test_least(uint8_t kind) {
    if (kind == ROWS_COLUMN_WORDS) return 160;
    if (kind == ROWS_COLUMN_MOMENT) return 144;
    if (kind == ROWS_COLUMN_STATE) return 120;
    if (kind == ROWS_COLUMN_DAY || kind == ROWS_COLUMN_MONEY) return 96;
    if (kind == ROWS_COLUMN_NUMBER) return 64;
    if (kind == ROWS_COLUMN_CLOCK) return 56;
    return 0;
}

static void face_list_check_expect(ctest_t *test, const face_list_plan *plan, const face_list_expect *want) {
    CHECK_EQ_U64(test, plan->wide ? 1 : 0, want->wide ? 1 : 0);
    CHECK_EQ_U64(test, plan->count, want->count);
    CHECK_EQ_U64(test, plan->dropped, want->dropped);
    for (uint32_t index = 0; index < plan->count && index < want->count; index++) {
        CHECK_EQ_STR(test, plan->columns[index].field->name, want->names[index]);
        CHECK_EQ_U64(test, plan->columns[index].pixels, want->pixels[index]);
        CHECK_EQ_U64(test, plan->columns[index].weight, want->weights[index]);
    }
}

static void face_list_check_room(ctest_t *test, const rows_table *table, uint32_t room, const face_list_expect *want) {
    face_list_ask ask = face_list_base_ask(table, room);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    face_list_check_expect(test, &plan, want);
}

static void t_face_list_notices_at_key_rooms(ctest_t *test) {
    face_list_expect phone = {.names = {"subject", "status"}, .pixels = {0, 0}, .weights = {9, 7}, .count = 2};
    face_list_expect w600 = {.names = {"subject", "status"}, .pixels = {310, 241}, .weights = {9, 7}, .count = 2, .wide = true};
    face_list_expect w768 = {.names = {"subject", "status"}, .pixels = {405, 315}, .weights = {9, 7}, .count = 2, .wide = true};
    face_list_expect w984 = {.names = {"subject", "status"}, .pixels = {513, 399}, .weights = {9, 7}, .count = 2, .wide = true};
    face_list_expect w1184 = {.names = {"subject", "status"}, .pixels = {513, 399}, .weights = {9, 7}, .count = 2, .wide = true};
    face_list_expect w1200 = {.names = {"subject", "status"}, .pixels = {648, 504}, .weights = {9, 7}, .count = 2, .wide = true};
    face_list_check_room(test, &face_list_notices_table, 288, &phone);
    face_list_check_room(test, &face_list_notices_table, 358, &phone);
    face_list_check_room(test, &face_list_notices_table, 599, &phone);
    face_list_check_room(test, &face_list_notices_table, 600, &w600);
    face_list_check_room(test, &face_list_notices_table, 768, &w768);
    face_list_check_room(test, &face_list_notices_table, 984, &w984);
    face_list_check_room(test, &face_list_notices_table, 1184, &w1184);
    face_list_check_room(test, &face_list_notices_table, 1200, &w1200);
}

static const face_list_expect face_list_art_phone = {
    .names = {"headline", "day", "state"}, .pixels = {0, 0, 0}, .weights = {9, 5, 7}, .count = 3};
static const face_list_expect face_list_art_600 = {
    .names = {"headline", "state", "day"}, .pixels = {233, 181, 129}, .weights = {9, 7, 5}, .count = 3, .dropped = 2, .wide = true};
static const face_list_expect face_list_art_768 = {
    .names = {"headline", "state", "published", "day", "price"}, .pixels = {184, 143, 163, 102, 102}, .weights = {9, 7, 8, 5, 5}, .count = 5, .wide = true};
static const face_list_expect face_list_art_984 = {
    .names = {"headline", "state", "published", "day", "price"}, .pixels = {235, 182, 208, 130, 130}, .weights = {9, 7, 8, 5, 5}, .count = 5, .wide = true};
static const face_list_expect face_list_art_1200 = {
    .names = {"headline", "state", "published", "day", "price"}, .pixels = {298, 232, 265, 165, 165}, .weights = {9, 7, 8, 5, 5}, .count = 5, .wide = true};

static void t_face_list_articles_at_key_rooms(ctest_t *test) {
    face_list_check_room(test, &face_list_articles_table, 288, &face_list_art_phone);
    face_list_check_room(test, &face_list_articles_table, 358, &face_list_art_phone);
    face_list_check_room(test, &face_list_articles_table, 599, &face_list_art_phone);
    face_list_check_room(test, &face_list_articles_table, 600, &face_list_art_600);
    face_list_check_room(test, &face_list_articles_table, 768, &face_list_art_768);
    face_list_check_room(test, &face_list_articles_table, 984, &face_list_art_984);
    face_list_check_room(test, &face_list_articles_table, 1200, &face_list_art_1200);
}

static const face_list_expect face_list_cat_phone = {
    .names = {"name", "count", "status", "opens_at"}, .weights = {9, 4, 7, 3}, .count = 4, .dropped = 1};
static const face_list_expect face_list_cat_600 = {
    .names = {"name", "status", "count", "opens_at"}, .pixels = {209, 163, 93, 69},
    .weights = {9, 7, 4, 3}, .count = 4, .dropped = 3, .wide = true};
static const face_list_expect face_list_cat_768 = {
    .names = {"name", "status", "count", "opens_at", "day"}, .pixels = {223, 174, 99, 74, 124},
    .weights = {9, 7, 4, 3, 5}, .count = 5, .dropped = 2, .wide = true};
static const face_list_expect face_list_cat_984 = {
    .names = {"name", "status", "count", "opens_at", "day", "updated"}, .pixels = {220, 171, 97, 73, 122, 195},
    .weights = {9, 7, 4, 3, 5, 8}, .count = 6, .dropped = 1, .wide = true};
static const face_list_expect face_list_cat_1200 = {
    .names = {"name", "status", "count", "opens_at", "day", "updated"}, .pixels = {280, 217, 124, 93, 155, 248},
    .weights = {9, 7, 4, 3, 5, 8}, .count = 6, .dropped = 1, .wide = true};

static void t_face_list_catalog_at_key_rooms(ctest_t *test) {
    face_list_check_room(test, &face_list_catalog_table, 288, &face_list_cat_phone);
    face_list_check_room(test, &face_list_catalog_table, 358, &face_list_cat_phone);
    face_list_check_room(test, &face_list_catalog_table, 599, &face_list_cat_phone);
    face_list_check_room(test, &face_list_catalog_table, 600, &face_list_cat_600);
    face_list_check_room(test, &face_list_catalog_table, 768, &face_list_cat_768);
    face_list_check_room(test, &face_list_catalog_table, 984, &face_list_cat_984);
    face_list_check_room(test, &face_list_catalog_table, 1200, &face_list_cat_1200);
}

static uint32_t face_list_check_col_rule(ctest_t *test, const face_list_plan *plan, uint32_t index) {
    const face_list_column *column = &plan->columns[index];
    CHECK(test, column->weight >= 1 && column->weight <= 9);
    CHECK(test, column->field->rank != 3);
    if (plan->wide && plan->count > 1) CHECK(test, column->pixels >= face_list_test_least(column->field->kind));
    return column->pixels;
}

static uint32_t face_list_test_step(uint32_t room) {
    if (room >= 1200) return 1200;
    if (room >= 960) return 960;
    if (room >= 768) return 768;
    if (room >= 600) return 600;
    return room;
}

static void face_list_check_sum_rule(ctest_t *test, const face_list_ask *ask, const face_list_plan *plan, uint32_t sum) {
    uint32_t children = plan->count + (ask->opens != NULL ? 1U : 0U);
    uint32_t gaps = children > 1U ? (children - 1U) * 8U : 0U;
    uint32_t inset = ask->opens != NULL ? 32U : 0U;
    uint32_t step = face_list_test_step(ask->room);
    if (plan->wide) {
        CHECK(test, sum + gaps + inset <= step - 24U - 16U);
    } else {
        CHECK_EQ_U64(test, sum, 0);
    }
}

static void face_list_check_one_room(ctest_t *test, const face_list_ask *ask) {
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(ask, &plan), FACE_LIST_MADE);
    CHECK(test, plan.count >= 1 && plan.count <= 6);
    uint32_t sum = 0;
    for (uint32_t index = 0; index < plan.count; index++) sum += face_list_check_col_rule(test, &plan, index);
    face_list_check_sum_rule(test, ask, &plan, sum);
}

static void face_list_check_sweep(ctest_t *test, const rows_table *table, const char *opens) {
    for (uint32_t room = TEST_ROOM_START; room <= TEST_ROOM_END; room++) {
        face_list_ask ask = face_list_base_ask(table, room);
        ask.opens = opens;
        face_list_check_one_room(test, &ask);
    }
}

static void t_face_list_every_room_from_200_to_1500(ctest_t *test) {
    face_list_check_sweep(test, &face_list_notices_table, NULL);
    face_list_check_sweep(test, &face_list_articles_table, NULL);
    face_list_check_sweep(test, &face_list_articles_table, "open");
    face_list_check_sweep(test, &face_list_catalog_table, NULL);
    face_list_check_sweep(test, &face_list_catalog_table, "open");
}

static void t_face_list_classes_left_out_and_all_out(ctest_t *test) {
    face_list_ask ask = face_list_base_ask(&face_list_articles_table, 1184);
    face_list_plan plan;
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_MONEY;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 4);
    for (uint32_t index = 0; index < plan.count; index++) CHECK(test, strcmp(plan.columns[index].field->name, "price") != 0);
    ask.classes_left_out = UINT32_MAX;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
    ask.room = 358;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
}

static void t_face_list_a_share_is_no_column_of_a_list(ctest_t *test) {
    face_list_ask ask = face_list_base_ask(&face_list_share_table, 1500);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 1);
    CHECK_EQ_STR(test, plan.columns[0].field->name, "subject");
    ask.room = 200;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 1);
}

static void t_face_list_a_share_leaves_its_figure_a_column(ctest_t *test) {
    static const rows_field fields[] = {
        {.name = "subject", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Subject"},
        {.name = "used", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_SHARE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Used",
         .words_of = 3},
        {.name = "fee", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_PAY, .label = "Fee"},
    };
    static const rows_table table = {.columns = fields, .shape = TEST_SHAPE, .column_count = 3};
    face_list_ask ask = face_list_base_ask(&table, 1500);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 2);
    CHECK_EQ_STR(test, plan.count > 1 ? plan.columns[1].field->name : "no second column", "fee");
}

static void t_face_list_state_order_and_two_states(ctest_t *test) {
    static const rows_field first_state[] = {
        {.name = "status", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
        {.name = "title", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
        {.name = "amount", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Amount"},
    };
    static const rows_field two_states[] = {
        {.name = "first", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "First"},
        {.name = "title", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
        {.name = "second", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Second"},
        {.name = "amount", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Amount"},
        {.name = "note", .shape = TEST_SHAPE, .key = 5, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"},
    };
    rows_table one_table = {.columns = first_state, .shape = TEST_SHAPE, .column_count = 3};
    rows_table two_table = {.columns = two_states, .shape = TEST_SHAPE, .column_count = 5};
    face_list_expect want_one = {.names = {"title", "amount", "status"}, .weights = {9, 5, 7}, .count = 3};
    face_list_expect want_two = {.names = {"title", "amount", "first", "second"}, .weights = {9, 5, 7, 7}, .count = 4, .dropped = 1};
    face_list_check_room(test, &one_table, 358, &want_one);
    face_list_check_room(test, &two_table, 358, &want_two);
}

static void t_face_list_single_column_and_only_states(ctest_t *test) {
    static const rows_field single[] = {
        {.name = "title", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
    };
    static const rows_field states[] = {
        {.name = "one", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "One"},
        {.name = "two", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Two"},
        {.name = "three", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Three"},
        {.name = "four", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Four"},
    };
    rows_table single_table = {.columns = single, .shape = TEST_SHAPE, .column_count = 1};
    rows_table states_table = {.columns = states, .shape = TEST_SHAPE, .column_count = 4};
    face_list_expect want_single = {.names = {"title"}, .weights = {9}, .count = 1};
    face_list_expect want_states = {.names = {"one", "two", "three"}, .weights = {7, 7, 7}, .count = 3, .dropped = 1};
    face_list_check_room(test, &single_table, 358, &want_single);
    face_list_check_room(test, &states_table, 358, &want_states);
}

static void t_face_list_six_and_seven_wide_columns(ctest_t *test) {
    static const rows_field seven[] = {
        {.name = "first", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "One"},
        {.name = "second", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Two"},
        {.name = "third", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Three"},
        {.name = "fourth", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Four"},
        {.name = "fifth", .shape = TEST_SHAPE, .key = 5, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Five"},
        {.name = "sixth", .shape = TEST_SHAPE, .key = 6, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Six"},
        {.name = "seventh", .shape = TEST_SHAPE, .key = 7, .kind = ROWS_COLUMN_NUMBER, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Seven"},
    };
    rows_table six_table = {.columns = seven, .shape = TEST_SHAPE, .column_count = 6};
    rows_table seven_table = {.columns = seven, .shape = TEST_SHAPE, .column_count = 7};
    face_list_plan plan;
    face_list_ask ask = face_list_base_ask(&six_table, 1184);
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 6);
    CHECK_EQ_U64(test, plan.dropped, 0);
    ask.table = &seven_table;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 6);
    CHECK_EQ_U64(test, plan.dropped, 1);
    CHECK_EQ_STR(test, plan.columns[5].field->name, "sixth");
}

static void t_face_list_room_exact_and_one_less(ctest_t *test) {
    face_list_ask ask = face_list_base_ask(&face_list_articles_table, 768);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 5);
    CHECK_EQ_U64(test, plan.dropped, 0);
    ask.room = 767;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 3);
    CHECK_EQ_U64(test, plan.dropped, 2);
    ask.opens = "open";
    ask.room = 960;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 5);
    CHECK_EQ_U64(test, plan.dropped, 0);
    ask.room = 959;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 4);
    CHECK_EQ_U64(test, plan.dropped, 1);
}

static void t_face_list_ask_faults(ctest_t *test) {
    face_list_ask ask = face_list_base_ask(&face_list_notices_table, 358);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(NULL, &plan), FACE_LIST_WRONG_ASK);
    CHECK_EQ_U64(test, face_list_planned(&ask, NULL), FACE_LIST_WRONG_ASK);
    ask.room = 199;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.room = 200;
    ask.rows = 0;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.rows = 41;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.rows = 40;
    ask.name = core_str_from_cstr("Bad");
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("two__parts");
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.name = core_str_from_cstr("items");
    ask.read = core_str_from_cstr("");
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.read = core_str_from_cstr("desk.items");
    ask.title = core_str_from_cstr("");
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
}

static void t_face_list_table_faults(ctest_t *test) {
    static const rows_field untold_fields[] = {
        {.name = "title", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS},
    };
    rows_table untold = {.columns = untold_fields, .shape = TEST_SHAPE, .column_count = 1};
    rows_table broken = {.columns = NULL, .shape = TEST_SHAPE, .column_count = 1};
    face_list_ask ask = face_list_base_ask(&untold, 358);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_UNTOLD);
    ask.table = &broken;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_UNTOLD);
}

static void t_face_list_link_and_id_faults(ctest_t *test) {
    static const rows_field no_id_fields[] = {
        {.name = "title", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
        {.name = "open", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
    };
    static const rows_field inner_link[] = {
        {.name = "id", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
        {.name = "title", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
        {.name = "open", .shape = TEST_INNER, .key = 1, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
    };
    static const rows_list inner_list[] = {{.name = "more", .shape = TEST_INNER, .parent = TEST_SHAPE}};
    rows_table no_id = {.columns = no_id_fields, .shape = TEST_SHAPE, .column_count = 2};
    rows_table inner = {.columns = inner_link, .lists = inner_list, .shape = TEST_SHAPE, .column_count = 3, .list_count = 1};
    face_list_ask ask = face_list_base_ask(&face_list_articles_table, 768);
    face_list_plan plan;
    ask.opens = "missing";
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_LINK);
    ask.opens = "headline";
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_LINK);
    ask.table = &inner;
    ask.opens = "open";
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_LINK);
    ask.table = &no_id;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_ID);
    ask.opens = NULL;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
}

static void t_face_list_rank_three_and_rank_two_phone(ctest_t *test) {
    static const rows_field only_rank_two[] = {
        {.name = "wide_only", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Wide"},
        {.name = "hidden", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Hidden"},
    };
    rows_table table = {.columns = only_rank_two, .shape = TEST_SHAPE, .column_count = 2};
    face_list_ask ask = face_list_base_ask(&table, 599);
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
    ask.room = 600;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 1);
    CHECK_EQ_STR(test, plan.columns[0].field->name, "wide_only");
}

static const rows_field face_list_four_fields[] = {
    {.name = "id", .shape = TEST_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Id"},
    {.name = "title", .shape = TEST_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Title"},
    {.name = "state", .shape = TEST_SHAPE, .key = 3, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "State"},
    {.name = "when", .shape = TEST_SHAPE, .key = 4, .kind = ROWS_COLUMN_MOMENT, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "When"},
    {.name = "fee", .shape = TEST_SHAPE, .key = 5, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Fee"},
    {.name = "open", .shape = TEST_SHAPE, .key = 6, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Open"},
};
static const rows_table face_list_four_table = {.columns = face_list_four_fields, .shape = TEST_SHAPE, .column_count = 6};

static void face_list_check_room_open(ctest_t *test, uint32_t room, const char *opens, const face_list_expect *want) {
    face_list_ask ask = face_list_base_ask(&face_list_four_table, room);
    ask.opens = opens;
    face_list_plan plan;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    face_list_check_expect(test, &plan, want);
}

static void t_face_list_plan_says_the_truth(ctest_t *test) {
    static const face_list_expect closed[] = {
        {.names = {"title", "state", "when"}, .pixels = {204, 158, 181}, .weights = {9, 7, 8}, .count = 3, .dropped = 1, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {218, 169, 194, 121}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {278, 216, 247, 154}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {352, 274, 313, 195}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
    };
    static const face_list_expect opened[] = {
        {.names = {"title", "state", "when"}, .pixels = {174, 135, 155}, .weights = {9, 7, 8}, .count = 3, .dropped = 1, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {192, 149, 171, 107}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {248, 193, 220, 138}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
        {.names = {"title", "state", "when", "fee"}, .pixels = {318, 247, 282, 176}, .weights = {9, 7, 8, 5}, .count = 4, .wide = true},
    };
    static const uint32_t rooms[] = {600, 768, 960, 1200};
    for (uint32_t index = 0; index < 4; index++) {
        face_list_check_room_open(test, rooms[index], NULL, &closed[index]);
        face_list_check_room_open(test, rooms[index], "open", &opened[index]);
    }
}

CTEST_SUITE("face_list_plan",
            {"a_share_is_no_column_of_a_list", t_face_list_a_share_is_no_column_of_a_list},
            {"a_share_leaves_its_figure_a_column", t_face_list_a_share_leaves_its_figure_a_column},
            {"notices_at_key_rooms", t_face_list_notices_at_key_rooms},
            {"articles_at_key_rooms", t_face_list_articles_at_key_rooms},
            {"catalog_at_key_rooms", t_face_list_catalog_at_key_rooms},
            {"plan_says_the_truth", t_face_list_plan_says_the_truth},
            {"every_room_from_200_to_1500", t_face_list_every_room_from_200_to_1500},
            {"classes_left_out_and_all_out", t_face_list_classes_left_out_and_all_out},
            {"state_order_and_two_states", t_face_list_state_order_and_two_states},
            {"single_column_and_only_states", t_face_list_single_column_and_only_states},
            {"six_and_seven_wide_columns", t_face_list_six_and_seven_wide_columns},
            {"room_exact_and_one_less", t_face_list_room_exact_and_one_less},
            {"ask_faults", t_face_list_ask_faults},
            {"table_faults", t_face_list_table_faults},
            {"link_and_id_faults", t_face_list_link_and_id_faults},
            {"rank_three_and_rank_two_phone", t_face_list_rank_three_and_rank_two_phone})
