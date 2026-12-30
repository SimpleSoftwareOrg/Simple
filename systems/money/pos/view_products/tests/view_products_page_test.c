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

static bool vp_page_page_holds(const char *part) {
    return view_products_kit_bytes_hold(vp_page_place, sizeof vp_page_place, part, strlen(part));
}

static void vp_page_check_same_for_staff(ctest_t *test, uint32_t pos_id) {
    static char without[VP_PAGE_WORDS];
    (void)snprintf(without, sizeof without, "%s", vp_page_page_says(vp_key_of(pos_id), false));
    CHECK(test, strstr(without, "\"price_cents\"") != NULL && strstr(without, "777") == NULL);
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
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), true),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"none\",\"new_price_cents\":777}");
    CHECK(test, vp_failed(2, 1, "Locked by the till"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), true),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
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
    CHECK_EQ_STR(test, vp_page_page_says(8, false),
                 "{\"id\":\"new-8\",\"to_product\":\"product:new-8\",\"name\":\"Тоник\",\"sale\":\"on\",\"waits\":\"new\","
                 "\"price_cents\":null,\"new_price_cents\":null}");
    CHECK(test, vp_applied(1, 8, 55));
    CHECK_EQ_STR(test, vp_page_page_says(8, false),
                 "{\"id\":\"55\",\"to_product\":\"product:55\",\"name\":\"Тоник\",\"price_cents\":320,\"sale\":\"on\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
}

static void vp_page_test_a_product_without_a_name_has_none(ctest_t *test) {
    pos_put_item bare = vp_put_of(81, 400, VP_HOT);
    CHECK(test, vp_menu() && vp_put(&bare, ""));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(81), false),
                 "{\"id\":\"81\",\"to_product\":\"product:81\",\"price_cents\":400,\"sale\":\"on\",\"waits\":\"none\","
                 "\"name\":null,\"new_price_cents\":null}");
}

static void vp_page_check_stock(ctest_t *test, int32_t cents, uint32_t group, const char *wanted) {
    pos_put_item gin = vp_put_of(71, cents, group);
    CHECK(test, vp_menu() && vp_group(60, "Stock: Spirits") && vp_group(61, "Stockings") && vp_put(&gin, "House gin"));
    CHECK(test, strstr(vp_page_page_says(vp_key_of(71), true), wanted) != NULL);
}

static void vp_page_test_a_stock_item_without_a_price_shows_none(ctest_t *test) {
    vp_page_check_stock(test, 0, 60, "\"price_cents\":null");
    vp_page_check_stock(test, 450, 60, "\"price_cents\":450,");
    vp_page_check_stock(test, 0, 61, "\"price_cents\":0,");
}

static void vp_page_test_a_name_or_group_that_waits_is_a_change(ctest_t *test) {
    vp_change_spec named = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE,
                            .mask = POS_FIELD_NAME | POS_FIELD_PRICE, .price_cents = 777, .name = "New name"};
    vp_change_spec moved = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = VP_HOT};
    CHECK(test, vp_menu());
    named.key = vp_key_of(17);
    CHECK(test, vp_change(&named));
    CHECK_EQ_STR(test, vp_page_page_says(named.key, false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"New name\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"change\",\"new_price_cents\":null}");
    CHECK(test, vp_failed(2, 1, "Name is taken"));
    CHECK_EQ_STR(test, vp_page_page_says(named.key, false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
    CHECK(test, !vp_page_page_holds("taken"));
    CHECK(test, vp_menu());
    moved.key = vp_key_of(17);
    CHECK(test, vp_change(&moved));
    CHECK_EQ_STR(test, vp_page_page_says(moved.key, false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"change\",\"new_price_cents\":null}");
}

static void vp_page_test_what_is_off_sale_says_so(ctest_t *test) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_menu() && vp_put(&deleted, "Old punch"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(70), false),
                 "{\"id\":\"70\",\"to_product\":\"product:70\",\"name\":\"Old punch\",\"sale\":\"deleted\",\"waits\":\"none\","
                 "\"price_cents\":null,\"new_price_cents\":null}");
    CHECK_EQ_STR(test, vp_page_page_says(999, false), "");
}

static bool vp_page_list_holds(const char *open) {
    view_products_read read = vp_page_make(0, 0, 0, 40);
    uint32_t bytes = 0;
    if (!view_products_list_collect(&read, vp_page_place, sizeof vp_page_place, &bytes) || bytes == 0u) return false;
    return view_products_kit_bytes_hold(vp_page_place, bytes, open, strlen(open));
}

static void vp_page_test_a_stop_that_waits_is_leaving(ctest_t *test) {
    CHECK(test, vp_menu() && vp_page_list_holds("product:17") && vp_retire(3, 17, 1));
    CHECK(test, !vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"leaving\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
    CHECK(test, vp_applied(3, vp_key_of(17), 17) && !vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"off\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
}

static void vp_page_test_a_return_that_waits_is_coming(ctest_t *test) {
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK(test, vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"coming\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
    CHECK(test, vp_applied(4, vp_key_of(17), 17));
    CHECK_EQ_STR(test, vp_page_page_says(vp_key_of(17), false),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"price_cents\":650,\"sale\":\"on\","
                 "\"waits\":\"none\",\"new_price_cents\":null}");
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

static void vp_page_test_everything_asked_for_stands_beside_the_old(ctest_t *test) {
    vp_change_spec all = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .group = VP_HOT, .price_cents = 1234, .name = "Gin fizz", .forbid = 1,
                          .mask = POS_FIELD_NAME | POS_FIELD_GROUP | POS_FIELD_PRICE | POS_FIELD_SALES};
    CHECK(test, vp_menu());
    all.key = vp_key_of(17);
    CHECK(test, vp_change(&all));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin fizz\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"in_till\":true,\"new_name\":\"Gin fizz\",\"group_asked\":true,\"new_group\":\"Hot drinks\","
                 "\"new_group_number\":7,\"new_price_cents\":1234,\"new_sale\":\"off\",\"old_name\":\"Gin tonic\","
                 "\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,\"old_price_cents\":650,"
                 "\"till_words\":null,\"till_words_cut\":null,\"server_words\":null}");
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"in_till\":true,\"group_asked\":false,\"new_sale\":\"on\",\"old_name\":\"Gin tonic\","
                 "\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,\"old_price_cents\":650,"
                 "\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,\"new_group\":null,"
                 "\"new_group_number\":null,\"new_price_cents\":null}");
}

static void vp_page_test_a_new_product_has_no_old_values(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(1));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"new-8\",\"to_product\":\"product:new-8\",\"name\":\"Тоник\",\"kind\":\"new\",\"state\":\"waiting\","
                 "\"in_till\":false,\"group_asked\":true,\"new_group\":\"Soft drinks\",\"new_group_number\":9,"
                 "\"new_price_cents\":320,\"new_sale\":\"off\",\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,"
                 "\"new_name\":null,\"old_name\":null,"
                 "\"old_group\":null,\"old_group_number\":null,\"old_groups_count\":null,\"old_price_cents\":null}");
    CHECK(test, vp_failed(1, 1, "No room"));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"new-8\",\"to_product\":\"product:new-8\",\"name\":\"Тоник\",\"kind\":\"new\",\"state\":\"refused\","
                 "\"till_words\":\"No room\",\"till_words_cut\":false,\"in_till\":false,\"group_asked\":true,\"new_group\":\"Soft drinks\","
                 "\"new_group_number\":9,\"new_price_cents\":320,\"new_sale\":\"off\",\"server_words\":null,\"new_name\":null,\"old_name\":null,"
                 "\"old_group\":null,\"old_group_number\":null,\"old_groups_count\":null,\"old_price_cents\":null}");
    CHECK(test, vp_menu() && vp_add_tonic(0));
    CHECK(test, strstr(vp_page_waiting(), "\"new_sale\":null") != NULL);
}

static void vp_page_test_a_refusal_has_the_answer_of_the_till_only_when_there_is_one(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"in_till\":true,\"group_asked\":false,\"new_price_cents\":5,\"old_name\":\"Gin tonic\","
                 "\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,\"old_price_cents\":650,"
                 "\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,\"new_group\":null,"
                 "\"new_group_number\":null,\"new_sale\":null}");
    CHECK(test, vp_failed(2, 1, "Too cheap"));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"refused\","
                 "\"till_words\":\"Too cheap\",\"till_words_cut\":false,\"in_till\":true,\"group_asked\":false,\"new_price_cents\":5,"
                 "\"old_name\":\"Gin tonic\",\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,"
                 "\"old_price_cents\":650,\"server_words\":null,\"new_name\":null,\"new_group\":null,\"new_group_number\":null,\"new_sale\":null}");
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_failed(2, 1, ""));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"refused\","
                 "\"in_till\":true,\"group_asked\":false,\"new_price_cents\":5,\"old_name\":\"Gin tonic\","
                 "\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,\"old_price_cents\":650,"
                 "\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,\"new_group\":null,"
                 "\"new_group_number\":null,\"new_sale\":null}");
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_held(2, "No answer"));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"in_till\":true,\"group_asked\":false,\"new_price_cents\":5,\"old_name\":\"Gin tonic\","
                 "\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,\"old_price_cents\":650,"
                 "\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,\"new_group\":null,"
                 "\"new_group_number\":null,\"new_sale\":null}");
}

static void vp_page_test_a_change_that_waits_for_its_group_says_so(ctest_t *test) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
    CHECK(test, vp_menu() && vp_local_category(1, 1, "Summer"));
    move.key = vp_key_of(17);
    CHECK(test, vp_change(&move));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\","
                 "\"state\":\"group_waits\",\"in_till\":true,\"group_asked\":true,\"new_group\":\"Summer\","
                 "\"old_name\":\"Gin tonic\",\"old_group\":\"Cocktails\",\"old_group_number\":5,\"old_groups_count\":1,"
                 "\"old_price_cents\":650,\"till_words\":null,\"till_words_cut\":null,\"server_words\":null,\"new_name\":null,"
                 "\"new_group_number\":null,"
                 "\"new_price_cents\":null,\"new_sale\":null}");
    CHECK(test, vp_category_failed(1, "Denied"));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"17\",\"to_product\":\"product:17\",\"name\":\"Gin tonic\",\"kind\":\"change\","
                 "\"state\":\"group_refused\",\"till_words\":\"Denied\",\"till_words_cut\":false,\"in_till\":true,\"group_asked\":true,"
                 "\"new_group\":\"Summer\",\"old_name\":\"Gin tonic\",\"old_group\":\"Cocktails\",\"old_group_number\":5,"
                 "\"old_groups_count\":1,\"old_price_cents\":650,\"server_words\":null,\"new_name\":null,\"new_group_number\":null,"
                 "\"new_price_cents\":null,\"new_sale\":null}");
}

static void vp_page_test_our_words_and_a_cut_answer_are_told_apart(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5));
    CHECK(test, vp_failed(2, 1, "iCash didn't answer twice; check iCash, then change it again"));
    CHECK(test, strstr(vp_page_waiting(), "\"server_words\":\"iCash didn't answer twice; check iCash, then change it again\"") != NULL);
    CHECK(test, strstr(vp_page_waiting(), "\"till_words\":null,\"till_words_cut\":null") != NULL);
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5));
    CHECK(test, vp_failed(2, 1, "\xD0\xA6\xD0\xB5\xD0\xBD\xD0\xB0: a long answer of the till that does not fit into its place"));
    CHECK(test, strstr(vp_page_waiting(), "into its p\",\"till_words_cut\":true") != NULL);
}

static bool vp_page_seed_four_groups(void) {
    pos_put_item item = vp_put_of(80, 500, 91);
    item.n_groups = POS_ITEM_GROUPS;
    for (uint32_t index = 0; index < POS_ITEM_GROUPS; index++) item.groups[index] = 91u + index;
    return vp_menu() && vp_group(91, "Ales") && vp_group(92, "Beers") && vp_group(93, "Ciders") && vp_group(94, "Drafts") && vp_put(&item, "Multi");
}

static void vp_page_test_the_groups_of_the_till_are_counted(ctest_t *test) {
    pos_put_item bare = vp_put_of(81, 400, 0);
    CHECK(test, vp_page_seed_four_groups());
    vp_change_spec move = {.change = 2, .rev = 1, .key = vp_key_of(80), .kind = POS_CHANGE_UPDATE, .group = VP_HOT, .mask = POS_FIELD_GROUP};
    CHECK(test, vp_change(&move));
    CHECK(test, strstr(vp_page_waiting(), "\"old_group\":\"Ales\",\"old_group_number\":91,\"old_groups_count\":4") != NULL);
    CHECK(test, vp_menu() && vp_put(&bare, ""));
    vp_change_spec filled = {.change = 2, .rev = 1, .key = vp_key_of(81), .kind = POS_CHANGE_UPDATE,
                             .group = VP_HOT, .name = "Filled", .mask = POS_FIELD_NAME | POS_FIELD_GROUP};
    CHECK(test, vp_change(&filled));
    CHECK_EQ_STR(test, vp_page_waiting(),
                 "{\"id\":\"81\",\"to_product\":\"product:81\",\"name\":\"Filled\",\"kind\":\"change\",\"state\":\"waiting\","
                 "\"in_till\":true,\"new_name\":\"Filled\",\"group_asked\":true,\"new_group\":\"Hot drinks\","
                 "\"new_group_number\":7,\"old_groups_count\":0,\"old_price_cents\":400,\"till_words\":null,"
                 "\"till_words_cut\":null,\"server_words\":null,\"old_name\":null,"
                 "\"old_group\":null,\"old_group_number\":null,\"new_price_cents\":null,\"new_sale\":null}");
}

static void vp_page_test_every_column_is_a_fact(ctest_t *test) {
    CHECK(test, rows_table_facts(&view_products_page_table) && rows_table_facts(&view_products_waiting_table));
    const rows_field *price = rows_table_column(&view_products_page_table, VIEW_PRODUCTS_SHAPE_PAGE, core_str_from_cstr("new_price_cents"));
    CHECK(test, price != NULL && price->class == ROWS_CLASS_MONEY);
}

CTEST_SUITE("view_products_page",
            {"a_price_that_waits_is_told_to_owners_only", vp_page_test_a_price_that_waits_is_told_to_owners_only},
            {"the_list_of_staff_stays_when_a_price_waits", vp_page_test_the_list_of_staff_stays_when_a_price_waits},
            {"what_the_till_lacks_has_no_price", vp_page_test_what_the_till_lacks_has_no_price},
            {"a_product_without_a_name_has_none", vp_page_test_a_product_without_a_name_has_none},
            {"a_stock_item_without_a_price_shows_none", vp_page_test_a_stock_item_without_a_price_shows_none},
            {"a_name_or_group_that_waits_is_a_change", vp_page_test_a_name_or_group_that_waits_is_a_change},
            {"what_is_off_sale_says_so", vp_page_test_what_is_off_sale_says_so},
            {"a_stop_that_waits_is_leaving", vp_page_test_a_stop_that_waits_is_leaving},
            {"a_return_that_waits_is_coming", vp_page_test_a_return_that_waits_is_coming},
            {"only_an_owner_reads_the_changes", vp_page_test_only_an_owner_reads_the_changes},
            {"everything_asked_for_stands_beside_the_old", vp_page_test_everything_asked_for_stands_beside_the_old},
            {"a_new_product_has_no_old_values", vp_page_test_a_new_product_has_no_old_values},
            {"a_refusal_has_the_answer_of_the_till_only_when_there_is_one", vp_page_test_a_refusal_has_the_answer_of_the_till_only_when_there_is_one},
            {"our_words_and_a_cut_answer_are_told_apart", vp_page_test_our_words_and_a_cut_answer_are_told_apart},
            {"a_change_that_waits_for_its_group_says_so", vp_page_test_a_change_that_waits_for_its_group_says_so},
            {"the_groups_of_the_till_are_counted", vp_page_test_the_groups_of_the_till_are_counted},
            {"every_column_is_a_fact", vp_page_test_every_column_is_a_fact})
