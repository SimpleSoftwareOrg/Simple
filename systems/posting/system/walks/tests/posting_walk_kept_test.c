#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_kept.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

/* A story that goes on from kept memory ends with the same memory, byte for byte, as the same story played from an empty system. */
static void kept_same_end(ctest_t *test, const char *story, const char *beside) {
    const size_t start = walk_start_length(story);
    size_t played = 0;
    uint64_t fresh;
    walk_kept_drop();
    CHECK(test, walk_play(test, story));
    fresh = walk_kept_sum();
    CHECK(test, fresh != 0u);
    CHECK(test, walk_play(test, beside));
    CHECK(test, walk_kept_sum() != fresh);
    CHECK(test, walk_kept_back(story, start, &played));
    CHECK(test, played >= start && played + 1u == strlen(story));
    CHECK(test, walk_play(test, story));
    CHECK_EQ_U64(test, walk_kept_sum(), fresh);
}

static void t_kept_after_a_correction(ctest_t *test) { kept_same_end(test, "leaw", "leac"); }
static void t_kept_without_event(ctest_t *test) { kept_same_end(test, "nlea", "nlec"); }
static void t_kept_of_a_week(ctest_t *test) { kept_same_end(test, "Wlw", "Wls"); }
static void t_kept_with_a_restart(ctest_t *test) { kept_same_end(test, "lSe", "lSw"); }
static void t_kept_of_another_channel(ctest_t *test) { kept_same_end(test, "3lw", "3lk"); }

static void t_kept_other_start_is_not_taken(ctest_t *test) {
    size_t played = 0;
    walk_kept_drop();
    CHECK(test, walk_play(test, "l"));
    CHECK(test, walk_kept_back("lw", walk_start_length("lw"), &played));
    CHECK_EQ_U64(test, played, 0u);
    CHECK(test, !walk_kept_back("nl", walk_start_length("nl"), &played));
    CHECK(test, !walk_kept_back("l", walk_start_length("l"), &played));
}

CTEST_SUITE("posting_walk_kept",
            {"after_a_correction", t_kept_after_a_correction},
            {"without_event", t_kept_without_event},
            {"of_a_week", t_kept_of_a_week},
            {"with_a_restart", t_kept_with_a_restart},
            {"of_another_channel", t_kept_of_another_channel},
            {"other_start_is_not_taken", t_kept_other_start_is_not_taken})
