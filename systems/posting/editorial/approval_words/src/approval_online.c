#include <string.h>

#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

static bool is_approved_text(const approval_words_case *item) {
    return item->state == EDITORIAL_POST_APPROVED_STATE || item->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static bool is_changed_by_the_yes(const approval_words_case *item) {
    return item->state == EDITORIAL_POST_DRAFT && item->will.kind == APPROVAL_WORDS_CHANGES && item->will.is_missing == 0;
}

static bool is_left_as_it_is(const approval_words_case *item) {
    return item->state == EDITORIAL_POST_DRAFT && item->will.kind == APPROVAL_WORDS_DOES_NOTHING;
}

static void put_step_to_the_yes(posting_view_buf *buf, const approval_words_case *item) {
    const bool draft_ok = item->state == EDITORIAL_POST_DRAFT && item->will.kind != APPROVAL_WORDS_CANNOT &&
                          item->will.kind != APPROVAL_WORDS_NOT_ASKED;
    posting_view_buf_cstr(buf, draft_ok ? "approve this new text"
                                        : item->state == EDITORIAL_POST_DRAFT ? "look at why approve refuses this new text above"
                                                                              : "call edit, then approve");
    if (draft_ok) posting_view_buf_mark_said_approve(buf);
}

static void approval_online_put_step(posting_view_buf *buf, const approval_words_case *item,
                                     bool is_typed, bool has_step) {
    if (has_step) put_step_to_the_yes(buf, item);
    if (is_typed) {
        if (has_step) posting_view_buf_cstr(buf, ", then ");
        posting_view_put_look_first(buf, item->typed_number, POSTING_LINES_LOOK_STEP);
        posting_view_buf_cstr(buf, "change it there by hand");
    } else if (!has_step) {
        posting_view_buf_cstr(buf, "change it by hand in the channel");
    } else if (is_left_as_it_is(item)) {
        posting_view_buf_cstr(buf, ", then change it there by hand");
    }
}

static bool is_left_to_a_person(const approval_words_case *item) {
    return item->state == EDITORIAL_POST_STALE_STATE && item->will.kind == APPROVAL_WORDS_DOES_NOTHING;
}

static void put_way(posting_view_buf *buf, const approval_words_case *item) {
    const bool is_typed = item->typed_number.len > 0;
    const bool has_step = item->found->can_edit != 0 && !(is_typed && is_approved_text(item)) && !is_left_to_a_person(item);
    if (item->will.is_missing != 0 && !is_typed && has_step && item->state == EDITORIAL_POST_DRAFT) {
        posting_view_buf_cstr(buf, " To correct it, first say whether the message is there: see look first above.");
        return;
    }
    posting_view_buf_cstr(buf, " To correct it, ");
    approval_online_put_step(buf, item, is_typed, has_step);
    if (item->found->can_edit == 0 && item->found->phase == POSTING_PHASE_AHEAD) {
        posting_view_buf_cstr(buf, ", or withdraw this post, then edit, approve and schedule it to send a new one");
    }
    posting_view_buf_cstr(buf, ".");
}

static void put_way_down(posting_view_buf *buf, const approval_words_case *item) {
    posting_view_buf_cstr(buf, " If it should not stay online, ");
    if (item->state != EDITORIAL_POST_WITHDRAWN_STATE) {
        posting_view_buf_cstr(buf, "withdraw this post, which takes it down.");
        return;
    }
    if (item->typed_number.len > 0) posting_view_put_look_first(buf, item->typed_number, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, "delete it there by hand, then call resolve as `alerts` says.");
}

static bool put_new_text_is_held(posting_view_buf *buf, const approval_words_case *item) {
    if (item->state == EDITORIAL_POST_DRAFT || !posting_content_new_text_is_held(item->found)) return false;
    posting_view_buf_cstr(buf, " The text below is not online.");
    if (item->will.kind != APPROVAL_WORDS_CHANGES) return false;
    posting_view_buf_cstr(buf, " It waits for a new yes: if it is right, approve it again; if it is wrong, call edit, then approve.");
    return true;
}

static bool approval_words_shows_no_number(const approval_words_case *item) {
    return item->why == POSTING_APPROVAL_NO_NUMBER || (item->found != NULL && item->found->without_number != 0);
}

void approval_words_online(posting_view_buf *buf, const approval_words_case *item) {
    const bool is_moved = item->why == POSTING_APPROVAL_EVENT_MOVED;
    if (item->why == POSTING_APPROVAL_EVENT_CANCELLED || item->why == POSTING_APPROVAL_EVENT_GONE) {
        put_way_down(buf, item);
        return;
    }
    if (approval_words_shows_no_number(item)) {
        posting_view_buf_cstr(buf, approval_words_no_number_way());
        return;
    }
    if (is_moved) posting_view_buf_cstr(buf, " If the text online names the old time, it is wrong now.");
    if (item->said_change != 0) return;
    if (put_new_text_is_held(buf, item)) return;
    if (!is_moved && !posting_content_new_text_is_held(item->found)) posting_view_buf_cstr(buf, " Nothing has to be done unless the text online is wrong.");
    put_way(buf, item);
}

static void put_after_the_yes(posting_view_buf *buf, const approval_words_case *item) {
    if (item->said_change != 0) {
        posting_view_buf_cstr(buf, "this post is live. After the approval the message online changes to the text below; until the change has gone"
                                   " out, it stays as it is. If the text online is right, do not approve this one.");
        posting_view_buf_mark_said_approve(buf);
        return;
    }
    posting_view_buf_cstr(buf, "this post is live and stays online as it is");
    posting_view_buf_cstr(buf, is_left_as_it_is(item) ? ", also after the approval." : ".");
}

void approval_words_after_the_yes(posting_view_buf *buf, approval_words_case *item) {
    item->said_change = is_changed_by_the_yes(item) ? 1u : 0u;
    posting_view_buf_part(buf, POSTING_PART_ONLINE, "online: ");
    put_after_the_yes(buf, item);
    if (item->lead == NULL) {
        approval_words_online(buf, item);
    } else {
        posting_view_buf_cstr(buf, " Changed since then: ");
        approval_words_say(buf, item);
    }
    posting_lines_put_row_end(buf);
}

static const char *new_picture_way(const posting_content_approval *found) {
    return found->older_live == POSTING_CONTENT_LIVE_KEPT ? "write a new post with compose" : "withdraw the post and send it as a new one";
}

void approval_words_bare(posting_view_buf *buf, const posting_content_state *content,
                         const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (!posting_content_goes_bare(content, post_id)) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "",
                               "This post has no text, as the form of its route says: it goes out as the event's title, date "
                               "and button with the pictures listed here.\n");
}

void approval_words_picture_stays(posting_view_buf *buf, const posting_content_state *content,
                                  const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, post_id, &found) || found.edits_live == 0 || found.without_number != 0) return;
    if (found.live_picture == 0 && found.picture_count == 0) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "picture: ", "stays as it is online");
    if (found.live_picture == 0) posting_view_buf_cstr(buf, " (none)");
    posting_view_buf_cstr(buf, ": this channel cannot change the picture of a live post.");
    if (found.picture_count > 0) posting_view_buf_cstr(buf, " The pictures named below are not sent.");
    posting_view_buf_cstr(buf, " To replace the picture too, ");
    posting_view_buf_cstr(buf, new_picture_way(&found));
    posting_view_buf_raw(buf, ".", 1u);
    posting_lines_put_row_end(buf);
}

bool approval_words_no_new_picture(posting_view_buf *buf, const posting_content_state *content,
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, post_id, &found) || found.can_edit == 0) return false;
    if (!posting_content_stays_online(&found)) return false;
    posting_view_buf_cstr(buf, "Refused: this post is live, and this channel cannot change the picture of a live post. Leave images out, or ");
    posting_view_buf_cstr(buf, new_picture_way(&found));
    posting_view_buf_cstr(buf, ".");
    return true;
}

static const posting_content_post *row_of(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = posting_book_find_post(content->posts, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP ? &content->posts[slot] : NULL;
}

bool approval_words_picture_too_long(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_content_post *post = row_of(content, post_id);
    posting_pictures_list list;
    if (post == NULL || post->image_count > EDITORIAL_IMAGES_MAX) return false;
    list = posting_content_pictures_of(content, post->event_id);
    for (uint32_t index = 0; index < post->image_count; index++) {
        const char *slot = post->images + (size_t)index * EDITORIAL_IMAGE_NAME_BYTES;
        core_str_t name = {.ptr = slot, .len = posting_pictures_name_bytes(slot)};
        posting_content_picture picture = {.event_id = post->event_id, .channel = post->channel, .stored = posting_pictures_pick(list, name)};
        posting_route_address address;
        if (!posting_pictures_under_base(posting_content_image_base(content), picture.stored)) continue;
        if (!posting_content_picture_out(content, &picture, &address)) return true;
    }
    return false;
}

_Static_assert((int)POSTING_PICTURE_FORM_FORMATS == ((int)EDITORIAL_MEDIA_JPEG | (int)EDITORIAL_MEDIA_ANY), "one number for each format");

__attribute__((noinline)) static uint8_t form_of_picture(const posting_content_state *content, const posting_content_picture *picture,
                               const editorial_channel_desc *desc) {
    posting_picture_form_rule rule = {.formats = desc->media_formats, .service = desc->service};
    posting_route_address address;
    if (!posting_content_picture_out(content, picture, &address)) return POSTING_PICTURE_FORM_OK;
    rule.converted = address.len != picture->stored.len ? 1u : 0u;
    return posting_picture_form_check(&rule, (core_str_t){address.text, address.len});
}

static uint8_t first_form(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], bool unknown) {
    const posting_content_post *post = row_of(content, post_id);
    posting_content_channel channel;
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    if (post == NULL || post->image_count > EDITORIAL_IMAGES_MAX) return POSTING_PICTURE_FORM_OK;
    if (!posting_content_channel_of(content, post->channel, &channel) || channel.has_desc == 0) return POSTING_PICTURE_FORM_OK;
    posting_pictures_addresses(posting_content_pictures_of(content, post->event_id), post->images, post->image_count, urls);
    for (uint32_t index = 0; index < post->image_count; index++) {
        posting_content_picture picture = {.event_id = post->event_id, .channel = post->channel, .stored = urls[index]};
        uint8_t why = form_of_picture(content, &picture, &channel.desc);
        if (why != POSTING_PICTURE_FORM_OK && (why == POSTING_PICTURE_FORM_UNKNOWN) == unknown) return why;
    }
    return POSTING_PICTURE_FORM_OK;
}

uint8_t approval_words_picture_form(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return first_form(content, post_id, false);
}

void approval_words_picture_unknown(posting_view_buf *buf, const posting_content_state *content,
                                    const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, post_id, &found) || posting_content_stays_online(&found)) return;
    if (first_form(content, post_id, true) == POSTING_PICTURE_FORM_OK) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "picture: ",
                               "the format of a picture could not be judged, because its address has no known ending."
                               " Open it and look before you approve.");
    posting_lines_put_row_end(buf);
}

static bool lacks_number(const approval_words_post *post) {
    const posting_book_pub *online = posting_book_online(post->content->pubs, post->post_id);
    return online != NULL && online->mode == POSTING_BOOK_MODE_API && online->remote_id_bytes == 0 && online->due_utc != 0;
}

static bool is_posted_by_a_person(const approval_words_post *post) {
    const posting_book_pub *online = posting_book_online(post->content->pubs, post->post_id);
    return online != NULL && online->mode != POSTING_BOOK_MODE_API;
}

static const char CLOSED_BY_A_PERSON[] = "Not changed: a person posted this by hand, so Simple does not change it. Correct it there by hand. To send"
                                         " a new post instead, remove it there by hand, call withdraw and do what its answer says, then edit, approve"
                                         " and schedule.";

static const char *unposted_edit_way(uint8_t phase, bool all_quiet) {
    if (phase == POSTING_PHASE_OVER) {
        return "Not changed: this post is approved, and the event is over. Call withdraw to close it.";
    }
    if (phase == POSTING_PHASE_BEGUN) {
        return "Not changed: this post is approved, and the event has begun. Call withdraw to close it.";
    }
    if (all_quiet) {
        return "Not changed: this post is approved. To change it, call withdraw, then edit, approve; every day left before the event is a"
               " quiet day.";
    }
    return "Not changed: this post is approved. To change it, call withdraw, then edit, approve and schedule.";
}

static const char *way_to_a_new_text(const approval_words_post *post, const posting_content_approval *found, bool all_quiet) {
    const editorial_channel_desc *desc = &post->content->channels[post->channel - 1u].desc;
    uint16_t flags = desc->mode == EDITORIAL_MODE_API && found->place_moved == 0 ? desc->flags : 0u;
    if (!posting_content_stays_online(found)) return unposted_edit_way(found->phase, all_quiet);
    if (flags != 0 && is_posted_by_a_person(post)) return CLOSED_BY_A_PERSON;
    if ((flags & EDITORIAL_CHAN_CAN_DELETE) != 0 && lacks_number(post)) {
        return "Not changed: this post is live, but the number of its message is not known, so Simple cannot change or delete it. Delete the"
               " message there by hand, call withdraw and do what its answer says, then edit, approve and schedule: it goes out as a new post.";
    }
    if ((flags & EDITORIAL_CHAN_CAN_DELETE) != 0) {
        return "Not changed: this post is live. To correct it, call withdraw, which takes it down, then edit, approve and schedule:"
               " it goes out as a new post.";
    }
    return "Not changed: this post is live, and Simple cannot change or delete it on this channel. Remove it there by hand, call"
           " withdraw and do what its answer says, then edit, approve and schedule: it goes out as a new post.";
}

static const char *way_of_a_text_on_its_way(const approval_words_post *post, const posting_content_approval *found) {
    if (posting_content_stays_online(found) || !posting_book_is_being_sent(post->content->pubs, post->post_id, 0u)) return NULL;
    return "Not changed: this post is being sent right now, and the channel has not answered yet. Wait a minute, then call show:"
           " it says where the post stands.";
}

static const char *closed_for_edit_words(const approval_words_post *post, bool all_quiet) {
    posting_content_approval found;
    const char *on_its_way;
    if (post->state != EDITORIAL_POST_APPROVED_STATE && post->state != EDITORIAL_POST_SCHEDULED_STATE) return NULL;
    if (post->content == NULL || post->channel < 1u || post->channel > POSTING_CONTENT_CHANNELS_CAP) return NULL;
    if (!posting_content_approval_of(post->content, post->post_id, &found)) return NULL;
    on_its_way = way_of_a_text_on_its_way(post, &found);
    return on_its_way != NULL ? on_its_way : way_to_a_new_text(post, &found, all_quiet);
}

void approval_words_closed_for_edit(posting_view_buf *buf, const approval_words_post *post) {
    const char *words = closed_for_edit_words(post, false);
    if (words != NULL) posting_view_buf_cstr(buf, words);
}

bool approval_words_closed_for_edit_quiet(posting_view_buf *buf, const approval_words_post *post, bool all_quiet) {
    const char *words = closed_for_edit_words(post, all_quiet);
    if (words == NULL) return false;
    posting_view_buf_cstr(buf, words);
    return true;
}

bool approval_words_call_without_number(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    if (content == NULL || post_id == NULL) return false;
    for (uint32_t index = 0u; index < POSTING_CONTENT_PUBS_CAP; index++) {
        const posting_content_pub *pub = &content->pubs[index];
        if (pub->is_call_out == 0u || pub->used == 0u || pub->sent.has_left == 0u || pub->remote_id_bytes != 0u) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}
