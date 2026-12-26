#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_bar_stage.h"
#include "ctest/ctest.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"

enum { BAR_ANSWER_BYTES = 65488, BAR_ARENA_BYTES = 65536, BAR_ROWS = 40, BAR_FULL_GROUP = 41, BAR_LOOKS = 6, BAR_ROW_BYTES = 80 };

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

CTEST_SUITE("face_collect_bar", {"every_look_of_the_bar_is_sound_and_quiet", t_every_look_of_the_bar_is_sound_and_quiet},
            {"the_changes_are_read_for_an_owner_only", t_the_changes_are_read_for_an_owner_only},
            {"a_missing_state_or_a_short_place_is_no_answer", t_a_missing_state_or_a_short_place_is_no_answer},
            {"a_wrong_or_missing_argument_is_no_answer", t_a_wrong_or_missing_argument_is_no_answer},
            {"an_unknown_thing_is_an_empty_answer", t_an_unknown_thing_is_an_empty_answer},
            {"one_group_is_one_row", t_one_group_is_one_row},
            {"a_long_group_goes_on_after_a_row_and_says_when_it_left", t_a_long_group_goes_on_after_a_row_and_says_when_it_left},
            {"groups_and_changes_go_on_after_a_row_too", t_groups_and_changes_go_on_after_a_row_too},
            {"lists_ask_for_no_more_rows_than_wanted", t_lists_ask_for_no_more_rows_than_wanted},
            {"only_an_owner_gets_the_note_of_a_waiting_price", t_only_an_owner_gets_the_note_of_a_waiting_price})
