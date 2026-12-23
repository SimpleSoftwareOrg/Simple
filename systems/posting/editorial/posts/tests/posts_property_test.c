#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

enum { PROP_STEPS = 400, PROP_POSTS = 6, PROP_OPS = 7 };

static uint64_t next_rand(uint64_t *seed) {
    uint64_t value = *seed;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *seed = value;
    return value;
}

static bool invariant_holds(void) {
    for (size_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &test_state.entries[slot];
        posts_content_ref ref;
        uint8_t digest[EDITORIAL_HASH_BYTES];
        if (entry->state != 3 && entry->state != 4) continue;
        if (entry->approver == 0) return false;
        memset(&ref, 0, sizeof ref);
        ref.text = test_state.texts[slot];
        ref.text_bytes = entry->text_bytes;
        ref.image_count = entry->image_count;
        ref.images = entry->images;
        ref.lang[0] = entry->lang[0];
        ref.lang[1] = entry->lang[1];
        if (!posts_content_hash(&ref, digest)) return false;
        if (entry->hash_version != POSTS_HASH_V3) return false;
        if (!posting_approval_covers_content(entry->approved_hash, digest)) return false;
    }
    return true;
}

static posts_draft_req prop_draft;
static editorial_post_drafted prop_out_draft;
static editorial_rejected prop_out_rej;

static void step_draft(uint32_t post_num, uint8_t actor, uint64_t roll, uint64_t seq) {
    static const char *const samples[] = {"Opening", "Lineup", "Doors at nine", "Final call"};
    uint8_t post_id[16];
    const posts_entry *entry;
    test_make_id(post_id, 0xA0, post_num);
    entry = posts_find(&test_state, post_id);
    prop_draft = test_draft_req(post_num, entry == NULL ? 1 : entry->revision + 1u, actor, samples[roll % 4u]);
    if (entry == NULL) {
        if (posts_create(&test_state, &prop_draft, &prop_out_draft, &prop_out_rej)) {
            (void)test_fold_draft(&prop_draft, (int64_t)seq * 100, seq);
        }
        return;
    }
    if (posts_edit(&test_state, &prop_draft, &prop_out_draft, &prop_out_rej)) {
        (void)test_fold_draft(&prop_draft, (int64_t)seq * 100, seq);
    }
}

static void step_approve(uint32_t post_num, uint8_t actor, uint64_t roll, uint64_t seq) {
    posts_approve_req req = test_approve_req(post_num, 1, (uint32_t)(roll % 5u), 0);
    uint8_t post_id[16];
    const posts_entry *entry;
    editorial_post_approved fact;
    editorial_rejected rej;
    test_make_id(post_id, 0xA0, post_num);
    entry = posts_find(&test_state, post_id);
    if (entry != NULL) req.fact.revision = entry->revision;
    if (entry != NULL && (roll % 3u) == 0u) req.fact.content_hash[0] = (uint8_t)(req.fact.content_hash[0] ^ 1u);
    req.cut_mask = (roll % 5u) == 0u ? 1 : 0;
    req.actor = actor;
    if (posts_approve(&test_state, &req, &fact, &rej)) {
        (void)test_fold_fixed(EDITORIAL_POST_APPROVED, &fact, sizeof fact, seq);
    }
}

static void step_note_op(uint32_t post_num, uint8_t actor, uint32_t rev, uint64_t op_code) {
    editorial_rejected rej;
    if (op_code == 3) {
        posts_reject_req req = test_reject_req(post_num, rev, actor, "nope");
        editorial_post_rejected fact;
        if (posts_reject(&test_state, &req, &fact, &rej)) {
            (void)test_fold_note(EDITORIAL_POST_REJECTED, &fact, sizeof fact, req.note);
        }
        return;
    }
    posts_withdraw_req req = test_withdraw_req(post_num, rev, actor, "gone");
    editorial_post_withdrawn fact;
    if (posts_withdraw(&test_state, &req, &fact, &rej)) {
        (void)test_fold_note(EDITORIAL_POST_WITHDRAWN, &fact, sizeof fact, req.note);
    }
}

static void step_other(uint32_t post_num, uint8_t actor, uint64_t op_code, uint64_t seq) {
    uint8_t post_id[16];
    const posts_entry *entry;
    uint32_t rev = 1;
    editorial_rejected rej;
    test_make_id(post_id, 0xA0, post_num);
    entry = posts_find(&test_state, post_id);
    if (entry != NULL) rev = entry->revision;
    if (op_code == 2) {
        posts_stale_req req = test_stale_req(post_num, rev, actor, 1);
        editorial_post_stale fact;
        if (posts_mark_stale(&test_state, &req, &fact, &rej)) {
            (void)test_fold_fixed(EDITORIAL_POST_STALE, &fact, sizeof fact, seq);
        }
    } else if (op_code == 3 || op_code == 4) {
        step_note_op(post_num, actor, rev, op_code);
    } else {
        posts_schedule_req req = test_schedule_req(post_num, rev, actor, 1800000000 + (int64_t)seq);
        editorial_post_scheduled fact;
        if (posts_schedule(&test_state, &req, &fact, &rej)) {
            (void)test_fold_fixed(EDITORIAL_POST_SCHEDULED, &fact, sizeof fact, seq);
        }
    }
}

static void t_approved_or_scheduled_always_matches_approved_hash(ctest_t *test) {
    uint64_t seed = 0x9E3779B97F4A7C15ULL;
    test_reset();
    for (uint64_t step = 1; step <= PROP_STEPS; step++) {
        uint64_t roll = next_rand(&seed);
        uint32_t post_num = (uint32_t)(roll % PROP_POSTS) + 1u;
        uint8_t actor = (uint8_t)((roll / 7u) % 3u) + 1u;
        uint64_t op_code = (roll / 29u) % PROP_OPS;
        if (op_code == 0 || op_code == 6) step_draft(post_num, actor, roll, step);
        else if (op_code == 1) step_approve(post_num, actor, roll, step);
        else step_other(post_num, actor, op_code, step);
        CHECK(test, invariant_holds());
    }
}

CTEST_SUITE("posts_property",
            {"approved_or_scheduled_always_matches_approved_hash",
             t_approved_or_scheduled_always_matches_approved_hash})
