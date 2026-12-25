#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rowspanel/tests/rowspanel_kit.h"

enum { ROWS_BLOCK_HEAD = 8 };

typedef struct rows_weight {
    size_t values;
    size_t bytes;
} rows_weight;

static core_str_t rows_words(const char *words) {
    return core_str_from_cstr(words);
}

static void rows_show(ctest_t *test) {
    CHECK_EQ_I64(test, rowspanel_kit_show("tabs(runs)"), A2UI_VIEW_OK);
}

static void rows_states(const rowspanel_state *states, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) rowspanel_kit_row(index)->state = states[index];
}

static void rows_head(ctest_t *test, const char *const *expected) {
    static const char *const keys[] = {"title", "sign", "tone", "count"};
    for (size_t index = 0; index < sizeof keys / sizeof *keys; index++) {
        CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_head", keys[index]), expected[index]);
    }
}

static void t_unknown_is_not_well(ctest_t *test) {
    static const uint64_t fresh[] = {500, 1000, 1500};
    static const uint64_t old[] = {0, 499, 1501, UINT64_MAX};
    rowspanel_list *list = rowspanel_kit_begin();
    rows_states((const rowspanel_state[]){ROWSPANEL_DONE, ROWSPANEL_DONE, ROWSPANEL_RUNS}, 3);
    for (size_t index = 0; index < sizeof fresh / sizeof *fresh; index++) {
        list->news.now = fresh[index];
        rows_show(test);
        rows_head(test, (const char *const[]){"\"All are well\"", "\"item\"", "none", "3"});
    }
    for (size_t index = 0; index < sizeof old / sizeof *old; index++) {
        list->news.now = old[index];
        rows_show(test);
        rows_head(test, (const char *const[]){"\"No news since 14:02\"", "\"info\"", "\"warning\"", "none"});
    }
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "success") == NULL);
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "accent") == NULL);
    list->news = (rowspanel_news){.heard = 0, .now = 100, .good_for = 500};
    rows_show(test);
    rows_head(test, (const char *const[]){"\"No news since 14:02\"", "\"info\"", "\"warning\"", "none"});
}

static void t_old_rows_that_need_somebody_keep_their_sign(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    rows_states((const rowspanel_state[]){ROWSPANEL_DONE, ROWSPANEL_BROKEN}, 2);
    list->row_count = 2;
    list->news.now = 9000;
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"),
                 "[{\"key\":\"k1\",\"sign\":\"failed\",\"tone\":\"error\",\"title\":\"k1\",\"label\":\"Word\"},"
                 "{\"key\":\"k0\",\"sign\":\"info\",\"tone\":\"quiet\",\"title\":\"k0\",\"label\":\"Word\"}]");
}

static void t_empty_has_its_own_sentence(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->row_count = 0;
    list->total = 0;
    list->rows = NULL;
    rows_show(test);
    rows_head(test, (const char *const[]){"\"Nothing runs\"", "\"item\"", "none", "none"});
    CHECK_EQ_STR(test, rowspanel_kit_prop("runsC_head", "spoken"), "\"Runs: Nothing runs\"");
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/rows"), "[]");
    list->news.now = 9000;
    rows_show(test);
    rows_head(test, (const char *const[]){"\"No news since 14:02\"", "\"info\"", "\"warning\"", "none"});
}

static void t_the_head_has_the_sign_of_the_worst_row(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->thing = ROWSPANEL_MACHINE;
    rows_states((const rowspanel_state[]){ROWSPANEL_RUNS, ROWSPANEL_CALM, ROWSPANEL_WAITS}, 3);
    rows_show(test);
    rows_head(test, (const char *const[]){"\"All are well\"", "\"machine\"", "none", "3"});
    rows_states((const rowspanel_state[]){ROWSPANEL_DONE, ROWSPANEL_DONE, ROWSPANEL_WAITS}, 3);
    rows_show(test);
    rows_head(test, (const char *const[]){"\"All are well\"", "\"machine\"", "none", "3"});
    rowspanel_kit_row(2)->state = ROWSPANEL_STUCK;
    rows_show(test);
    rows_head(test, (const char *const[]){"\"All are well\"", "\"stuck\"", "\"error\"", "3"});
    rowspanel_kit_row(1)->state = ROWSPANEL_REVIEW;
    rows_show(test);
    rows_head(test, (const char *const[]){"\"All are well\"", "\"review\"", "\"warning\"", "3"});
}

static void t_a_new_time_moves_no_row(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->row_count = 6;
    list->total = 6;
    rows_states((const rowspanel_state[]){ROWSPANEL_CALM, ROWSPANEL_ASKS, ROWSPANEL_RUNS, ROWSPANEL_BROKEN, ROWSPANEL_ASKS, ROWSPANEL_DONE}, 6);
    for (uint32_t index = 0; index < 6; index++) rowspanel_kit_row(index)->time = rows_words("1 min");
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_keys(), "k1 k4 k3 k2 k0 k5");
    rowspanel_kit_row(4)->time = rows_words("9 min");
    rowspanel_kit_row(5)->time = rows_words("0 min");
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_keys(), "k1 k4 k3 k2 k0 k5");
    CHECK(test, strstr(rowspanel_kit_sent(), "9 min") != NULL);
    CHECK(test, strstr(rowspanel_kit_sent(), "updateComponents") == NULL);
    rowspanel_kit_row(2)->state = ROWSPANEL_ASKS;
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_keys(), "k1 k2 k4 k3 k0 k5");
}

static void t_two_hundred_rows_give_forty_eight(ctest_t *test) {
    rowspanel_list *list = rowspanel_kit_begin();
    list->row_count = 48;
    list->total = 48;
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/more"), "[]");
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 52);
    list->row_count = 200;
    list->total = 200;
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/more"), "[{\"title\":\"152 more\"}]");
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "\"k47\"") != NULL);
    CHECK(test, strstr(rowspanel_kit_data("/runsC/rows"), "\"k48\"") == NULL);
    CHECK_EQ_U64(test, rowspanel_kit_drawn(), 53);
    CHECK(test, strstr(rowspanel_kit_sent(), "deleteSurface") == NULL);
    list->total = 1000;
    list->more = rows_words("and # others");
    rowspanel_kit_row(199)->state = ROWSPANEL_BROKEN;
    rows_show(test);
    CHECK_EQ_STR(test, rowspanel_kit_data("/runsC/more"), "[{\"title\":\"and 952 others\"}]");
    CHECK(test, core_str_starts_with(rows_words(rowspanel_kit_keys()), rows_words("k199 k0 k1 ")));
}

static core_str_t rows_big_key(uint32_t index) {
    static const char digits[] = "0123456789";
    static char keys[ROWSPANEL_KIT_ROWS][ROWSPANEL_NAME_MAX];
    char *key = keys[index];
    memset(key, 'k', ROWSPANEL_NAME_MAX);
    key[ROWSPANEL_NAME_MAX - 3] = digits[index / 100u];
    key[ROWSPANEL_NAME_MAX - 2] = digits[(index / 10u) % 10u];
    key[ROWSPANEL_NAME_MAX - 1] = digits[index % 10u];
    return (core_str_t){.ptr = key, .len = ROWSPANEL_NAME_MAX};
}

static void rows_fill_big(core_str_t long_text) {
    for (uint32_t index = 0; index < ROWSPANEL_KIT_ROWS; index++) {
        *rowspanel_kit_row(index) = (rowspanel_row){.key = rows_big_key(index), .title = long_text, .note = long_text,
                                                    .label = long_text, .time = long_text, .count = UINT32_MAX, .share = 1000, .due = 1000,
                                                    .state = ROWSPANEL_ASKS, .has = ROWSPANEL_HAS_COUNT | ROWSPANEL_HAS_SHARE | ROWSPANEL_HAS_DUE};
    }
}

static rows_weight rows_weigh(const char *json) {
    rows_weight weight = {.values = 0, .bytes = 0};
    const char *place = json;
    while (*place != '\0') {
        size_t length = 0;
        if (*place == '"') {
            length = strcspn(place + 1, "\"") + 1;
            weight.bytes += ROWS_BLOCK_HEAD + (length + 2) / 4 * 4;
        }
        if (*place == '[' || *place == '{' || *place == ':') weight.values++;
        place += length + 1;
    }
    return weight;
}

static void t_the_largest_list_has_the_weight_of_the_readme(ctest_t *test) {
    static char signs[200];
    rowspanel_list *list = rowspanel_kit_begin();
    rows_weight weight;
    memset(signs, 'x', sizeof signs);
    rows_fill_big((core_str_t){.ptr = signs, .len = sizeof signs});
    list->row_count = 48;
    list->total = 48;
    rows_show(test);
    weight = rows_weigh(rowspanel_kit_data("/runsC/rows"));
    CHECK_EQ_U64(test, weight.values, 529);
    CHECK_EQ_U64(test, weight.bytes, 25728);
}

static void t_the_largest_list_stays_under_32_kib(ctest_t *test) {
    static char signs[200];
    rowspanel_list *list = rowspanel_kit_begin();
    memset(signs, 'x', sizeof signs);
    rows_fill_big((core_str_t){.ptr = signs, .len = sizeof signs});
    list->row_count = 200;
    list->total = UINT32_MAX;
    rows_show(test);
    CHECK_EQ_U64(test, strlen(rowspanel_kit_data("/runsC/rows")), 22033);
    CHECK(test, strlen(rowspanel_kit_sent()) < 32768);
    memset(signs, '"', sizeof signs);
    rows_show(test);
    CHECK_EQ_U64(test, strlen(rowspanel_kit_data("/runsC/rows")), 21841);
}

CTEST_SUITE("rowspanel_rows",
            {"unknown_is_not_well", t_unknown_is_not_well},
            {"old_rows_that_need_somebody_keep_their_sign", t_old_rows_that_need_somebody_keep_their_sign},
            {"empty_has_its_own_sentence", t_empty_has_its_own_sentence},
            {"the_head_has_the_sign_of_the_worst_row", t_the_head_has_the_sign_of_the_worst_row},
            {"a_new_time_moves_no_row", t_a_new_time_moves_no_row},
            {"two_hundred_rows_give_forty_eight", t_two_hundred_rows_give_forty_eight},
            {"the_largest_list_has_the_weight_of_the_readme", t_the_largest_list_has_the_weight_of_the_readme},
            {"the_largest_list_stays_under_32_kib", t_the_largest_list_stays_under_32_kib})
