#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

static posting_view_bench stands_kit_bench;
static char stands_kit_draft[8192];
static char stands_kit_planned[8192];

static const char *const OBSTACLES[] = {
    "the old message of this post may still be online, `alerts` says what to do",
    "no place is set for this post, `route_ids_set` sets one",
    "this channel is switched off in its settings",
    "this channel is stopped, `alerts` says why",
    "publishing is switched off",
    "this channel is not posted through its API, so somebody has to put it up there",
};

static int32_t stands_kit_obstacle(const char *text, const char *label) {
    const char *line = strstr(text, label);
    const char *end;
    if (line == NULL) return -1;
    end = strchr(line + 1, '\n');
    for (uint32_t idx = 0u; idx < sizeof OBSTACLES / sizeof OBSTACLES[0]; idx++) {
        const char *hit = strstr(line, OBSTACLES[idx]);
        if (hit != NULL && (end == NULL || hit < end)) return (int32_t)idx;
    }
    return -1;
}

static void stands_kit_render_both(ctest_t *test, posting_view_show_kit_case which, uint32_t *matched) {
    posts_entry *entry;
    posting_content_post *held;
    int32_t after_idx;
    int32_t stand_idx;
    CHECK(test, posting_view_show_kit_open(&stands_kit_bench));
    posting_view_show_kit_seed(which);
    entry = &posting_view_bench_posts()->entries[0];
    held = &posting_view_bench_content()->posts[0];
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    CHECK(test, posting_view_show_kit_render(&stands_kit_bench, which));
    strncpy(stands_kit_draft, stands_kit_bench.rendered, sizeof stands_kit_draft - 1u);
    stands_kit_draft[sizeof stands_kit_draft - 1u] = '\0';
    after_idx = stands_kit_obstacle(stands_kit_draft, "\nafter approve: ");
    if (after_idx < 0) return;
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    entry->due_utc = POSTING_VIEW_SHOW_KIT_NOW + 3600;
    CHECK(test, posting_content_kit_approve(posting_view_bench_content(), entry->post_id));
    held->state = POSTING_BOOK_POST_SCHEDULED;
    CHECK(test, posting_view_show_kit_render(&stands_kit_bench, which));
    strncpy(stands_kit_planned, stands_kit_bench.rendered, sizeof stands_kit_planned - 1u);
    stands_kit_planned[sizeof stands_kit_planned - 1u] = '\0';
    stand_idx = stands_kit_obstacle(stands_kit_planned, "\nas things stand: ");
    CHECK_EQ_I64(test, stand_idx, after_idx);
    *matched += 1u;
}

static void t_draft_after_approve_matches_planned_stands_now(ctest_t *test) {
    uint32_t matched = 0u;
    for (uint32_t which = 0u; which < SHOW_KIT_COUNT; which++) {
        stands_kit_render_both(test, (posting_view_show_kit_case)which, &matched);
    }
    CHECK(test, matched >= 1u);
}

static void t_show_kit_channel_stopped_and_off_match_when_planned(ctest_t *test) {
    static const posting_view_show_kit_case CASES[2] = {SHOW_KIT_CHANNEL_STOPPED, SHOW_KIT_CHANNEL_OFF};
    static const int32_t EXPECTED[2] = {3, 4};
    for (uint32_t idx = 0u; idx < 2u; idx++) {
        int32_t stand_idx;
        CHECK(test, posting_view_show_kit_open(&stands_kit_bench));
        posting_view_show_kit_seed(CASES[idx]);
        posting_view_bench_pubs()->count = 0u;
        memset(posting_view_bench_content()->pubs, 0, sizeof posting_view_bench_content()->pubs[0]);
        posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_SHOW_KIT_NOW + 3600;
        CHECK(test, posting_view_show_kit_render(&stands_kit_bench, CASES[idx]));
        stand_idx = stands_kit_obstacle(stands_kit_bench.rendered, "\nas things stand: ");
        CHECK_EQ_I64(test, stand_idx, EXPECTED[idx]);
    }
}

CTEST_SUITE("posting_view_stands_now",
            {"draft_after_approve_matches_planned_stands_now", t_draft_after_approve_matches_planned_stands_now},
            {"show_kit_channel_stopped_and_off_match_when_planned", t_show_kit_channel_stopped_and_off_match_when_planned})
