#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_content/tests/posting_content_story_kit.h"
#include "systems/posting/shared/posting_content/tests/posting_content_week_kit.h"

enum { KEPT_STEPS = 1500, KEPT_CASE_SEEDS = 2, KEPT_PLANT_SEEDS = 4 };

typedef struct kept_look {
    posting_book_kept_hash kept[STORY_KIT_POSTS];
    uint8_t had_event[STORY_KIT_POSTS];
    uint32_t matters[STORY_KIT_STEPS];
    uint32_t lost_row;
    uint32_t held;
    uint32_t dropped;
} kept_look;

static kept_look kept_seen;
static posting_content_approval kept_fresh;
static bool kept_has_hash;

static uint32_t kept_slot(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    story_kit_post_id(number, post_id);
    return pc_find_post(story_kit_state(), post_id);
}

static void kept_make_fresh(uint32_t slot) {
    const posting_content_post *post = &story_kit_state()->posts[slot];
    const posting_send_facts facts = pc_facts_of(story_kit_state(), post->channel);
    memset(&kept_fresh, 0, sizeof kept_fresh);
    kept_has_hash = posting_send_hash(&facts, post, &kept_fresh);
}

static bool kept_is_same(const posting_book_kept_hash *kept) {
    if (kept->state != (kept_has_hash ? POSTING_BOOK_KEPT_HASH : POSTING_BOOK_KEPT_NO_HASH)) return false;
    return memcmp(kept->hash, kept_fresh.hash, sizeof kept->hash) == 0 && memcmp(kept->around, kept_fresh.around, sizeof kept->around) == 0;
}

static bool kept_is_fresh(uint32_t slot, const posting_book_kept_hash *kept) {
    kept_make_fresh(slot);
    return kept_is_same(kept);
}

static bool kept_knows_event(uint32_t slot) {
    return pc_find_event(story_kit_state(), story_kit_state()->posts[slot].event_id) != PC_NO_SLOT;
}

static void kept_note(uint32_t number, uint32_t slot, story_kit_step step) {
    const posting_book_kept_hash *before = &kept_seen.kept[number];
    const bool knows_event = kept_knows_event(slot);
    kept_seen.held += 1u;
    if (before->state != POSTING_BOOK_KEPT_NOT && !kept_is_same(before)) {
        kept_seen.matters[step] += 1u;
        if (step != STORY_KIT_REMOVE && kept_seen.had_event[number] != 0 && !knows_event) kept_seen.lost_row += 1u;
    }
    kept_seen.kept[number] = story_kit_state()->posts[slot].kept;
    kept_seen.had_event[number] = knows_event ? 1u : 0u;
}

static uint32_t kept_wrong_after(story_kit_step step) {
    uint32_t wrong = 0;
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &story_kit_state()->posts[slot];
        const uint32_t number = story_kit_number(post->post_id);
        if (post->used == 0 || number >= STORY_KIT_POSTS) continue;
        if (post->has_approval == 0) {
            if (post->kept.state != POSTING_BOOK_KEPT_NOT) wrong += 1u;
            if (step == STORY_KIT_DROP && kept_seen.kept[number].state != POSTING_BOOK_KEPT_NOT) kept_seen.dropped += 1u;
            memset(&kept_seen.kept[number], 0, sizeof kept_seen.kept[number]);
            continue;
        }
        if (!kept_is_fresh(slot, &post->kept)) wrong += 1u;
        kept_note(number, slot, step);
    }
    return wrong;
}

static void kept_check_seeds(ctest_t *test, uint64_t first) {
    static const uint8_t must_matter[] = {STORY_KIT_EVENT, STORY_KIT_NAME, STORY_KIT_SLUG, STORY_KIT_EVENT_PICTURES, STORY_KIT_REMOVE,
                                          STORY_KIT_RULE, STORY_KIT_PLACE, STORY_KIT_CHANNEL, STORY_KIT_POST_PICTURES};
    memset(&kept_seen, 0, sizeof kept_seen);
    for (uint64_t seed = first; seed < first + KEPT_CASE_SEEDS; seed++) {
        story_kit_open(seed);
        posting_content_week_leave_seats(story_kit_state());
        memset(kept_seen.kept, 0, sizeof kept_seen.kept);
        for (uint32_t step = 0; step < KEPT_STEPS; step++) CHECK_EQ_U64(test, kept_wrong_after(story_kit_next()), 0);
    }
    CHECK(test, kept_seen.held > KEPT_STEPS);
    CHECK_EQ_U64(test, kept_seen.matters[STORY_KIT_OTHER], 0);
    CHECK_EQ_U64(test, kept_seen.matters[STORY_KIT_MESSAGE], 0);
    for (size_t index = 0; index < sizeof must_matter; index++) CHECK(test, kept_seen.matters[must_matter[index]] > 0);
    CHECK(test, kept_seen.lost_row > 0);
    CHECK(test, kept_seen.dropped > 0);
}

static void t_kept_is_fresh_seeds_1_and_2(ctest_t *test) { kept_check_seeds(test, 1u); }
static void t_kept_is_fresh_seeds_3_and_4(ctest_t *test) { kept_check_seeds(test, 3u); }
static void t_kept_is_fresh_seeds_5_and_6(ctest_t *test) { kept_check_seeds(test, 5u); }
static void t_kept_is_fresh_seeds_7_and_8(ctest_t *test) { kept_check_seeds(test, 7u); }

static uint32_t kept_plant(ctest_t *test, uint64_t seed) {
    uint32_t planted = 0;
    story_kit_open(seed);
    for (uint32_t step = 0; step < KEPT_STEPS; step++) {
        const uint32_t slot = kept_slot(story_kit_below(STORY_KIT_POSTS));
        posting_book_kept_hash old;
        if (slot != PC_NO_SLOT) old = story_kit_state()->posts[slot].kept;
        (void)story_kit_next();
        if (slot == PC_NO_SLOT || old.state == POSTING_BOOK_KEPT_NOT || kept_is_fresh(slot, &old)) continue;
        story_kit_state()->posts[slot].kept = old;
        CHECK(test, !kept_is_fresh(slot, &story_kit_state()->posts[slot].kept));
        pc_keep_hash(story_kit_state(), slot);
        planted += 1u;
    }
    return planted;
}

static void kept_plant_seeds(ctest_t *test, uint64_t first) {
    uint32_t planted = 0;
    for (uint64_t seed = first; seed < first + KEPT_PLANT_SEEDS; seed++) planted += kept_plant(test, seed);
    CHECK(test, planted > 0);
}

static void t_kept_missed_is_seen_seeds_1_to_4(ctest_t *test) { kept_plant_seeds(test, 1u); }
static void t_kept_missed_is_seen_seeds_5_to_8(ctest_t *test) { kept_plant_seeds(test, 5u); }

CTEST_SUITE("posting_content_kept",
            {"is_the_fresh_hash_after_every_record_seeds_1_and_2", t_kept_is_fresh_seeds_1_and_2},
            {"is_the_fresh_hash_after_every_record_seeds_3_and_4", t_kept_is_fresh_seeds_3_and_4},
            {"is_the_fresh_hash_after_every_record_seeds_5_and_6", t_kept_is_fresh_seeds_5_and_6},
            {"is_the_fresh_hash_after_every_record_seeds_7_and_8", t_kept_is_fresh_seeds_7_and_8},
            {"a_missed_record_is_seen_seeds_1_to_4", t_kept_missed_is_seen_seeds_1_to_4},
            {"a_missed_record_is_seen_seeds_5_to_8", t_kept_missed_is_seen_seeds_5_to_8})
