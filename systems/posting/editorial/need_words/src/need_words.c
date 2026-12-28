#include <stddef.h>

#include "systems/posting/editorial/need_words/need_words.h"

static const char *const ACTIONS[NEED_WORDS_MAX + 1] = {"none", "show", "approve", "edit",
                                                          "show", "show", "edit", "show", "edit", "show", "show", "edit"};

static const char NEED_WORDS_GONE_CORE[] =
    "open the channel and look; only if the post is really gone: "
    "withdraw it, call edit, approve it and schedule it again";
static const char NEED_WORDS_GONE_BEGUN_CORE[] =
    "open the channel and look; only if the post is really gone: "
    "withdraw it; the event has begun, so it is not sent a second time";

static const char *const STEPS[NEED_WORDS_MAX + 1] = {
    "",
    "put the picture into the event's page in the calendar; the draft follows by itself, then approve it",
    "look at it with show, then approve it, or reject it",
    "look at it with show, then call edit and approve the new revision",
    "open the channel and look; only if the post is really gone: "
    "withdraw it, call edit, approve it and schedule it again"
    "; if it is there, call resolve with the pub_id of this publication and outcome online",
    "open the channel and look whether it is still online; then withdraw it, call edit, approve it and schedule it again; or only withdraw it",
    "add a picture with edit, then approve it",
    "call show, it names the step that repairs this; then approve it",
    "write its text with edit, then approve it",
    "open the channel and look; only if the post is really gone: "
    "withdraw it; the event has begun, so it is not sent a second time"
    "; if it is there, call resolve with the pub_id of this publication and outcome online",
    "open the channel and look whether it is still online; then withdraw it; the event has begun, so it is not sent a second time",
    "call edit, then approve it (shorten the text first)"
};

static const char WHY_GONE[] = "a later look did not find it on the channel";
static const char WHY_REJECTED[] = "the channel has rejected it and does not say whether an older version is online";

static const char *const REASONS[NEED_WORDS_MAX + 1] = {
    [NEED_WORDS_APPROVAL] = "it waits for approval",
    [NEED_WORDS_NEW_LOOK] = "it needs a new look: something changed after it was written",
    [NEED_WORDS_GONE] = WHY_GONE,
    [NEED_WORDS_REJECTED] = WHY_REJECTED,
    [NEED_WORDS_TEXT] = "it has no text yet",
    [NEED_WORDS_GONE_BEGUN] = WHY_GONE,
    [NEED_WORDS_REJECTED_BEGUN] = WHY_REJECTED,
};

static uint8_t need_of_draft(const need_words_post *post) {
    if (post->pictures < post->pictures_least) return post->no_event != 0 ? NEED_WORDS_PICTURE_BY_EDIT : NEED_WORDS_PICTURE;
    if (post->picture_refused != NULL) return NEED_WORDS_PICTURE_REFUSED;
    if (post->no_text != 0) return NEED_WORDS_TEXT;
    return post->too_long != 0 ? NEED_WORDS_TOO_LONG : NEED_WORDS_APPROVAL;
}

static bool may_be_online(uint8_t state) {
    return state == EDITORIAL_POST_APPROVED_STATE || state == EDITORIAL_POST_SCHEDULED_STATE;
}

uint8_t need_words_after_live(bool is_gone, bool has_begun) {
    if (is_gone) return has_begun ? NEED_WORDS_GONE_BEGUN : NEED_WORDS_GONE;
    return has_begun ? NEED_WORDS_REJECTED_BEGUN : NEED_WORDS_REJECTED;
}

bool need_words_is_after_live(uint8_t need) {
    return need == NEED_WORDS_GONE || need == NEED_WORDS_REJECTED || need == NEED_WORDS_GONE_BEGUN || need == NEED_WORDS_REJECTED_BEGUN;
}

uint8_t need_words_of(const need_words_post *post) {
    if (post->state == EDITORIAL_POST_DRAFT) return need_of_draft(post);
    if (post->state == EDITORIAL_POST_STALE_STATE) return NEED_WORDS_NEW_LOOK;
    if (!may_be_online(post->state)) return NEED_WORDS_NOTHING;
    if (post->message == NEED_WORDS_MESSAGE_FINE) return NEED_WORDS_NOTHING;
    return need_words_after_live(post->message == NEED_WORDS_MESSAGE_GONE, post->has_begun != 0);
}

const char *need_words_action(uint8_t need) {
    return ACTIONS[need <= NEED_WORDS_MAX ? need : NEED_WORDS_NOTHING];
}

const char *need_words_do(uint8_t need) {
    return STEPS[need <= NEED_WORDS_MAX ? need : NEED_WORDS_NOTHING];
}

uint8_t need_words_sends(uint8_t need) {
    return need == NEED_WORDS_GONE || need == NEED_WORDS_REJECTED ? POSTING_SENDS : 0u;
}

const char *need_words_gone_core(bool has_begun) {
    return has_begun ? NEED_WORDS_GONE_BEGUN_CORE : NEED_WORDS_GONE_CORE;
}

static void put_pictures(posting_view_buf *buf, const need_words_post *post) {
    posting_view_buf_cstr(buf, post->pictures_least == 1u ? "a picture is missing: this channel needs one, the post has none"
                                                          : "a picture is missing: this channel needs at least ");
    if (post->pictures_least == 1u) return;
    posting_view_buf_u64(buf, post->pictures_least);
    posting_view_buf_cstr(buf, ", the post has ");
    posting_view_buf_u64(buf, post->pictures);
}

void need_words_put_why(posting_view_buf *buf, const need_words_post *post) {
    uint8_t need = need_words_of(post);
    if (need == NEED_WORDS_PICTURE || need == NEED_WORDS_PICTURE_BY_EDIT) put_pictures(buf, post);
    if (need == NEED_WORDS_PICTURE_REFUSED) posting_view_buf_cstr(buf, post->picture_refused);
    if (need == NEED_WORDS_PICTURE_REFUSED && post->picture_format != NULL) posting_view_buf_cstr(buf, post->picture_format);
    if (need <= NEED_WORDS_MAX && REASONS[need] != NULL) posting_view_buf_cstr(buf, REASONS[need]);
}

bool need_words_lacks_picture(uint8_t need) {
    return need == NEED_WORDS_PICTURE || need == NEED_WORDS_PICTURE_BY_EDIT || need == NEED_WORDS_PICTURE_REFUSED;
}

bool need_words_lacks_part(uint8_t need) {
    return need == NEED_WORDS_TEXT || need == NEED_WORDS_TOO_LONG || need_words_lacks_picture(need);
}

const char *need_words_pack(bool event_ahead) {
    if (event_ahead) return "post it by hand, manual_pack shows it; then call manual_posted, or manual_skip if it will not be posted";
    return "the event has begun or is over: call manual_posted if it was posted, else manual_skip";
}

const char *need_words_older_pack(void) {
    return "the post has a newer text, do not post this one: call manual_skip, or manual_posted only if it is online already";
}

const char *need_words_held_pack(void) {
    return "this post is held, do not post it by hand: call manual_skip, or manual_posted only if it is online already";
}

static void need_words_put_draft_counts(posting_view_buf *buf, const need_words_drafts *drafts) {
    posting_view_buf_u64(buf, drafts->count);
    posting_view_buf_cstr(buf, " drafts wait for approval");
    if (drafts->no_picture != 0) {
        posting_view_buf_cstr(buf, ", a picture is missing for ");
        posting_view_buf_u64(buf, drafts->no_picture);
        posting_view_buf_cstr(buf, " of them");
    }
    if (drafts->refused != 0) {
        posting_view_buf_cstr(buf, ", approve refuses ");
        posting_view_buf_u64(buf, drafts->refused);
        posting_view_buf_cstr(buf, " of them");
    }
}

void need_words_put_drafts(posting_view_buf *buf, const need_words_drafts *drafts) {
    posting_view_buf_cstr(buf, "alert kind=drafts_wait channel=");
    posting_view_buf_u64(buf, drafts->channel);
    posting_view_buf_cstr(buf, " severity=person count=");
    posting_view_buf_u64(buf, drafts->count);
    posting_view_buf_cstr(buf, " reason=");
    need_words_put_draft_counts(buf, drafts);
    posting_view_buf_cstr(buf, drafts->can_approve != 0
                                   ? " action=waiting do=look at waiting and approve them there; the first of them:"
                                   : " action=waiting do=look at waiting; the first of them:");
}
