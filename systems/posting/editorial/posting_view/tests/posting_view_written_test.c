#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum { VIEW_WRITTEN_PERSON = 7 };

static posting_view_bench view_written_bench;
static char view_written_long[EDITORIAL_TEXT_MAX + 1];

static posts_entry *view_written_open(ctest_t *test, const char *text) {
    posting_view_bench_post_spec spec = {.num = 1, .channel = 2, .state = EDITORIAL_POST_DRAFT, .text = text,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    CHECK(test, posting_view_bench_open(&view_written_bench));
    posting_view_bench_seed_post(&spec);
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->editor = VIEW_WRITTEN_PERSON;
    return entry;
}

static bool view_written_says(ctest_t *test, uint8_t action, const char *words) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1}, .address = {.system = 1, .slot = 1}},
                                         .action = action, .outcome = POSTING_OUTCOME_OK, .revision = 2u};
    posting_view_bench_id(answer.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_written_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, view_written_bench.is_error, 0);
    return strstr(view_written_bench.rendered, words) != NULL;
}

static void t_view_written_longest_text_comes_back_whole(ctest_t *test) {
    memset(view_written_long, 'w', EDITORIAL_TEXT_MAX);
    memcpy(view_written_long, "head", 4u);
    memcpy(view_written_long + EDITORIAL_TEXT_MAX - 4, "tail", 4u);
    (void)view_written_open(test, view_written_long);
    CHECK(test, view_written_says(test, POSTING_TOOL_EDIT, "of the one that person 7 wrote on "));
    CHECK(test, strstr(view_written_bench.rendered, view_written_long) != NULL);
}

static void t_view_written_nothing_replaced_says_nothing(ctest_t *test) {
    posts_entry *entry = view_written_open(test, "");
    CHECK(test, !view_written_says(test, POSTING_TOOL_EDIT, "replaced"));
    entry = view_written_open(test, "words");
    entry->origin = EDITORIAL_ORIGIN_SYSTEM;
    entry->editor = 0u;
    CHECK(test, !view_written_says(test, POSTING_TOOL_EDIT, "replaced"));
    CHECK(test, !view_written_says(test, POSTING_TOOL_SHOW, "written: "));
    entry = view_written_open(test, "words");
    entry->revision = 2u;
    CHECK(test, !view_written_says(test, POSTING_TOOL_EDIT, "replaced"));
}

static void t_view_written_names_no_time_it_does_not_know(ctest_t *test) {
    posts_entry *entry = view_written_open(test, "words");
    CHECK(test, view_written_says(test, POSTING_TOOL_SHOW, "written: by person 7 on "));
    entry->state = EDITORIAL_POST_REJECTED_STATE;
    CHECK(test, view_written_says(test, POSTING_TOOL_EDIT, "person 7 wrote\nold text:\nwords\n"));
}

CTEST_SUITE("posting_view_written", {"longest_text_comes_back_whole", t_view_written_longest_text_comes_back_whole},
            {"nothing_replaced_says_nothing", t_view_written_nothing_replaced_says_nothing},
            {"names_no_time_it_does_not_know", t_view_written_names_no_time_it_does_not_know})
