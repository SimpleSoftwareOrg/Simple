#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { MOVES_EVENTS = 8, MOVES_TEXTS = 4 };

typedef struct moves_event {
    uint8_t why;
    uint8_t phase;
} moves_event;

static const moves_event EVENTS[MOVES_EVENTS] = {
    {POSTING_APPROVAL_OK, POSTING_PHASE_AHEAD}, {POSTING_APPROVAL_EVENT_MOVED, POSTING_PHASE_AHEAD},
    {POSTING_APPROVAL_EVENT_NOT_PUBLIC, POSTING_PHASE_AHEAD}, {POSTING_APPROVAL_OK, POSTING_PHASE_BEGUN},
    {POSTING_APPROVAL_OK, POSTING_PHASE_OVER}, {POSTING_APPROVAL_EVENT_GONE, POSTING_PHASE_AHEAD},
    {POSTING_APPROVAL_EVENT_CANCELLED, POSTING_PHASE_AHEAD}, {POSTING_APPROVAL_EVENT_MOVED, POSTING_PHASE_BEGUN}
};

static uint8_t moves_step(uint32_t text, const moves_event *event, uint8_t corrects) {
    static const uint8_t STATES[MOVES_TEXTS] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_STALE_STATE,
                                                EDITORIAL_POST_STALE_STATE};
    const posting_content_approval found = {.event_why = event->why, .phase = event->phase, .edits_live = corrects,
                                            .approve_again = text == 2u ? 1u : 0u};
    return (uint8_t)post_moves_named(&found, STATES[text]);
}

static void t_a_new_post_goes_out_only_before_the_start_of_a_public_event(ctest_t *test) {
    static const uint8_t STEPS[MOVES_TEXTS][MOVES_EVENTS] = {
        {POST_MOVES_APPROVE, POST_MOVES_EDIT, POST_MOVES_PUBLISH_EVENT, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW},
        {POST_MOVES_SCHEDULE, POST_MOVES_WRITE_AGAIN, POST_MOVES_PUBLISH_EVENT, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW},
        {POST_MOVES_APPROVE, POST_MOVES_EDIT, POST_MOVES_PUBLISH_EVENT, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW},
        {POST_MOVES_EDIT, POST_MOVES_EDIT, POST_MOVES_PUBLISH_EVENT, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW}};
    for (uint32_t text = 0; text < MOVES_TEXTS; text++) {
        for (uint32_t event = 0; event < MOVES_EVENTS; event++) CHECK_EQ_U64(test, moves_step(text, &EVENTS[event], 0u), STEPS[text][event]);
    }
}

static void t_a_correction_goes_out_until_the_event_is_over(ctest_t *test) {
    static const uint8_t STEPS[MOVES_TEXTS][MOVES_EVENTS] = {
        {POST_MOVES_APPROVE, POST_MOVES_EDIT, POST_MOVES_APPROVE, POST_MOVES_APPROVE, POST_MOVES_REJECT, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_EDIT},
        {POST_MOVES_SCHEDULE, POST_MOVES_WRITE_AGAIN, POST_MOVES_SCHEDULE, POST_MOVES_SCHEDULE, POST_MOVES_LEAVE, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_WRITE_AGAIN},
        {POST_MOVES_APPROVE, POST_MOVES_EDIT, POST_MOVES_APPROVE, POST_MOVES_APPROVE, POST_MOVES_LEAVE, POST_MOVES_WITHDRAW,
         POST_MOVES_WITHDRAW, POST_MOVES_EDIT},
        {POST_MOVES_EDIT, POST_MOVES_EDIT, POST_MOVES_EDIT, POST_MOVES_EDIT, POST_MOVES_LEAVE, POST_MOVES_WITHDRAW, POST_MOVES_WITHDRAW,
         POST_MOVES_EDIT}};
    for (uint32_t text = 0; text < MOVES_TEXTS; text++) {
        for (uint32_t event = 0; event < MOVES_EVENTS; event++) CHECK_EQ_U64(test, moves_step(text, &EVENTS[event], 1u), STEPS[text][event]);
    }
}

static void t_a_draft_beside_a_live_post_is_rejected_and_the_post_stays(ctest_t *test) {
    static const uint8_t PHASES[2] = {POSTING_PHASE_BEGUN, POSTING_PHASE_OVER};
    posting_content_approval found = {.older_live = 1u};
    for (uint32_t index = 0; index < 2u; index++) {
        found.phase = PHASES[index];
        CHECK(test, post_moves_is_online(&found));
        CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_DRAFT), POST_MOVES_REJECT);
        CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_APPROVED_STATE), POST_MOVES_LEAVE);
    }
    found.phase = POSTING_PHASE_AHEAD;
    found.event_why = POSTING_APPROVAL_EVENT_CANCELLED;
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_DRAFT), POST_MOVES_WITHDRAW);
    found.event_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_DRAFT), POST_MOVES_PUBLISH_EVENT);
}

static void t_a_new_text_waits_until_the_old_post_is_taken_down(ctest_t *test) {
    static const uint8_t STATES[3] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_STALE_STATE};
    static const uint8_t WHYS[2] = {POSTING_APPROVAL_OK, POSTING_APPROVAL_EVENT_MOVED};
    for (uint32_t index = 0; index < 6u; index++) {
        const posting_content_approval found = {.older_live = 1u, .event_why = WHYS[index / 3u], .phase = POSTING_PHASE_AHEAD};
        CHECK_EQ_U64(test, post_moves_named(&found, STATES[index % 3u]), POST_MOVES_REPLACE);
    }
}

static void t_a_text_beside_a_leaving_post_takes_its_own_steps(ctest_t *test) {
    const posting_content_approval found = {.older_live = POSTING_CONTENT_LIVE_LEAVING, .phase = POSTING_PHASE_AHEAD};
    CHECK(test, !post_moves_is_online(&found));
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_DRAFT), POST_MOVES_APPROVE);
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_APPROVED_STATE), POST_MOVES_SCHEDULE);
}

static void t_a_live_text_is_corrected_where_the_channel_can(ctest_t *test) {
    posting_content_approval found = {.is_live = 1u, .can_edit = 1u, .event_why = POSTING_APPROVAL_EVENT_MOVED, .phase = POSTING_PHASE_BEGUN};
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_STALE_STATE), POST_MOVES_EDIT);
    found.can_edit = 0u;
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_STALE_STATE), POST_MOVES_LEAVE);
    found.phase = POSTING_PHASE_AHEAD;
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_STALE_STATE), POST_MOVES_REPLACE);
}

static void t_a_post_no_rule_sends_is_written_with_compose(ctest_t *test) {
    const posting_content_approval found = {.route_why = POSTING_APPROVAL_NO_ROUTE, .approve_again = 1u};
    CHECK_EQ_U64(test, post_moves_named(&found, EDITORIAL_POST_STALE_STATE), POST_MOVES_COMPOSE);
}

CTEST_SUITE("post_moves", {"a_new_post_goes_out_only_before_the_start_of_a_public_event",
                           t_a_new_post_goes_out_only_before_the_start_of_a_public_event},
            {"a_correction_goes_out_until_the_event_is_over", t_a_correction_goes_out_until_the_event_is_over},
            {"a_draft_beside_a_live_post_is_rejected_and_the_post_stays", t_a_draft_beside_a_live_post_is_rejected_and_the_post_stays},
            {"a_new_text_waits_until_the_old_post_is_taken_down", t_a_new_text_waits_until_the_old_post_is_taken_down},
            {"a_text_beside_a_leaving_post_takes_its_own_steps", t_a_text_beside_a_leaving_post_takes_its_own_steps},
            {"a_live_text_is_corrected_where_the_channel_can", t_a_live_text_is_corrected_where_the_channel_can},
            {"a_post_no_rule_sends_is_written_with_compose", t_a_post_no_rule_sends_is_written_with_compose})
