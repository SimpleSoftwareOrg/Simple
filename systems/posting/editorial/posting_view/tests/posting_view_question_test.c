#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/posting_view_question.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

enum { QUESTION_BITS = 12 };

static const char question_number[] = "10000000000000000000000000000001";

static posting_view_bench question_bench;
static posting_view_scratch question_scratch;
static posting_view_question_post question_post;

static posting_view_facts question_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static bool question_of(posting_view_show_kit_case which, const char *number) {
    posting_view_facts facts;
    if (!posting_view_show_kit_open(&question_bench)) return false;
    posting_view_show_kit_seed(which);
    facts = question_facts();
    return posting_view_question_of(&facts, &question_scratch, core_str_from_cstr(number), &question_post);
}

static void t_a_post(ctest_t *test) {
    static const char text_row[] = "\ntext:\nCome hear the band.";
    char signs[EDITORIAL_HASH_BYTES * 2];
    CHECK(test, question_of(SHOW_KIT_DRAFT_READY, question_number));
    CHECK(test, question_post.can_approve && question_post.is_whole);
    CHECK_EQ_U64(test, question_post.channel_number, 1u);
    CHECK_EQ_MEM(test, question_post.channel.ptr, question_post.channel.len, "News", 4u);
    CHECK_EQ_MEM(test, question_post.text.ptr, question_post.text.len, "Come hear the band.", 19u);
    CHECK(test, question_post.rows.len > sizeof text_row);
    CHECK(test, memcmp(question_post.rows.ptr, "post: 10000000000000000000000000000001\n", 39u) == 0);
    CHECK_EQ_U64(test, question_post.shown_hex.len, sizeof signs);
    posting_view_question_hex(question_post.shown, sizeof question_post.shown, signs);
    CHECK_EQ_MEM(test, question_post.shown_hex.ptr, question_post.shown_hex.len, signs, sizeof signs);
    posting_view_question_hex(question_post.post_id, sizeof question_post.post_id, signs);
    CHECK(test, memcmp(signs, question_number, 32u) == 0);
}

static void t_a_number_nobody_has(ctest_t *test) {
    CHECK(test, !question_of(SHOW_KIT_DRAFT_READY, "ffffffffffffffffffffffffffffffff"));
}

static void t_a_number_of_31_signs(ctest_t *test) {
    CHECK(test, !question_of(SHOW_KIT_DRAFT_READY, "1000000000000000000000000000001"));
}

static void t_a_sheet_of_a_post_with_an_unread_part(ctest_t *test) {
    CHECK(test, question_of(SHOW_KIT_EVENT_REMOVED, question_number));
    CHECK(test, !question_post.is_whole);
}

static void t_an_unread_bit(ctest_t *test) {
    CHECK(test, posting_view_question_is_whole(0u, false));
    for (uint32_t bit = 0; bit < QUESTION_BITS; bit++) {
        uint32_t unread = 1u << bit;
        if (unread == POSTING_COLUMNS_UNREAD_PRICES || unread == POSTING_COLUMNS_UNREAD_DAY) continue;
        CHECK(test, !posting_view_question_is_whole(unread, false));
    }
}

static void t_prices_alone(ctest_t *test) {
    CHECK(test, posting_view_question_is_whole(POSTING_COLUMNS_UNREAD_PRICES, false));
}

static void t_day_alone(ctest_t *test) {
    CHECK(test, posting_view_question_is_whole(POSTING_COLUMNS_UNREAD_DAY, false));
}

static void t_overflow(ctest_t *test) {
    CHECK(test, !posting_view_question_is_whole(0u, true));
}

CTEST_SUITE("posting_view_question", {"a_post", t_a_post}, {"a_number_nobody_has", t_a_number_nobody_has},
            {"a_number_of_31_signs", t_a_number_of_31_signs},
            {"a_sheet_of_a_post_with_an_unread_part", t_a_sheet_of_a_post_with_an_unread_part},
            {"an_unread_bit", t_an_unread_bit}, {"prices_alone", t_prices_alone}, {"day_alone", t_day_alone},
            {"overflow", t_overflow})
