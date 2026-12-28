#include "systems/posting/editorial/channel_side/channel_side.h"

#include <string.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

typedef struct side_words {
    const char *place;
    const char *call;
    const char *values;
} side_words;

static const side_words SIDES[] = {
    [POSTING_CHANNEL_MODE_SETTING] = {"setting", "posting_channel_set", ", mode=1 and its other values as they are"},
    [POSTING_CHANNEL_MODE_DESCRIPTOR] = {"descriptor", "posting_channel_desc_set",
                                         ", mode=1, its service (1 to 8) and its other values as they are"}};

static const char *mode_name(uint8_t mode) {
    if (mode == EDITORIAL_MODE_API) return "API, Simple posts by itself";
    return mode == EDITORIAL_MODE_DESK ? "desk, the desk posts" : "by hand, a person posts";
}

static void put_call(posting_view_buf *buf, const side_words *side, uint8_t channel) {
    posting_view_buf_cstr(buf, side->call);
    posting_view_buf_cstr(buf, " with channel=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, side->values);
}

void channel_side_put_mode(posting_view_buf *buf, uint8_t said, uint8_t channel) {
    const uint8_t mode = posting_channel_mode_of(said);
    const posting_channel_mode_side held_by = posting_channel_mode_held_by(said);
    if (mode == 0) return;
    posting_view_buf_cstr(buf, "Mode that counts: ");
    posting_view_buf_cstr(buf, mode_name(mode));
    posting_view_buf_cstr(buf, ".\n");
    if (held_by == POSTING_CHANNEL_MODE_NO_SIDE) return;
    posting_view_buf_cstr(buf, "Only the ");
    posting_view_buf_cstr(buf, SIDES[held_by].place);
    posting_view_buf_cstr(buf, " of the channel says so, and that is enough: Simple sends nothing there. To end that call ");
    put_call(buf, &SIDES[held_by], channel);
    posting_view_buf_cstr(buf, ".\n");
}

void channel_side_put_note(posting_view_buf *buf, uint8_t said, uint8_t channel) {
    const posting_channel_mode_side held_by = posting_channel_mode_held_by(said);
    if (held_by == POSTING_CHANNEL_MODE_NO_SIDE) return;
    posting_view_buf_cstr(buf, " note=Simple sends nothing to this channel, because its ");
    posting_view_buf_cstr(buf, SIDES[held_by].place);
    posting_view_buf_cstr(buf, " alone still says so; to end that call ");
    put_call(buf, &SIDES[held_by], channel);
    posting_view_buf_cstr(buf, "; that does not send this post");
}

const posting_book_pub *channel_side_publication_of(const posting_content_state *content, const channel_side_post *post) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        const posting_book_pub *pub = &content->pubs[slot];
        if (pub->used == 0 || pub->channel != post->channel || pub->revision != post->revision) continue;
        if (memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return pub;
    }
    return NULL;
}

channel_side_stay channel_side_stay_of(const posting_book_pub *pub) {
    if (pub->state == POSTING_BOOK_PUB_LIVE || pub->state == POSTING_BOOK_PUB_UNKNOWN || pub->sent.has_left != 0) return CHANNEL_SIDE_NOT_DUE;
    if (pub->mode == EDITORIAL_MODE_API) return pub->state == POSTING_BOOK_PUB_WAITS ? CHANNEL_SIDE_NOT_DUE : CHANNEL_SIDE_UNSENT;
    return pub->state == POSTING_BOOK_PUB_FAILED ? CHANNEL_SIDE_UNSENT : CHANNEL_SIDE_PACK;
}

void channel_side_put_ahead(posting_view_buf *buf, bool has_place) {
    posting_view_buf_cstr(buf, has_place ? "These posts go out by themselves"
                                         : "These posts have no destination and go out by themselves once one is set (alerts names the call)");
    posting_view_buf_cstr(buf, has_place ? " once the channel is switched on" : " and the channel is switched on");
    posting_view_buf_cstr(buf, "; if a person already posted one of them there, stop it, or it is online twice:\n");
}

void channel_side_put_first(posting_view_buf *buf, bool is_off) {
    posting_view_buf_cstr(buf, is_off ? "These posts waited for a destination; they go out there once the channel is switched on with switch_set:\n"
                                      : "These posts waited for a destination and go out there by themselves:\n");
}

void channel_side_put_due(posting_view_buf *buf, uint32_t due) {
    if (due == 0) {
        posting_view_buf_cstr(buf, "No post is due there now.\n");
        return;
    }
    posting_view_buf_u64(buf, due);
    posting_view_buf_cstr(buf, due == 1u ? " post that was due is now for a person; within a minute alerts names it with its next step.\n"
                                         : " posts that were due are now for a person; within a minute alerts names each with its next step.\n");
}

void channel_side_put_step(posting_view_buf *buf, channel_side_stay stay, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (stay == CHANNEL_SIDE_PACK) {
        posting_view_buf_cstr(buf, "; a person posts it there by hand, then calls manual_posted, or manual_skip if nobody posts it");
    } else if (stay == CHANNEL_SIDE_LATE) {
        posting_view_buf_id(buf, "; to send it after all call schedule with at=\"now\" or a new time and post_id=", post_id);
    } else if (stay == CHANNEL_SIDE_LATE_BEGUN) {
        posting_view_buf_cstr(buf, "; its event has begun, so it stays unsent");
    } else {
        posting_view_buf_id(buf, "; show names the next step, post_id=", post_id);
    }
    posting_view_buf_cstr(buf, "\n");
}

void channel_side_put_more_going(posting_view_buf *buf, uint32_t left_out) {
    if (left_out == 0) return;
    posting_view_buf_cstr(buf, "and ");
    posting_view_buf_u64(buf, left_out);
    posting_view_buf_cstr(buf, " more; waiting does not list a planned post: call where with the event_id of its event, or show with its post_id\n");
}

void channel_side_put_more(posting_view_buf *buf, uint32_t left_out, const char *tool) {
    if (left_out == 0) return;
    posting_view_buf_cstr(buf, "and ");
    posting_view_buf_u64(buf, left_out);
    posting_view_buf_cstr(buf, " more; ");
    posting_view_buf_cstr(buf, tool);
    posting_view_buf_cstr(buf, " names them\n");
}
