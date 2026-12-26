#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"

static void t_posting_view_posts_reasons_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, posting_view_reason_text(0), "");
    CHECK_EQ_STR(test, posting_view_reason_text(1), "posts list is full");
    CHECK_EQ_STR(test, posting_view_reason_text(2), "channel must be between 1 and 16");
    CHECK_EQ_STR(test, posting_view_reason_text(3), "text exceeds 8192 bytes");
    CHECK_EQ_STR(test, posting_view_reason_text(4), "too many images (max 4)");
    CHECK_EQ_STR(test, posting_view_reason_text(5), "source event has a cut field and cannot be approved");
    CHECK_EQ_STR(test, posting_view_reason_text(6), "transition is not allowed for the current post state");
    CHECK_EQ_STR(test, posting_view_reason_text(7), "request violates an editorial rule");
    for (uint8_t code = 1u; code <= 7u; code++) {
        CHECK_EQ_STR(test, posting_view_reason_text(code), posts_reason_text(code));
    }
}

static void t_posting_view_pub_reasons_pinned_first(ctest_t *test) {
    CHECK_EQ_STR(test, posting_view_reason_text(8), "invalid publication request");
    CHECK_EQ_STR(test, posting_view_reason_text(9), "actor is not allowed to perform this transition");
    CHECK_EQ_STR(test, posting_view_reason_text(10),
                 "a worker cannot move a publication to due or waits for a person");
    CHECK_EQ_STR(test, posting_view_reason_text(11),
                 "transition is not allowed from the current publication state");
    CHECK_EQ_STR(test, posting_view_reason_text(12),
                 "an unknown publication moves only by read-back, escalation, or a person");
    CHECK_EQ_STR(test, posting_view_reason_text(13), "a live publication cannot leave the live state");
    CHECK_EQ_STR(test, posting_view_reason_text(14),
                 "a non-retryable failed publication cannot be retried by the system");
    CHECK_EQ_STR(test, posting_view_reason_text(15), "the system can update a live publication only when confirmed");
    CHECK_EQ_STR(test, posting_view_reason_text(16), "a manual channel publication cannot enter in-flight");
    CHECK_EQ_STR(test, posting_view_reason_text(17),
                 "only a manual channel publication moves directly from due to waits for a person");
    CHECK_EQ_STR(test, posting_view_reason_text(18), "channel is outside 1 to 16");
}

static void t_posting_view_pub_reasons_pinned_second(ctest_t *test) {
    CHECK_EQ_STR(test, posting_view_reason_text(19), "channel does not match the stored publication");
    CHECK_EQ_STR(test, posting_view_reason_text(20), "publication id does not match post, revision, and channel");
    CHECK_EQ_STR(test, posting_view_reason_text(21), "publication does not exist");
    CHECK_EQ_STR(test, posting_view_reason_text(22), "publications list is full");
    CHECK_EQ_STR(test, posting_view_reason_text(23), "field value is outside catalog bounds");
    CHECK_EQ_STR(test, posting_view_reason_text(24), "text tail exceeds catalog limit");
    CHECK_EQ_STR(test, posting_view_reason_text(25),
                 "publication already exists for this post revision and channel");
    CHECK_EQ_STR(test, posting_view_reason_text(26), "publication mode is outside 1 to 3");
    CHECK_EQ_STR(test, posting_view_reason_text(27), "attempt count is outside catalog bounds");
    CHECK_EQ_STR(test, posting_view_reason_text(28), "post id is empty");
    CHECK_EQ_STR(test, posting_view_reason_text(29), "post revision must be at least 1");
    for (uint8_t code = 8u; code <= 29u; code++) {
        CHECK_EQ_STR(test, posting_view_reason_text(code),
                     publications_reason_text((publications_reason)(code - 7u)));
    }
}

static void t_posting_view_own_reasons_pinned_first(ctest_t *test) {
    CHECK_EQ_STR(test, posting_view_reason_text(30), "Refused: only an active person may use the posting tool.");
    CHECK_EQ_STR(test, posting_view_reason_text(31), "Refused: you do not have permission for this posting action.");
    CHECK_EQ_STR(test, posting_view_reason_text(32),
                 "Refused: only a person with the approver right may approve posts.");
    CHECK_EQ_STR(test, posting_view_reason_text(33),
                 "Refused: this tool is not in the version of the server that runs now.");
    CHECK_EQ_STR(test, posting_view_reason_text(34),
                 "Failed: the posting tool is not available; nothing was changed.");
    CHECK_EQ_STR(test, posting_view_reason_text(35), "Refused: invalid argument.");
    CHECK_EQ_STR(test, posting_view_reason_text(36), "Not found: no post with that id.");
    CHECK_EQ_STR(test, posting_view_reason_text(37), "Not found: no posts for that event.");
    CHECK_EQ_STR(test, posting_view_reason_text(38),
                 "Refused: content hash does not match the current text, somebody may have changed it. Call show, read it,"
                 " and approve with the hash it gives.");
    CHECK_EQ_STR(test, posting_view_reason_text(39), "Refused: the text is missing or empty. Call edit again with text set to the whole text of the post.");
}

static void t_posting_view_own_reasons_pinned_second(ctest_t *test) {
    CHECK_EQ_STR(test, posting_view_reason_text(40), "Refused: invalid blob reference.");
    CHECK_EQ_STR(test, posting_view_reason_text(41), "Refused: text blob is not available or size does not match.");
    CHECK_EQ_STR(test, posting_view_reason_text(42), "Refused: text blob hash does not match.");
    CHECK_EQ_STR(test, posting_view_reason_text(43),
                 "Refused: invalid period; give start and end UTC seconds with end not before start.");
    CHECK_EQ_STR(test, posting_view_reason_text(44), "Refused: at most 64 posts may be approved per call.");
    CHECK_EQ_STR(test, posting_view_reason_text(45), "Refused: post text contains a restricted term.");
    CHECK_EQ_STR(test, posting_view_reason_text(46), "Refused: post text contains a forbidden price.");
    CHECK_EQ_STR(test, posting_view_reason_text(47), "Refused: post text is not valid UTF-8.");
    CHECK_EQ_STR(test, posting_view_reason_text(48),
                 "Refused: every post in the period must be listed with its current content hash.");
    CHECK_EQ_STR(test, posting_view_reason_text(49), "Refused: post event start is outside the requested period.");
    CHECK_EQ_STR(test, posting_view_reason_text(50), "Refused: desk cannot type this post.");
    CHECK_EQ_STR(test, posting_view_reason_text(51), "Refused: desk field object exceeds 8192 bytes.");
    CHECK_EQ_STR(test, posting_view_reason_text(52), "Refused: the post cannot go out at this time.");
    CHECK_EQ_STR(test, posting_view_reason_text(53), "Refused: the post has fewer pictures than its channel needs.");
    CHECK_EQ_STR(test, posting_view_reason_text(54),
                 "Refused: the post may not go out as it was written. Call show for the cause.");
    CHECK_EQ_STR(test, posting_view_reason_text(55),
                 "Refused: the event or a setting changed after this draft was written; in a few seconds call show again and approve the new text.");
    CHECK_EQ_STR(test, posting_view_reason_text(56),
                 "Refused: an earlier sending of this post is not settled. Call waiting for it, then resolve.");
    CHECK_EQ_STR(test, posting_view_reason_text(57),
                 "Refused: the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show and"
                 " approve with the new content_hash.");
}

CTEST_SUITE("posting_view_reasons",
            {"posts_reasons_pinned", t_posting_view_posts_reasons_pinned},
            {"pub_reasons_pinned_first", t_posting_view_pub_reasons_pinned_first},
            {"pub_reasons_pinned_second", t_posting_view_pub_reasons_pinned_second},
            {"own_reasons_pinned_first", t_posting_view_own_reasons_pinned_first},
            {"own_reasons_pinned_second", t_posting_view_own_reasons_pinned_second})
