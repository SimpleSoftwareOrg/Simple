#include <string.h>

#include "apps/club/face/goods/face_goods.h"
#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"

enum { WRISTBAND = 15, ENTRY_GROUP = 77, GIN = 201, LEMON = 402, DRINK = 11, TICKET = 12, SHOT = 13, BOTTLE = 14, PACK_MILLI = 700000 };

static money_sales_shared_sales sales;
static supply_book supply;
static supply_nights_book nights;
static recipes_book recipes;
static recipes_sold_book sold;
static mix_sales_book menu;
static mix_attend_book entries;
static costs_book costs;
static money_venue_venue venue;
static face_goods_scratch scratch;
static int32_t first;

static face_goods_states states(void) {
    return (face_goods_states){.sales = &sales, .supply = &supply, .nights = &nights, .recipes = &recipes, .sold = &sold,
                               .menu = &menu, .entries = &entries, .costs = &costs, .venue = &venue};
}

static costs_month_goods month_at(int32_t tonight) {
    face_goods_states read = states();
    return face_goods_month(&read, first, tonight, &scratch);
}

static void reset(void) {
    memset(&sales, 0, sizeof sales);
    memset(&supply, 0, sizeof supply);
    memset(&nights, 0, sizeof nights);
    memset(&recipes, 0, sizeof recipes);
    memset(&sold, 0, sizeof sold);
    memset(&menu, 0, sizeof menu);
    memset(&entries, 0, sizeof entries);
    memset(&costs, 0, sizeof costs);
    memset(&venue, 0, sizeof venue);
    (void)eutime_month_from_text(core_str_from_cstr("2027-01"), &first);
    supply.supplier_count = 1;
    supply.suppliers[0].article_count = 1;
    supply.suppliers[0].articles[0] = (supply_article){.stock = GIN, .unit = SUPPLY_UNIT_ML, .pack_milli = PACK_MILLI, .price_count = 1};
    supply.suppliers[0].articles[0].prices[0] = (supply_price){.effective = first, .net_pack_cents = 1400, .vat_permille = 200};
    recipes.recipe_count = 1;
    recipes.recipes[0] = (trade_drain_recipe){.product = DRINK, .count = 1, .parts = {{.stock = GIN, .amount_milli = 50000}}};
    recipes.link_count = 1;
    recipes.links[0] = (recipes_link){.stock = BOTTLE, .unit = SUPPLY_UNIT_PIECE, .pack_milli = 24000};
}

static void sale(int32_t night, uint8_t source) {
    sales.nights[sales.n_nights] = (money_sales_shared_night){.night = night, .source = source};
    sales.n_nights++;
}

static void on_menu(uint32_t pos_id, uint32_t group) {
    menu.items[menu.item_count] = (mix_sales_item){.pos_id = pos_id, .groups = {group}};
    menu.item_count++;
}

static void entry_menu(void) {
    static const char word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
    menu.category_count = 1;
    menu.categories[0].group = ENTRY_GROUP;
    memcpy(menu.categories[0].name, word, sizeof word);
    on_menu(DRINK, 0);
    on_menu(TICKET, ENTRY_GROUP);
    on_menu(WRISTBAND, 0);
    on_menu(SHOT, 0);
}

static void till(int32_t night, uint32_t unknown_lines) {
    menu.nights[night % MIX_SALES_NIGHTS] = (mix_sales_night){.night = night, .receipts = 1, .unknown_lines = unknown_lines};
}

static supply_night *drained(int32_t night) {
    supply_night *kept = &nights.nights[nights.count];
    nights.count++;
    *kept = (supply_night){.night = night, .count = 1};
    kept->lines[0] = (recipes_drained_stock){.stock = GIN, .unit = SUPPLY_UNIT_ML, .amount_milli = 700000};
    return kept;
}

static void sell(int32_t night, uint32_t product) {
    recipes_sold_night *record = &sold.nights[recipes_sold_slot(night)];
    record->night = night;
    record->lines[record->count] = (trade_drain_sold){.product = product, .quantity_milli = 1000};
    record->count++;
    if (night > sold.latest) sold.latest = night;
}

static bool goods_equal(costs_month_goods got, costs_month_goods wanted) {
    return got.known == (wanted.net_cents != 0) && got.net_cents == wanted.net_cents && got.nights_without == wanted.nights_without &&
           got.items_without_price == wanted.items_without_price && got.products_without_recipe == wanted.products_without_recipe;
}

static uint32_t unheld_without(uint32_t first_product, uint32_t second_product) {
    reset();
    entry_menu();
    entries.count = 1;
    entries.pos_ids[0] = WRISTBAND;
    sale(first, MONEY_SOURCE_RECEIPTS);
    till(first, 0);
    sell(first, first_product);
    if (second_product != 0u) sell(first, second_product);
    return month_at(first + 9).nights_without;
}

static void t_held_nights_with_till_sales_cost_by_recipe(ctest_t *test) {
    reset();
    for (int32_t night = 0; night < 3; night++) {
        sale(first + night, MONEY_SOURCE_RECEIPTS);
        (void)drained(first + night);
        sell(first + night, DRINK);
    }
    CHECK(test, goods_equal(month_at(first + 40), (costs_month_goods){.net_cents = 3 * 1400}));
    CHECK(test, goods_equal(month_at(first + 1), (costs_month_goods){.net_cents = 2 * 1400}));
}

static void t_every_night_with_sales_that_is_not_held_whole_counts_once(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_TOTALS);
    (void)drained(first);
    sale(first + 1, MONEY_SOURCE_RECEIPTS);
    sale(first + 2, MONEY_SOURCE_RECEIPTS);
    drained(first + 2)->flags = RECIPES_DRAINED_PARTIAL;
    sale(first + 3, MONEY_SOURCE_TOTALS);
    sale(first + 4, MONEY_SOURCE_NONE);
    sale(first + 5, MONEY_SOURCE_RECEIPTS);
    (void)drained(first + 5);
    sell(first + 5, DRINK);
    CHECK(test, goods_equal(month_at(first + 9), (costs_month_goods){.net_cents = 3 * 1400, .nights_without = 4}));
}

static void t_a_night_older_than_what_supply_keeps_counts(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    for (int32_t night = 0; night < SUPPLY_NIGHTS; night++) (void)drained(first + 100 + night);
    CHECK(test, goods_equal(month_at(first + 9), (costs_month_goods){.nights_without = 1}));
}

static void t_items_and_products_without_are_counted_once(ctest_t *test) {
    reset();
    for (int32_t night = 0; night < 2; night++) {
        sale(first + night, MONEY_SOURCE_RECEIPTS);
        drained(first + night)->lines[1] = (recipes_drained_stock){.stock = LEMON, .amount_milli = 1000};
        nights.nights[night].count = 2;
        sell(first + night, DRINK);
        sell(first + night, TICKET);
        sell(first + night, BOTTLE);
    }
    sell(first + 1, SHOT);
    CHECK(test, goods_equal(month_at(first + 9), (costs_month_goods){.net_cents = 2 * 1400, .items_without_price = 1, .products_without_recipe = 2}));
    recipes.links[0].stock = 999;
    CHECK(test, month_at(first + 9).products_without_recipe == 3u);
}

static void t_an_item_no_supplier_article_restocks_counts_as_without_a_price(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    drained(first)->lines[0] = (recipes_drained_stock){.stock = LEMON, .amount_milli = 1000};
    sell(first, DRINK);
    CHECK(test, goods_equal(month_at(first + 9), (costs_month_goods){.items_without_price = 1}));
}

static void t_a_product_with_a_recipe_of_no_parts_is_not_without_one(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    (void)drained(first);
    sell(first, TICKET);
    CHECK(test, month_at(first + 9).products_without_recipe == 1u);
    recipes.recipe_count = 2;
    recipes.recipes[1] = (trade_drain_recipe){.product = TICKET};
    recipes.recipes[0].product = DRINK;
    CHECK(test, month_at(first + 9).products_without_recipe == 0u);
}

static void t_only_tickets_by_category_are_not_without(ctest_t *test) {
    CHECK(test, unheld_without(TICKET, 0) == 0u);
    CHECK(test, month_at(first + 9).products_without_recipe == 0u);
}

static void t_only_tickets_by_the_list_are_not_without(ctest_t *test) {
    CHECK(test, unheld_without(WRISTBAND, TICKET) == 0u);
    CHECK(test, month_at(first + 9).products_without_recipe == 0u);
}

static void t_tickets_and_a_bar_product_stay_without(ctest_t *test) {
    CHECK(test, unheld_without(TICKET, SHOT) == 1u);
    CHECK(test, month_at(first + 9).products_without_recipe == 1u);
    CHECK(test, unheld_without(TICKET, DRINK) == 1u);
}

static void t_a_product_not_on_the_menu_is_a_bar_product(ctest_t *test) {
    CHECK(test, unheld_without(TICKET, BOTTLE + 100u) == 1u);
    CHECK(test, month_at(first + 9).products_without_recipe == 1u);
}

static void t_without_the_menu_or_the_list_a_ticket_is_a_bar_product(ctest_t *test) {
    face_goods_states read;
    costs_month_goods got;
    CHECK(test, unheld_without(TICKET, 0) == 0u);
    for (int missing = 0; missing < 2; missing++) {
        read = states();
        if (missing == 0) read.menu = NULL;
        if (missing == 1) read.entries = NULL;
        got = face_goods_month(&read, first, first + 9, &scratch);
        CHECK(test, !got.known && got.nights_without == 1u && got.products_without_recipe == 1u);
    }
}

static void t_a_cut_an_empty_a_missing_or_an_unknown_till_record_stays_without(ctest_t *test) {
    CHECK(test, unheld_without(TICKET, 0) == 0u);
    sold.nights[recipes_sold_slot(first)].count = RECIPES_SOLD_PRODUCTS;
    for (uint32_t index = 0; index < RECIPES_SOLD_PRODUCTS; index++) {
        sold.nights[recipes_sold_slot(first)].lines[index].product = TICKET;
    }
    CHECK(test, month_at(first + 9).nights_without == 1u);
    sold.nights[recipes_sold_slot(first)].count = 0;
    CHECK(test, month_at(first + 9).nights_without == 1u);
    sold.nights[recipes_sold_slot(first)].night = 0;
    CHECK(test, month_at(first + 9).nights_without == 1u);
    CHECK(test, unheld_without(TICKET, 0) == 0u);
    till(first, 1);
    CHECK(test, month_at(first + 9).nights_without == 1u);
}

static void t_a_held_night_with_a_sale_the_till_could_not_name_is_not_whole(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    (void)drained(first);
    sell(first, DRINK);
    till(first, 0);
    CHECK(test, costs_month_goods_whole(&(costs_month_goods){0}) == false);
    CHECK(test, month_at(first + 9).nights_without == 0u);
    till(first, 1);
    CHECK(test, month_at(first + 9).nights_without == 1u);
}

static void t_a_held_night_without_the_menu_or_its_sales_is_not_whole(ctest_t *test) {
    face_goods_states read;
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    (void)drained(first);
    CHECK(test, month_at(first + 9).nights_without == 1u);
    sell(first, DRINK);
    CHECK(test, month_at(first + 9).nights_without == 0u);
    read = states();
    read.menu = NULL;
    CHECK(test, face_goods_month(&read, first, first + 9, &scratch).nights_without == 1u);
}

static void mark_only_till(int32_t night) {
    costs.days[costs.n_days] = ((uint32_t)(night - MONEY_COSTS_DAYS_FIRST) * 2u) & UINT16_MAX;
    costs.n_days++;
}

static void t_only_till_totals_or_no_products_are_not_without(ctest_t *test) {
    costs_month_goods got;
    reset();
    sale(first, MONEY_SOURCE_TOTALS);
    mark_only_till(first);
    got = month_at(first + 9);
    CHECK(test, got.known && got.nights_without == 0u && costs_month_goods_whole(&got));
    sales.nights[0].source = MONEY_SOURCE_RECEIPTS;
    got = month_at(first + 9);
    CHECK(test, got.known && got.nights_without == 0u && costs_month_goods_whole(&got));
    sell(first, DRINK);
    CHECK_EQ_U64(test, month_at(first + 9).nights_without, 1u);
}

static void t_only_till_mark_with_live_event_still_counts(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_TOTALS);
    mark_only_till(first);
    venue.calendar.n_events = 1;
    venue.calendar.events[0].used = 1;
    venue.calendar.events[0].core.brand = 1;
    venue.calendar.events[0].core.event_id[0] = 1;
    venue.calendar.events[0].core.start_utc = eutime_night_start_utc(first, MONEY_VENUE_UTC_OFFSET_S) + 36000;
    venue.calendar.events[0].core.end_utc = venue.calendar.events[0].core.start_utc + 14400;
    CHECK_EQ_U64(test, month_at(first + 9).nights_without, 1u);
}

static void t_tickets_on_a_night_entered_by_hand_stay_without(ctest_t *test) {
    CHECK(test, unheld_without(TICKET, 0) == 0u);
    sales.nights[0].source = MONEY_SOURCE_TOTALS;
    CHECK(test, month_at(first + 9).nights_without == 1u);
}

static void t_a_missing_state_or_a_month_not_begun_is_not_known(ctest_t *test) {
    face_goods_states read;
    costs_month_goods got;
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    CHECK(test, !month_at(first - 1).known);
    for (int missing = 0; missing < 5; missing++) {
        read = states();
        if (missing == 0) read.sales = NULL;
        if (missing == 1) read.supply = NULL;
        if (missing == 2) read.nights = NULL;
        if (missing == 3) read.recipes = NULL;
        if (missing == 4) read.sold = NULL;
        got = face_goods_month(&read, first, first + 9, &scratch);
        CHECK(test, !got.known && got.nights_without == 0u);
    }
}

static void t_more_products_than_fit_are_not_known(ctest_t *test) {
    reset();
    for (int32_t night = 0; night < 5; night++) {
        for (uint32_t product = 0; product < RECIPES_SOLD_PRODUCTS; product++) sell(first + night, 1000u + (uint32_t)night * 256u + product);
    }
    CHECK(test, !month_at(first + 9).known);
    CHECK(test, month_at(first + 3).units_sold == FACE_GOODS_PRODUCTS && month_at(first + 3).products_without_recipe == FACE_GOODS_PRODUCTS);
}

static bool covers(costs_month_goods got, uint32_t part, uint32_t whole) {
    return got.units_covered == part && got.units_sold == whole && costs_month_goods_whole(&got) == (part == whole && got.known);
}

static void sell_many(int32_t night, uint32_t product, int32_t quantity_milli) {
    recipes_sold_night *record = &sold.nights[recipes_sold_slot(night)];
    sell(night, product);
    record->lines[record->count - 1u].quantity_milli = quantity_milli;
}

static void t_every_unit_covered_is_the_whole_month(ctest_t *test) {
    reset();
    entry_menu();
    sale(first, MONEY_SOURCE_RECEIPTS);
    (void)drained(first);
    sell_many(first, DRINK, 14000);
    sell_many(first, TICKET, 90000);
    CHECK(test, covers(month_at(first + 9), 14, 14));
    CHECK(test, month_at(first + 9).net_cents == 1400 && month_at(first + 9).known);
}

static void t_a_product_without_a_recipe_is_sold_and_not_covered(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    (void)drained(first);
    sell_many(first, DRINK, 38000);
    sell_many(first, SHOT, 13500);
    CHECK(test, covers(month_at(first + 9), 38, 52));
    CHECK(test, month_at(first + 9).known);
}

static void t_a_part_without_a_price_or_a_line_leaves_the_product_out(ctest_t *test) {
    supply_night *kept;
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    kept = drained(first);
    recipes.recipe_count = 2;
    recipes.recipes[1] = (trade_drain_recipe){.product = SHOT, .count = 2, .parts = {{.stock = GIN, .amount_milli = 1}, {.stock = LEMON, .amount_milli = 1}}};
    sell_many(first, DRINK, 3000);
    sell_many(first, SHOT, 2000);
    CHECK(test, covers(month_at(first + 9), 3, 5));
    kept->count = 2;
    kept->lines[1] = (recipes_drained_stock){.stock = LEMON, .unit = SUPPLY_UNIT_PIECE, .amount_milli = 1000};
    CHECK(test, covers(month_at(first + 9), 3, 5) && month_at(first + 9).items_without_price == 1u);
}

static void t_a_price_that_comes_later_covers_only_the_later_night(ctest_t *test) {
    reset();
    supply.suppliers[0].articles[0].prices[0].effective = first + 1;
    for (int32_t night = 0; night < 2; night++) {
        sale(first + night, MONEY_SOURCE_RECEIPTS);
        (void)drained(first + night);
        sell(first + night, DRINK);
    }
    CHECK(test, covers(month_at(first + 9), 1, 2) && month_at(first + 9).net_cents == 1400);
}

static void t_nothing_covered_is_not_known_and_says_how_many(ctest_t *test) {
    reset();
    sale(first, MONEY_SOURCE_RECEIPTS);
    sell_many(first, SHOT, 7000);
    CHECK(test, covers(month_at(first + 9), 0, 7));
    CHECK(test, !month_at(first + 9).known && month_at(first + 9).net_cents == 0);
}

static void t_a_month_without_sales_used_nothing(ctest_t *test) {
    reset();
    CHECK(test, covers(month_at(first + 9), 0, 0));
    CHECK(test, month_at(first + 9).known && month_at(first + 9).net_cents == 0);
}

static void t_the_last_night_belongs_to_its_month_after_midnight(ctest_t *test) {
    int32_t last;
    reset();
    last = first + 30;
    sale(last, MONEY_SOURCE_RECEIPTS);
    sale(last + 1, MONEY_SOURCE_RECEIPTS);
    (void)drained(last);
    (void)drained(last + 1);
    sell(last, DRINK);
    sell_many(last + 1, DRINK, 5000);
    CHECK(test, covers(month_at(last), 1, 1) && month_at(last).net_cents == 1400);
    CHECK(test, covers(month_at(last + 1), 1, 1) && month_at(last + 1).net_cents == 1400);
    first = last + 1;
    CHECK(test, !month_at(last).known && covers(month_at(first), 5, 5));
}

CTEST_SUITE("face_goods",
            {"a_held_night_with_a_sale_the_till_could_not_name_is_not_whole",
             t_a_held_night_with_a_sale_the_till_could_not_name_is_not_whole},
            {"a_held_night_without_the_menu_or_its_sales_is_not_whole", t_a_held_night_without_the_menu_or_its_sales_is_not_whole},
            {"every_unit_covered_is_the_whole_month", t_every_unit_covered_is_the_whole_month},
            {"a_product_without_a_recipe_is_sold_and_not_covered", t_a_product_without_a_recipe_is_sold_and_not_covered},
            {"a_part_without_a_price_or_a_line_leaves_the_product_out", t_a_part_without_a_price_or_a_line_leaves_the_product_out},
            {"a_price_that_comes_later_covers_only_the_later_night", t_a_price_that_comes_later_covers_only_the_later_night},
            {"nothing_covered_is_not_known_and_says_how_many", t_nothing_covered_is_not_known_and_says_how_many},
            {"a_month_without_sales_used_nothing", t_a_month_without_sales_used_nothing},
            {"the_last_night_belongs_to_its_month_after_midnight", t_the_last_night_belongs_to_its_month_after_midnight},
            {"only_tickets_by_category_are_not_without", t_only_tickets_by_category_are_not_without},
            {"only_tickets_by_the_list_are_not_without", t_only_tickets_by_the_list_are_not_without},
            {"tickets_and_a_bar_product_stay_without", t_tickets_and_a_bar_product_stay_without},
            {"a_product_not_on_the_menu_is_a_bar_product", t_a_product_not_on_the_menu_is_a_bar_product},
            {"without_the_menu_or_the_list_a_ticket_is_a_bar_product", t_without_the_menu_or_the_list_a_ticket_is_a_bar_product},
            {"a_cut_an_empty_a_missing_or_an_unknown_till_record_stays_without",
             t_a_cut_an_empty_a_missing_or_an_unknown_till_record_stays_without},
            {"tickets_on_a_night_entered_by_hand_stay_without", t_tickets_on_a_night_entered_by_hand_stay_without},
            {"only_till_totals_or_no_products_are_not_without", t_only_till_totals_or_no_products_are_not_without},
            {"only_till_mark_with_live_event_still_counts", t_only_till_mark_with_live_event_still_counts},
            {"held_nights_with_till_sales_cost_by_recipe", t_held_nights_with_till_sales_cost_by_recipe},
            {"every_night_with_sales_that_is_not_held_whole_counts_once", t_every_night_with_sales_that_is_not_held_whole_counts_once},
            {"a_night_older_than_what_supply_keeps_counts", t_a_night_older_than_what_supply_keeps_counts},
            {"items_and_products_without_are_counted_once", t_items_and_products_without_are_counted_once},
            {"an_item_no_supplier_article_restocks_counts_as_without_a_price",
             t_an_item_no_supplier_article_restocks_counts_as_without_a_price},
            {"a_product_with_a_recipe_of_no_parts_is_not_without_one", t_a_product_with_a_recipe_of_no_parts_is_not_without_one},
            {"a_missing_state_or_a_month_not_begun_is_not_known", t_a_missing_state_or_a_month_not_begun_is_not_known},
            {"more_products_than_fit_are_not_known", t_more_products_than_fit_are_not_known})
