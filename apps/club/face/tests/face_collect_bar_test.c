#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_bar_stage.h"
#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"

enum { BAR_ANSWER_BYTES = 65488, BAR_ARENA_BYTES = 65536, BAR_ROWS = 40, BAR_FULL_GROUP = 41, BAR_LOOKS = 6, BAR_ROW_BYTES = 80, BAR_KEPT_BYTES = 65536,
       BAR_NEW_KEY = 77, BAR_IDLE_GROUP = 77 };

static face_day_stage *bar_stage;
static face_day_scratch bar_scratch;
static _Alignas(16) unsigned char bar_place[BAR_ANSWER_BYTES];
static _Alignas(16) unsigned char bar_arena[BAR_ARENA_BYTES];
static face_day_answer bar_answer;
static uint32_t bar_capacity = BAR_ANSWER_BYTES;

static const face_look *const bar_looks[BAR_LOOKS] = {&club_look_pos_list_categories, &club_look_pos_list_products, &club_look_pos_product,
                                                      &club_look_pos_check_changes, &club_look_recipes_get, &club_look_pos_waiting_groups};
static const char *const bar_good[BAR_LOOKS] = {"{}", "{\"category\":\"10\"}", "{\"product\":\"101\"}", "{}", "{\"product\":\"101\"}", "{}"};

static bool bar_begin(invented_words words) {
    bar_stage = face_day_stage_begin();
    bar_capacity = BAR_ANSWER_BYTES;
    return face_bar_stage_begin(bar_stage, words);
}

static bool bar_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.context = bar_stage, .state = face_day_stage_state, .scratch = &bar_scratch};
    core_arena_t arena;
    if (!core_arena_init(&arena, bar_arena, sizeof bar_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(arguments), NULL, &ask.arguments, NULL) != JSON_OK) return false;
    if (ask.rows == 0) ask.rows = BAR_ROWS;
    bar_answer = (face_day_answer){.place = bar_place, .capacity = bar_capacity};
    return face_collect_day(&from, &ask, &bar_answer);
}

static bool bar_read(const face_look *look, const char *arguments) {
    return bar_collect((face_day_ask){.look = look}, arguments);
}

static uint32_t bar_rows(const rows_table *table) {
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0;
    if (!rows_data_open(&data, bar_answer.place, bar_answer.bytes, table)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) count++;
    return count;
}

static void t_every_look_of_the_bar_is_sound_and_quiet(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT));
    for (uint32_t index = 0; index < BAR_LOOKS; index++) {
        CHECK_EQ_U64(test, face_look_check(bar_looks[index]), FACE_SOUND);
        CHECK_EQ_U64(test, bar_looks[index]->class, FACE_QUIET);
        CHECK(test, bar_collect((face_day_ask){.look = bar_looks[index], .owner = true}, bar_good[index]) && bar_answer.bytes > 0);
        CHECK(test, !bar_answer.gone && bar_answer.before == 0);
    }
}

static void t_the_changes_are_read_for_an_owner_only(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT));
    CHECK(test, bar_collect((face_day_ask){.look = &club_look_pos_check_changes, .owner = true}, "{}"));
    CHECK(test, bar_rows(&view_products_waiting_table) > 0);
    CHECK(test, !bar_collect((face_day_ask){.look = &club_look_pos_check_changes}, "{}") && bar_answer.bytes == 0);
    CHECK(test, bar_collect((face_day_ask){.look = &club_look_pos_waiting_groups, .owner = true}, "{}"));
    CHECK_EQ_U64(test, bar_rows(&view_categories_waiting_table), 2);
    CHECK(test, !bar_collect((face_day_ask){.look = &club_look_pos_waiting_groups}, "{}") && bar_answer.bytes == 0);
}

static void t_a_missing_state_or_a_short_place_is_no_answer(ctest_t *test) {
    for (uint32_t index = 0; index < BAR_LOOKS; index++) {
        CHECK(test, bar_begin(INVENTED_SHORT));
        bar_capacity = BAR_ROW_BYTES / 4;
        CHECK(test, !bar_collect((face_day_ask){.look = bar_looks[index], .owner = true}, bar_good[index]));
        CHECK(test, bar_begin(INVENTED_SHORT));
        bar_stage->menu = NULL;
        CHECK(test, !bar_collect((face_day_ask){.look = bar_looks[index], .owner = true}, bar_good[index]));
    }
    CHECK(test, bar_begin(INVENTED_SHORT));
    bar_stage->recipes = NULL;
    CHECK(test, !bar_read(&club_look_recipes_get, "{\"product\":\"101\"}") && bar_read(&club_look_pos_product, "{\"product\":\"101\"}"));
    CHECK(test, !bar_read(&club_look_recipes_get, "{\"product\":\"999\"}"));
}

static void t_a_wrong_or_missing_argument_is_no_answer(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT));
    CHECK(test, !bar_read(&club_look_pos_list_categories, "{\"group\":10}"));
    CHECK(test, !bar_read(&club_look_pos_list_products, "{}") && !bar_read(&club_look_pos_list_products, "{\"category\":10}"));
    CHECK(test, !bar_read(&club_look_pos_product, "{}") && !bar_read(&club_look_pos_product, "{\"product\":101}"));
    CHECK(test, !bar_read(&club_look_recipes_get, "{}") && !bar_read(&club_look_recipes_get, "{\"product\":101}"));
}

static void t_an_unknown_thing_is_an_empty_answer(ctest_t *test) {
    static const char *const strangers[] = {"\"999\"", "\"0\"", "\"new-999\"", "\"new-0\"", "\"x\"", "\"\"", "\"0101\"", "\"4294967397\""};
    char arguments[BAR_ROW_BYTES];
    CHECK(test, bar_begin(INVENTED_SHORT));
    for (uint32_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        for (uint32_t look = 0; look < BAR_LOOKS; look++) {
            static const char *const names[BAR_LOOKS] = {"group", "category", "product", NULL, "product", NULL};
            core_buf_t text;
            if (names[look] == NULL || !core_buf_init(&text, arguments, sizeof arguments)) continue;
            core_buf_put_str(&text, core_str_from_cstr("{\""));
            core_buf_put_str(&text, core_str_from_cstr(names[look]));
            core_buf_put_str(&text, core_str_from_cstr("\":"));
            core_buf_put_str(&text, core_str_from_cstr(strangers[index]));
            core_buf_put_str(&text, core_str_from_cstr("}"));
            CHECK(test, bar_read(bar_looks[look], arguments) && bar_answer.bytes == 0);
        }
    }
}

static void t_one_group_is_one_row(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT));
    CHECK(test, bar_read(&club_look_pos_list_categories, "{\"group\":\"10\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_categories_page_table), 1);
    CHECK(test, bar_read(&club_look_pos_list_categories, "{\"group\":\"new-1\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_categories_page_table), 1);
    CHECK(test, bar_read(&club_look_pos_product, "{\"product\":\"101\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), 1);
}

static void t_a_long_group_goes_on_after_a_row_and_says_when_it_left(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_pos_list_products, .after = core_str_from_cstr("1040")};
    CHECK(test, bar_begin(INVENTED_FULL));
    CHECK(test, bar_read(&club_look_pos_list_products, "{\"category\":\"10\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), BAR_ROWS);
    CHECK(test, bar_collect(ask, "{\"category\":\"10\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), BAR_FULL_GROUP - BAR_ROWS);
    CHECK(test, bar_answer.before == BAR_ROWS && !bar_answer.gone);
    CHECK(test, face_bar_stage_gone(INVENTED_PROD_FULL_FIRST + BAR_ROWS - 1));
    CHECK(test, bar_collect(ask, "{\"category\":\"10\"}"));
    CHECK(test, bar_answer.gone && bar_answer.before == 0);
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), BAR_ROWS);
}

static void bar_check_goes_on(ctest_t *test, const face_look *look, const char *after) {
    face_day_ask ask = {.look = look, .owner = true};
    CHECK(test, bar_begin(INVENTED_SHORT) && bar_collect(ask, "{}"));
    uint32_t all = bar_rows(look->thing);
    ask.after = core_str_from_cstr(after);
    CHECK(test, bar_collect(ask, "{}") && !bar_answer.gone);
    CHECK(test, bar_answer.before > 0 && bar_answer.before < all);
    CHECK_EQ_U64(test, bar_rows(look->thing), all - bar_answer.before);
    ask.after = core_str_from_cstr("4000");
    CHECK(test, bar_collect(ask, "{}") && bar_answer.gone && bar_answer.before == 0);
    CHECK_EQ_U64(test, bar_rows(look->thing), all);
}

static void t_groups_and_changes_go_on_after_a_row_too(ctest_t *test) {
    bar_check_goes_on(test, &club_look_pos_list_categories, "10");
    bar_check_goes_on(test, &club_look_pos_check_changes, "new-12");
    bar_check_goes_on(test, &club_look_pos_waiting_groups, "new-2");
}

static void t_lists_ask_for_no_more_rows_than_wanted(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_FULL));
    CHECK(test, bar_collect((face_day_ask){.look = &club_look_pos_list_products, .rows = 3}, "{\"category\":\"10\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), 3);
    CHECK(test, bar_collect((face_day_ask){.look = &club_look_pos_list_products, .rows = UINT32_MAX}, "{\"category\":\"10\"}"));
    CHECK_EQ_U64(test, bar_rows(&view_products_page_table), BAR_ROWS);
}

static void t_only_an_owner_gets_the_note_of_a_waiting_price(ctest_t *test) {
    static unsigned char staff[BAR_ANSWER_BYTES / 64];
    face_day_ask ask = {.look = &club_look_pos_product};
    CHECK(test, bar_begin(INVENTED_SHORT) && bar_collect(ask, "{\"product\":\"101\"}"));
    uint32_t bytes = bar_answer.bytes;
    memcpy(staff, bar_place, sizeof staff);
    CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
    CHECK(test, bar_collect(ask, "{\"product\":\"101\"}"));
    CHECK(test, bar_answer.bytes == bytes && memcmp(staff, bar_place, bytes) == 0);
    ask.owner = true;
    CHECK(test, bar_collect(ask, "{\"product\":\"101\"}") && bar_answer.bytes > bytes);
}

typedef struct bar_kept {
    unsigned char bytes[BAR_KEPT_BYTES];
    uint32_t used;
} bar_kept;

typedef struct bar_question {
    const face_look *look;
    const char *arguments;
    const char *after;
    uint32_t rows;
} bar_question;

static bar_kept bar_first;
static bar_kept bar_second;

static const bar_question bar_questions[] = {
    {&club_look_pos_list_categories, "{}", "", 0},
    {&club_look_pos_list_categories, "{}", "", 1},
    {&club_look_pos_list_categories, "{}", "10", 0},
    {&club_look_pos_list_categories, "{}", "new-77", 0},
    {&club_look_pos_list_categories, "{\"group\":\"10\"}", "", 0},
    {&club_look_pos_list_products, "{\"category\":\"10\"}", "", 0},
    {&club_look_pos_list_products, "{\"category\":\"10\"}", "", 1},
    {&club_look_pos_list_products, "{\"category\":\"10\"}", "101", 0},
    {&club_look_pos_list_products, "{\"category\":\"20\"}", "", 0},
    {&club_look_pos_product, "{\"product\":\"101\"}", "", 0},
    {&club_look_pos_product, "{\"product\":\"new-77\"}", "", 0},
    {&club_look_pos_check_changes, "{}", "", 0},
    {&club_look_pos_check_changes, "{}", "new-12", 0},
    {&club_look_pos_waiting_groups, "{}", "", 0},
    {&club_look_pos_waiting_groups, "{}", "new-2", 0},
    {&club_look_recipes_get, "{\"product\":\"101\"}", "", 0},
    {&club_look_recipes_get, "{\"product\":\"501\"}", "", 0},
};

static bool bar_keep_bytes(bar_kept *kept, const void *bytes, uint32_t count) {
    if (count > sizeof kept->bytes - kept->used) return false;
    memcpy(kept->bytes + kept->used, bytes, count);
    kept->used += count;
    return true;
}

static bool bar_keep_all(bar_kept *kept, face_day_ask who) {
    kept->used = 0;
    for (size_t index = 0; index < sizeof bar_questions / sizeof bar_questions[0]; index++) {
        who.look = bar_questions[index].look;
        who.after = core_str_from_cstr(bar_questions[index].after);
        who.rows = bar_questions[index].rows;
        bool whole = bar_collect(who, bar_questions[index].arguments);
        const uint32_t told[] = {whole, bar_answer.gone, bar_answer.before, bar_answer.bytes};
        if (!bar_keep_bytes(kept, told, sizeof told) || !bar_keep_bytes(kept, bar_place, bar_answer.bytes)) return false;
    }
    return true;
}

static bool bar_same(void) {
    return bar_first.used > 0 && bar_first.used == bar_second.used && memcmp(bar_first.bytes, bar_second.bytes, bar_first.used) == 0;
}

static const face_day_ask bar_not_owners[] = {{.person = 1}, {.viewer = true}};

static void t_who_is_no_owner_cannot_tell_that_a_price_waits_or_was_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof bar_not_owners / sizeof bar_not_owners[0]; index++) {
        CHECK(test, bar_begin(INVENTED_SHORT) && bar_keep_all(&bar_first, bar_not_owners[index]));
        CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_PRICE, 0));
        CHECK(test, bar_keep_all(&bar_second, bar_not_owners[index]) && bar_same());
        CHECK(test, face_bar_stage_refused("Locked by the till"));
        CHECK(test, bar_keep_all(&bar_second, bar_not_owners[index]) && bar_same());
    }
}

static void t_a_price_beside_a_change_that_everybody_sees_stays_hidden(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT) && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES, 1));
    CHECK(test, bar_keep_all(&bar_first, bar_not_owners[0]));
    CHECK(test, bar_begin(INVENTED_SHORT) && face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, POS_FIELD_SALES | POS_FIELD_PRICE, 1));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
}

static void t_a_refused_change_leaves_no_trace_for_a_colleague(ctest_t *test) {
    static const uint8_t masks[] = {POS_FIELD_NAME, POS_FIELD_GROUP, POS_FIELD_SALES, POS_FIELD_PRICE | POS_FIELD_SALES};
    for (size_t index = 0; index < sizeof masks / sizeof masks[0]; index++) {
        CHECK(test, bar_begin(INVENTED_SHORT) && bar_keep_all(&bar_first, bar_not_owners[0]));
        CHECK(test, face_bar_stage_ask(INVENTED_PROD_GIN_TONIC, masks[index], 1) && face_bar_stage_refused("Locked by the till"));
        CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    }
}

static void t_the_price_of_a_new_product_and_its_refusal_stay_hidden(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT) && face_bar_stage_new_for(BAR_NEW_KEY, "Cedar", 100));
    CHECK(test, bar_keep_all(&bar_first, bar_not_owners[0]));
    CHECK(test, bar_begin(INVENTED_SHORT) && face_bar_stage_new_for(BAR_NEW_KEY, "Cedar", 98700));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    CHECK(test, face_bar_stage_new_refused(BAR_NEW_KEY));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
}

static void t_a_place_that_waits_or_a_refused_name_of_a_group_stays_hidden(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT) && bar_keep_all(&bar_first, bar_not_owners[0]));
    CHECK(test, face_bar_stage_group_ask(INVENTED_MENU_CAT_LONG, POS_CATEGORY_FIELD_ORDER, ""));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    CHECK(test, face_bar_stage_group_refused() && bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    CHECK(test, face_bar_stage_group_ask(INVENTED_MENU_CAT_LONG, POS_CATEGORY_FIELD_NAME, "Zebra"));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && !bar_same());
    CHECK(test, face_bar_stage_group_refused() && bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
}

static void t_the_list_of_a_colleague_is_silent_about_a_group_with_nothing_on_sale(ctest_t *test) {
    CHECK(test, bar_begin(INVENTED_SHORT) && bar_keep_all(&bar_first, bar_not_owners[0]));
    CHECK(test, face_bar_stage_group_ask(POS_GROUP_LOCAL + BAR_IDLE_GROUP, POS_CATEGORY_FIELDS_ALL, "Aperitifs"));
    CHECK(test, bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    CHECK(test, face_bar_stage_group_refused() && bar_keep_all(&bar_second, bar_not_owners[0]) && bar_same());
    CHECK(test, bar_collect((face_day_ask){.look = &club_look_pos_list_categories, .owner = true, .after = core_str_from_cstr("new-77")}, "{}"));
    CHECK(test, !bar_answer.gone);
}

static void bar_check_waiting_silent(ctest_t *test, const face_look *look, const char *after) {
    static const invented_words menus[] = {INVENTED_EMPTY, INVENTED_SHORT};
    for (size_t index = 0; index < sizeof menus / sizeof menus[0]; index++) {
        CHECK(test, bar_begin(menus[index]));
        CHECK(test, !bar_collect((face_day_ask){.look = look, .after = core_str_from_cstr(after)}, "{}"));
        CHECK(test, bar_answer.bytes == 0 && bar_answer.before == 0);
        CHECK_EQ_U64(test, bar_answer.gone, after[0] != 0);
    }
}

static void t_the_waiting_lists_answer_a_colleague_the_same_with_and_without_changes(ctest_t *test) {
    bar_check_waiting_silent(test, &club_look_pos_check_changes, "");
    bar_check_waiting_silent(test, &club_look_pos_check_changes, "new-12");
    bar_check_waiting_silent(test, &club_look_pos_waiting_groups, "");
    bar_check_waiting_silent(test, &club_look_pos_waiting_groups, "new-2");
}

static void t_a_recipe_is_the_same_for_everybody(ctest_t *test) {
    static const char *const products[] = {"{\"product\":\"101\"}", "{\"product\":\"103\"}", "{\"product\":\"110\"}", "{\"product\":\"501\"}"};
    static const face_day_ask people[] = {{.person = 1}, {.viewer = true}, {.person = 1, .owner = true}};
    CHECK(test, bar_begin(INVENTED_SHORT));
    for (size_t index = 0; index < sizeof products / sizeof products[0]; index++) {
        for (size_t person = 0; person < sizeof people / sizeof people[0]; person++) {
            face_day_ask ask = people[person];
            bar_kept *kept = person == 0 ? &bar_first : &bar_second;
            ask.look = &club_look_recipes_get;
            kept->used = 0;
            CHECK(test, bar_collect(ask, products[index]) && bar_keep_bytes(kept, bar_place, bar_answer.bytes));
            CHECK(test, person == 0 || bar_same());
        }
    }
}

CTEST_SUITE("face_collect_bar", {"every_look_of_the_bar_is_sound_and_quiet", t_every_look_of_the_bar_is_sound_and_quiet},
            {"the_changes_are_read_for_an_owner_only", t_the_changes_are_read_for_an_owner_only},
            {"a_missing_state_or_a_short_place_is_no_answer", t_a_missing_state_or_a_short_place_is_no_answer},
            {"a_wrong_or_missing_argument_is_no_answer", t_a_wrong_or_missing_argument_is_no_answer},
            {"an_unknown_thing_is_an_empty_answer", t_an_unknown_thing_is_an_empty_answer},
            {"one_group_is_one_row", t_one_group_is_one_row},
            {"a_long_group_goes_on_after_a_row_and_says_when_it_left", t_a_long_group_goes_on_after_a_row_and_says_when_it_left},
            {"groups_and_changes_go_on_after_a_row_too", t_groups_and_changes_go_on_after_a_row_too},
            {"lists_ask_for_no_more_rows_than_wanted", t_lists_ask_for_no_more_rows_than_wanted},
            {"only_an_owner_gets_the_note_of_a_waiting_price", t_only_an_owner_gets_the_note_of_a_waiting_price},
            {"who_is_no_owner_cannot_tell_that_a_price_waits_or_was_refused", t_who_is_no_owner_cannot_tell_that_a_price_waits_or_was_refused},
            {"a_price_beside_a_change_that_everybody_sees_stays_hidden", t_a_price_beside_a_change_that_everybody_sees_stays_hidden},
            {"a_refused_change_leaves_no_trace_for_a_colleague", t_a_refused_change_leaves_no_trace_for_a_colleague},
            {"the_price_of_a_new_product_and_its_refusal_stay_hidden", t_the_price_of_a_new_product_and_its_refusal_stay_hidden},
            {"a_place_that_waits_or_a_refused_name_of_a_group_stays_hidden", t_a_place_that_waits_or_a_refused_name_of_a_group_stays_hidden},
            {"the_list_of_a_colleague_is_silent_about_a_group_with_nothing_on_sale",
             t_the_list_of_a_colleague_is_silent_about_a_group_with_nothing_on_sale},
            {"the_waiting_lists_answer_a_colleague_the_same_with_and_without_changes",
             t_the_waiting_lists_answer_a_colleague_the_same_with_and_without_changes},
            {"a_recipe_is_the_same_for_everybody", t_a_recipe_is_the_same_for_everybody})
