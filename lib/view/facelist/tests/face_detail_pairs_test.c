#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/facelist/face_detail.h"

enum {
    PAIRS_BUF = 16384,
    PAIRS_SHAPE = 1,
    PAIRS_LIST_A = 2,
    PAIRS_LIST_B = 3
};

static char pairs_room[PAIRS_BUF];
static char pairs_other[PAIRS_BUF];

typedef struct marked_expect {
    const char *mark;
    uint8_t class_num;
    bool is_head;
} marked_expect;

static const rows_field marked_fields[] = {
    {.name = "id", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Mk01"},
    {.name = "mk_head", .shape = PAIRS_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Mk02"},
    {.name = "mk_open", .shape = PAIRS_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Mk03"},
    {.name = "mk_staff", .shape = PAIRS_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_STAFF, .label = "Mk04"},
    {.name = "mk_pay", .shape = PAIRS_SHAPE, .key = 5, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Mk05"},
    {.name = "mk_money", .shape = PAIRS_SHAPE, .key = 6, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_MONEY, .label = "Mk06"},
    {.name = "mk_guest", .shape = PAIRS_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_GUEST, .label = "Mk07"},
    {.name = "mk_contact", .shape = PAIRS_SHAPE, .key = 8, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_CONTACT, .label = "Mk08"},
    {.name = "mk_special", .shape = PAIRS_SHAPE, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_SPECIAL, .label = "Mk09"},
    {.name = "mk_acct", .shape = PAIRS_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_ACCOUNT, .label = "Mk10"},
    {.name = "mk_signin", .shape = PAIRS_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_SIGNIN, .label = "Mk11"},
    {.name = "id", .shape = PAIRS_LIST_A, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Mk12"},
    {.name = "mk_la_val", .shape = PAIRS_LIST_A, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Mk13"},
    {.name = "mk_la_lnk", .shape = PAIRS_LIST_A, .key = 3, .kind = ROWS_COLUMN_LINK, .rank = ROWS_RANK_THING, .class = ROWS_CLASS_SPECIAL, .label = "Mk14"},
    {.name = "mk_lb_val", .shape = PAIRS_LIST_B, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_GUEST, .label = "Mk15"},
};
static const rows_list marked_lists[] = {
    {.name = "mk_list_a", .shape = PAIRS_LIST_A, .parent = PAIRS_SHAPE},
    {.name = "mk_list_b", .shape = PAIRS_LIST_B, .parent = PAIRS_SHAPE},
};
static const rows_table marked_table = {
    .columns = marked_fields, .lists = marked_lists, .shape = PAIRS_SHAPE, .column_count = 15, .list_count = 2};
static const face_detail_list marked_specs[2] = {
    {.name = "mk_list_a", .title = {.ptr = "MkTitleA", .len = 8}, .opens = "mk_la_lnk"},
    {.name = "mk_list_b", .title = {.ptr = "MkTitleB", .len = 8}},
};

static face_detail_ask pairs_base_ask(const rows_table *table) {
    return (face_detail_ask){
        .table = table,
        .name = core_str_from_cstr("item"),
        .read = core_str_from_cstr("desk.item"),
        .title = core_str_from_cstr("Item"),
        .icon = core_str_from_cstr("info"),
    };
}

static void pairs_check_marks(ctest_t *test, const char *doc, uint32_t left_out) {
    static const marked_expect items[] = {
        {"mk_head", ROWS_CLASS_OPEN, true}, {"Mk02", ROWS_CLASS_OPEN, true},
        {"mk_open", ROWS_CLASS_OPEN, false}, {"Mk03", ROWS_CLASS_OPEN, false},
        {"mk_staff", ROWS_CLASS_STAFF, false}, {"Mk04", ROWS_CLASS_STAFF, false},
        {"mk_pay", ROWS_CLASS_PAY, false}, {"Mk05", ROWS_CLASS_PAY, false},
        {"mk_money", ROWS_CLASS_MONEY, false}, {"Mk06", ROWS_CLASS_MONEY, false},
        {"mk_guest", ROWS_CLASS_GUEST, false}, {"Mk07", ROWS_CLASS_GUEST, false},
        {"mk_contact", ROWS_CLASS_CONTACT, false}, {"Mk08", ROWS_CLASS_CONTACT, false},
        {"mk_special", ROWS_CLASS_SPECIAL, false}, {"Mk09", ROWS_CLASS_SPECIAL, false},
        {"mk_acct", ROWS_CLASS_ACCOUNT, false}, {"Mk10", ROWS_CLASS_ACCOUNT, false},
        {"mk_signin", ROWS_CLASS_SIGNIN, false}, {"Mk11", ROWS_CLASS_SIGNIN, false},
        {"mk_la_val", ROWS_CLASS_PAY, false}, {"mk_list_a", ROWS_CLASS_PAY, false},
        {"MkTitleA", ROWS_CLASS_PAY, false}, {"mk_lb_val", ROWS_CLASS_GUEST, false},
        {"mk_list_b", ROWS_CLASS_GUEST, false}, {"MkTitleB", ROWS_CLASS_GUEST, false},
    };
    CHECK(test, strstr(doc, "not shown") == NULL);
    for (size_t index = 0; index < sizeof items / sizeof items[0]; index++) {
        bool hidden = items[index].is_head || ((left_out >> items[index].class_num) & 1U) != 0;
        CHECK_EQ_U64(test, strstr(doc, items[index].mark) != NULL, !hidden);
    }
    bool link_shown = ((left_out >> ROWS_CLASS_PAY) & 1U) == 0 && ((left_out >> ROWS_CLASS_SPECIAL) & 1U) == 0;
    CHECK_EQ_U64(test, strstr(doc, "mk_la_lnk") != NULL, link_shown);
}

static void t_face_detail_marked_single_and_pair_classes(ctest_t *test) {
    face_detail_ask ask = pairs_base_ask(&marked_table);
    ask.headline = "mk_head";
    ask.lists = marked_specs;
    ask.list_count = 2;
    core_buf_t out;
    for (uint32_t class_one = ROWS_CLASS_OPEN; class_one <= ROWS_CLASS_SIGNIN; class_one++) {
        ask.classes_left_out = UINT32_C(1) << class_one;
        CHECK(test, core_buf_init(&out, pairs_room, sizeof pairs_room));
        CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
        pairs_check_marks(test, core_buf_cstr(&out), ask.classes_left_out);
        for (uint32_t class_two = class_one + 1; class_two <= ROWS_CLASS_SIGNIN; class_two++) {
            ask.classes_left_out = (UINT32_C(1) << class_one) | (UINT32_C(1) << class_two);
            CHECK(test, core_buf_init(&out, pairs_room, sizeof pairs_room));
            CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
            pairs_check_marks(test, core_buf_cstr(&out), ask.classes_left_out);
        }
    }
}

static void t_face_detail_closed_list_leaves_no_number(ctest_t *test) {
    core_buf_t both;
    core_buf_t second;
    face_detail_ask ask = pairs_base_ask(&marked_table);
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_PAY;
    ask.lists = marked_specs;
    ask.list_count = 2;
    CHECK(test, core_buf_init(&both, pairs_room, sizeof pairs_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &both), FACE_LIST_MADE);
    ask.lists = marked_specs + 1;
    ask.list_count = 1;
    CHECK(test, core_buf_init(&second, pairs_room + sizeof pairs_room / 2, sizeof pairs_room / 2));
    CHECK_EQ_U64(test, face_detail_write(&ask, &second), FACE_LIST_MADE);
    CHECK_EQ_STR(test, core_buf_cstr(&both), core_buf_cstr(&second));
}

static void t_face_detail_same_bytes_without_closed_column(ctest_t *test) {
    static const rows_field with_secret[] = {
        {.name = "open_a", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
        {.name = "secret_b", .shape = PAIRS_SHAPE, .key = 2, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Pay"},
    };
    static const rows_field without_secret[] = {
        {.name = "open_a", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open"},
    };
    rows_table table_a = {.columns = with_secret, .shape = PAIRS_SHAPE, .column_count = 2};
    rows_table table_b = {.columns = without_secret, .shape = PAIRS_SHAPE, .column_count = 1};
    face_detail_ask ask_a = pairs_base_ask(&table_a);
    face_detail_ask ask_b = pairs_base_ask(&table_b);
    ask_a.classes_left_out = UINT32_C(1) << ROWS_CLASS_PAY;
    ask_b.classes_left_out = UINT32_C(1) << ROWS_CLASS_PAY;
    core_buf_t out_a;
    core_buf_t out_b;
    CHECK(test, core_buf_init(&out_a, pairs_room, sizeof pairs_room));
    CHECK(test, core_buf_init(&out_b, pairs_other, sizeof pairs_other));
    CHECK_EQ_U64(test, face_detail_write(&ask_a, &out_a), FACE_LIST_MADE);
    CHECK_EQ_U64(test, face_detail_write(&ask_b, &out_b), FACE_LIST_MADE);
    CHECK_EQ_MEM(test, core_buf_str(&out_a).ptr, core_buf_len(&out_a), core_buf_str(&out_b).ptr, core_buf_len(&out_b));
}

static void t_face_detail_faults_win_over_no_column(ctest_t *test) {
    static const face_detail_list bad_list = {.name = "nope", .title = {.ptr = "N", .len = 1}};
    static const face_detail_list bad_link = {.name = "mk_list_a", .title = {.ptr = "A", .len = 1}, .opens = "missing"};
    face_detail_plan plan;
    face_detail_ask ask = pairs_base_ask(&marked_table);
    ask.classes_left_out = UINT32_MAX;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_COLUMN);
    ask.lists = &bad_list;
    ask.list_count = 1;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_WRONG_ASK);
    ask.lists = &bad_link;
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_NO_LINK);
}

static const rows_field pair_ranks_fields[] = {
    {.name = "first_val", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "First"},
    {.name = "mid_txt", .shape = PAIRS_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Mid"},
    {.name = "third_words", .shape = PAIRS_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .words_of = 4, .label = "Third"},
    {.name = "third_val", .shape = PAIRS_SHAPE, .key = 4, .kind = ROWS_COLUMN_MONEY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_PAY, .label = "Third"},
    {.name = "both_val", .shape = PAIRS_SHAPE, .key = 5, .kind = ROWS_COLUMN_NUMBER,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Both"},
    {.name = "both_words", .shape = PAIRS_SHAPE, .key = 6, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .words_of = 5, .label = "Both"},
    {.name = "first_words", .shape = PAIRS_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .words_of = 1, .label = "First"},
};
static const rows_table pair_ranks_table = {.columns = pair_ranks_fields, .shape = PAIRS_SHAPE, .column_count = 7};

static void t_face_detail_pairs_in_facts(ctest_t *test) {
    face_detail_plan plan;
    core_buf_t out;
    face_detail_ask ask = pairs_base_ask(&pair_ranks_table);
    CHECK(test, rows_table_sound(&pair_ranks_table));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 4);
    CHECK_EQ_U64(test, plan.dropped, 0);
    CHECK_EQ_STR(test, plan.facts[0]->name, "first_words");
    CHECK_EQ_STR(test, plan.facts[1]->name, "both_words");
    CHECK_EQ_STR(test, plan.facts[2]->name, "mid_txt");
    CHECK_EQ_STR(test, plan.facts[3]->name, "third_words");
    CHECK(test, core_buf_init(&out, pairs_room, sizeof pairs_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), "first_val") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "both_val") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "third_val") == NULL);
    ask.classes_left_out = UINT32_C(1) << ROWS_CLASS_MONEY;
    CHECK(test, core_buf_init(&out, pairs_room, sizeof pairs_room));
    CHECK_EQ_U64(test, face_detail_write(&ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), "first_val") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "first_words") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "\"First\"") == NULL);
}

static void t_face_detail_pairs_in_inner_list(ctest_t *test) {
    static const rows_list inner_spec = {.name = "items", .shape = PAIRS_SHAPE, .parent = PAIRS_LIST_A};
    static const rows_field outer_col = {
        .name = "note", .shape = PAIRS_LIST_A, .key = 1, .kind = ROWS_COLUMN_WORDS,
        .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Note"};
    static rows_field combined[8];
    combined[0] = outer_col;
    memcpy(combined + 1, pair_ranks_fields, sizeof pair_ranks_fields);
    rows_table inner_table = {.columns = combined, .lists = &inner_spec, .shape = PAIRS_LIST_A, .column_count = 8, .list_count = 1};
    face_detail_list list_req = {.name = "items", .title = {.ptr = "Items", .len = 5}};
    face_detail_ask detail_ask = pairs_base_ask(&inner_table);
    detail_ask.lists = &list_req;
    detail_ask.list_count = 1;
    core_buf_t out;
    CHECK(test, core_buf_init(&out, pairs_room, sizeof pairs_room));
    CHECK_EQ_U64(test, face_detail_write(&detail_ask, &out), FACE_LIST_MADE);
    CHECK(test, strstr(core_buf_cstr(&out), "first_val") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "first_words") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "both_val") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "both_words") == NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "third_words") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "third_val") == NULL);
}

static void t_face_list_pairs_phone_and_wide(ctest_t *test) {
    face_list_plan phone;
    face_list_plan wide;
    face_list_ask list_ask = {
        .table = &pair_ranks_table, .name = core_str_from_cstr("list"), .read = core_str_from_cstr("desk.list"),
        .title = core_str_from_cstr("List"), .icon = core_str_from_cstr("info"), .room = 358, .rows = 10};
    CHECK_EQ_U64(test, face_list_planned(&list_ask, &phone), FACE_LIST_MADE);
    CHECK_EQ_U64(test, phone.count, 3);
    CHECK_EQ_STR(test, phone.columns[0].field->name, "first_val");
    CHECK_EQ_STR(test, phone.columns[1].field->name, "third_words");
    CHECK_EQ_STR(test, phone.columns[2].field->name, "both_val");
    list_ask.room = 1200;
    CHECK_EQ_U64(test, face_list_planned(&list_ask, &wide), FACE_LIST_MADE);
    CHECK_EQ_U64(test, wide.count, 4);
    CHECK_EQ_STR(test, wide.columns[0].field->name, "first_val");
    CHECK_EQ_STR(test, wide.columns[1].field->name, "mid_txt");
    CHECK_EQ_STR(test, wide.columns[2].field->name, "third_words");
    CHECK_EQ_STR(test, wide.columns[3].field->name, "both_val");
}

static void t_face_detail_twelve_facts_with_one_pair(ctest_t *test) {
    static const rows_field fields[13] = {
        {.name = "f_a", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "A"},
        {.name = "f_b", .shape = PAIRS_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "B"},
        {.name = "f_c", .shape = PAIRS_SHAPE, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "C"},
        {.name = "f_d", .shape = PAIRS_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "D"},
        {.name = "f_e", .shape = PAIRS_SHAPE, .key = 5, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "E"},
        {.name = "f_f", .shape = PAIRS_SHAPE, .key = 6, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "F"},
        {.name = "f_g", .shape = PAIRS_SHAPE, .key = 7, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "G"},
        {.name = "f_h", .shape = PAIRS_SHAPE, .key = 8, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "H"},
        {.name = "f_i", .shape = PAIRS_SHAPE, .key = 9, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "I"},
        {.name = "f_j", .shape = PAIRS_SHAPE, .key = 10, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "J"},
        {.name = "f_k", .shape = PAIRS_SHAPE, .key = 11, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "K"},
        {.name = "pair_v", .shape = PAIRS_SHAPE, .key = 12, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_MONEY, .label = "L"},
        {.name = "pair_w", .shape = PAIRS_SHAPE, .key = 13, .kind = ROWS_COLUMN_WORDS,
         .rank = ROWS_RANK_THING, .class = ROWS_CLASS_MONEY, .words_of = 12, .label = "L"},
    };
    rows_table table = {.columns = fields, .shape = PAIRS_SHAPE, .column_count = 13};
    face_detail_plan plan;
    face_detail_ask ask = pairs_base_ask(&table);
    CHECK(test, rows_table_sound(&table));
    CHECK_EQ_U64(test, face_detail_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 12);
    CHECK_EQ_U64(test, plan.dropped, 0);
    CHECK_EQ_STR(test, plan.facts[11]->name, "pair_w");
}

static void t_face_list_wide_pair_rank_two_and_one(ctest_t *test) {
    static const rows_field fields[] = {
        {.name = "w1_val", .shape = PAIRS_SHAPE, .key = 1, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "One"},
        {.name = "w1_words", .shape = PAIRS_SHAPE, .key = 2, .kind = ROWS_COLUMN_WORDS,
         .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .words_of = 1, .label = "One"},
        {.name = "w2_val", .shape = PAIRS_SHAPE, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .label = "Two"},
        {.name = "w2_words", .shape = PAIRS_SHAPE, .key = 4, .kind = ROWS_COLUMN_WORDS,
         .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .words_of = 3, .label = "Two"},
    };
    rows_table table = {.columns = fields, .shape = PAIRS_SHAPE, .column_count = 4};
    face_list_plan plan;
    face_list_ask ask = {
        .table = &table, .name = core_str_from_cstr("list"), .read = core_str_from_cstr("desk.list"),
        .title = core_str_from_cstr("List"), .icon = core_str_from_cstr("info"), .room = 1200, .rows = 10};
    CHECK(test, rows_table_sound(&table));
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 2);
    CHECK_EQ_STR(test, plan.columns[0].field->name, "w1_words");
    CHECK_EQ_STR(test, plan.columns[1].field->name, "w2_val");
    ask.room = 358;
    CHECK_EQ_U64(test, face_list_planned(&ask, &plan), FACE_LIST_MADE);
    CHECK_EQ_U64(test, plan.count, 1);
    CHECK_EQ_STR(test, plan.columns[0].field->name, "w1_words");
}

CTEST_SUITE("face_detail_pairs",
            {"marked_single_and_pair_classes", t_face_detail_marked_single_and_pair_classes},
            {"closed_list_leaves_no_number", t_face_detail_closed_list_leaves_no_number},
            {"same_bytes_without_closed_column", t_face_detail_same_bytes_without_closed_column},
            {"faults_win_over_no_column", t_face_detail_faults_win_over_no_column},
            {"pairs_in_facts", t_face_detail_pairs_in_facts},
            {"pairs_in_inner_list", t_face_detail_pairs_in_inner_list},
            {"pairs_phone_and_wide", t_face_list_pairs_phone_and_wide},
            {"twelve_facts_with_one_pair", t_face_detail_twelve_facts_with_one_pair},
            {"wide_pair_rank_two_and_one", t_face_list_wide_pair_rank_two_and_one})
