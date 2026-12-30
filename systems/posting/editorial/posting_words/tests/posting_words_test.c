#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

enum { WORDS_STATES = 8, WORDS_WAITS = 7 };

static const char *const REASONS[] = {
    "",
    "posts list is full",
    "channel must be between 1 and 16",
    "text exceeds 8192 bytes",
    "too many images (max 4)",
    "source event has a cut field and cannot be approved",
    "transition is not allowed for the current post state",
    "request violates an editorial rule",
    "invalid publication request",
    "actor is not allowed to perform this transition",
    "a worker cannot move a publication to due or waits for a person",
    "transition is not allowed from the current publication state",
    "an unknown publication moves only by read-back, escalation, or a person",
    "a live publication cannot leave the live state",
    "a non-retryable failed publication cannot be retried by the system",
    "the system can update a live publication only when confirmed",
    "a manual channel publication cannot enter in-flight",
    "only a manual channel publication moves directly from due to waits for a person",
    "channel is outside 1 to 16",
    "channel does not match the stored publication",
    "publication id does not match post, revision, and channel",
    "publication does not exist",
    "publications list is full",
    "field value is outside catalog bounds",
    "text tail exceeds catalog limit",
    "publication already exists for this post revision and channel",
    "publication mode is outside 1 to 3",
    "attempt count is outside catalog bounds",
    "post id is empty",
    "post revision must be at least 1",
    "Refused: only an active person may use the posting tool.",
    "Refused: you do not have permission for this posting action.",
    "Refused: only a person with the approver right may approve posts.",
    "Refused: this tool is not in the version of the server that runs now.",
    "Failed: the posting tool is not available; nothing was changed.",
    "Refused: invalid argument.",
    "Not found: no post with that id.",
    "Not found: no posts for that event.",
    "Refused: content hash does not match the current text, somebody may have changed it. Call show, read it, and approve with the hash it gives.",
    "Refused: the text is missing or empty. Call edit again with text set to the whole text of the post.",
    "Refused: invalid blob reference.",
    "Refused: text blob is not available or size does not match.",
    "Refused: text blob hash does not match.",
    "Refused: invalid period; give start and end UTC seconds with end not before start.",
    "Refused: at most 64 posts may be approved per call.",
    "Refused: post text contains a restricted term.",
    "Refused: post text contains a forbidden price.",
    "Refused: post text is not valid UTF-8.",
    "Refused: every post in the period must be listed with its current content hash.",
    "Refused: post event start is outside the requested period.",
    "Refused: desk cannot type this post.",
    "Refused: desk field object exceeds 8192 bytes.",
    "Refused: the post cannot go out at this time.",
    "Refused: the post has fewer pictures than its channel needs.",
    "Refused: the post may not go out as it was written. Call show for the cause.",
    "Refused: the event or a setting changed after this draft was written; in a few seconds call show again and approve the new text.",
    "Refused: an earlier sending of this post is not settled. Call waiting for it, then resolve.",
    "Refused: the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show and approve with the new content_hash.",
    "Refused: the rule for this channel has changed since you looked. Call show, read it, and approve with the new content_hash.",
    "Refused: this post would now go out on another day than its sheet said. Call show, read it, and approve with the new content_hash.",
    "Refused: no free time for this post after the day you saw.",
    "Refused: this post would now go out on an earlier day than its sheet said. Call show, read it, and approve with the new content_hash.",
    "Refused: the text has a sign that nobody can see.",
    "Refused: unknown reason.",
    "Refused: unknown reason.",
    "Refused: unknown reason.",
    "Refused: unknown reason.",
    "Refused: unknown reason.",
    "Refused: unknown reason.",
};

static const char *const POST_STATES[] = {
    "unknown",
    "draft",
    "stale",
    "approved",
    "scheduled",
    "rejected",
    "withdrawn",
    "unknown",
};

static const char *const PUB_STATES[] = {
    "none",
    "due",
    "in_flight",
    "live",
    "failed",
    "unknown",
    "waits_person",
    "none",
};

static const char *const ACTIONS[WORDS_STATES][WORDS_WAITS] = {
    {"none", "none", "none", "none", "none", "none", "none"},
    {"none", "none", "none", "none", "none", "none", "none"},
    {"none", "none", "none", "none", "none", "none", "none"},
    {"none", "none", "none", "none", "none", "none", "none"},
    {"show", "show", "show", "show", "show", "show", "show"},
    {"resolve", "resolve", "resolve", "resolve", "resolve", "resolve", "resolve"},
    {"review", "manual_posted", "resolve", "complete_challenge", "refresh_auth", "fix_desk_content", "review"},
    {"none", "none", "none", "none", "none", "none", "none"},
};

static void test_every_reason_has_its_sentence(ctest_t *test) {
    for (size_t reason = 0; reason < sizeof REASONS / sizeof REASONS[0]; reason++) {
        CHECK_EQ_STR(test, posting_view_reason_text((uint8_t)reason), REASONS[reason]);
    }
}

static void test_a_reason_is_known_when_it_has_a_sentence(ctest_t *test) {
    for (unsigned reason = 0; reason <= UINT8_MAX; reason++) {
        bool named = strcmp(posting_view_reason_text((uint8_t)reason), "Refused: unknown reason.") != 0;
        CHECK_EQ_U64(test, posting_view_reason_known((uint8_t)reason), named);
    }
}

static void test_no_reason_with_a_name_is_unknown(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof REASONS / sizeof REASONS[0] > POSTING_REASON_END, 1u);
    for (unsigned reason = 1u; reason < POSTING_REASON_END; reason++) {
        CHECK(test, posting_view_reason_known((uint8_t)reason));
        CHECK(test, strstr(posting_view_reason_text((uint8_t)reason), "unknown reason") == NULL);
    }
    CHECK(test, !posting_view_reason_known(POSTING_REASON_END));
}

static void test_every_state_has_its_name(ctest_t *test) {
    for (unsigned state = 0; state < WORDS_STATES; state++) {
        CHECK_EQ_STR(test, posting_view_post_state_name((uint8_t)state), POST_STATES[state]);
        CHECK_EQ_STR(test, posting_view_pub_state_name((uint8_t)state), PUB_STATES[state]);
    }
}

static void test_every_waiting_publication_has_its_action(ctest_t *test) {
    for (unsigned state = 0; state < WORDS_STATES; state++) {
        for (unsigned reason = 0; reason < WORDS_WAITS; reason++) {
            CHECK_EQ_STR(test, posting_view_pub_action_name((uint8_t)state, (uint8_t)reason), ACTIONS[state][reason]);
        }
    }
}

CTEST_SUITE("posting_words", {"every_reason_has_its_sentence", test_every_reason_has_its_sentence},
            {"a_reason_is_known_when_it_has_a_sentence", test_a_reason_is_known_when_it_has_a_sentence},
            {"no_reason_with_a_name_is_unknown", test_no_reason_with_a_name_is_unknown},
            {"every_state_has_its_name", test_every_state_has_its_name},
            {"every_waiting_publication_has_its_action", test_every_waiting_publication_has_its_action})
