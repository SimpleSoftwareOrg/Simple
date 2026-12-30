#include <string.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/approval_words/src/approval_named.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/editorial/text_signs/text_signs.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static bool look_up(const approval_words_post *post, posting_content_approval *found) {
    if (!posting_content_approval_of(post->content, post->post_id, found)) {
        *found = (posting_content_approval){0};
        return false;
    }
    if (found->edits_live == 0 && found->is_live == 0 && found->pictures_why == POSTING_APPROVAL_OK &&
        approval_words_picture_form(post->content, post->post_id) != 0) {
        found->pictures_why = APPROVAL_WORDS_PICTURE_FORM;
    }
    return found->revision == post->revision;
}

static bool may_go_out(const approval_words_post *post) {
    return post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE;
}

static const uint8_t *blocked_by(const approval_words_post *post) {
    return posting_content_unclear_pub(post->content, post->post_id, may_go_out(post) ? post->revision : 0u);
}

bool approval_words_is_being_sent(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state,
                                  uint32_t revision) {
    const bool goes_out = post_state == EDITORIAL_POST_APPROVED_STATE || post_state == EDITORIAL_POST_SCHEDULED_STATE;
    if (content == NULL || post_state == EDITORIAL_POST_WITHDRAWN_STATE || post_state == EDITORIAL_POST_REJECTED_STATE) return false;
    return posting_book_is_being_sent(content->pubs, post_id, goes_out ? revision : 0u);
}

static bool is_being_sent(const approval_words_post *post) {
    return approval_words_is_being_sent(post->content, post->post_id, post->state, post->revision);
}

static bool lacks_room(const approval_words_post *post, const posting_content_approval *found) {
    return found->edits_live != 0 && posting_out_text_of(post->content, post->post_id).has_room == 0;
}

static bool is_held_up(const posting_content_approval *found) {
    if (found->event_why != POSTING_APPROVAL_OK) return found->edits_live == 0;
    return found->pictures_why != POSTING_APPROVAL_OK;
}

bool approval_words_may_approve(const approval_words_post *post, posting_content_approval *found) {
    if (!look_up(post, found) || is_being_sent(post)) return false;
    if (blocked_by(post) != NULL || found->without_number != 0) return false;
    if (approval_words_too_late(found) != POSTING_APPROVAL_OK || approval_named_is_off(post)) return false;
    return !is_held_up(found) && !lacks_room(post, found) && found->route_why == POSTING_APPROVAL_OK;
}

static bool goes_or_is_live(const posting_content_pub *pub) {
    return pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE || pub->state == EDITORIAL_PUB_LIVE_STATE;
}

static bool waits_for_its_event(const posting_content_approval *found) {
    if (found->for_edit != POSTING_CONTENT_EDIT_WITH_EVENT || found->older_live == POSTING_CONTENT_LIVE_KEPT) return false;
    return found->send_why == POSTING_APPROVAL_EDIT_ONLY && found->event_why == POSTING_APPROVAL_OK;
}

static bool edit_is_under_way(const approval_words_post *post, const posting_content_approval *found) {
    if (!waits_for_its_event(found)) return false;
    for (uint32_t index = 0; index < POSTING_CONTENT_PUBS_CAP; index++) {
        const posting_content_pub *pub = &post->content->pubs[index];
        if (pub->used == 0 || pub->revision != post->revision || pub->channel != post->channel) continue;
        if (goes_or_is_live(pub) && memcmp(pub->post_id, post->post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool is_left_to_a_person(const approval_words_post *post, const posting_content_approval *found) {
    return found->edits_live != 0 && post->next.is_for_a_person != 0;
}

bool approval_words_may_plan(const approval_words_post *post, posting_content_approval *found) {
    if (!look_up(post, found) || is_left_to_a_person(post, found)) return false;
    return approval_words_send_why(found) == POSTING_APPROVAL_OK || edit_is_under_way(post, found);
}

static uint8_t composed_with_one_picture(const approval_words_post *post) {
    static const char name[EDITORIAL_IMAGE_NAME_BYTES] = {'p', 'o', 's', 't', 'e', 'r'};
    if (!posting_approval_has_no_event(post->event_id)) return 0;
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *held = &post->content->posts[index];
        if (held->used == 0 || memcmp(held->post_id, post->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        return held->image_count == 1u && memcmp(held->images, name, sizeof name) == 0 ? 1 : 0;
    }
    return 0;
}

static bool went_with_its_event(const approval_words_post *post) {
    if (post->state != EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return post->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED || post->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED;
}

static uint8_t late_why(const approval_words_post *post, const posting_content_approval *found) {
    const uint8_t late = approval_words_too_late(found);
    if ((post->state == EDITORIAL_POST_WITHDRAWN_STATE || post->state == EDITORIAL_POST_REJECTED_STATE) &&
        late != POSTING_APPROVAL_OK) return late;
    return post->for_send != 0 ? approval_words_send_why(found) : approval_words_why(found, post->state);
}

static bool waits_for_a_yes(const approval_words_post *post, const posting_content_approval *found) {
    return post->state == EDITORIAL_POST_DRAFT || post->state == EDITORIAL_POST_STALE_STATE || found->approve_again != 0;
}

static uint8_t post_why(const approval_words_post *post, const posting_content_approval *found) {
    if (!may_go_out(post) && blocked_by(post) != NULL) return POSTING_APPROVAL_UNCLEAR;
    if (is_being_sent(post)) return APPROVAL_WORDS_BEING_SENT;
    if (found->without_number != 0) return POSTING_APPROVAL_NO_NUMBER;
    if (lacks_room(post, found)) return APPROVAL_WORDS_NO_ROOM;
    if (waits_for_a_yes(post, found) && approval_named_is_off(post)) return APPROVAL_WORDS_NAMED_OFF;
    if (went_with_its_event(post)) return found->event_why != POSTING_APPROVAL_OK ? found->event_why : POSTING_APPROVAL_NOT_APPROVED;
    return late_why(post, found);
}

static bool is_gone(const approval_words_post *post) {
    return post->state == EDITORIAL_POST_WITHDRAWN_STATE && posting_book_online(post->content->pubs, post->post_id) == NULL;
}

static approval_words_case case_of(const approval_words_post *post, posting_content_approval *found) {
    approval_words_case item = {.post_id = post->post_id, .content = post->content, .found = found, .why = APPROVAL_WORDS_NOT_HELD, .state = post->state,
                                .typed_number = post->next.typed, .will = post->will};
    if (look_up(post, found)) item.why = post_why(post, found);
    item.composed = composed_with_one_picture(post);
    item.is_sending = is_being_sent(post) ? 1u : 0u;
    item.is_gone = is_gone(post) ? 1u : 0u;
    item.settle_pub = item.why == POSTING_APPROVAL_NO_NUMBER ? posting_content_without_number(post->content, post->post_id) : blocked_by(post);
    item.is_older_pack = posting_out_has_open_pack(post->content, post->post_id) ? 1u : 0u;
    item.form = approval_words_picture_form(post->content, post->post_id);
    item.too_long = approval_words_picture_too_long(post->content, post->post_id) ? 1u : 0u;
    return item;
}

static bool refuse_case(posting_view_buf *buf, const approval_words_post *post, approval_words_case *item,
                        const posting_content_approval *found) {
    if (is_left_to_a_person(post, found) && (item->why == POSTING_APPROVAL_OK || waits_for_its_event(found))) {
        posting_view_buf_cstr(buf, item->lead);
        approval_words_put_left(buf, post->next.hold);
        posting_view_buf_cstr(buf, ". Change the message there by hand, then do what `alerts` says. To end it now, call withdraw.");
        return true;
    }
    approval_words_say(buf, item);
    return item->why != POSTING_APPROVAL_OK;
}

__attribute__((noinline)) bool approval_words_refuse(posting_view_buf *buf, const approval_words_post *post, const char *lead,
                                                    posting_content_approval *found) {
    approval_words_case item = case_of(post, found);
    item.lead = lead;
    return refuse_case(buf, post, &item, found);
}

__attribute__((noinline)) bool approval_words_refuse_quiet(posting_view_buf *buf, const approval_words_post *post, const char *lead,
                                                           posting_content_approval *found) {
    approval_words_post sending = *post;
    sending.for_send = post->state == EDITORIAL_POST_APPROVED_STATE || post->state == EDITORIAL_POST_SCHEDULED_STATE ? 1u : 0u;
    approval_words_case item = case_of(&sending, found);
    item.lead = lead;
    item.all_quiet = 1u;
    return refuse_case(buf, &sending, &item, found);
}

bool approval_words_event_hidden(const approval_words_post *post) {
    posting_content_approval found;
    return look_up(post, &found) && found.event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

bool approval_words_is_closed_event(const approval_words_post *post) {
    posting_content_approval found;
    return look_up(post, &found) && approval_words_too_late(&found) != POSTING_APPROVAL_OK;
}

static bool is_about_the_event(uint8_t why) {
    return why == POSTING_APPROVAL_EVENT_GONE || why == POSTING_APPROVAL_EVENT_CANCELLED || why == POSTING_APPROVAL_EVENT_NOT_PUBLIC ||
           why == POSTING_APPROVAL_EVENT_OVER || why == APPROVAL_WORDS_BEGUN;
}

bool approval_words_refuse_withdrawn(posting_view_buf *buf, const approval_words_post *post, posting_content_approval *found) {
    if (post->state != EDITORIAL_POST_WITHDRAWN_STATE || !look_up(post, found)) return false;
    approval_words_case item = case_of(post, found);
    item.lead = "Not approved: ";
    if (item.settle_pub == NULL) item.why = approval_words_why(found, EDITORIAL_POST_DRAFT);
    if (item.why != POSTING_APPROVAL_UNCLEAR && !is_about_the_event(item.why)) return false;
    approval_words_say(buf, &item);
    if (item.why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) {
        posting_view_buf_cstr(buf, " To use it after all, call edit, then approve the new revision.");
    }
    return true;
}

int64_t approval_words_start(const approval_words_post *post) {
    const posting_content_event *event = posting_lines_event(post->content, post->event_id);
    return event != NULL && event->has_core != 0 ? event->start_utc : post->event_start_utc;
}

static const char *lead_of(const approval_words_case *item) {
    if (item->why == APPROVAL_WORDS_NOT_HELD) return "no room: ";
    if (item->why == POSTING_APPROVAL_UNCLEAR && item->state != EDITORIAL_POST_DRAFT) return "not settled: ";
    if (item->why == APPROVAL_WORDS_BEING_SENT) return "wait: ";
    if (item->why == POSTING_APPROVAL_OLD_ONLINE) return "online: ";
    if (item->why == POSTING_APPROVAL_NO_NUMBER) return "online: this post is live and stays online as it is. ";
    if (item->online != 0) return "";
    return item->state == EDITORIAL_POST_DRAFT ? "cannot go out: " : "not sent: ";
}

static bool is_rejected_change(const approval_words_post *post, const posting_content_approval *found) {
    return post->state == EDITORIAL_POST_REJECTED_STATE &&
           (found->edits_live != 0 || posting_content_stays_online(found));
}

static void say_hidden(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    if (!approval_words_hidden_online(post, found)) return;
    posting_view_buf_part(buf, POSTING_PART_ONLINE, "hidden: ");
    approval_words_hidden(buf, post);
    posting_view_buf_raw(buf, ".", 1u);
    posting_lines_put_row_end(buf);
}

static bool say_rejected(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    if (!is_rejected_change(post, found)) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ONLINE, "online: ",
                               "this post is live and stays online as it is. The new text was rejected and does not go out."
                               " To take the post down, call withdraw.");
    posting_lines_put_row_end(buf);
    return true;
}

static bool only_says_online(const approval_words_case *item, const approval_words_post *post, const posting_content_approval *found) {
    if (item->why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return approval_words_hidden_online(post, found);
    return item->why == POSTING_APPROVAL_OK && item->online != 0 && post->state == EDITORIAL_POST_DRAFT;
}

static bool ended_with_its_event(const approval_words_post *post) {
    return post->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED || post->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED;
}

static const char *why_it_goes(uint8_t withdrawn_for) {
    if (withdrawn_for == EDITORIAL_FOLLOW_ALERT_PERSON) return "this post was withdrawn and its message is still online.";
    if (withdrawn_for == EDITORIAL_FOLLOW_ALERT_CANCELLED) return "the event was cancelled, and the message of this post is still online.";
    if (withdrawn_for == EDITORIAL_FOLLOW_ALERT_REMOVED) return "the event was removed, and the message of this post is still online.";
    return "this post is to be taken down, and its message is still online.";
}

static bool stays_by_itself(const approval_words_post *post, uint8_t why) {
    if (post->next.is_withdrawn == 0) return true;
    return post->state == EDITORIAL_POST_WITHDRAWN_STATE && (why == POSTING_APPROVAL_OK || ended_with_its_event(post));
}

static bool may_be_approved(const approval_words_post *post, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OLD_CAME) return item->found->approve_again != 0;
    return post->state == EDITORIAL_POST_DRAFT;
}

static bool brings_it_back(const approval_words_post *post, const approval_words_case *item) {
    if (post->will.kind != APPROVAL_WORDS_CHANGES || !may_be_approved(post, item)) return false;
    return item->found->edits_live != 0 && post->next.typed.len == 0u && post->next.is_moved == 0;
}

static bool is_refused_by_approve(const approval_words_post *post, const approval_words_case *item) {
    if (item->why == POSTING_APPROVAL_OK) return false;
    return post->will.kind == APPROVAL_WORDS_CANNOT || post->will.kind == APPROVAL_WORDS_NOT_ASKED;
}

static bool say_withdrawn(posting_view_buf *buf, const approval_words_post *post, const approval_words_case *item) {
    if (stays_by_itself(post, item->why)) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ONLINE, "online: ", why_it_goes(post->next.withdrawn_for));
    posting_view_buf_mark_online(buf, "resolve");
    posting_view_buf_cstr(buf, " To end it, ");
    if (post->next.typed.len != 0u) posting_view_put_look_first(buf, post->next.typed, POSTING_LINES_LOOK_STEP);
    posting_view_buf_cstr(buf, "delete it there by hand, then call resolve as `alerts` says.");
    if (brings_it_back(post, item)) {
        posting_view_buf_cstr(buf, " Or approve this new text: then the post is wanted again and the text changes the live message.");
    } else if (is_refused_by_approve(post, item)) {
        posting_view_buf_cstr(buf, " A new text does not go out: ");
        if (!approval_words_put_refused(buf, &post->will)) approval_words_put_why(buf, item);
    }
    posting_lines_put_row_end(buf);
    return true;
}

static void say_lead_and_body(posting_view_buf *buf, approval_words_case *item) {
    static const char online[] = "online: ";
    if (core_str_starts_with(core_str_from_cstr(item->lead), core_str_from_cstr(online))) {
        posting_view_buf_part(buf, POSTING_PART_ONLINE, online);
        item->lead += sizeof online - 1u;
    } else {
        posting_view_buf_part(buf, POSTING_PART_OTHER, "");
    }
    approval_words_say(buf, item);
    posting_lines_put_row_end(buf);
}

__attribute__((noinline)) static void say_state(posting_view_buf *buf, const approval_words_post *post,
                      posting_content_approval *found, bool all_quiet) {
    approval_words_case item = case_of(post, found);
    item.all_quiet = all_quiet ? 1u : 0u;
    if (say_withdrawn(buf, post, &item) || say_rejected(buf, post, found)) return;
    item.online = posting_content_stays_online(found) || found->without_number != 0 ? 1u : 0u;
    if (!only_says_online(&item, post, found)) {
        if (item.why == POSTING_APPROVAL_OK) return;
        item.lead = lead_of(&item);
    }
    if (item.lead == NULL || item.lead[0] == '\0') approval_words_after_the_yes(buf, &item);
    else say_lead_and_body(buf, &item);
}

static void put_place(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found) {
    if (found->edits_live == 0 || found->without_number != 0) {
        approval_words_place_line(buf, post->content, found, posting_content_unclear_pub(post->content, post->post_id, 0u) != NULL);
        return;
    }
    posting_view_buf_part(buf, POSTING_PART_PLACE, "place: ");
    if (post->next.typed.len == 0) {
        if (post->next.is_moved != 0) approval_words_moved(buf, &post->next);
        else approval_words_goes_to(buf, post->content, found);
        if (post->next.is_moved == 0) approval_words_beside(buf, &post->next);
    } else {
        posting_view_buf_cstr(buf, "Simple changes nothing in the post that is live; after the approval, ");
        posting_view_put_look_first(buf, post->next.typed, POSTING_LINES_LOOK_STEP);
        posting_view_buf_cstr(buf, "change it there by hand");
    }
    posting_lines_put_row_end(buf);
}

static bool may_still_go_out(const approval_words_post *post, const posting_content_approval *found) {
    return post->state == EDITORIAL_POST_DRAFT || found->approve_again != 0 || may_go_out(post);
}

static void put_sheet_body(posting_view_buf *buf, const approval_words_post *post,
                           const posting_content_approval *found) {
    posting_view_buf_part(buf, POSTING_PART_BUTTON, "button: ");
    approval_words_button(buf, &found->current);
    posting_lines_put_row_end(buf);
    if (!is_rejected_change(post, found)) put_place(buf, post, found);
    approval_words_times(buf, post->content, post->event_id);
}

bool approval_words_show_top(posting_view_buf *buf, const approval_words_post *post, core_str_t text) {
    posting_content_approval found;
    bool may_go;
    posting_view_buf_part(buf, POSTING_PART_HASH, "content_hash: ");
    if (!look_up(post, &found) || !approval_words_put_hash(buf, post, &found)) {
        posting_view_buf_cstr(buf, "none");
        posting_lines_put_row_end(buf);
        return false;
    }
    posting_lines_put_row_end(buf);
    may_go = may_still_go_out(post, &found);
    if (may_go) text_signs_say_unseen(buf, text);
    return may_go && found.is_live == 0u && approval_words_too_late(&found) == POSTING_APPROVAL_OK;
}

void approval_words_show_rest(posting_view_buf *buf, const approval_words_post *post, bool all_quiet) {
    posting_content_approval found;
    if (look_up(post, &found) && found.has_hash != 0u) put_sheet_body(buf, post, &found);
    say_hidden(buf, post, &found);
    say_state(buf, post, &found, all_quiet);
}

void approval_words_show(posting_view_buf *buf, const approval_words_post *post, core_str_t text) {
    approval_words_show_quiet(buf, post, text, false);
}

void approval_words_show_quiet(posting_view_buf *buf, const approval_words_post *post, core_str_t text, bool all_quiet) {
    (void)approval_words_show_top(buf, post, text);
    approval_words_show_rest(buf, post, all_quiet);
}

void approval_words_moved_button(posting_view_buf *buf, const posting_content_state *content,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(content, post_id, &found) || found.button_known == 0) return;
    if (memcmp(&found.approved, &found.current, sizeof found.current) == 0) return;
    posting_view_buf_cstr(buf, " button_address=changed ");
    approval_words_addresses(buf, &found);
}

bool approval_words_refuse_stale_reject(posting_view_buf *buf, const approval_words_post *post,
                                        posting_content_approval *found, bool all_quiet) {
    if (found->phase != POSTING_PHASE_OVER && found->phase != POSTING_PHASE_BEGUN &&
        found->event_why != POSTING_APPROVAL_EVENT_NOT_PUBLIC && found->without_number == 0u &&
        !approval_words_call_without_number(post->content, post->post_id)) return false;
    if (all_quiet) return approval_words_refuse_quiet(buf, post, "Not rejected: ", found);
    return approval_words_refuse(buf, post, "Not rejected: ", found);
}
