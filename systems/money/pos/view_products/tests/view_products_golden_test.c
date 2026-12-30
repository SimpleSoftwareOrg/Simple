#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/pos/view_products/tests/view_products_bench.h"

static const char golden_gin[] = "17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS";
static const char golden_mojito[] = "18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS";
static const char golden_cappuccino[] = "23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS";
static const char golden_espresso[] = "22 | Espresso | 2.00 EUR | Hot drinks | on sale | on the POS";
static const char golden_ayran[] = "31 | Айрян | 2.50 EUR | Soft drinks | retired | on the POS";
static const char golden_lemonade[] = "30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS";
static const char golden_entry[] = "40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS";
static const char golden_tonic_req[] =
    "add with name \"Тоник\", category Soft drinks, price 3.20 EUR, tax group 2, unit 1, inventory number CLUB-8";
static char golden_expected[512];

static void view_products_golden_list_typical(ctest_t *test) {
    const char *const active[] = {"6 products.", golden_gin, golden_mojito, golden_cappuccino, golden_espresso,
                                  golden_lemonade, golden_entry};
    const char *const all_items[] = {"7 products.", golden_gin, golden_mojito, golden_cappuccino, golden_espresso,
                                     golden_ayran, golden_lemonade, golden_entry};
    const char *const soft_all[] = {"2 products.", golden_ayran, golden_lemonade};
    CHECK(test, vp_menu());
    CHECK(test, vp_lists("", 0, vp_joined(active, 7)));
    CHECK(test, vp_lists_all("", 0, vp_joined(all_items, 8)));
    CHECK(test, vp_lists_all("", VP_SOFT, vp_joined(soft_all, 3)));
    CHECK(test, vp_lists("", VP_SOFT, "1 product.\n30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("GIN", 0, "1 product.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
}

static void view_products_golden_list_offsets_and_unread(ctest_t *test) {
    const char *const tail_lines[] = {"6 products.", golden_lemonade, golden_entry};
    pos_answered_products answered = vp_answered(POS_TOOL_LIST_PRODUCTS, POS_OUTCOME_READ);
    CHECK(test, vp_reset());
    CHECK(test, vp_lists("", 0, "0 products. The POS menu has not been read yet."));
    CHECK(test, vp_menu());
    CHECK(test, vp_lists("missing", 0, "0 products."));
    answered.offset = 4;
    CHECK(test, vp_says(&answered, "", vp_joined(tail_lines, 3)));
    answered.offset = 6;
    CHECK(test, vp_says(&answered, "", "6 products."));
    answered.offset = 512;
    CHECK(test, vp_says(&answered, "", "6 products."));
}

static bool view_products_golden_seed_states_and_groups(void) {
    pos_put_item deleted = vp_put_of(70, 300, VP_SPECIALS);
    pos_put_item twice = vp_put_of(63, -120, VP_COCKTAILS);
    deleted.status = POS_STATUS_DELETED;
    twice.groups[1] = VP_SOFT;
    twice.n_groups = 2;
    if (!vp_menu() || !vp_group(77, "")) return false;
    if (!vp_put(&deleted, "Old punch") || !vp_item(80, 350, VP_SPECIALS, "Summer punch")) return false;
    if (!vp_pull_complete(75, 1)) return false;
    return vp_item(60, 0, 77, "Mystery") && vp_item(61, 100, 0, "") && vp_put(&twice, "Double");
}

static void view_products_golden_list_states_and_groups(ctest_t *test) {
    CHECK(test, view_products_golden_seed_states_and_groups());
    CHECK(test, vp_lists_all("", VP_SPECIALS,
                             "2 products.\n70 | Old punch | 3.00 EUR | Specials | deleted on the POS | -\n"
                             "80 | Summer punch | 3.50 EUR | Specials | gone from the POS | -"));
    CHECK(test, vp_lists("mystery", 0, "1 product.\n60 | Mystery | 0.00 EUR | group 77 | on sale | on the POS"));
    CHECK(test, vp_lists("double", 0, "1 product.\n63 | Double | -1.20 EUR | Cocktails, Soft drinks | on sale | on the POS"));
    CHECK(test, vp_lists("", 0,
                         "9 products.\n60 | Mystery | 0.00 EUR | group 77 | on sale | on the POS\n"
                         "63 | Double | -1.20 EUR | Cocktails, Soft drinks | on sale | on the POS\n"
                         "17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS\n"
                         "18 | Mojito | 7.00 EUR | Cocktails | on sale | on the POS\n"
                         "23 | Cappuccino | 2.80 EUR | Hot drinks | on sale | on the POS\n"
                         "22 | Espresso | 2.00 EUR | Hot drinks | on sale | on the POS\n"
                         "30 | Лимонада | 4.00 EUR | Soft drinks | on sale | on the POS\n"
                         "40 | Вход вечер | 10.00 EUR | Вход | on sale | on the POS\n"
                         "61 | (no name) | 1.00 EUR | no category | on sale | on the POS"));
}

static void view_products_golden_list_pending_and_failed(ctest_t *test) {
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_held(1, "No answer"));
    CHECK(test, vp_update(2, 22, POS_FIELD_PRICE, 220) && vp_failed(2, 1, "Item locked"));
    CHECK(test, vp_lists("Тоник", 0, "1 product.\nnew-8 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting"));
    CHECK(test, vp_lists("espresso", 0,
                         "1 product.\n22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item locked"));
}

static void view_products_golden_changes_list_empty_and_categories(ctest_t *test) {
    CHECK(test, vp_menu());
    CHECK(test, vp_changes_say(0, "0 changes: nothing is waiting for the POS."));
    CHECK(test, vp_local_category(1, 1, "Лятно меню"));
    CHECK(test, vp_changes_say(0,
                               "0 changes: no product change is waiting for the POS.\n"
                               "Category changes: 1 waiting, 0 failed; list_categories shows them."));
    CHECK(test, vp_category_failed(1, "Group refused"));
    CHECK(test, vp_changes_say(0,
                               "0 changes: no product change is waiting for the POS.\n"
                               "Category changes: 0 waiting, 1 failed; list_categories shows them."));
}

static void view_products_golden_changes_list_entries_and_offset(ctest_t *test) {
    pos_answered_products answered = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_update(2, 22, POS_FIELD_PRICE, 220) && vp_failed(2, 1, "Locked"));
    CHECK(test, vp_local_category(3, 1, "Лятно меню"));
    strcpy(golden_expected, "2 changes: 1 waiting, 1 failed.\nCategory changes: 1 waiting, 0 failed; list_categories shows them.\n");
    strcat(golden_expected, "new-8 | waiting | ");
    strcat(golden_expected, golden_tonic_req);
    strcat(golden_expected, "\n22 | failed: Locked | price 2.20 EUR");
    CHECK(test, vp_changes_say(0, golden_expected));
    answered.offset = 1;
    CHECK(test, vp_says(&answered, "",
                        "2 changes: 1 waiting, 1 failed.\nCategory changes: 1 waiting, 0 failed; list_categories shows them.\n"
                        "22 | failed: Locked | price 2.20 EUR"));
    answered.offset = 256;
    CHECK(test, vp_says(&answered, "",
                        "2 changes: 1 waiting, 1 failed.\nCategory changes: 1 waiting, 0 failed; list_categories shows them."));
}

static void view_products_golden_change_one_none_and_applied(ctest_t *test) {
    pos_put_item changed = vp_put_of(18, 720, VP_COCKTAILS);
    vp_change_spec rename = {.change = 1, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_NAME, .name = "Gin XL"};
    CHECK(test, vp_menu());
    CHECK(test, vp_changes_say(vp_key_of(17),
                               "17: no change waiting.\n17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS"));
    rename.key = vp_key_of(17);
    CHECK(test, vp_change(&rename) && vp_applied(1, rename.key, 17));
    CHECK(test, vp_changes_say(rename.key,
                               "17: no change waiting; the last change made here is on the POS.\n"
                               "17 | Gin XL | 6.50 EUR | Cocktails | on sale | on the POS"));
    CHECK(test, vp_put(&changed, "Mojito"));
    CHECK(test, vp_changes_say(vp_key_of(18),
                               "18: no change waiting; the POS changed it itself since.\n"
                               "18 | Mojito | 7.20 EUR | Cocktails | on sale | on the POS"));
}

static void view_products_golden_change_one_waiting_and_failed(ctest_t *test) {
    pos_answered_products missing = vp_answered(POS_TOOL_GET_PRODUCT_CHANGE, POS_OUTCOME_READ);
    CHECK(test, vp_menu() && vp_add_tonic(0) && vp_held(1, "iCash didn't answer"));
    CHECK(test, vp_update(2, 22, POS_FIELD_PRICE, 220) && vp_failed(2, 1, "Item locked"));
    strcpy(golden_expected, "new-8: change waiting: iCash didn't answer; checking whether the item is there before sending it again.\n");
    strcat(golden_expected, "Requested: ");
    strcat(golden_expected, golden_tonic_req);
    strcat(golden_expected, ".\nnew-8 | Тоник | 3.20 EUR | Soft drinks | on sale | change waiting");
    CHECK(test, vp_changes_say(8, golden_expected));
    CHECK(test, vp_changes_say(vp_key_of(22),
                               "22: last change failed: Item locked\nRequested: price 2.20 EUR.\n"
                               "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item locked"));
    missing.key = 999;
    CHECK(test, vp_says_error(&missing, "", "the catalog is not available"));
}

static void view_products_golden_change_one_category_wait(ctest_t *test) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                           .group = POS_GROUP_LOCAL + 1u};
    CHECK(test, vp_menu() && vp_local_category(1, 1, "Лятно меню"));
    move.key = vp_key_of(17);
    CHECK(test, vp_change(&move));
    CHECK(test, vp_changes_say(move.key,
                               "17: change waiting until category new-1 is on the POS.\nRequested: category Лятно меню.\n"
                               "17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting"));
    CHECK(test, vp_category_failed(1, "Group refused"));
    CHECK(test, vp_changes_say(move.key,
                               "17: change waiting; category new-1 was not added to the POS: Group refused\n"
                               "Requested: category Лятно меню.\n"
                               "17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting"));
}

static void view_products_golden_changes_list_kinds_and_reasons(ctest_t *test) {
    vp_change_spec mixed = {.change = 4, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_PRICE | POS_FIELD_SALES,
                            .price_cents = 500, .forbid = 1};
    vp_change_spec empty_mask = {.change = 5, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = 0};
    CHECK(test, vp_menu() && vp_retire(1, 17, 1) && vp_retire(2, 31, 0) && vp_update(3, 22, POS_FIELD_PRICE, 0));
    CHECK(test, vp_failed(3, 1, "") && vp_held(1, "Timeout"));
    mixed.key = vp_key_of(18);
    empty_mask.key = vp_key_of(23);
    CHECK(test, vp_change(&mixed) && vp_change(&empty_mask));
    CHECK(test, vp_changes_say(0,
                               "5 changes: 4 waiting, 1 failed.\n"
                               "17 | waiting: Timeout; checking whether the item is there before sending it again | off sale\n"
                               "31 | waiting | back on sale\n"
                               "22 | failed: no reason given | price 0.00 EUR\n"
                               "18 | waiting | price 5.00 EUR, off sale\n"
                               "23 | waiting | "));
}

static bool golden_seed_reasons(vp_change_spec *move, vp_change_spec *unknown) {
    if (!vp_menu() || !vp_local_category(1, 1, "Лятно меню") || !vp_category_failed(1, "")) return false;
    move->key = vp_key_of(17);
    unknown->key = vp_key_of(18);
    return vp_change(move) && vp_change(unknown) && vp_update(4, 22, POS_FIELD_PRICE, -5) && vp_failed(4, 1, "");
}

static void view_products_golden_change_one_reasons_and_group(ctest_t *test) {
    vp_change_spec move = {.change = 2, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                           .group = POS_GROUP_LOCAL + 1u};
    vp_change_spec unknown = {.change = 3, .rev = 1, .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP, .group = 77};
    CHECK(test, golden_seed_reasons(&move, &unknown));
    CHECK(test, vp_changes_say(move.key,
                               "17: change waiting; category new-1 was not added to the POS: no reason given\n"
                               "Requested: category Лятно меню.\n"
                               "17 | Gin tonic | 6.50 EUR | Лятно меню | on sale | change waiting"));
    CHECK(test, vp_changes_say(unknown.key,
                               "18: change waiting.\nRequested: category group 77.\n"
                               "18 | Mojito | 7.00 EUR | group 77 | on sale | change waiting"));
    CHECK(test, vp_changes_say(vp_key_of(22),
                               "22: last change failed: no reason given\nRequested: price -0.05 EUR.\n"
                               "22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: no reason given"));
}

CTEST_SUITE("view_products_golden",
            {"list_typical", view_products_golden_list_typical},
            {"list_offsets_and_unread", view_products_golden_list_offsets_and_unread},
            {"list_states_and_groups", view_products_golden_list_states_and_groups},
            {"list_pending_and_failed", view_products_golden_list_pending_and_failed},
            {"changes_list_empty_and_categories", view_products_golden_changes_list_empty_and_categories},
            {"changes_list_entries_and_offset", view_products_golden_changes_list_entries_and_offset},
            {"change_one_none_and_applied", view_products_golden_change_one_none_and_applied},
            {"change_one_waiting_and_failed", view_products_golden_change_one_waiting_and_failed},
            {"change_one_category_wait", view_products_golden_change_one_category_wait},
            {"changes_list_kinds_and_reasons", view_products_golden_changes_list_kinds_and_reasons},
            {"change_one_reasons_and_group", view_products_golden_change_one_reasons_and_group})
