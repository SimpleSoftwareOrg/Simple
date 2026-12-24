#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_watch/approval_watch.h"
#include "systems/posting/shared/posting_content/tests/posting_content_story_kit.h"

enum { STORIES_SEEDS = 4, STORIES_STEPS = 600 };

typedef struct stories_list {
    approval_watch_finding found[STORY_KIT_POSTS];
    uint32_t count;
} stories_list;

static stories_list stories_glanced;
static stories_list stories_fresh;
static uint8_t stories_kept[POSTING_CONTENT_POSTS_CAP];

static void stories_look(stories_list *list) {
    approval_watch_walk walk = {.now_utc = STORY_KIT_START};
    memset(list, 0, sizeof *list);
    while (list->count < STORY_KIT_POSTS && approval_watch_next(story_kit_state(), &walk, &list->found[list->count])) list->count += 1u;
}

static void stories_forget_hashes(void) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        stories_kept[slot] = story_kit_state()->posts[slot].kept.state;
        story_kit_state()->posts[slot].kept.state = POSTING_BOOK_KEPT_NOT;
    }
}

static void stories_give_back(void) {
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) story_kit_state()->posts[slot].kept.state = stories_kept[slot];
}

static uint32_t stories_waiting(void) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &story_kit_state()->posts[slot];
        if (post->used != 0 && post->has_approval != 0) count += 1u;
    }
    return count;
}

static void t_stories_a_glance_finds_what_a_full_look_finds(ctest_t *test) {
    uint32_t findings = 0;
    uint32_t quiet = 0;
    for (uint64_t seed = 21; seed < 21 + STORIES_SEEDS; seed++) {
        story_kit_open(seed);
        for (uint32_t step = 0; step < STORIES_STEPS; step++) {
            (void)story_kit_next();
            stories_look(&stories_glanced);
            stories_forget_hashes();
            stories_look(&stories_fresh);
            stories_give_back();
            CHECK_EQ_U64(test, stories_glanced.count, stories_fresh.count);
            CHECK_EQ_MEM(test, stories_glanced.found, stories_glanced.count * sizeof stories_glanced.found[0], stories_fresh.found,
                         stories_fresh.count * sizeof stories_fresh.found[0]);
            findings += stories_fresh.count;
            quiet += stories_waiting() - stories_fresh.count;
        }
    }
    CHECK(test, findings > STORIES_STEPS);
    CHECK(test, quiet > STORIES_STEPS);
}

CTEST_SUITE("approval_watch_story", {"a_glance_finds_what_a_full_look_finds", t_stories_a_glance_finds_what_a_full_look_finds})
