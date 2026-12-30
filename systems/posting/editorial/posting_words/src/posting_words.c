#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

static const char *const POSTING_OWN_REASONS[] = {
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
};

_Static_assert(POSTING_REASON_CALLER_CLASS + sizeof POSTING_OWN_REASONS / sizeof POSTING_OWN_REASONS[0] == POSTING_REASON_END,
               "every refusal reason has its sentence");

bool posting_view_reason_known(uint8_t reason) {
    return reason < POSTING_REASON_END;
}

const char *posting_view_reason_text(uint8_t reason) {
    static const publications_reason pub_codes[22] = {
        PUB_REASON_BAD_ARG, PUB_REASON_BAD_ACTOR, PUB_REASON_WORKER_FORBIDDEN, PUB_REASON_BAD_TRANSITION,
        PUB_REASON_UNKNOWN_LOCKED, PUB_REASON_LIVE_TERMINAL, PUB_REASON_NOT_RETRYABLE, PUB_REASON_NOT_CONFIRMED,
        PUB_REASON_MANUAL_MODE, PUB_REASON_NOT_MANUAL, PUB_REASON_BAD_CHANNEL, PUB_REASON_CHANNEL_MISMATCH,
        PUB_REASON_BAD_KEY, PUB_REASON_NOT_FOUND, PUB_REASON_FULL, PUB_REASON_BAD_FIELD, PUB_REASON_TOO_LONG,
        PUB_REASON_DUPLICATE, PUB_REASON_BAD_MODE, PUB_REASON_BAD_ATTEMPT, PUB_REASON_BAD_POST,
        PUB_REASON_BAD_REVISION,
    };
    if (reason == POSTING_REASON_OK) return "";
    if (reason <= EDITORIAL_REJECTED_BAD_RULE) return posts_reason_text(reason);
    if (reason < POSTING_REASON_CALLER_CLASS) {
        return publications_reason_text(pub_codes[reason - POSTING_REASON_PUB_BASE]);
    }
    if (posting_view_reason_known(reason)) return POSTING_OWN_REASONS[reason - POSTING_REASON_CALLER_CLASS];
    return "Refused: unknown reason.";
}

const char *posting_view_post_state_name(uint8_t state) {
    static const char *const names[] = {"unknown", "draft", "stale", "approved", "scheduled", "rejected", "withdrawn"};
    return state >= 1u && state < sizeof names / sizeof names[0] ? names[state] : names[0];
}

const char *posting_view_pub_state_name(uint8_t state) {
    static const char *const names[] = {"none", "due", "in_flight", "live", "failed", "unknown", "waits_person"};
    return state >= 1u && state < sizeof names / sizeof names[0] ? names[state] : names[0];
}

const char *posting_view_pub_action_name(uint8_t state, uint8_t reason) {
    if (state == EDITORIAL_PUB_FAILED_STATE) return "show";
    if (state == EDITORIAL_PUB_UNKNOWN_STATE) return "resolve";
    if (state != EDITORIAL_PUB_WAITS_PERSON_STATE) return "none";
    if (reason == EDITORIAL_WAIT_MANUAL) return "manual_posted";
    if (reason == EDITORIAL_WAIT_UNKNOWN) return "resolve";
    if (reason == EDITORIAL_WAIT_CHALLENGE) return "complete_challenge";
    if (reason == EDITORIAL_WAIT_AUTH_FAILED) return "refresh_auth";
    if (reason == EDITORIAL_WAIT_DESK_CONTENT) return "fix_desk_content";
    return "review";
}
