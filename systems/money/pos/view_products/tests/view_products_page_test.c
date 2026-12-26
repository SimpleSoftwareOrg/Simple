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
                 "\"name\":\"Gin tonic\",\"price\":650,\"notes\":[],\"waits\":[{\"words\":\"New price waiting\"}]}"), "");
    CHECK(test, vp_failed(2, 1, "Locked by the till"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), true, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"notes\":[],\"waits\":[]}"), "");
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
                 "\"name\":\"Тоник\",\"notes\":[{\"words\":\"Not in the till yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(1, 8, 55));
    CHECK_EQ_STR(test, vp_page_parts(8, false, "{\"id\":\"55\",\"open\":\"product:55\","
                 "\"name\":\"Тоник\",\"price\":320,\"notes\":[],\"waits\":[]}"), "");
}

static void vp_page_test_a_name_that_waits_stands_with_a_note(ctest_t *test) {
    vp_change_spec named = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE,
                              .mask = POS_FIELD_NAME | POS_FIELD_PRICE, .price_cents = 777, .name = "New name"};
    CHECK(test, vp_menu());
    named.key = vp_key_of(17);
    CHECK(test, vp_change(&named));
    CHECK_EQ_STR(test, vp_page_parts(named.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"New name\",\"price\":650,\"notes\":[{\"words\":\"Change not in the till yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_failed(2, 1, "Name is taken"));
    CHECK_EQ_STR(test, vp_page_parts(named.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"notes\":[],\"waits\":[]}"), "");
    CHECK(test, !vp_page_page_holds("taken"));
}

static void vp_page_test_a_category_that_waits_stands_with_a_note(ctest_t *test) {
    vp_change_spec moved = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = VP_HOT};
    CHECK(test, vp_menu());
    moved.key = vp_key_of(17);
    CHECK(test, vp_change(&moved));
    CHECK_EQ_STR(test, vp_page_parts(moved.key, false, "{\"id\":\"17\",\"open\":\"product:17\","
                 "\"name\":\"Gin tonic\",\"price\":650,\"notes\":[{\"words\":\"Change not in the till yet\"}],\"waits\":[]}"), "");
}

static void vp_page_test_what_is_off_sale_says_so(ctest_t *test) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    CHECK(test, vp_menu() && vp_put(&deleted, "Old punch"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(70), false, "{\"id\":\"70\",\"open\":\"product:70\","
                 "\"name\":\"Old punch\",\"notes\":[{\"words\":\"Deleted at the till\"}],\"waits\":[]}"), "");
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
                 "\"notes\":[{\"words\":\"To be taken off sale. The till still sells it\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(3, vp_key_of(17), 17) && !vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"notes\":[{\"words\":\"Not on sale now\"}],\"waits\":[]}"), "");
}

static void vp_page_test_a_return_that_waits_says_the_till_does_not_sell_it(ctest_t *test) {
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK(test, vp_page_list_holds("product:17"));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"notes\":[{\"words\":\"To be put on sale. The till does not sell it yet\"}],\"waits\":[]}"), "");
    CHECK(test, vp_applied(4, vp_key_of(17), 17));
    CHECK_EQ_STR(test, vp_page_parts(vp_key_of(17), false, "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"price\":650,"
                 "\"notes\":[],\"waits\":[]}"), "");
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
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin fizz\",\"asked\":[{\"words\":\"New name: Gin fizz\"},"
                 "{\"words\":\"New group: Hot drinks\"},{\"words\":\"New price: 12.34 €\"},{\"words\":\"Take it off sale\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
    CHECK(test, vp_menu() && vp_retire(3, 17, 1) && vp_applied(3, vp_key_of(17), 17) && vp_retire(4, 17, 0));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"asked\":[{\"words\":\"Put it on sale\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
}

static void vp_page_test_a_new_product_is_told_in_sentences(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(1));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"new-8\",\"open\":\"product:new-8\",\"name\":\"Тоник\",\"asked\":[{\"words\":\"New product\"},"
                 "{\"words\":\"Group: Soft drinks\"},{\"words\":\"Price: 3.20 €\"},{\"words\":\"Not on sale at first\"}],"
                 "\"notes\":[{\"words\":\"Not in the till yet\"}]}");
}

static void vp_page_test_a_refusal_has_a_line_for_a_reason_only_when_there_is_one(ctest_t *test) {
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_failed(2, 1, "Too cheap"));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"asked\":[{\"words\":\"New price: 0.05 €\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"},{\"words\":\"Too cheap\"}]}");
    CHECK(test, vp_menu() && vp_update(2, 17, POS_FIELD_PRICE, 5) && vp_failed(2, 1, ""));
    CHECK_EQ_STR(test, vp_page_waiting(), "{\"id\":\"17\",\"open\":\"product:17\",\"name\":\"Gin tonic\",\"asked\":[{\"words\":\"New price: 0.05 €\"}],"
                 "\"notes\":[{\"words\":\"Refused by the till\"}]}");
}

static bool vp_page_waits_for_group(const char *state) {
    const char *said = vp_page_waiting();
    const char *notes = strstr(said, "\"notes\":");
    return strstr(said, "\"asked\":[{\"words\":\"New group: Summer\"}]") != NULL && notes != NULL && strcmp(notes, state) == 0;
}

static void vp_page_test_a_change_that_waits_for_its_group_says_so(ctest_t *test) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
    CHECK(test, vp_menu() && vp_local_category(1, 1, "Summer"));
    move.key = vp_key_of(17);
    CHECK(test, vp_change(&move));
    CHECK(test, vp_page_waits_for_group("\"notes\":[{\"words\":\"Waiting for its group\"}]}"));
    CHECK(test, vp_category_failed(1, "Denied"));
    CHECK(test, vp_page_waits_for_group("\"notes\":[{\"words\":\"Its group was refused by the till\"},{\"words\":\"Denied\"}]}"));
}

CTEST_SUITE("view_products_page",
            {"a_change_that_waits_for_its_group_says_so", vp_page_test_a_change_that_waits_for_its_group_says_so},
            {"a_change_is_told_in_sentences", vp_page_test_a_change_is_told_in_sentences},
            {"a_new_product_is_told_in_sentences", vp_page_test_a_new_product_is_told_in_sentences},
            {"a_refusal_has_a_line_for_a_reason_only_when_there_is_one", vp_page_test_a_refusal_has_a_line_for_a_reason_only_when_there_is_one},
            {"a_category_that_waits_stands_with_a_note", vp_page_test_a_category_that_waits_stands_with_a_note},
            {"a_stop_that_waits_says_the_till_still_sells_it", vp_page_test_a_stop_that_waits_says_the_till_still_sells_it},
            {"a_return_that_waits_says_the_till_does_not_sell_it", vp_page_test_a_return_that_waits_says_the_till_does_not_sell_it},
            {"a_price_that_waits_is_told_to_owners_only", vp_page_test_a_price_that_waits_is_told_to_owners_only},
            {"the_list_of_staff_stays_when_a_price_waits", vp_page_test_the_list_of_staff_stays_when_a_price_waits},
            {"what_the_till_lacks_has_no_price", vp_page_test_what_the_till_lacks_has_no_price},
            {"a_name_that_waits_stands_with_a_note", vp_page_test_a_name_that_waits_stands_with_a_note},
            {"what_is_off_sale_says_so", vp_page_test_what_is_off_sale_says_so},
            {"only_an_owner_reads_the_changes", vp_page_test_only_an_owner_reads_the_changes})
