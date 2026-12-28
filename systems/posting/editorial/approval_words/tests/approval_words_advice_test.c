#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static char advice_test_room[2 * APPROVAL_WORDS_MAX];
static posting_content_state advice_test_content;

static bool advice_test_says(const posting_content_approval *found, uint8_t state, uint8_t why,
                             const char *expected) {
    posting_view_buf buf = {.data = advice_test_room, .cap = sizeof advice_test_room - 1u};
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    approval_words_case item = {.lead = "Not planned: ", .post_id = post_id, .content = &advice_test_content, .found = found,
                                .why = why, .state = state};
    memset(advice_test_room, 0, sizeof advice_test_room);
    approval_words_say(&buf, &item);
    return strstr(advice_test_room, expected) != NULL;
}

static void t_hidden_event_publishes_before_schedule(ctest_t *test) {
    static const posting_content_approval found = {.event_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC, .phase = POSTING_PHASE_AHEAD};
    CHECK(test, advice_test_says(&found, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED,
                                 " Publish the event in the calendar first; then call edit, then approve, then schedule."));
}

static void t_event_over_and_begun_say_nothing_to_do(ctest_t *test) {
    static const posting_content_approval over = {.phase = POSTING_PHASE_OVER};
    static const posting_content_approval hidden_over = {.event_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC, .phase = POSTING_PHASE_OVER};
    static const posting_content_approval begun = {.phase = POSTING_PHASE_BEGUN};
    CHECK(test, advice_test_says(&over, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED,
                                 " The event is over, nothing to do."));
    CHECK(test, advice_test_says(&hidden_over, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_EVENT_NOT_PUBLIC,
                                 " The event is over, nothing to do."));
    CHECK(test, advice_test_says(&begun, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_EVENT_MOVED,
                                 " The event has begun, so nothing can go out for it any more."));
}

static void t_event_over_keeps_the_step_for_a_message_still_online(ctest_t *test) {
    static const posting_content_approval live = {.phase = POSTING_PHASE_OVER, .is_live = 1};
    static const posting_content_approval older = {.phase = POSTING_PHASE_OVER, .older_live = 1};
    static const posting_content_approval edits = {.phase = POSTING_PHASE_OVER, .edits_live = 1};
    static const posting_content_approval unknown = {.phase = POSTING_PHASE_OVER, .without_number = 1};
    CHECK(test, advice_test_says(&live, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED,
                                 "To post it after all, call edit, then approve, then schedule."));
    CHECK(test, !advice_test_says(&live, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED, "nothing to do"));
    CHECK(test, !advice_test_says(&older, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_OLD_ONLINE, "nothing to do"));
    CHECK(test, advice_test_says(&edits, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED,
                                 "To post it after all, call edit, then approve, then schedule."));
    CHECK(test, advice_test_says(&unknown, EDITORIAL_POST_SCHEDULED_STATE, POSTING_APPROVAL_SETUP_CHANGED,
                                 "To correct it, call resolve, it says how to give the number or how to send the new text as a new post."));
}

static void t_event_over_keeps_the_wait_for_a_call_without_number(ctest_t *test) {
    static const posting_content_approval over = {.phase = POSTING_PHASE_OVER};
    memset(&advice_test_content, 0, sizeof advice_test_content);
    advice_test_content.pubs[0] = (posting_content_pub){.used = 1, .is_call_out = 1, .sent = {.has_left = 1}};
    memcpy(advice_test_content.pubs[0].post_id, (uint8_t[EDITORIAL_ID_BYTES]){5}, EDITORIAL_ID_BYTES);
    CHECK(test, advice_test_says(&over, EDITORIAL_POST_STALE_STATE, POSTING_APPROVAL_CONTENT_CHANGED,
                                 " Wait a minute, then call show: it says where the post stands."));
    memset(&advice_test_content, 0, sizeof advice_test_content);
}

static void t_unknown_number_names_resolve(ctest_t *test) {
    static const posting_content_approval found = {.without_number = 1, .place_moved = 1};
    CHECK(test, advice_test_says(&found, EDITORIAL_POST_SCHEDULED_STATE, POSTING_APPROVAL_SETUP_CHANGED,
                                 "call resolve"));
}

CTEST_SUITE("approval_words_advice",
            {"hidden_event_publishes_before_schedule", t_hidden_event_publishes_before_schedule},
            {"event_over_and_begun_say_nothing_to_do", t_event_over_and_begun_say_nothing_to_do},
            {"event_over_keeps_the_step_for_a_message_still_online", t_event_over_keeps_the_step_for_a_message_still_online},
            {"event_over_keeps_the_wait_for_a_call_without_number", t_event_over_keeps_the_wait_for_a_call_without_number},
            {"unknown_number_names_resolve", t_unknown_number_names_resolve})
