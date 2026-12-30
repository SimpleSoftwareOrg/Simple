#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

__attribute__((noinline)) static bool check_draft_move(uint8_t state, uint8_t actor, bool expected) {
    posts_draft_req req = test_draft_req(1, 2, actor, "Edited text");
    static editorial_post_drafted fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    if (posts_edit(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.revision == 2 : rej.reason == 6;
}

static bool check_stale_move(uint8_t state, uint8_t actor, bool expected) {
    posts_stale_req req = test_stale_req(1, 1, actor, 1);
    editorial_post_stale fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    if (posts_mark_stale(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.reason == 1 : rej.reason == 6;
}

static bool check_approve_move(uint8_t state, uint8_t actor, bool expected) {
    posts_approve_req req;
    editorial_post_approved fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    req = test_approve_req(1, 1, 9, 0);
    req.actor = actor;
    if (posts_approve(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.person == 9 : rej.reason == 6;
}

static bool check_reject_move(uint8_t state, uint8_t actor, bool expected) {
    posts_reject_req req = test_reject_req(1, 1, actor, "no");
    editorial_post_rejected fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    if (posts_reject(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.reason == 1 : rej.reason == 6;
}

static bool check_withdraw_move(uint8_t state, uint8_t actor, bool expected) {
    posts_withdraw_req req = test_withdraw_req(1, 1, actor, "done");
    editorial_post_withdrawn fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    if (posts_withdraw(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.actor == actor : rej.reason == 6;
}

static bool check_schedule_move(uint8_t state, uint8_t actor, bool expected) {
    posts_schedule_req req = test_schedule_req(1, 1, actor, 1800009000);
    editorial_post_scheduled fact;
    editorial_rejected rej;
    test_reset();
    if (!test_seed_state(1, state, 1000, 1)) return false;
    if (posts_schedule(&test_state, &req, &fact, &rej) != expected) return false;
    return expected ? fact.due_utc == 1800009000 : rej.reason == 6;
}

static posts_draft_req tr_draft_one;
static posts_draft_req tr_draft_two;
static editorial_post_drafted tr_out_draft;
static editorial_rejected tr_out_rej;

static void t_create_allowed_for_system_and_person(ctest_t *test) {
    tr_draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Auto");
    tr_draft_two = test_draft_req(2, 1, POSTS_ACTOR_PERSON, "Manual");
    test_reset();
    CHECK(test, posts_create(&test_state, &tr_draft_one, &tr_out_draft, &tr_out_rej));
    CHECK(test, posts_create(&test_state, &tr_draft_two, &tr_out_draft, &tr_out_rej));
}

static void t_create_refused_for_worker_and_duplicate(ctest_t *test) {
    tr_draft_one = test_draft_req(1, 1, POSTS_ACTOR_WORKER, "Bot");
    tr_draft_two = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "Dup");
    test_reset();
    CHECK(test, !posts_create(&test_state, &tr_draft_one, &tr_out_draft, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, test_fold_draft(&tr_draft_two, 1000, 1));
    CHECK(test, !posts_create(&test_state, &tr_draft_two, &tr_out_draft, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
}

static void t_draft_edit_from_draft_stale_rejected(ctest_t *test) {
    CHECK(test, check_draft_move(1, 1, true));
    CHECK(test, check_draft_move(1, 2, true));
    CHECK(test, check_draft_move(2, 1, true));
    CHECK(test, check_draft_move(2, 2, true));
    CHECK(test, check_draft_move(5, 1, true));
    CHECK(test, check_draft_move(5, 2, true));
}

static void t_draft_edit_from_withdrawn_person_only(ctest_t *test) {
    CHECK(test, check_draft_move(6, 2, true));
    CHECK(test, check_draft_move(6, 1, false));
    CHECK(test, check_draft_move(6, 3, false));
}

static void t_draft_edit_refused_from_approved_and_scheduled(ctest_t *test) {
    CHECK(test, check_draft_move(3, 1, false));
    CHECK(test, check_draft_move(3, 2, false));
    CHECK(test, check_draft_move(3, 3, false));
    CHECK(test, check_draft_move(4, 1, false));
    CHECK(test, check_draft_move(4, 2, false));
    CHECK(test, check_draft_move(4, 3, false));
}

static void t_stale_allowed_from_draft_approved_scheduled_system_only(ctest_t *test) {
    CHECK(test, check_stale_move(1, 1, true));
    CHECK(test, check_stale_move(3, 1, true));
    CHECK(test, check_stale_move(4, 1, true));
    CHECK(test, check_stale_move(1, 2, false));
    CHECK(test, check_stale_move(3, 2, false));
    CHECK(test, check_stale_move(4, 2, false));
}

static void t_stale_refused_from_stale_rejected_withdrawn_and_worker(ctest_t *test) {
    CHECK(test, check_stale_move(2, 1, false));
    CHECK(test, check_stale_move(5, 1, false));
    CHECK(test, check_stale_move(6, 1, false));
    CHECK(test, check_stale_move(1, 3, false));
    CHECK(test, check_stale_move(3, 3, false));
    CHECK(test, check_stale_move(4, 3, false));
}

static void t_approve_allowed_draft_person_only(ctest_t *test) {
    CHECK(test, check_approve_move(1, 2, true));
    CHECK(test, check_approve_move(1, 1, false));
    CHECK(test, check_approve_move(1, 3, false));
}

static void t_approve_refused_from_other_states(ctest_t *test) {
    CHECK(test, check_approve_move(2, 2, false));
    CHECK(test, check_approve_move(3, 2, false));
    CHECK(test, check_approve_move(4, 2, false));
    CHECK(test, check_approve_move(5, 2, false));
    CHECK(test, check_approve_move(6, 2, false));
}

static void t_reject_allowed_from_draft_only(ctest_t *test) {
    CHECK(test, check_reject_move(1, 1, true));
    CHECK(test, check_reject_move(1, 2, true));
    CHECK(test, check_reject_move(1, 3, false));
    CHECK(test, check_reject_move(2, 2, false));
    CHECK(test, check_reject_move(3, 2, false));
    CHECK(test, check_reject_move(4, 2, false));
    CHECK(test, check_reject_move(5, 2, false));
    CHECK(test, check_reject_move(6, 2, false));
}

static void t_withdraw_allowed_from_draft_stale_approved_scheduled(ctest_t *test) {
    CHECK(test, check_withdraw_move(1, 1, true));
    CHECK(test, check_withdraw_move(1, 2, true));
    CHECK(test, check_withdraw_move(2, 1, true));
    CHECK(test, check_withdraw_move(2, 2, true));
    CHECK(test, check_withdraw_move(3, 1, true));
    CHECK(test, check_withdraw_move(3, 2, true));
    CHECK(test, check_withdraw_move(4, 1, true));
    CHECK(test, check_withdraw_move(4, 2, true));
}

static void t_withdraw_allowed_from_rejected(ctest_t *test) {
    CHECK(test, check_withdraw_move(5, 1, true));
    CHECK(test, check_withdraw_move(5, 2, true));
}

static void t_withdraw_refused_from_withdrawn_and_worker(ctest_t *test) {
    CHECK(test, check_withdraw_move(6, 2, false));
    CHECK(test, check_withdraw_move(1, 3, false));
    CHECK(test, check_withdraw_move(2, 3, false));
    CHECK(test, check_withdraw_move(3, 3, false));
    CHECK(test, check_withdraw_move(4, 3, false));
    CHECK(test, check_withdraw_move(5, 3, false));
}

static void t_schedule_allowed_from_approved_and_reschedule_person(ctest_t *test) {
    CHECK(test, check_schedule_move(3, 1, true));
    CHECK(test, check_schedule_move(3, 2, true));
    CHECK(test, check_schedule_move(4, 2, true));
    CHECK(test, check_schedule_move(4, 1, false));
    CHECK(test, check_schedule_move(3, 3, false));
    CHECK(test, check_schedule_move(4, 3, false));
}

static void t_schedule_refused_from_draft_stale_rejected_withdrawn(ctest_t *test) {
    CHECK(test, check_schedule_move(1, 2, false));
    CHECK(test, check_schedule_move(2, 2, false));
    CHECK(test, check_schedule_move(5, 2, false));
    CHECK(test, check_schedule_move(6, 2, false));
}

static posts_approve_req miss_app;
static posts_reject_req miss_rej;
static posts_withdraw_req miss_wdr;
static posts_stale_req miss_stl;
static posts_schedule_req miss_sch;
static editorial_post_approved miss_out_app;
static editorial_post_rejected miss_out_rej;
static editorial_post_withdrawn miss_out_wdr;
static editorial_post_stale miss_out_stl;
static editorial_post_scheduled miss_out_sch;

static void t_missing_post_refuses_every_transition(ctest_t *test) {
    tr_draft_one = test_draft_req(9, 2, POSTS_ACTOR_PERSON, "Nope");
    miss_app = test_approve_req(9, 1, 7, 0);
    miss_rej = test_reject_req(9, 1, POSTS_ACTOR_PERSON, "no");
    miss_wdr = test_withdraw_req(9, 1, POSTS_ACTOR_PERSON, "no");
    miss_stl = test_stale_req(9, 1, POSTS_ACTOR_SYSTEM, 1);
    miss_sch = test_schedule_req(9, 1, POSTS_ACTOR_PERSON, 100);
    test_reset();
    CHECK(test, !posts_edit(&test_state, &tr_draft_one, &tr_out_draft, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, !posts_approve(&test_state, &miss_app, &miss_out_app, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, !posts_reject(&test_state, &miss_rej, &miss_out_rej, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, !posts_withdraw(&test_state, &miss_wdr, &miss_out_wdr, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, !posts_mark_stale(&test_state, &miss_stl, &miss_out_stl, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
    CHECK(test, !posts_schedule(&test_state, &miss_sch, &miss_out_sch, &tr_out_rej));
    CHECK_EQ_U64(test, tr_out_rej.reason, 6);
}

static void t_an_approved_text_stays_wanted_until_a_withdrawal(ctest_t *test) {
    for (uint8_t state = EDITORIAL_POST_DRAFT; state <= EDITORIAL_POST_WITHDRAWN_STATE; state++) {
        const bool is_wanted = state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
        test_reset();
        CHECK(test, test_seed_state(1, state, 1000, 1));
        CHECK_EQ_U64(test, posts_wish_beside(&test_state.entries[0], 0), is_wanted ? POSTS_WISH_NEWER : POSTS_WISH_NONE);
        CHECK_EQ_U64(test, posts_wish_beside(&test_state.entries[0], 1), is_wanted ? POSTS_WISH_SAME : POSTS_WISH_NONE);
    }
    CHECK_EQ_U64(test, posts_wish_beside(NULL, 0), POSTS_WISH_NONE);
}

static void check_wish(ctest_t *test, posts_wish beside_nothing, posts_wish beside_first) {
    CHECK_EQ_U64(test, posts_wish_beside(&test_state.entries[0], 0), beside_nothing);
    CHECK_EQ_U64(test, posts_wish_beside(&test_state.entries[0], 1), beside_first);
}

static void t_a_later_text_leaves_the_approved_one_wanted(ctest_t *test) {
    posts_stale_req stale = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, EDITORIAL_STALE_EVENT_CHANGED);
    test_reset();
    tr_draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "Later");
    miss_rej = test_reject_req(1, 2, POSTS_ACTOR_PERSON, "");
    miss_wdr = test_withdraw_req(1, 2, POSTS_ACTOR_PERSON, "");
    CHECK(test, test_seed_state(1, EDITORIAL_POST_APPROVED_STATE, 1000, 1));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, 9));
    check_wish(test, POSTS_WISH_NEWER, POSTS_WISH_SAME);
    CHECK(test, test_fold_draft(&tr_draft_one, 2000, 10));
    check_wish(test, POSTS_WISH_NEWER, POSTS_WISH_SAME);
    CHECK(test, test_fold_note(EDITORIAL_POST_REJECTED, &miss_rej.fact, sizeof miss_rej.fact, ""));
    check_wish(test, POSTS_WISH_NEWER, POSTS_WISH_SAME);
    CHECK(test, test_fold_note(EDITORIAL_POST_WITHDRAWN, &miss_wdr.fact, sizeof miss_wdr.fact, ""));
    check_wish(test, POSTS_WISH_NONE, POSTS_WISH_NONE);
}

static bool stale_folds(uint8_t state, uint8_t reason) {
    posts_stale_req req = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, reason);
    test_reset();
    return test_seed_state(1, state, 1000, 1) && test_fold_fixed(EDITORIAL_POST_STALE, &req.fact, sizeof req.fact, 9);
}

static void t_a_log_with_a_persons_edit_of_a_live_post_is_read(ctest_t *test) {
    posts_approve_req approve;
    tr_draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "A person wrote this");
    CHECK(test, stale_folds(EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_STALE_PERSON_EDITS));
    CHECK_EQ_U64(test, test_state.entries[0].state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, test_fold_draft(&tr_draft_one, 2000, 10));
    approve = test_approve_req(1, 2, 7, 0);
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &approve.fact, sizeof approve.fact, 11));
    CHECK_EQ_U64(test, test_state.entries[0].state, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, test_state.entries[0].revision, 2);
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_a_stale_reason_without_a_meaning_is_not_read(ctest_t *test) {
    CHECK(test, !stale_folds(EDITORIAL_POST_APPROVED_STATE, 0));
    CHECK(test, !stale_folds(EDITORIAL_POST_APPROVED_STATE, EDITORIAL_STALE_PERSON_EDITS + 1));
    CHECK_EQ_U64(test, test_state.entries[0].state, EDITORIAL_POST_APPROVED_STATE);
}

static void t_nobody_writes_the_reason_of_a_persons_edit_yet(ctest_t *test) {
    posts_stale_req req = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, EDITORIAL_STALE_PERSON_EDITS);
    test_reset();
    CHECK(test, test_seed_state(1, EDITORIAL_POST_SCHEDULED_STATE, 1000, 1));
    CHECK(test, !posts_mark_stale(&test_state, &req, &miss_out_stl, &tr_out_rej));
}

CTEST_SUITE("posts_transition",
            {"create_allowed_for_system_and_person", t_create_allowed_for_system_and_person},
            {"create_refused_for_worker_and_duplicate", t_create_refused_for_worker_and_duplicate},
            {"draft_edit_from_draft_stale_rejected", t_draft_edit_from_draft_stale_rejected},
            {"draft_edit_from_withdrawn_person_only", t_draft_edit_from_withdrawn_person_only},
            {"draft_edit_refused_from_approved_and_scheduled", t_draft_edit_refused_from_approved_and_scheduled},
            {"stale_allowed_from_draft_approved_scheduled_system_only",
             t_stale_allowed_from_draft_approved_scheduled_system_only},
            {"stale_refused_from_stale_rejected_withdrawn_and_worker",
             t_stale_refused_from_stale_rejected_withdrawn_and_worker},
            {"approve_allowed_draft_person_only", t_approve_allowed_draft_person_only},
            {"approve_refused_from_other_states", t_approve_refused_from_other_states},
            {"reject_allowed_from_draft_only", t_reject_allowed_from_draft_only},
            {"withdraw_allowed_from_draft_stale_approved_scheduled",
             t_withdraw_allowed_from_draft_stale_approved_scheduled},
            {"withdraw_allowed_from_rejected", t_withdraw_allowed_from_rejected},
            {"withdraw_refused_from_withdrawn_and_worker",
             t_withdraw_refused_from_withdrawn_and_worker},
            {"schedule_allowed_from_approved_and_reschedule_person",
             t_schedule_allowed_from_approved_and_reschedule_person},
            {"schedule_refused_from_draft_stale_rejected_withdrawn",
             t_schedule_refused_from_draft_stale_rejected_withdrawn},
            {"missing_post_refuses_every_transition", t_missing_post_refuses_every_transition},
            {"a_log_with_a_persons_edit_of_a_live_post_is_read", t_a_log_with_a_persons_edit_of_a_live_post_is_read},
            {"a_stale_reason_without_a_meaning_is_not_read", t_a_stale_reason_without_a_meaning_is_not_read},
            {"nobody_writes_the_reason_of_a_persons_edit_yet", t_nobody_writes_the_reason_of_a_persons_edit_yet},
            {"an_approved_text_stays_wanted_until_a_withdrawal", t_an_approved_text_stays_wanted_until_a_withdrawal},
            {"a_later_text_leaves_the_approved_one_wanted", t_a_later_text_leaves_the_approved_one_wanted})
