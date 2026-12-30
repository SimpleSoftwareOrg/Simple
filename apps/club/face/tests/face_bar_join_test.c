#include <stdio.h>

#include "apps/club/face/face_collect_bar.h"
#include "apps/club/face/tests/face_bar_stage.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { JOIN_KEY = 7, JOIN_NUMBER = 300, JOIN_OTHER_KEY = 300, JOIN_OTHER_NUMBER = 7, JOIN_NEW_KEY = 3, JOIN_LATE_NUMBER = 900, JOIN_LINES_BYTES = 65536 };

static face_day_kit *join_kit(const char *thing) {
    face_day_kit *kit = face_day_kit_begin("product");
    kit->thing = thing;
    return face_bar_stage_begin(kit->stage, INVENTED_EMPTY) ? kit : NULL;
}

static bool join_title_is(const face_day_kit *kit, const char *thing, const char *wanted) {
    const face_day_from from = {.context = kit->stage, .state = face_day_stage_state};
    const face_day_ask ask = {.after = core_str_from_cstr(thing)};
    return core_str_eq(face_bar_title(&from, &ask, false), core_str_from_cstr(wanted));
}

static bool join_shows(face_day_kit *kit, const char *thing, const char *title, const char *recipe) {
    kit->thing = thing;
    return join_title_is(kit, thing, title) && face_day_kit_run(kit) && face_day_kit_sound(kit) && face_day_kit_says(recipe) &&
           face_day_kit_count("\"amount_milli\":") <= 1;
}

static void t_price_and_recipe_are_of_the_same_drink_when_number_and_key_cross(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, face_bar_stage_item(JOIN_OTHER_KEY, JOIN_OTHER_NUMBER, "Birch") && face_bar_stage_recipe(JOIN_OTHER_NUMBER, 22));
    CHECK(test, join_shows(kit, "300", "Aster", "\"amount_milli\":11000") && !face_day_kit_says("Birch"));
    CHECK(test, join_shows(kit, "7", "Birch", "\"amount_milli\":22000") && !face_day_kit_says("Aster"));
}

static void t_a_product_without_a_recipe_never_borrows_the_one_of_its_key(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster"));
    CHECK(test, face_bar_stage_item(JOIN_OTHER_KEY, JOIN_OTHER_NUMBER, "Birch") && face_bar_stage_recipe(JOIN_OTHER_NUMBER, 22));
    CHECK(test, join_shows(kit, "300", "Aster", "No recipe is known for it."));
    CHECK(test, !face_day_kit_says("\"amount_milli\":22000"));
}

static void t_a_product_without_a_number_shows_no_recipe(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar"));
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NEW_KEY, "Aster") && face_bar_stage_recipe(JOIN_NEW_KEY, 11));
    CHECK(test, join_shows(kit, "new-3", "Cedar", "No recipe is known for it."));
    CHECK(test, !face_day_kit_says("\"amount_milli\":11000") && !face_day_kit_says("Aster"));
    CHECK(test, join_shows(kit, "3", "Aster", "\"amount_milli\":11000") && !face_day_kit_says("Cedar"));
}

static bool join_missing(face_day_kit *kit, const char *thing) {
    return join_shows(kit, thing, "", "No recipe is known for it.") && face_day_kit_says("This product is not on the menu.");
}

static void t_a_recipe_written_before_the_number_is_shown_once_it_is_known(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar") && face_bar_stage_recipe(JOIN_LATE_NUMBER, 33));
    CHECK(test, join_shows(kit, "new-3", "Cedar", "No recipe is known for it."));
    CHECK(test, join_missing(kit, "900"));
    CHECK(test, face_bar_stage_applied(JOIN_NEW_KEY, BAR_STAGE_NEW + JOIN_NEW_KEY, JOIN_LATE_NUMBER));
    CHECK(test, join_shows(kit, "900", "Cedar", "\"amount_milli\":33000"));
    CHECK(test, join_shows(kit, "new-3", "Cedar", "\"amount_milli\":33000"));
    CHECK(test, !face_day_kit_says("This product is not on the menu.") && face_day_kit_says("\"waits\":\"none\""));
}

static void t_the_address_from_before_the_number_shows_the_same_page(ctest_t *test) {
    static char kept[JOIN_LINES_BYTES];
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar") && face_bar_stage_recipe(JOIN_LATE_NUMBER, 33));
    CHECK(test, face_bar_stage_applied(JOIN_NEW_KEY, BAR_STAGE_NEW + JOIN_NEW_KEY, JOIN_LATE_NUMBER));
    CHECK(test, join_shows(kit, "900", "Cedar", "\"amount_milli\":33000"));
    (void)snprintf(kept, sizeof kept, "%s", face_day_kit_lines());
    CHECK(test, join_shows(kit, "new-3", "Cedar", "\"amount_milli\":33000"));
    CHECK_EQ_STR(test, face_day_kit_lines(), kept);
    CHECK(test, face_bar_stage_gone(JOIN_LATE_NUMBER) && join_shows(kit, "new-3", "Cedar", "\"amount_milli\":33000"));
    CHECK(test, face_day_kit_says("\"sale\":\"gone\""));
    CHECK(test, join_missing(kit, "new-900"));
}

static void t_a_product_that_is_gone_says_so_and_keeps_its_own_recipe(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, join_shows(kit, "300", "Aster", "\"price_cents\":12345"));
    CHECK(test, face_bar_stage_gone(JOIN_NUMBER));
    CHECK(test, join_shows(kit, "300", "Aster", "\"amount_milli\":11000"));
    CHECK(test, face_day_kit_says("\"sale\":\"gone\"") && !face_day_kit_says("Birch") && !face_day_kit_says("12345"));
}

static void t_a_part_that_is_not_on_the_menu_opens_nothing(ctest_t *test) {
    face_day_kit *kit = join_kit("300");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"parts\":[],\"plain\":[{") && face_day_kit_says("\"amount_milli\":11000"));
    CHECK_EQ_U64(test, face_day_kit_count("\"to_product\":\""), 0);
}

CTEST_SUITE("face_bar_join",
            {"a_part_that_is_not_on_the_menu_opens_nothing", t_a_part_that_is_not_on_the_menu_opens_nothing},
            {"price_and_recipe_are_of_the_same_drink_when_number_and_key_cross", t_price_and_recipe_are_of_the_same_drink_when_number_and_key_cross},
            {"a_product_without_a_recipe_never_borrows_the_one_of_its_key", t_a_product_without_a_recipe_never_borrows_the_one_of_its_key},
            {"a_product_without_a_number_shows_no_recipe", t_a_product_without_a_number_shows_no_recipe},
            {"a_recipe_written_before_the_number_is_shown_once_it_is_known", t_a_recipe_written_before_the_number_is_shown_once_it_is_known},
            {"the_address_from_before_the_number_shows_the_same_page", t_the_address_from_before_the_number_shows_the_same_page},
            {"a_product_that_is_gone_says_so_and_keeps_its_own_recipe", t_a_product_that_is_gone_says_so_and_keeps_its_own_recipe})
