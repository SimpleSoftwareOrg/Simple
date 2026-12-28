#include <stdio.h>

#include "apps/club/face/tests/face_bar_stage.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { JOIN_KEY = 7, JOIN_NUMBER = 300, JOIN_OTHER_KEY = 300, JOIN_OTHER_NUMBER = 7, JOIN_NEW_KEY = 3, JOIN_LATE_NUMBER = 900, JOIN_LINES_BYTES = 65536 };

static face_day_kit *join_kit(const char *thing) {
    face_day_kit *kit = face_day_kit_begin("product");
    kit->thing = thing;
    return face_bar_stage_begin(kit->stage, INVENTED_EMPTY) ? kit : NULL;
}

static bool join_shows(face_day_kit *kit, const char *thing, const char *name, const char *recipe) {
    kit->thing = thing;
    return face_day_kit_run(kit) && face_day_kit_sound(kit) && face_day_kit_says(name) && face_day_kit_says(recipe) &&
           face_day_kit_count("\"amount\":") <= 1;
}

static void t_price_and_recipe_are_of_the_same_drink_when_number_and_key_cross(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, face_bar_stage_item(JOIN_OTHER_KEY, JOIN_OTHER_NUMBER, "Birch") && face_bar_stage_recipe(JOIN_OTHER_NUMBER, 22));
    CHECK(test, join_shows(kit, "300", "\"name\":\"Aster\"", "\"amount\":\"11\"") && !face_day_kit_says("Birch"));
    CHECK(test, join_shows(kit, "7", "\"name\":\"Birch\"", "\"amount\":\"22\"") && !face_day_kit_says("Aster"));
}

static void t_a_product_without_a_recipe_never_borrows_the_one_of_its_key(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster"));
    CHECK(test, face_bar_stage_item(JOIN_OTHER_KEY, JOIN_OTHER_NUMBER, "Birch") && face_bar_stage_recipe(JOIN_OTHER_NUMBER, 22));
    CHECK(test, join_shows(kit, "300", "\"name\":\"Aster\"", "No recipe is known for it."));
    CHECK(test, !face_day_kit_says("\"amount\":\"22\""));
}

static void t_a_product_without_a_number_shows_no_recipe(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar"));
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NEW_KEY, "Aster") && face_bar_stage_recipe(JOIN_NEW_KEY, 11));
    CHECK(test, join_shows(kit, "new-3", "\"name\":\"Cedar\"", "No recipe is known for it."));
    CHECK(test, !face_day_kit_says("\"amount\":\"11\"") && !face_day_kit_says("Aster"));
    CHECK(test, join_shows(kit, "3", "\"name\":\"Aster\"", "\"amount\":\"11\"") && !face_day_kit_says("Cedar"));
}

static void t_a_recipe_written_before_the_number_is_shown_once_it_is_known(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar") && face_bar_stage_recipe(JOIN_LATE_NUMBER, 33));
    CHECK(test, join_shows(kit, "new-3", "\"name\":\"Cedar\"", "No recipe is known for it."));
    CHECK(test, join_shows(kit, "900", "This product is not on the menu.", "No recipe is known for it."));
    CHECK(test, face_bar_stage_applied(JOIN_NEW_KEY, BAR_STAGE_NEW + JOIN_NEW_KEY, JOIN_LATE_NUMBER));
    CHECK(test, join_shows(kit, "900", "\"name\":\"Cedar\"", "\"amount\":\"33\""));
    CHECK(test, join_shows(kit, "new-3", "\"name\":\"Cedar\"", "\"amount\":\"33\""));
    CHECK(test, !face_day_kit_says("not on the menu") && !face_day_kit_says("Not in the till yet"));
}

static void t_the_address_from_before_the_number_shows_the_same_page(ctest_t *test) {
    static char kept[JOIN_LINES_BYTES];
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_new(JOIN_NEW_KEY, "Cedar") && face_bar_stage_recipe(JOIN_LATE_NUMBER, 33));
    CHECK(test, face_bar_stage_applied(JOIN_NEW_KEY, BAR_STAGE_NEW + JOIN_NEW_KEY, JOIN_LATE_NUMBER));
    CHECK(test, join_shows(kit, "900", "\"name\":\"Cedar\"", "\"amount\":\"33\""));
    (void)snprintf(kept, sizeof kept, "%s", face_day_kit_lines());
    CHECK(test, join_shows(kit, "new-3", "\"name\":\"Cedar\"", "\"amount\":\"33\""));
    CHECK_EQ_STR(test, face_day_kit_lines(), kept);
    CHECK(test, face_bar_stage_gone(JOIN_LATE_NUMBER) && join_shows(kit, "new-3", "Gone from the till", "\"amount\":\"33\""));
    CHECK(test, join_shows(kit, "new-900", "This product is not on the menu.", "No recipe is known for it."));
}

static void t_a_product_that_is_gone_says_so_and_keeps_its_own_recipe(ctest_t *test) {
    face_day_kit *kit = join_kit("");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, join_shows(kit, "300", "\"name\":\"Aster\"", "123.45"));
    CHECK(test, face_bar_stage_gone(JOIN_NUMBER));
    CHECK(test, join_shows(kit, "300", "\"name\":\"Aster\"", "\"amount\":\"11\""));
    CHECK(test, face_day_kit_says("Gone from the till") && !face_day_kit_says("Birch") && !face_day_kit_says("123.45"));
}

static void t_a_part_that_is_not_on_the_menu_opens_nothing(ctest_t *test) {
    face_day_kit *kit = join_kit("300");
    CHECK(test, face_bar_stage_item(JOIN_KEY, JOIN_NUMBER, "Aster") && face_bar_stage_recipe(JOIN_NUMBER, 11));
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"parts\":[],\"plain\":[{") && face_day_kit_says("\"amount\":\"11\""));
    CHECK_EQ_U64(test, face_day_kit_count("\"open\":"), 0);
}

CTEST_SUITE("face_bar_join",
            {"a_part_that_is_not_on_the_menu_opens_nothing", t_a_part_that_is_not_on_the_menu_opens_nothing},
            {"price_and_recipe_are_of_the_same_drink_when_number_and_key_cross", t_price_and_recipe_are_of_the_same_drink_when_number_and_key_cross},
            {"a_product_without_a_recipe_never_borrows_the_one_of_its_key", t_a_product_without_a_recipe_never_borrows_the_one_of_its_key},
            {"a_product_without_a_number_shows_no_recipe", t_a_product_without_a_number_shows_no_recipe},
            {"a_recipe_written_before_the_number_is_shown_once_it_is_known", t_a_recipe_written_before_the_number_is_shown_once_it_is_known},
            {"the_address_from_before_the_number_shows_the_same_page", t_the_address_from_before_the_number_shows_the_same_page},
            {"a_product_that_is_gone_says_so_and_keeps_its_own_recipe", t_a_product_that_is_gone_says_so_and_keeps_its_own_recipe})
