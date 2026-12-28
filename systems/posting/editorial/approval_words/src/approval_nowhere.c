#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_out/posting_out.h"

static void put_missing(posting_view_buf *buf, uint8_t channel, uint16_t route_id) {
    if (route_id != 0) {
        posting_view_buf_cstr(buf, "route ");
        posting_view_buf_u64(buf, route_id);
        posting_view_buf_cstr(buf, " of ");
    }
    posting_view_buf_cstr(buf, "channel ");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, route_id != 0 ? " has ids, but no destination" : " has no default destination");
}

static void put_call(posting_view_buf *buf, uint8_t channel, uint16_t route_id) {
    posting_view_buf_cstr(buf, ". An owner sets it with route_ids_set, route_id ");
    posting_view_buf_u64(buf, route_id);
    posting_view_buf_cstr(buf, " and channel ");
    posting_view_buf_u64(buf, channel);
}

static const char HOLDS_WITHOUT_A_BUTTON[] = "; the approval then still holds. If the post gets a button with it, the approval ends, and `waiting` names the"
                                             " post again.\n";

static bool may_get_a_button(const approval_words_post *post) {
    posting_content_approval found;
    if (!posting_content_approval_of(post->content, post->post_id, &found)) return false;
    return found.event_start_utc != 0 && found.current.status == POSTING_CONTENT_BUTTON_NONE;
}

void approval_words_put_nowhere(posting_view_buf *buf, const approval_words_post *post) {
    uint16_t route_id = 0;
    if (!posting_content_has_no_place(post->content, post->post_id, &route_id)) return;
    posting_view_buf_cstr(buf, "This post goes nowhere yet and is not sent: ");
    put_missing(buf, post->channel, route_id);
    put_call(buf, post->channel, route_id);
    posting_view_buf_cstr(buf, may_get_a_button(post) ? HOLDS_WITHOUT_A_BUTTON : "; the approval then still holds.\n");
}

void approval_words_put_nowhere_note(posting_view_buf *buf, const approval_words_post *post) {
    uint16_t route_id = 0;
    if (!posting_content_has_no_place(post->content, post->post_id, &route_id)) return;
    posting_view_buf_cstr(buf, "; it goes nowhere yet: ");
    put_missing(buf, post->channel, route_id);
    put_call(buf, post->channel, route_id);
}

static void put_set(posting_view_buf *buf, uint8_t channel, uint16_t route_id) {
    put_missing(buf, channel, route_id);
    posting_view_buf_part(buf, POSTING_PART_ACTION, " action=");
    posting_view_buf_cstr(buf, "route_ids_set");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " route_id=");
    posting_view_buf_u64(buf, route_id);
    posting_view_buf_part(buf, POSTING_PART_CHANNEL, " channel=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    posting_view_buf_cstr(buf, "set it with route_ids_set, route_id ");
    posting_view_buf_u64(buf, route_id);
    posting_view_buf_cstr(buf, " and channel ");
    posting_view_buf_u64(buf, channel);
}

typedef struct nowhere_then {
    const char *words;
    uint8_t sends;
    uint8_t reserved[7];
} nowhere_then;

static void put_step(posting_view_buf *buf, const approval_words_post *post, nowhere_then then) {
    uint16_t route_id = 0;
    if (!posting_content_has_no_place(post->content, post->post_id, &route_id)) return;
    posting_view_buf_cstr(buf, "this post goes nowhere: ");
    put_set(buf, post->channel, route_id);
    posting_view_buf_cstr(buf, then.words);
    posting_view_buf_put_shut(buf, then.sends);
}

void approval_words_nowhere_change(posting_view_buf *buf, uint8_t channel, uint16_t route_id) {
    posting_view_buf_cstr(buf, "; ");
    put_set(buf, channel, route_id);
    posting_view_buf_cstr(buf, ", to the one it had when the post went out");
    posting_view_buf_put_shut(buf, POSTING_SENDS);
}

void approval_words_nowhere_step(posting_view_buf *buf, const approval_words_post *post) {
    put_step(buf, post, (nowhere_then){.words = ", then the post goes out at its time", .sends = POSTING_SENDS});
}

void approval_words_nowhere_held(posting_view_buf *buf, const approval_words_post *post) {
    put_step(buf, post, (nowhere_then){.words = "; the post also waits for the other posts of its week", .sends = POSTING_SENDS});
}

void approval_words_nowhere_again(posting_view_buf *buf, const approval_words_post *post) {
    put_step(buf, post, (nowhere_then){.words = ", then look at it with show for the next step; or withdraw it"});
}

void approval_words_nowhere_too_late(posting_view_buf *buf, const approval_words_post *post) {
    put_step(buf, post, (nowhere_then){.words = "; this post is on its way already and fails all the same: then withdraw it, call edit,"
                                                " approve it and schedule it again",
                                       .sends = POSTING_SENDS});
}
