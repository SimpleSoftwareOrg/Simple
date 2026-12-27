#include <string.h>

#include "apps/club/face/tests/face_bar_stage.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { BAR_LINES_BYTES = 65536 };

static char bar_before[BAR_LINES_BYTES];

static face_day_kit *bar_kit(const char *block, const char *thing, invented_words words) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->thing = thing;
    return face_bar_stage_begin(kit->stage, words) ? kit : NULL;
}

static bool bar_run(face_day_kit *kit) {
    return kit != NULL && face_day_kit_run(kit) && face_day_kit_sound(kit) && !face_day_kit_says("could not be read");
}

static bool bar_run_wide(const char *block, const char *thing, uint32_t wide) {
    face_day_kit *kit = bar_kit(block, thing, INVENTED_SHORT);
    if (kit == NULL) return false;
    kit->ask.wide = wide;
    return bar_run(kit);
}

static void t_the_menu_shows_its_groups_and_leads_to_them(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        CHECK(test, bar_run_wide("categories", "", face_day_kit_widths[index]));
        CHECK(test, face_day_kit_says("\"name\":\"Long drinks\"") && face_day_kit_says("\"open\":\"/bar/group/10\""));
        CHECK(test, face_day_kit_says("\"name\":\"Mocktails\"") && face_day_kit_says("\"open\":\"/bar/group/new-1\""));
        CHECK(test, face_day_kit_says("Not in the till yet"));
        CHECK(test, !face_day_kit_says("refused by till"));
    }
}

static void t_a_group_shows_what_is_on_sale_with_the_prices_of_the_till(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        CHECK(test, bar_run_wide("products", "10", face_day_kit_widths[index]));
        CHECK(test, face_day_kit_says("\"name\":\"Long drinks\"") && !face_day_kit_says("\"name\":\"Beer\""));
        CHECK(test, face_day_kit_says("\"name\":\"Gin tonic\"") && face_day_kit_says("\"open\":\"/bar/101\"") && face_day_kit_says("6.50"));
        CHECK(test, !face_day_kit_says("Pilsner") && !face_day_kit_says("Stout"));
    }
}

static void t_a_new_product_leads_to_its_page_and_has_no_price_yet(ctest_t *test) {
    CHECK(test, bar_run_wide("products", "30", 390));
    CHECK(test, face_day_kit_says("\"open\":\"/bar/new-12\"") && !face_day_kit_says("3.80"));
}

static void t_a_product_shows_its_price_and_its_recipe(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        CHECK(test, bar_run_wide("product", "101", face_day_kit_widths[index]));
        CHECK(test, face_day_kit_says("\"name\":\"Gin tonic\"") && face_day_kit_says("6.50"));
        CHECK(test, face_day_kit_says("\"amount\":\"50 ml\"") && face_day_kit_says("\"name\":\"House gin\"") && face_day_kit_says("\"open\":\"/bar/501\""));
    }
}

static void t_a_recipe_of_eight_parts_one_of_none_and_a_drink_not_on_sale(ctest_t *test) {
    CHECK(test, bar_run_wide("product", "103", 390));
    CHECK_EQ_U64(test, face_day_kit_count("\"amount\":"), 8);
    CHECK(test, bar_run_wide("product", "110", 390) && face_day_kit_says("Uses no stock."));
    CHECK(test, bar_run_wide("product", "106", 390) && face_day_kit_says("Not on sale now"));
}

static void t_what_is_not_there_is_said(ctest_t *test) {
    static const char *const strangers[] = {"999", "0", "new-999", "x", "101.5", "4294967296"};
    for (uint32_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        CHECK(test, bar_run(bar_kit("product", strangers[index], INVENTED_SHORT)));
        CHECK(test, face_day_kit_says("This product is not on the menu.") && face_day_kit_says("No recipe is known for it."));
        CHECK(test, bar_run(bar_kit("products", strangers[index], INVENTED_SHORT)));
        CHECK(test, face_day_kit_says("This group is not on the menu.") && face_day_kit_says("Nothing of this group is on sale now."));
        CHECK(test, !face_day_kit_says("Gin tonic"));
    }
}

static void t_an_empty_menu_is_calm(ctest_t *test) {
    CHECK(test, bar_run(bar_kit("categories", "", INVENTED_EMPTY)) && face_day_kit_says("The menu has no groups yet."));
    CHECK(test, bar_run(bar_kit("products", "10", INVENTED_EMPTY)) && face_day_kit_says("This group is not on the menu."));
    CHECK(test, bar_run(bar_kit("product", "101", INVENTED_EMPTY)) && face_day_kit_says("This product is not on the menu."));
}

static void t_a_full_group_goes_on(ctest_t *test) {
    face_day_kit *kit = bar_kit("products", "10", INVENTED_FULL);
    CHECK(test, bar_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"open\":\"/bar/10"), 40);
    CHECK(test, !face_day_kit_says("\"open\":\"/bar/1041\""));
    kit->ask.address = core_str_from_cstr("/?after=b1.1040");
    CHECK(test, bar_run(kit));
    CHECK(test, face_day_kit_says("\"open\":\"/bar/1041\"") && !face_day_kit_says("\"open\":\"/bar/1040\""));
}

static void t_long_and_hostile_names_stay_words(ctest_t *test) {
    static const char *const blocks[] = {"categories", "products", "product"};
    static const char *const things[] = {"", "10", "103"};
    for (uint32_t index = 0; index < 6; index++) {
        face_day_kit *kit = bar_kit(blocks[index % 3], things[index % 3], index < 3 ? INVENTED_LONG : INVENTED_HOSTILE);
        CHECK(test, bar_run(kit));
        CHECK(test, face_day_kit_count("\"name\":") > 0);
    }
}

static bool bar_same_as_before(void) {
    return strcmp(bar_before, face_day_kit_lines()) == 0;
}

static void bar_keep(void) {
    (void)strncpy(bar_before, face_day_kit_lines(), sizeof bar_before - 1);
}

static void t_staff_cannot_tell_that_a_price_waits_or_was_refused(ctest_t *test) {
    static const char *const blocks[] = {"categories", "products", "product"};
    static const char *const things[] = {"", "10", "101"};
    for (uint32_t index = 0; index < 3; index++) {
        face_day_kit *kit = bar_kit(blocks[index], things[index], INVENTED_SHORT);
        CHECK(test, bar_run(kit));
        bar_keep();
        CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
        CHECK(test, bar_run(kit) && bar_same_as_before());
        CHECK(test, face_bar_stage_refused("Locked by the till"));
        CHECK(test, bar_run(kit) && bar_same_as_before());
        CHECK(test, !face_day_kit_says("do not have access"));
    }
}

static void t_only_an_owner_sees_what_waits_for_the_till(ctest_t *test) {
    face_day_kit *kit = bar_kit("till_changes", "", INVENTED_SHORT);
    CHECK(test, kit != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    kit->person.flags = MAY_IS_ACTIVE | MAY_IS_OWNER;
    CHECK(test, bar_run(kit) && face_day_kit_says("New price 123.45") && face_day_kit_says("\"open\":\"/bar/101\""));
    CHECK(test, face_day_kit_says("Price blocked by till") && !face_day_kit_says("Place in the till"));
    CHECK_EQ_U64(test, face_day_kit_count("\"Gin tonic\""), 1);
}

static void t_staff_see_nothing_of_what_waits_for_the_till(ctest_t *test) {
    face_day_kit *kit = bar_kit("till_changes", "", INVENTED_SHORT);
    CHECK(test, kit != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("123.45") && !face_day_kit_says("Gin tonic") && !face_day_kit_says("Price blocked by till"));
}

static void t_a_stop_that_waits_is_said_on_its_own_page(ctest_t *test) {
    CHECK(test, bar_kit("products", "10", INVENTED_SHORT) != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES, 1));
    face_day_kit *kit = face_day_kit_begin("product");
    kit->thing = "101";
    CHECK(test, face_bar_stage_begin(kit->stage, INVENTED_SHORT) && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES, 1));
    CHECK(test, bar_run(kit) && face_day_kit_says("To be taken off sale. The till still sells it") && face_day_kit_says("6.50"));
}

static void t_a_product_that_leaves_the_till_leaves_its_group(ctest_t *test) {
    face_day_kit *kit = bar_kit("products", "10", INVENTED_SHORT);
    CHECK(test, bar_run(kit) && face_day_kit_says("/bar/101"));
    CHECK(test, face_bar_stage_gone(INVENTED_PROD_GIN_TONIC));
    CHECK(test, bar_run(kit) && !face_day_kit_says("/bar/101"));
}

CTEST_SUITE("face_bar_blocks", {"the_menu_shows_its_groups_and_leads_to_them", t_the_menu_shows_its_groups_and_leads_to_them},
            {"a_group_shows_what_is_on_sale_with_the_prices_of_the_till", t_a_group_shows_what_is_on_sale_with_the_prices_of_the_till},
            {"a_new_product_leads_to_its_page_and_has_no_price_yet", t_a_new_product_leads_to_its_page_and_has_no_price_yet},
            {"a_recipe_of_eight_parts_one_of_none_and_a_drink_not_on_sale", t_a_recipe_of_eight_parts_one_of_none_and_a_drink_not_on_sale},
            {"a_product_shows_its_price_and_its_recipe", t_a_product_shows_its_price_and_its_recipe},
            {"what_is_not_there_is_said", t_what_is_not_there_is_said},
            {"an_empty_menu_is_calm", t_an_empty_menu_is_calm},
            {"a_full_group_goes_on", t_a_full_group_goes_on},
            {"long_and_hostile_names_stay_words", t_long_and_hostile_names_stay_words},
            {"staff_cannot_tell_that_a_price_waits_or_was_refused", t_staff_cannot_tell_that_a_price_waits_or_was_refused},
            {"only_an_owner_sees_what_waits_for_the_till", t_only_an_owner_sees_what_waits_for_the_till},
            {"staff_see_nothing_of_what_waits_for_the_till", t_staff_see_nothing_of_what_waits_for_the_till},
            {"a_stop_that_waits_is_said_on_its_own_page", t_a_stop_that_waits_is_said_on_its_own_page},
            {"a_product_that_leaves_the_till_leaves_its_group", t_a_product_that_leaves_the_till_leaves_its_group})
