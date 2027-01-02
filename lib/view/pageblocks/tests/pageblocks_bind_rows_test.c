#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/pageblocks.h"

enum { BROWS_COLS = 6, BROWS_DOC_BYTES = 8192 };

static const rows_field brows_base_cols[BROWS_COLS] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .label = "Id", .fact = "Row id"},
    {.name = "note", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_WORDS, .field_bytes = 24, .label = "Note"},
    {.name = "amount", .shape = 1, .key = 3, .kind = ROWS_COLUMN_MONEY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_MONEY, .label = "Amount", .fact = "Amount"},
    {.name = "kind", .shape = 1, .key = 4, .kind = ROWS_COLUMN_STATE, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_CHOICE, .label = "Kind", .fact = "Kind", .states = "cash card"},
    {.name = "paid", .shape = 1, .key = 5, .kind = ROWS_COLUMN_SWITCH, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .field = ROWS_FIELD_YES, .label = "Paid"},
    {.name = "extra_body", .shape = 1, .key = 6, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .whole = 1, .label = "Extra"},
};
static const char *const brows_takes[] = {"rows"};
static const screendoc_press brows_presses[] = {
    {.name = "shop.save_rows", .takes = brows_takes, .word = "Save rows", .take_count = 1, .lists = 1, .fields = true},
};
static const pageblocks_words brows_words[] = {{.name = "Items", .area = "the shop", .calm = "None.", .one = "One.", .many = "Many."}};
static const char *const brows_also_id[] = {"id"};
static const char *const brows_also_whole[] = {"id", "extra_body"};

static const char brows_doc[] =
    "{\"surfaceId\":\"shop_grid\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Items\",\"icon\":\"edit\",\"sources\":{\"items\":{\"read\":\"shop.items\",\"rows\":2}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"save\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Row\",\"children\":[\"note\",\"amount\",\"kind\",\"paid\"]},"
    "{\"id\":\"note\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"amount\",\"component\":\"MoneyInput\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"currency\":\"EUR\",\"value\":{\"@path\":\"amount\"}},"
    "{\"id\":\"kind\",\"component\":\"Select\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\","
    "\"value\":{\"@path\":\"kind\"},\"children\":[\"opt_a\",\"opt_b\"]},"
    "{\"id\":\"opt_a\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Cash\",\"value\":\"cash\"},"
    "{\"id\":\"opt_b\",\"component\":\"SelectOption\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.form.v1\",\"label\":\"Card\",\"value\":\"card\"},"
    "{\"id\":\"paid\",\"component\":\"CheckBox\",\"label\":\"Paid\",\"value\":{\"@path\":\"paid\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"/items/rows\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}]}";

static rows_field brows_cols[BROWS_COLS];
static rows_table brows_table;
static face_look brows_look;
static face_source brows_source;
static screenblock_drawn brows_drawn;
static pageblocks_part brows_part;
static screendoc_read brows_read;
static screendoc_rules brows_rules;
static pageblocks_bound brows_bound;
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char brows_arena[PAGEBLOCKS_ARENA_BYTES];

static void brows_setup(const char *const *also, uint32_t also_count) {
    memcpy(brows_cols, brows_base_cols, sizeof brows_cols);
    brows_table = (rows_table){.columns = brows_cols, .shape = 1, .column_count = BROWS_COLS};
    brows_look = (face_look){.read = "shop.items", .thing = &brows_table, .way = FACE_COLLECT, .class = FACE_QUIET};
    brows_source = (face_source){.name = "items", .look = &brows_look, .also = also, .also_count = (uint16_t)also_count};
    brows_drawn = (screenblock_drawn){.name = "shop_grid", .document = brows_doc, .sources = &brows_source, .number = 1, .source_count = 1};
    brows_part = (pageblocks_part){.drawn = &brows_drawn, .words = brows_words};
    brows_read = (screendoc_read){.name = "shop.items", .table = &brows_table, .says = "note"};
    brows_rules = (screendoc_rules){.reads = &brows_read, .presses = brows_presses, .read_count = 1, .press_count = 1, .moves = true};
}

static bool brows_bind(void) {
    core_arena_t arena;
    if (!core_arena_init(&arena, brows_arena, sizeof brows_arena)) return false;
    return pageblocks_bind(&brows_bound, &brows_part, &brows_rules, &arena) && core_arena_used(&arena) == 0;
}

static void t_row_inputs_with_open_id_bind_and_mark_pressed(ctest_t *test) {
    brows_setup(brows_also_id, 1);
    CHECK(test, brows_bind() && brows_bound.sources[0].pressed);
}

static void t_missing_or_closed_id_is_refused(ctest_t *test) {
    brows_setup(NULL, 0);
    CHECK(test, !brows_bind());
    brows_setup(brows_also_id, 1);
    brows_cols[0].class = ROWS_CLASS_PAY;
    CHECK(test, !brows_bind());
}

static void t_also_column_pushing_payload_over_16kb_is_refused(ctest_t *test) {
    brows_setup(brows_also_whole, 2);
    CHECK(test, !brows_bind());
}

static const rows_field brows_nested_cols[] = {
    {.name = "id", .shape = 1, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "title", .shape = 1, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Title"},
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY, .label = "Id", .fact = "Id"},
    {.name = "note", .shape = 2, .key = 2, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .field = ROWS_FIELD_WORDS, .field_bytes = 24, .label = "Note"},
    {.name = "extra_body", .shape = 2, .key = 3, .kind = ROWS_COLUMN_WORDS, .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_PAY,
     .whole = 1, .label = "Extra"},
};
static const rows_list brows_nested_lists[] = {{.name = "subs", .shape = 2, .parent = 1, .row_limit = 8}};
static const char *const brows_nested_also[] = {"id", "subs/id"};
static const char *const brows_nested_also_big[] = {"id", "subs/id", "subs/extra_body"};
static const char *const brows_nested_also_outer[] = {"id"};
static const char brows_nested_doc[] =
    "{\"surfaceId\":\"shop_grid\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"metadata\":{\"extensions\":{"
    "\"simple_screen\":{\"title\":\"Items\",\"icon\":\"edit\",\"sources\":{\"items\":{\"read\":\"shop.nested\",\"rows\":1}}}}},\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\"]},"
    "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/items/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"subs\",\"save\"]},"
    "{\"id\":\"subs\",\"component\":\"Column\",\"children\":{\"path\":\"subs\",\"componentId\":\"sub\"}},"
    "{\"id\":\"sub\",\"component\":\"TextField\",\"label\":\"Note\",\"value\":{\"@path\":\"note\"}},"
    "{\"id\":\"save\",\"component\":\"Button\",\"child\":\"save_t\",\"action\":{\"event\":{\"name\":\"shop.save_rows\","
    "\"context\":{\"rows\":{\"@path\":\"subs\"}}}}},"
    "{\"id\":\"save_t\",\"component\":\"Text\",\"text\":\"Save rows\"}]}";

static rows_field brows_nc[5];
static rows_table brows_nt;

static bool brows_nested_bind(const char *const *also, uint32_t also_count, uint8_t id_class) {
    memcpy(brows_nc, brows_nested_cols, sizeof brows_nc);
    brows_nc[0].class = id_class;
    brows_nc[2].class = id_class;
    brows_nt = (rows_table){.columns = brows_nc, .lists = brows_nested_lists, .shape = 1, .column_count = 5, .list_count = 1};
    brows_look = (face_look){.read = "shop.nested", .thing = &brows_nt, .way = FACE_COLLECT, .class = FACE_QUIET};
    brows_source = (face_source){.name = "items", .look = &brows_look, .also = also, .also_count = (uint16_t)also_count};
    brows_drawn = (screenblock_drawn){.name = "shop_grid", .document = brows_nested_doc, .sources = &brows_source, .number = 1, .source_count = 1};
    brows_part = (pageblocks_part){.drawn = &brows_drawn, .words = brows_words};
    brows_read = (screendoc_read){.name = "shop.nested", .table = &brows_nt, .says = "title"};
    brows_rules = (screendoc_rules){.reads = &brows_read, .presses = brows_presses, .read_count = 1, .press_count = 1, .moves = true};
    return brows_bind();
}

static void t_own_row_list_with_pay_id_binds_and_records_class(ctest_t *test) {
    CHECK(test, brows_nested_bind(brows_nested_also, 2, ROWS_CLASS_PAY));
    CHECK(test, (brows_bound.sources[0].classes & (UINT32_C(1) << ROWS_CLASS_PAY)) != 0);
    CHECK(test, !brows_bound.sources[0].pressed);
}

static void t_own_row_list_refuses_missing_id_signin_and_oversized_also(ctest_t *test) {
    CHECK(test, !brows_nested_bind(brows_nested_also_outer, 1, ROWS_CLASS_PAY));
    CHECK(test, !brows_nested_bind(brows_nested_also, 2, ROWS_CLASS_SIGNIN));
    CHECK(test, !brows_nested_bind(brows_nested_also_big, 3, ROWS_CLASS_PAY));
}

CTEST_SUITE("pageblocks_bind_rows",
            {"row_inputs_with_open_id_bind_and_mark_pressed", t_row_inputs_with_open_id_bind_and_mark_pressed},
            {"missing_or_closed_id_is_refused", t_missing_or_closed_id_is_refused},
            {"also_column_pushing_payload_over_16kb_is_refused", t_also_column_pushing_payload_over_16kb_is_refused},
            {"own_row_list_with_pay_id_binds_and_records_class", t_own_row_list_with_pay_id_binds_and_records_class},
            {"own_row_list_refuses_missing_id_signin_and_oversized_also", t_own_row_list_refuses_missing_id_signin_and_oversized_also})
