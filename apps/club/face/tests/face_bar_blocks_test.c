#include <stdio.h>
#include <string.h>

#include "apps/club/face/face_collect_bar.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_bar_stage.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { BAR_LINES_BYTES = 65536, BAR_ANSWER_BYTES = 65488, BAR_ARENA_BYTES = 4096 };

static char bar_before[BAR_LINES_BYTES];
static face_day_scratch bar_scratch;
static _Alignas(16) unsigned char bar_place[BAR_ANSWER_BYTES];
static _Alignas(16) unsigned char bar_arena[BAR_ARENA_BYTES];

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

static core_str_t bar_title_of(const face_day_stage *stage, const char *thing, bool is_group) {
    const face_day_from from = {.context = (void *)(uintptr_t)stage, .state = face_day_stage_state};
    const face_day_ask ask = {.after = core_str_from_cstr(thing)};
    return face_bar_title(&from, &ask, is_group);
}

static void t_the_menu_shows_its_groups_and_leads_to_them(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        CHECK(test, bar_run_wide("categories", "", face_day_kit_widths[index]));
        CHECK(test, face_day_kit_says("\"name\":\"Long drinks\"") && face_day_kit_says("\"to_group\":\"/bar/group/10\""));
        CHECK(test, face_day_kit_says("\"name\":\"Mocktails\"") && face_day_kit_says("\"to_group\":\"/bar/group/new-1\""));
        CHECK(test, face_day_kit_says("\"waits\":\"new\""));
        CHECK(test, !face_day_kit_says("refused by till"));
    }
}

static void bar_check_group_row(ctest_t *test, uint32_t wide) {
    static const char *const present[] = {"\"component\":\"Card\"", "\"name\":\"Gin tonic\"", "\"to_product\":\"/bar/101\"", "\"price_cents\":650"};
    static const char *const absent[] = {"\"name\":\"Long drinks\"", "\"name\":\"Beer\"", "The menu", "Pilsner", "Stout"};
    CHECK(test, bar_run_wide("products", "10", wide));
    for (size_t index = 0; index < sizeof present / sizeof present[0]; index++) CHECK(test, face_day_kit_says(present[index]));
    for (size_t index = 0; index < sizeof absent / sizeof absent[0]; index++) CHECK(test, !face_day_kit_says(absent[index]));
}

static void t_a_group_shows_what_is_on_sale_with_the_prices_of_the_till(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) bar_check_group_row(test, face_day_kit_widths[index]);
}

static void t_a_new_product_leads_to_its_page_and_has_no_price_yet(ctest_t *test) {
    CHECK(test, bar_run_wide("products", "30", 390));
    CHECK(test, face_day_kit_says("\"to_product\":\"/bar/new-12\"") && !face_day_kit_says("\"price_cents\":380"));
}

static void bar_check_product_row(ctest_t *test, uint32_t wide) {
    CHECK(test, bar_run_wide("product", "101", wide));
    CHECK(test, !face_day_kit_says("\"name\":\"Gin tonic\"") && face_day_kit_says("\"price_cents\":650"));
    CHECK(test, face_day_kit_says("\"juiSize\":\"title\"") && face_day_kit_says("\"### Recipe\""));
    CHECK(test, face_day_kit_says("\"amount_milli\":50000,\"unit\":\"ml\"") && face_day_kit_says("\"name\":\"House gin\""));
    CHECK(test, face_day_kit_says("\"to_product\":\"/bar/501\""));
    CHECK(test, face_day_kit_says("\"${juiKnown(value: name, otherwise: '(no name)')}, ${"));
}

static void t_a_product_shows_its_price_and_its_recipe(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) bar_check_product_row(test, face_day_kit_widths[index]);
}

static void t_a_recipe_of_eight_parts_one_of_none_and_a_drink_not_on_sale(ctest_t *test) {
    CHECK(test, bar_run_wide("product", "103", 390));
    CHECK_EQ_U64(test, face_day_kit_count("\"amount_milli\":"), 8);
    CHECK(test, bar_run_wide("product", "110", 390) && face_day_kit_says("\"recipe\":\"empty\""));
    CHECK(test, bar_run_wide("product", "106", 390) && face_day_kit_says("\"sale\":\"off\""));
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
    CHECK_EQ_U64(test, face_day_kit_count("\"to_product\":\"/bar/10"), 40);
    CHECK(test, !face_day_kit_says("\"to_product\":\"/bar/1041\""));
    kit->ask.address = core_str_from_cstr("/?after=b1.1040");
    CHECK(test, bar_run(kit));
    CHECK(test, face_day_kit_says("\"to_product\":\"/bar/1041\"") && !face_day_kit_says("\"to_product\":\"/bar/1040\""));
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

static void bar_check_staff_blind(ctest_t *test, const char *block, const char *thing) {
    face_day_kit *kit = bar_kit(block, thing, INVENTED_SHORT);
    CHECK(test, bar_run(kit));
    bar_keep();
    CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    CHECK(test, bar_run(kit) && bar_same_as_before());
    CHECK(test, face_bar_stage_refused("Locked by the till"));
    CHECK(test, bar_run(kit) && bar_same_as_before());
    CHECK(test, !face_day_kit_says("do not have access"));
}

static void t_staff_cannot_tell_that_a_price_waits_or_was_refused(ctest_t *test) {
    static const char *const blocks[] = {"categories", "products", "product"};
    static const char *const things[] = {"", "10", "101"};
    for (uint32_t index = 0; index < 3; index++) bar_check_staff_blind(test, blocks[index], things[index]);
}

static void t_only_an_owner_sees_what_waits_for_the_till(ctest_t *test) {
    face_day_kit *kit = bar_kit("till_changes", "", INVENTED_SHORT);
    CHECK(test, kit != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    kit->person.flags = MAY_IS_ACTIVE | MAY_IS_OWNER;
    CHECK(test, bar_run(kit) && face_day_kit_says("\"new_price_cents\":12345") && face_day_kit_says("\"to_product\":\"/bar/101\""));
    CHECK(test, face_day_kit_says("Price blocked by till") && !face_day_kit_says("Place in the till"));
    CHECK_EQ_U64(test, face_day_kit_count("\"name\":\"Gin tonic\""), 1);
}

static bool bar_changes_look_as_before(invented_words words) {
    return face_day_kit_run(bar_kit("till_changes", "", words)) && bar_same_as_before();
}

static void t_staff_see_nothing_of_what_waits_for_the_till(ctest_t *test) {
    face_day_kit *kit = bar_kit("till_changes", "", INVENTED_SHORT);
    CHECK(test, kit != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    CHECK(test, face_day_kit_run(kit));
    bar_keep();
    CHECK(test, bar_changes_look_as_before(INVENTED_EMPTY));
    CHECK(test, bar_changes_look_as_before(INVENTED_SHORT));
    CHECK(test, !face_day_kit_says("12345") && !face_day_kit_says("Gin tonic") && !face_day_kit_says("Price blocked by till"));
}

static void t_a_stop_that_waits_is_said_on_its_own_page(ctest_t *test) {
    CHECK(test, bar_kit("products", "10", INVENTED_SHORT) != NULL && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES, 1));
    face_day_kit *kit = face_day_kit_begin("product");
    kit->thing = "101";
    CHECK(test, face_bar_stage_begin(kit->stage, INVENTED_SHORT) && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES, 1));
    CHECK(test, bar_run(kit) && face_day_kit_says("\"sale\":\"leaving\"") && face_day_kit_says("\"price_cents\":650"));
}

static void t_a_product_that_leaves_the_till_leaves_its_group(ctest_t *test) {
    face_day_kit *kit = bar_kit("products", "10", INVENTED_SHORT);
    CHECK(test, bar_run(kit) && face_day_kit_says("/bar/101"));
    CHECK(test, face_bar_stage_gone(INVENTED_PROD_GIN_TONIC));
    CHECK(test, bar_run(kit) && !face_day_kit_says("/bar/101"));
}

static bool bar_row_collect(const face_day_stage *stage, const char *thing, bool is_group, face_day_answer *answer) {
    char args[64];
    core_arena_t arena;
    face_day_from from = {.context = (void *)(uintptr_t)stage, .state = face_day_stage_state, .scratch = &bar_scratch};
    face_day_ask ask = {.look = is_group ? &club_look_pos_list_categories : &club_look_pos_product, .rows = 1};
    int written = snprintf(args, sizeof args, is_group ? "{\"group\":\"%s\"}" : "{\"product\":\"%s\"}", thing);
    if (written <= 0 || (size_t)written >= sizeof args || !core_arena_init(&arena, bar_arena, sizeof bar_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(args), NULL, (json_output_t){&ask.arguments, NULL}) != JSON_OK) return false;
    *answer = (face_day_answer){.place = bar_place, .capacity = sizeof bar_place};
    return face_collect_day(&from, &ask, answer) && answer->bytes > 0;
}

static bool bar_row_name(const face_day_stage *stage, const char *thing, bool is_group, core_str_t *out) {
    char digits[ROWS_DIGITS_BYTES];
    face_day_answer answer = {0};
    rows_data data;
    rows_place place = {0};
    const rows_table *table = is_group ? club_look_pos_list_categories.thing : club_look_pos_product.thing;
    if (!bar_row_collect(stage, thing, is_group, &answer)) return false;
    if (!rows_data_open(&data, bar_place, answer.bytes, table) || !rows_data_next(&data, &place)) return false;
    *out = rows_data_text(&data, place, core_str_from_cstr("name"), digits);
    return out->len > 0;
}

static void t_title_and_rows_speak_of_the_same_thing(ctest_t *test) {
    static const char *const groups[] = {"10", "20", "30", "40", "50", "new-1", "new-2", "999", "0"};
    static const char *const drinks[] = {"101", "102", "103", "104", "105", "106", "107", "108", "109", "110",
                                         "111", "113", "114", "new-12", "new-15", "new-16", "999", "0"};
    face_day_kit *kit = bar_kit("products", "10", INVENTED_SHORT);
    CHECK(test, kit != NULL);
    for (size_t index = 0; index < sizeof groups / sizeof groups[0]; index++) {
        core_str_t row = {0};
        core_str_t title = bar_title_of(kit->stage, groups[index], true);
        bool has_row = bar_row_name(kit->stage, groups[index], true, &row);
        CHECK(test, (title.len > 0) == has_row);
        if (has_row) CHECK_EQ_MEM(test, title.ptr, title.len, row.ptr, row.len);
    }
    for (size_t index = 0; index < sizeof drinks / sizeof drinks[0]; index++) {
        core_str_t row = {0};
        core_str_t title = bar_title_of(kit->stage, drinks[index], false);
        bool has_row = bar_row_name(kit->stage, drinks[index], false, &row);
        CHECK(test, (title.len > 0) == has_row);
        if (has_row) CHECK_EQ_MEM(test, title.ptr, title.len, row.ptr, row.len);
    }
}

static void t_a_group_without_drinks_says_so_in_its_card(ctest_t *test) {
    CHECK(test, bar_run_wide("products", "40", 390));
    CHECK(test, face_day_kit_says("\"component\":\"Card\"") && face_day_kit_says("Nothing of this group is on sale now."));
    CHECK(test, !face_day_kit_says("\"to_product\":\"/bar/"));
}

static void t_a_drink_without_a_recipe_has_no_card(ctest_t *test) {
    CHECK(test, bar_run_wide("product", "new-12", 390));
    CHECK(test, face_day_kit_says("No recipe is known for it.") && face_day_kit_says("\"recipe\":{\"rows\":[]"));
    CHECK(test, !face_day_kit_says("\"id\":\"_b1\",\"component\":\"Card\""));
    CHECK(test, bar_run_wide("product", "114", 390));
    CHECK(test, face_day_kit_says("No recipe is known for it.") && face_day_kit_says("\"recipe\":{\"rows\":[]"));
    CHECK(test, !face_day_kit_says("\"id\":\"_b1\",\"component\":\"Card\""));
}

static void t_a_drink_without_a_price_says_no_currency(ctest_t *test) {
    CHECK(test, bar_run_wide("product", "new-12", 390));
    CHECK(test, face_day_kit_says("\"price_cents\":null"));
    CHECK(test, bar_run_wide("product", "113", 390));
    CHECK(test, face_day_kit_says("\"price_cents\":null"));
    CHECK(test, bar_run_wide("product", "114", 390));
    CHECK(test, face_day_kit_says("\"price_cents\":null"));
}

static void t_one_drink_says_nothing_of_a_waiting_price(ctest_t *test) {
    face_day_kit *kit = bar_kit("product", "101", INVENTED_SHORT);
    CHECK(test, bar_run(kit));
    bar_keep();
    CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    CHECK(test, bar_run(kit) && bar_same_as_before() && !face_day_kit_says("12345"));
    CHECK(test, !face_day_kit_says("\"juiTone\":\"warning\""));
    kit->person.flags = MAY_IS_ACTIVE | MAY_IS_OWNER;
    CHECK(test, bar_run(kit) && !face_day_kit_says("12345"));
    CHECK(test, !face_day_kit_says("\"juiTone\":\"warning\""));
}

static void t_a_recipe_of_eight_parts_stands_in_one_card(ctest_t *test) {
    CHECK(test, bar_run_wide("product", "103", 390));
    CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"b1__recipe_card\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"id\":\"b1__recipe_card\",\"component\":\"Card\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"amount_milli\":"), 8);
    CHECK(test, face_day_kit_says("\"### Recipe\"") && face_day_kit_says("\"juiRows\":true"));
    CHECK(test, face_day_kit_says("\"${juiKnown(value: name, otherwise: '(no name)')}, ${"));
    CHECK(test, bar_run_wide("product", "103", 195));
    CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"b1__recipe_card\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"amount_milli\":"), 8);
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
            {"a_product_that_leaves_the_till_leaves_its_group", t_a_product_that_leaves_the_till_leaves_its_group},
            {"title_and_rows_speak_of_the_same_thing", t_title_and_rows_speak_of_the_same_thing},
            {"a_group_without_drinks_says_so_in_its_card", t_a_group_without_drinks_says_so_in_its_card},
            {"a_drink_without_a_recipe_has_no_card", t_a_drink_without_a_recipe_has_no_card},
            {"a_drink_without_a_price_says_no_currency", t_a_drink_without_a_price_says_no_currency},
            {"one_drink_says_nothing_of_a_waiting_price", t_one_drink_says_nothing_of_a_waiting_price},
            {"a_recipe_of_eight_parts_stands_in_one_card", t_a_recipe_of_eight_parts_stands_in_one_card})
