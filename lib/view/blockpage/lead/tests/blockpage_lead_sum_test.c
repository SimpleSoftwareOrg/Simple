#include <limits.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/blockpage/lead/blockpage_lead.h"

enum { LEAD_SUM_ARENA = 4096, LEAD_SUM_BUF = 512 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char lead_sum_arena[LEAD_SUM_ARENA];
static char lead_sum_buf[LEAD_SUM_BUF];

static const json_value_t *lead_sum_rows(const char *json) {
    core_arena_t arena;
    const json_value_t *value = NULL;
    if (!core_arena_init(&arena, lead_sum_arena, sizeof lead_sum_arena)) return NULL;
    if (json_parse(&arena, core_str_from_cstr(json), NULL, (json_output_t){&value, NULL}) != JSON_OK) return NULL;
    return value;
}

static void t_add_saturates_at_max(ctest_t *test) {
    CHECK_EQ_U64(test, blockpage_lead_add(0, 0), 0);
    CHECK_EQ_U64(test, blockpage_lead_add(3, 4), 7);
    CHECK_EQ_U64(test, blockpage_lead_add(UINT64_MAX - 1, 1), UINT64_MAX);
    CHECK_EQ_U64(test, blockpage_lead_add(UINT64_MAX, 1), UINT64_MAX);
    CHECK_EQ_U64(test, blockpage_lead_add(UINT64_MAX, UINT64_MAX), UINT64_MAX);
}

static void t_tally_empty_and_null(ctest_t *test) {
    blockpage_lead_sum sum;
    blockpage_lead_tally(NULL, 0, &sum);
    CHECK_EQ_U64(test, sum.total, 0);
    CHECK(test, !sum.all_read && !sum.unknown);
    blockpage_lead_tally(NULL, 2, &sum);
    CHECK_EQ_U64(test, sum.total, 0);
    CHECK(test, !sum.all_read && !sum.unknown);
}

static void t_tally_rows_and_uint32_max(ctest_t *test) {
    const json_value_t *one = lead_sum_rows("[{}]");
    blockpage_lead_sum sum;
    screenframe_source sources[2] = {
        {.rows = one, .state = SCREENFRAME_ROWS, .before = UINT32_MAX, .rest = UINT32_MAX},
        {.rows = one, .state = SCREENFRAME_ROWS, .before = UINT32_MAX, .rest = 0},
    };
    CHECK(test, one != NULL);
    blockpage_lead_tally(sources, 2, &sum);
    CHECK(test, sum.all_read && !sum.unknown);
    CHECK_EQ_U64(test, sum.total, (uint64_t)UINT32_MAX * 3 + 2);
}

static void t_tally_states_and_cut(ctest_t *test) {
    const json_value_t *two = lead_sum_rows("[{},{}]");
    blockpage_lead_sum sum;
    screenframe_source mixed[2] = {
        {.rows = two, .state = SCREENFRAME_ROWS, .cut = true, .rest = 0},
        {.state = SCREENFRAME_NONE},
    };
    CHECK(test, two != NULL);
    blockpage_lead_tally(mixed, 2, &sum);
    CHECK(test, sum.all_read && sum.unknown);
    CHECK_EQ_U64(test, sum.total, 2);
    mixed[0].rest = 3;
    blockpage_lead_tally(mixed, 2, &sum);
    CHECK(test, sum.all_read && !sum.unknown);
    CHECK_EQ_U64(test, sum.total, 5);
    mixed[1].state = SCREENFRAME_FAILED;
    blockpage_lead_tally(mixed, 2, &sum);
    CHECK(test, !sum.all_read);
    mixed[1].state = SCREENFRAME_DENIED;
    blockpage_lead_tally(mixed, 2, &sum);
    CHECK(test, !sum.all_read);
}

static void t_words_singular_plural_and_more_than(ctest_t *test) {
    core_buf_t out;
    core_str_t leads[2] = {core_str_from_cstr("change"), core_str_from_cstr("changes")};
    blockpage_lead_sum sum = {.total = 1, .all_read = true, .unknown = false};
    CHECK(test, core_buf_init(&out, lead_sum_buf, sizeof lead_sum_buf));
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_str(&out).len, "1 change", 8);
    sum.total = 4;
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_str(&out).len, "4 changes", 9);
    sum.total = 5;
    sum.unknown = true;
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_str(&out).len, "More than 5 changes", 19);
    sum.total = 1;
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_str(&out).len, "More than 1 changes", 19);
}

static void t_words_limit_160_and_161_and_max(ctest_t *test) {
    core_buf_t out;
    char long_word[162];
    memset(long_word, 'a', 161);
    long_word[161] = '\0';
    core_str_t leads[2] = {{.ptr = long_word, .len = 160}, {.ptr = long_word, .len = 161}};
    blockpage_lead_sum sum = {.total = 1, .all_read = true, .unknown = false};
    CHECK(test, core_buf_init(&out, lead_sum_buf, sizeof lead_sum_buf));
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_U64(test, core_buf_len(&out), 2 + 160);
    sum.total = 2;
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_U64(test, core_buf_len(&out), 2 + 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr + core_buf_len(&out) - 3, 3, "\xe2\x80\xa6", 3);
    sum.total = UINT64_MAX;
    blockpage_lead_words(&out, leads, &sum, 160);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, 20, "18446744073709551615", 20);
}

CTEST_SUITE("blockpage_lead_sum", {"add_saturates_at_max", t_add_saturates_at_max}, {"tally_empty_and_null", t_tally_empty_and_null},
            {"tally_rows_and_uint32_max", t_tally_rows_and_uint32_max}, {"tally_states_and_cut", t_tally_states_and_cut},
            {"words_singular_plural_and_more_than", t_words_singular_plural_and_more_than},
            {"words_limit_160_and_161_and_max", t_words_limit_160_and_161_and_max})
