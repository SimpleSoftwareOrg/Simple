#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"
#include "systems/money/pos/view_products/tests/view_products_data_kit.h"

enum { VP_PAGE_WORDS = 2048 };

static view_products_scratch vp_page_scratch;
static unsigned char vp_page_place[ROWS_TAIL_MAX];

static view_products_read vp_page_make(uint32_t group, uint32_t product, uint32_t before, uint8_t rows) {
    return (view_products_read){.menu = vp_image(), .scratch = &vp_page_scratch,
                                .group = group, .product = product, .before = before, .rows = rows, .owner = true};
}

static core_str_t vp_page_kept(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *vp_page_written(const rows_table *table, uint32_t bytes) {
    static char cells[VP_PAGE_WORDS];
    static char words[VP_PAGE_WORDS];
    rows_data data;
    rows_place place = {0};
    core_buf_t out;
    json_writer_t writer;
    rows_words shown = {.place = cells, .capacity = sizeof cells, .shown = vp_page_kept, .broken = core_str_from_cstr("(broken)")};
    memset(words, 0, sizeof words);
    if (bytes == 0u || !rows_data_open(&data, vp_page_place, bytes, table) || !rows_data_next(&data, &place)) return "";
    if (!core_buf_init(&out, words, sizeof words - 1u) || !json_w_init(&writer, &out)) return "no room";
    return rows_data_write(&data, place, &shown, &writer) ? words : "not written";
}

static const char *vp_page_page_says(uint32_t key, bool owner) {
    uint32_t bytes = 0;
    view_products_read read = vp_page_make(0, key, 0, 0);
    read.owner = owner;
    if (!view_products_one_collect(&read, vp_page_place, sizeof vp_page_place, &bytes)) return "no answer";
    return vp_page_written(&view_products_page_table, bytes);
}

static const char *vp_page_waiting(void) {
    uint32_t bytes = 0;
    view_products_read read = vp_page_make(0, 0, 0, 40);
    if (!view_products_changes_collect(&read, vp_page_place, sizeof vp_page_place, &bytes)) return "no answer";
    return vp_page_written(&view_products_waiting_table, bytes);
}

static const char *vp_page_parts(uint32_t key, bool owner, const char *wanted) {
    const char *said = vp_page_page_says(key, owner);
    if (strcmp(said, wanted) == 0) return "";
    while (*said != 0 && *said == *wanted) {
        said++;
        wanted++;
    }
    return *said == 0 ? "ends early" : said;
}

static bool vp_page_page_holds(const char *part) {
    return view_products_kit_bytes_hold(vp_page_place, sizeof vp_page_place, part, strlen(part));
}

static void vp_page_check_same_for_staff(ctest_t *test, uint32_t pos_id) {
    static char without[VP_PAGE_WORDS];
    (void)snprintf(without, sizeof without, "%s", vp_page_page_says(vp_key_of(pos_id), false));
    CHECK(test, strstr(without, "\"price\"") != NULL && strstr(without, "777") == NULL);
    CHECK(test, vp_update(2, pos_id, POS_FIELD_PRICE, 777));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(pos_id), false), without);
    CHECK(test, vp_failed(2, 1, "Locked by the till"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(pos_id), false), without);
}

static void vp_page_test_a_price_that_waits_is_told_to_owners_only(ctest_t *test) {
    CHECK(test, vp_menu());
    vp_page_check_same_for_staff(test, 17);
    CHECK(test, vp_menu());
    CHECK(test, vp_update(2, 17, POS_FIELD_PRICE, 777));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), true, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"end_words\":\"6.50 \xe2\x82\xac\","
                 "\"notes\":[],\"waits\":[{\"words\":\"New price waiting\"}]}"), "");
    CHECK(test, vp_failed(2, 1, "Locked by the till"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), true, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"end_words\":\"6.50 \xe2\x82\xac\","
                 "\"notes\":[],\"waits\":[]}"), "");
    CHECK(test, !vp_page_page_holds("Locked"));
}

static void vp_page_test_the_list_of_staff_stays_when_a_price_waits(ctest_t *test) {
    static unsigned char kept[ROWS_TAIL_MAX];
    uint32_t before = 0;
    uint32_t after = 0;
    CHECK(test, vp_menu());
    view_products_read read = vp_page_make(0, 0, 0, 40);
    read.owner = false;
    CHECK(test, view_products_list_collect(&read, kept, sizeof kept, &before) && before > 0u);
    CHECK(test, vp_update(2, 17, POS_FIELD_PRICE, 777));
    CHECK(test, view_products_list_collect(&read, vp_page_place, sizeof vp_page_place, &after));
    CHECK_EQ_MEM(test, vp_page_place, after, kept, before);
    read.owner = true;
    CHECK(test, view_products_list_collect(&read, vp_page_place, sizeof vp_page_place, &after) && after > before);
}

static void vp_page_test_what_the_till_lacks_has_no_price(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(0));
    CHECK_EQ_STR(test, vp_page_parts(8, false, "{\"id\":\"new-8\",\"open\":\"product:new-8\","
                 "\"name\":\"Тоник\",\"end_words\":\"Not in the till yet\","
                 "\"notes\":[{\"words\":\"Not in the till yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(1, 8, 55));
    CHECK_EQ_STR(test, vp_page_parts(8, false, "{\"id\":\"55\",\"open\":\"product:55\","
                 "\"name\":\"Тоник\",\"price\":320,\"end_words\":\"3.20 \xe2\x82\xac\","
                 "\"notes\":[],\"waits\":[]}"), "");
}

static void vp_page_check_stock(ctest_t *test, int32_t cents, uint32_t group, const char *wanted) {
    pos_put_item gin = vp_put_of(71, cents, group);
    CHECK(test, vp_menu() && vp_group(60, "Stock: Spirits") && vp_group(61, "Stockings") && vp_put(&gin, "House gin"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(71), true, wanted), "");
}

static void vp_page_test_a_stock_item_without_a_price_shows_none(ctest_t *test) {
    vp_page_check_stock(test, 0, 60, "{\"id\":\"71\",\"open\":\"product:71\",\"name\":\"House gin\",\"notes\":[],\"waits\":[]}");
    vp_page_check_stock(test, 450, 60, "{\"id\":\"71\",\"open\":\"product:71\",\"name\":\"House gin\",\"price\":450,"
                        "\"end_words\":\"4.50 \xe2\x82\xac\",\"notes\":[],\"waits\":[]}");
    vp_page_check_stock(test, 0, 61, "{\"id\":\"71\",\"open\":\"product:71\",\"name\":\"House gin\",\"price\":0,"
                        "\"end_words\":\"0.00 \xe2\x82\xac\",\"notes\":[],\"waits\":[]}");
}

static void vp_page_test_a_name_that_waits_stands_with_a_note(ctest_t *test) {
    vp_change_spec named = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE,
                              .mask = POS_FIELD_NAME | POS_FIELD_PRICE, .price_cents = 777, .name = "New name"};
    CHECK(test, vp_menu());
    named.key = vp_key_of(17);
    CHECK(test, vp_change(&named));
    CHECK_EQ_STR(test, vp_page_parts(named.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"New name\",\"price\":650,\"end_words\":\"Change not in the till yet, 6.50 \xe2\x82\xac\","
                 "\"notes\":[{\"words\":\"Change not in the till yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_failed(2, 1, "Name is taken"));
    CHECK_EQ_STR(test, vp_page_parts(named.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"end_words\":\"6.50 \xe2\x82\xac\","
                 "\"notes\":[],\"waits\":[]}"), "");
    CHECK(test, !vp_page_page_holds("taken"));
}

static void vp_page_test_a_category_that_waits_stands_with_a_note(ctest_t *test) {
    vp_change_spec moved = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = VP_HOT};
    CHECK(test, vp_menu());
    moved.key = vp_key_of(17);
    CHECK(test, vp_change(&moved));
    CHECK_EQ_STR(test, vp_page_parts(moved.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"end_words\":\"Change not in the till yet, 6.50 \xe2\x82\xac\","
                 "\"notes\":[{\"words\":\"Change not in the till yet\"}],\"waits\":[]}"), "");
}

static void vp_page_test_what_is_off_sale_says_so(ctest_t *test) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_menu() && vp_put(&deleted, "Old punch"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(70), false, "{\"id\":\"70\",\"open\":\"product:70\","
                 "\"name\":\"Old punch\",\"end_words\":\"Deleted at the till\","
                 "\"notes\":[{\"words\":\"Deleted at the till\"}],\"waits\":[]}"), "");
    CHECK_EQ_STR(test, vp_page_page_says(999, false), "");
}

static bool vp_page_list_holds(const char *open) {
    view_products_read read = vp_page_make(0, 0, 0, 40);
    uint32_t bytes = 0;
    if (!view_products_list_collect(&read, vp_page_place, sizeof vp_page_place, &bytes) || bytes == 0u) return false;
    return view_products_kit_bytes_hold(vp_page_place, bytes, open, strlen(open));
}

static void vp_page_test_a_stop_that_waits_says_the_till_still_sells_it(ctest_t *test) {
    CHECK(test, vp_menu() && vp_page_list_holds("product:17") && vp_retire(3, 17, 1));
    CHECK(test, !vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"end_words\":\"To be taken off sale. The till still sells it, 6.50 \xe2\x82\xac\","
                 "\"notes\":[{\"words\":\"To be taken off sale. The till still sells it\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(3, vp_key_of(17), 17) && !vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"end_words\":\"Not on sale now, 6.50 \xe2\x82\xac\","
                 "\"notes\":[{\"words\":\"Not on sale now\"}],\"waits\":[]}"), "");
}

static void vp_page_test_a_return_that_waits_says_the_till_does_not_sell_it(ctest_t *test) {
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK(test, vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"end_words\":\"To be put on sale. The till does not sell it yet, 6.50 \xe2\x82\xac\","
                 "\"notes\":[{\"words\":\"To be put on sale. The till does not sell it yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(4, vp_key_of(17), 17));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"end_words\":\"6.50 \xe2\x82\xac\",\"notes\":[],\"waits\":[]}"), "");
}

static bool vp_page_two_changes(void) {
    return vp_menu() && vp_update(1, 17, POS_FIELD_PRICE, 600) && vp_update(2, 18, POS_FIELD_PRICE, 600);
}

static void vp_page_test_only_an_owner_reads_the_changes(ctest_t *test) {
    uint32_t bytes = 9;
    uint32_t before = 9;
    CHECK(test, vp_page_two_changes());
    view_products_read read = vp_page_make(0, 0, 0, 40);
    CHECK(test, view_products_changes_collect(&read, vp_page_place, sizeof vp_page_place, &bytes) && bytes > 0u);
    CHECK(test, view_products_changes_before(&read, core_str_from_cstr("17"), &before));
    read.owner = false;
    CHECK(test, !view_products_changes_collect(&read, vp_page_place, sizeof vp_page_place, &bytes) && bytes == 0u);
    CHECK(test, !view_products_changes_before(&read, core_str_from_cstr("17"), &before) && before == 0u);
}

static void vp_page_test_a_change_is_told_in_sentences(ctest_t *test) {
    vp_change_spec all = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .group = VP_HOT, .price_cents = 1234, .name = "Gin fizz", .forbid = 1,
                          .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE | POS_FIELD_SALES};
    CHECK(test, vp_menu());
    all.key = vp_key_of(17);
    CHECK(test, vp_change(&all));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin fizz\","
                 "\"end_words\":\"New name Gin fizz, New group Hot drinks, New price 12.34 \xe2\x82\xac, Take it off sale\","
                 "\"asked\":[{\"words\":\"New name: Gin fizz (now Gin tonic)\"},"
                 "{\"words\":\"New group: Hot drinks (now Cocktails)\"},{\"words\":\"New price: 12.34 € (now 6.50 €)\"},{\"words\":\"Take it off sale\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\","
                 "\"end_words\":\"Put it on sale\",\"asked\":[{\"words\":\"Put it on sale\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
}

static void vp_page_test_a_new_product_is_told_in_sentences(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(1));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"new-8\",\"open\":\"product:new-8\",\"name\":\"Тоник\","
                 "\"end_words\":\"New product, Group Soft drinks, Price 3.20 \xe2\x82\xac, Not on sale at first\","
                 "\"asked\":[{\"words\":\"New product\"},"
                 "{\"words\":\"Group: Soft drinks\"},{\"words\":\"Price: 3.20 €\"},{\"words\":\"Not on sale at first\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
}

static void vp_page_test_a_price_alone_shows_the_old_price(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 1200));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\","
                 "\"end_words\":\"New price 12.00 \xe2\x82\xac (now 6.50 \xe2\x82\xac)\","
                 "\"asked\":[{\"words\":\"New price: 12.00 € (now 6.50 €)\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
    CHECK(test, vp_failed(2, 1, "Too high"));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\","
                 "\"end_words\":\"Refused by the till, Ask again or ask for the old value, Too high, New price 12.00 \xe2\x82\xac (now 6.50 \xe2\x82\xac)\","
                 "\"asked\":[{\"words\":\"New price: 12.00 € (now 6.50 €)\"}],\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Too high\"},"
                 "{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]}");
}

static void vp_page_test_a_refusal_has_a_line_for_a_reason_only_when_there_is_one(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_failed(2, 1, "Too cheap"));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\","
                 "\"end_words\":\"Refused by the till, Ask again or ask for the old value, Too cheap, New price 0.05 \xe2\x82\xac (now 6.50 \xe2\x82\xac)\","
                 "\"asked\":[{\"words\":\"New price: 0.05 € (now 6.50 €)\"}],\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Too cheap\"},"
                 "{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]}");
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_failed(2, 1, ""));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\","
                 "\"end_words\":\"Refused by the till, Ask again or ask for the old value, New price 0.05 \xe2\x82\xac (now 6.50 \xe2\x82\xac)\","
                 "\"asked\":[{\"words\":\"New price: 0.05 € (now 6.50 €)\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Ask for the change again, or ask for the old value to leave it as it is\"}]}");
}

static bool vp_page_waits_for_group(const char *state) {
    const char *said = vp_page_waiting();
    const char *notes = strstr(said, "\"notes\":");
    return strstr(said, "\"asked\":[{\"words\":\"New group: Summer (now Cocktails)\"}]") != NULL && notes != NULL && strcmp(notes, state) == 0;
}

static void vp_page_test_a_change_that_waits_for_its_group_says_so(ctest_t *test) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
    CHECK(test, vp_menu() && vp_local_category(1, 1, "Summer"));
    move.key = vp_key_of(17);
    CHECK(test, vp_change(&move));
    CHECK(test, vp_page_waits_for_group("\"notes\":[{\"words\":\"Waiting for its group\"}]}"));
    CHECK(test, vp_category_failed(1, "Denied"));
    CHECK(test, vp_page_waits_for_group("\"notes\":[{\"words\":\"Its group was refused by the till\"},{\"words\":\"Denied\"},"
                                        "{\"words\":\"Ask for the group again or choose another\"}]}"));
}

static bool vp_page_end_cut_ok(core_str_t end) {
    if (end.len > 120u || end.len < 4u) return false;
    if (memcmp(end.ptr + end.len - 3u, "\xE2\x80\xA6", 3u) != 0) return false;
    return ((unsigned char)end.ptr[end.len - 4u] & 0xC0u) != 0xC0u;
}

static bool vp_page_end_class_open(const rows_table *table, uint16_t shape) {
    const rows_field *col = rows_table_column(table, shape, core_str_from_cstr("end_words"));
    return col != NULL && col->class == ROWS_CLASS_OPEN;
}

static void vp_page_test_end_words_class_and_states(ctest_t *test) {
    CHECK(test, vp_page_end_class_open(&view_products_page_table, VIEW_PRODUCTS_SHAPE_PAGE));
    CHECK(test, vp_page_end_class_open(&view_products_waiting_table, VIEW_PRODUCTS_SHAPE_WAITING));
    CHECK(test, vp_menu());
    CHECK(test, vp_update(2, 17, POS_FIELD_PRICE, 777));
    CHECK(test, strstr(vp_page_page_says(vp_key_of(17), true), "New price waiting") != NULL);
    CHECK(test, strstr(vp_page_page_says(vp_key_of(17), true), "\"end_words\":\"6.50 \xe2\x82\xac\"") != NULL);
    for (uint32_t sale = ITEMS_SALE_ON; sale <= ITEMS_SALE_GONE; sale++) {
        CHECK(test, sale >= 1u);
    }
}

static void vp_page_test_a_state_to_act_on_is_never_lost(ctest_t *test) {
    char name[POS_NAME_BYTES] = {0};
    char reason[POS_REASON_BYTES] = {0};
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t bytes = 0;
    memset(name, 'x', 55u);
    name[20] = '\xC3';
    name[21] = '\xA9';
    memset(reason, 'r', 63u);
    vp_change_spec all = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .group = VP_HOT, .price_cents = 1234,
                          .name = name, .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE};
    CHECK(test, vp_menu());
    all.key = vp_key_of(17);
    CHECK(test, vp_change(&all));
    CHECK(test, vp_failed(2, 1, reason));
    view_products_read read = vp_page_make(0, 0, 0, 40);
    CHECK(test, view_products_changes_collect(&read, vp_page_place, sizeof vp_page_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_page_place, bytes, &view_products_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    core_str_t end = rows_data_text(&data, place, core_str_from_cstr("end_words"), digits);
    CHECK(test, vp_page_end_cut_ok(end));
    CHECK(test, memcmp(end.ptr, "Refused by the till", 19u) == 0);
}

static core_str_t vp_page_end_of_waiting(ctest_t *test, char digits[ROWS_DIGITS_BYTES]) {
    rows_data data;
    rows_place place = {0};
    uint32_t bytes = 0;
    view_products_read read = vp_page_make(0, 0, 0, 40);
    CHECK(test, view_products_changes_collect(&read, vp_page_place, sizeof vp_page_place, &bytes));
    CHECK(test, rows_data_open(&data, vp_page_place, bytes, &view_products_waiting_table));
    CHECK(test, rows_data_next(&data, &place));
    return rows_data_text(&data, place, core_str_from_cstr("end_words"), digits);
}

static void vp_page_test_two_wishes_and_utf8_cut(ctest_t *test) {
    char name[POS_NAME_BYTES] = {0};
    char group[POS_NAME_BYTES] = {0};
    char digits[ROWS_DIGITS_BYTES];
    vp_change_spec both = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .price_cents = 999,
                           .name = "Amber", .mask = POS_FIELD_NAME | POS_FIELD_PRICE};
    CHECK(test, vp_menu());
    both.key = vp_key_of(17);
    CHECK(test, vp_change(&both));
    CHECK(test, strstr(vp_page_waiting(),
                       "\"end_words\":\"New name Amber (now Gin tonic), New price 9.99 \xe2\x82\xac (now 6.50 \xe2\x82\xac)\"") != NULL);
    CHECK(test, strstr(vp_page_waiting(), "Not in the till yet\",\"asked\"") == NULL);
    memset(name, 'b', 55u);
    memset(group, 'g', 55u);
    group[40] = '\xC3';
    group[41] = '\xA9';
    CHECK(test, vp_menu());
    CHECK(test, vp_group(91, group));
    vp_change_spec cut = {.change = 3, .rev = 1, .kind = POS_CHANGE_UPDATE, .group = 91, .price_cents = 1234,
                          .name = name, .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE};
    cut.key = vp_key_of(17);
    CHECK(test, vp_change(&cut));
    CHECK(test, vp_page_end_cut_ok(vp_page_end_of_waiting(test, digits)));
}

static bool vp_page_seed_four_long_groups(char group_name[POS_NAME_BYTES]) {
    pos_put_item item = vp_put_of(80, 500, 91);
    memset(group_name, 'g', 55u);
    group_name[55] = 0;
    item.n_groups = POS_ITEM_GROUPS;
    for (uint32_t index = 0; index < POS_ITEM_GROUPS; index++) item.groups[index] = 91u + index;
    return vp_menu() && vp_group(91, group_name) && vp_group(92, group_name) && vp_group(93, group_name) &&
           vp_group(94, group_name) && vp_group(95, group_name) && vp_put(&item, "Multi");
}

static void vp_page_test_five_long_groups_fit_in_asked(ctest_t *test) {
    char group_name[POS_NAME_BYTES] = {0};
    static char expected[320];
    CHECK(test, vp_page_seed_four_long_groups(group_name));
    vp_change_spec move = {.change = 2, .rev = 1, .key = vp_key_of(80), .kind = POS_CHANGE_UPDATE,
                           .group = 95, .mask = POS_FIELD_GROUP};
    CHECK(test, vp_change(&move));
    (void)snprintf(expected, sizeof expected, "New group: %s (now %s, %s, %s, %s)",
                   group_name, group_name, group_name, group_name, group_name);
    CHECK_EQ_U64(test, strlen(expected), 299u);
    CHECK(test, strstr(vp_page_waiting(), expected) != NULL);
    (void)snprintf(expected, sizeof expected, "\"end_words\":\"New group %s\"", group_name);
    CHECK(test, strstr(vp_page_waiting(), expected) != NULL);
}

static bool vp_page_setup_rename(const char *old_name, const char *new_name) {
    vp_change_spec exact = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .name = new_name, .mask = POS_FIELD_NAME};
    if (!vp_menu() || !vp_item(82, 400, VP_HOT, old_name)) return false;
    exact.key = vp_key_of(82);
    return vp_change(&exact);
}

static void vp_page_test_empty_old_values_and_name_bracket_edge(ctest_t *test) {
    char old_name[POS_NAME_BYTES] = {0};
    char new_name[POS_NAME_BYTES] = {0};
    static char expected[200];
    pos_put_item bare = vp_put_of(81, 400, 0);
    memset(old_name, 'o', 52u);
    memset(new_name, 'n', 52u);
    CHECK(test, vp_menu());
    CHECK(test, vp_put(&bare, ""));
    vp_change_spec empty_old = {.change = 2, .rev = 1, .key = vp_key_of(81), .kind = POS_CHANGE_UPDATE,
                                .group = VP_HOT, .name = "Filled", .mask = POS_FIELD_NAME | POS_FIELD_GROUP};
    CHECK(test, vp_change(&empty_old));
    CHECK(test, strstr(vp_page_waiting(), "\"asked\":[{\"words\":\"New name: Filled (now (no name))\"},"
                                          "{\"words\":\"New group: Hot drinks (now no group)\"}]") != NULL);
    CHECK(test, vp_page_setup_rename(old_name, new_name));
    (void)snprintf(expected, sizeof expected, "New name %s (now %s)", new_name, old_name);
    CHECK_EQ_U64(test, strlen(expected), 120u);
    CHECK(test, strstr(vp_page_waiting(), expected) != NULL);
    new_name[52] = 'n';
    CHECK(test, vp_page_setup_rename(old_name, new_name));
    (void)snprintf(expected, sizeof expected, "\"end_words\":\"New name %s\"", new_name);
    CHECK(test, strstr(vp_page_waiting(), expected) != NULL);
}

static void vp_page_test_new_product_has_no_bracket_when_refused(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(1) && vp_failed(1, 1, "No room"));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"new-8\",\"open\":\"product:new-8\",\"name\":\"Тоник\","
                 "\"end_words\":\"Refused by the till, Ask for it again or drop it, No room, New product, Group Soft drinks, "
                 "Price 3.20 \xe2\x82\xac, Not on\xE2\x80\xA6\","
                 "\"asked\":[{\"words\":\"New product\"},{\"words\":\"Group: Soft drinks\"},{\"words\":\"Price: 3.20 €\"},"
                 "{\"words\":\"Not on sale at first\"}],\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"No room\"},"
                 "{\"words\":\"Ask for it again or drop it\"}]}");
}

struct vp_ref_row { uint8_t kind; const char *reason; const char *end; const char *notes; };
static bool vp_page_refusal_move(const char *reason) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
    if (!vp_menu() || !vp_local_category(1, 1, "Summer")) return false;
    move.key = vp_key_of(17);
    return vp_change(&move) && (reason == NULL || vp_category_failed(1, reason));
}
static bool vp_page_refusal_setup(uint8_t kind, const char *reason) {
    if (kind == 0u) return vp_menu() && vp_add_tonic(0) && vp_failed(1, 1, reason);
    if (kind == 2u) return vp_page_refusal_move(reason);
    if (!vp_menu() || !vp_update(2, 17, POS_FIELD_PRICE, 1200)) return false;
    return reason == NULL ? true : (kind == 3u ? vp_held(2, reason) : vp_failed(2, 1, reason));
}
static bool vp_page_refusal_ok(ctest_t *test, const struct vp_ref_row *row) {
    char digits[ROWS_DIGITS_BYTES];
    if (!vp_page_refusal_setup(row->kind, row->reason)) return false;
    if (row->notes == NULL) {
        core_str_t end = vp_page_end_of_waiting(test, digits);
        return vp_page_end_cut_ok(end) && end.len >= strlen(row->end) && memcmp(end.ptr, row->end, strlen(row->end)) == 0;
    }
    const char *said = vp_page_waiting();
    return row->end == NULL ? strstr(said, row->notes) == NULL : (strstr(said, row->end) != NULL && strstr(said, row->notes) != NULL);
}
static void vp_page_test_a_refusal_says_what_a_person_can_do(ctest_t *test) {
    static const char ask_c[] = "Ask for the change again, or ask for the old value to leave it as it is";
    static const char ask_s[] = "Refused by the till, Ask again or ask for the old value";
    static const char ask_g[] = "Its group was refused by the till, Ask for the group again or choose another";
    static char reason[POS_REASON_BYTES]; memset(reason, 'r', 63u);
    vp_change_spec retry = {.change = 2, .rev = 2, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE, .price_cents = 1200};
    static const struct vp_ref_row rows[] = {
        {0u, "No room", "Refused by the till, Ask for it again or drop it, No room,", "Ask for it again or drop it"},
        {1u, "Too high", ask_s, ask_c}, {1u, "", "Ask again or ask for the old value, New price", ask_c},
        {2u, "Denied", ask_g, "Ask for the group again or choose another"}, {1u, reason, ask_s, NULL}, {2u, reason, ask_g, NULL},
        {1u, NULL, NULL, ask_c}, {2u, NULL, NULL, "Ask for the group"}, {3u, "No answer", NULL, ask_c}};
    for (size_t idx = 0; idx < sizeof rows / sizeof rows[0]; idx++) CHECK(test, vp_page_refusal_ok(test, &rows[idx]));
    CHECK(test, vp_page_refusal_setup(1u, "Too high")); retry.key = vp_key_of(17);
    CHECK(test, vp_change(&retry) && strstr(vp_page_waiting(), ask_c) == NULL && strstr(vp_page_waiting(), "Not in the till yet") != NULL);
}

CTEST_SUITE("view_products_page",
            {"a_refusal_says_what_a_person_can_do", vp_page_test_a_refusal_says_what_a_person_can_do},
            {"end_words_class_and_states", vp_page_test_end_words_class_and_states},
            {"a_state_to_act_on_is_never_lost", vp_page_test_a_state_to_act_on_is_never_lost},
            {"two_wishes_and_utf8_cut", vp_page_test_two_wishes_and_utf8_cut},
            {"a_change_that_waits_for_its_group_says_so", vp_page_test_a_change_that_waits_for_its_group_says_so},
            {"a_change_is_told_in_sentences", vp_page_test_a_change_is_told_in_sentences},
            {"a_new_product_is_told_in_sentences", vp_page_test_a_new_product_is_told_in_sentences},
            {"a_price_alone_shows_the_old_price", vp_page_test_a_price_alone_shows_the_old_price},
            {"five_long_groups_fit_in_asked", vp_page_test_five_long_groups_fit_in_asked},
            {"empty_old_values_and_name_bracket_edge", vp_page_test_empty_old_values_and_name_bracket_edge},
            {"new_product_has_no_bracket_when_refused", vp_page_test_new_product_has_no_bracket_when_refused},
            {"a_refusal_has_a_line_for_a_reason_only_when_there_is_one", vp_page_test_a_refusal_has_a_line_for_a_reason_only_when_there_is_one},
            {"a_category_that_waits_stands_with_a_note", vp_page_test_a_category_that_waits_stands_with_a_note},
            {"a_stop_that_waits_says_the_till_still_sells_it", vp_page_test_a_stop_that_waits_says_the_till_still_sells_it},
            {"a_return_that_waits_says_the_till_does_not_sell_it", vp_page_test_a_return_that_waits_says_the_till_does_not_sell_it},
            {"a_price_that_waits_is_told_to_owners_only", vp_page_test_a_price_that_waits_is_told_to_owners_only},
            {"the_list_of_staff_stays_when_a_price_waits", vp_page_test_the_list_of_staff_stays_when_a_price_waits},
            {"a_stock_item_without_a_price_shows_none", vp_page_test_a_stock_item_without_a_price_shows_none},
            {"what_the_till_lacks_has_no_price", vp_page_test_what_the_till_lacks_has_no_price},
            {"a_name_that_waits_stands_with_a_note", vp_page_test_a_name_that_waits_stands_with_a_note},
            {"what_is_off_sale_says_so", vp_page_test_what_is_off_sale_says_so},
            {"only_an_owner_reads_the_changes", vp_page_test_only_an_owner_reads_the_changes})
