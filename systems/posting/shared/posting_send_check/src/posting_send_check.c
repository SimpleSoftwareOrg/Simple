#include <string.h>

#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_send_check/src/posting_send_steps.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

_Static_assert((int)POSTING_ROUTE_ID_BYTES == (int)POSTING_BUTTON_BASE_MAX, "a button base is one route id");
_Static_assert((int)POSTING_BOOK_AROUND_BYTES == (int)POSTING_APPROVAL_HALF_BYTES, "a post keeps the whole half around its text");
_Static_assert((int)POSTING_EVENT_BOOK_NAME_MAX == (int)POSTING_APPROVAL_TITLE_MAX, "an approval covers the whole event title");

static uint8_t pc_week_why(const posting_send_facts *facts, const posting_book_post *post) {
    const post_week_source week = {.events = facts->events, .times = facts->times, .names = facts->names, .zone = facts->zone};
    return post->is_live != 0 || post_week_is_followed(&week, post) ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_NO_ROOM;
}

static uint8_t pc_missing_why(const posting_send_facts *facts, const uint8_t event_id[POSTING_BOOK_ID_BYTES]) {
    if (posting_event_times_removed(facts->times, event_id)) return POSTING_APPROVAL_EVENT_GONE;
    return posting_event_times_holds(facts->times, event_id, POSTING_EVENT_CORE) ? POSTING_APPROVAL_EVENT_NO_ROOM
                                                                                  : POSTING_APPROVAL_EVENT_UNKNOWN;
}

static uint8_t pc_event_why(const posting_send_facts *facts, const posting_book_post *post,
                            const posting_event_book_event *event) {
    if (posting_approval_has_no_event(post->event_id)) return pc_week_why(facts, post);
    if (event == NULL || event->has_core == 0) return pc_missing_why(facts, post->event_id);
    if (event->status == POSTING_CONTENT_STATUS_CANCELLED) return POSTING_APPROVAL_EVENT_CANCELLED;
    if (event->status == POSTING_CONTENT_STATUS_COMPLETED) return POSTING_APPROVAL_EVENT_OVER;
    if (event->status != POSTING_CONTENT_STATUS_PUBLISHED) return POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    return event->start_utc == post->event_start_utc ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_MOVED;
}

bool posting_send_replaces_live(const posting_content_approval *found) {
    return found->older_live != 0 && found->older_live != POSTING_BOOK_LIVE_LEAVING && found->can_edit != 0;
}

bool posting_content_stays_online(const posting_content_approval *found) {
    return found->is_live != 0 || (found->older_live != 0 && found->older_live != POSTING_BOOK_LIVE_LEAVING);
}

bool posting_content_new_text_is_held(const posting_content_approval *found) {
    if (found->is_live != 0 || !posting_content_stays_online(found)) return false;
    return found->approve_again != 0 || (found->marks & POSTING_ROUTE_WEEK_CHANGED) != 0;
}

const posting_event_book_event *posting_send_event_of(const posting_send_facts *facts, const posting_book_post *post) {
    const uint32_t slot = posting_event_book_find(facts->events, post->event_id);
    return slot == PC_NO_SLOT ? NULL : &facts->events[slot];
}

const uint8_t *posting_send_without_number(const posting_send_facts *facts, const posting_book_post *post) {
    return facts->channel.can_edit != 0 ? posting_book_without_number(facts->pubs, post) : NULL;
}

static int64_t pc_start_that_counts(const posting_book_post *post, const posting_content_approval *found) {
    return posting_phase_start_of(post->event_id, posting_book_start_of(found));
}

static bool pc_begun(const posting_send_facts *facts, const posting_book_post *post, const posting_content_approval *found) {
    return posting_missed_begun(pc_start_that_counts(post, found), posting_event_times_now(facts->times));
}

bool posting_send_past_start(const posting_send_facts *facts, const posting_book_post *post, const posting_content_approval *found,
                             int64_t due_utc) {
    return found->is_live == 0 && posting_missed_past_start(due_utc, pc_start_that_counts(post, found), posting_event_times_now(facts->times));
}

uint8_t posting_send_new_why(const posting_send_facts *facts, const posting_book_post *post,
                             const posting_content_approval *found) {
    if (found->older_live != 0) return POSTING_APPROVAL_OLD_ONLINE;
    if (post->sent_again != 0 && pc_begun(facts, post, found)) return POSTING_APPROVAL_EVENT_BEGUN;
    if (found->route_why == POSTING_APPROVAL_NO_ROUTE) return POSTING_APPROVAL_NO_ROUTE;
    return found->marks != 0 ? POSTING_APPROVAL_SETUP_CHANGED : POSTING_APPROVAL_OK;
}

static bool pc_place_took_the_button(const posting_book_post *post, const posting_content_approval *found) {
    if (found->edit_why != POSTING_APPROVAL_BUTTON_CHANGED || post->approval_form != PC_FORM_SEND) return false;
    if (found->is_live != 0 || found->older_live != 0 || found->route.has_place != 0) return false;
    return (found->marks & POSTING_ROUTE_PLACE_CHANGED) != 0 && found->current.status == POSTING_CONTENT_BUTTON_NONE;
}

static uint8_t pc_uncovered_why(const posting_book_post *post, const posting_content_approval *found) {
    return pc_place_took_the_button(post, found) ? POSTING_APPROVAL_SETUP_CHANGED : found->edit_why;
}

static uint8_t pc_send_why(const posting_send_facts *facts, const posting_book_post *post,
                           const posting_content_approval *found) {
    if (found->edit_why == POSTING_APPROVAL_NOT_APPROVED || found->edit_why == POSTING_APPROVAL_OLD_FORM) {
        return found->edit_why;
    }
    if (found->event_why != POSTING_APPROVAL_OK) return found->event_why;
    if (found->edit_why != POSTING_APPROVAL_OK) return pc_uncovered_why(post, found);
    if (post->approval_form != PC_FORM_SEND) return POSTING_APPROVAL_EDIT_ONLY;
    if (posting_send_replaces_live(found)) return POSTING_APPROVAL_OLD_CAME;
    if (found->out == POSTING_BOOK_OUT_MAYBE && found->older_live == 0) return POSTING_APPROVAL_UNCLEAR;
    return post->is_live != 0 ? POSTING_APPROVAL_OK : posting_send_new_why(facts, post, found);
}

static void pc_judge_pictures(const posting_send_facts *facts, const posting_book_post *post,
                              posting_content_approval *found) {
    const posting_route_subject subject = posting_event_book_subject(facts->events, post);
    posting_approval_pictures pictures = {.is_story = posting_route_story_for(facts->places, &subject),
                                          .service = facts->channel.service, .set_max = facts->channel.picture_max};
    posting_content_pictures count;
    posting_send_count_pictures(facts, post, &count);
    pictures.named = count.named;
    pictures.ready = count.ready;
    found->picture_count = pictures.named;
    found->picture_max = posting_approval_pictures_max(&pictures);
    if (found->edits_live == 0) found->pictures_why = posting_approval_pictures_why(&pictures);
}

static void pc_judge_button(const posting_send_facts *facts, posting_content_approval *found) {
    if (found->send_why != POSTING_APPROVAL_OK || facts->channel.sends_event == 0) return;
    if (found->current.status > POSTING_CONTENT_BUTTON_ADDRESS) found->send_why = POSTING_APPROVAL_BUTTON_UNUSABLE;
}

static bool pc_would_go_out(uint8_t why) {
    return why == POSTING_APPROVAL_OK || why == POSTING_APPROVAL_EDIT_ONLY || why == POSTING_APPROVAL_OLD_CAME;
}

bool posting_send_goes_bare(const posting_send_facts *facts, const posting_book_post *post) {
    posting_route_form form;
    if (posting_utf8_says_something(post->text, post->text_bytes) || facts->channel.sends_event == 0) return false;
    if (posting_approval_has_no_event(post->event_id)) return false;
    return posting_send_form_of(facts, post, &form) && form.parts == 0u;
}

static void pc_judge_text(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *found) {
    if (posting_utf8_says_something(post->text, post->text_bytes) || posting_send_goes_bare(facts, post)) return;
    if (found->route_why == POSTING_APPROVAL_OK && found->pictures_why == POSTING_APPROVAL_OK) {
        found->route_why = POSTING_APPROVAL_NO_TEXT;
    }
    if (found->edit_why == POSTING_APPROVAL_OK) found->edit_why = POSTING_APPROVAL_NO_TEXT;
    if (pc_would_go_out(found->send_why)) found->send_why = POSTING_APPROVAL_NO_TEXT;
}

static bool pc_is_posted_by_hand(const posting_send_facts *facts, const posting_book_post *post) {
    const posting_book_pub *online = posting_book_online(facts->pubs, post->post_id);
    return online != NULL && online->mode != POSTING_BOOK_MODE_API;
}

static void pc_note_messages(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    const posting_book_answer answer = posting_book_out_of_text(facts->pubs, post);
    dest->out = answer.out & UINT8_MAX;
    dest->older_live = posting_book_older_live(facts->pubs, post, &answer);
    dest->without_number = posting_send_without_number(facts, post) != NULL ? 1u : 0u;
    if (posting_content_stays_online(dest) && pc_is_posted_by_hand(facts, post)) dest->can_edit = 0;
}

static void pc_judge_parts(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *found) {
    pc_judge_button(facts, found);
    pc_judge_pictures(facts, post, found);
    pc_judge_text(facts, post, found);
}

static void pc_judge_correction(posting_content_approval *found) {
    if (!posting_send_replaces_live(found)) return;
    found->route_why = found->is_live == 0 && found->phase == POSTING_PHASE_OVER ? POSTING_APPROVAL_EVENT_OVER : POSTING_APPROVAL_OK;
    found->edits_live = 1;
}

static uint8_t pc_edit_why(const posting_book_post *post, const posting_content_approval *found) {
    const uint8_t why = posting_book_edit_why(post, found);
    if (why != POSTING_APPROVAL_OK) return why;
    if (post->approval_form > PC_FORM_SEND && found->is_live == 0) {
        if ((found->marks & POSTING_ROUTE_WEEK_CHANGED) != 0) return POSTING_APPROVAL_SETUP_CHANGED;
        if (posting_approval_has_no_event(post->event_id) && found->event_why != POSTING_APPROVAL_OK) return found->event_why;
    }
    return found->edits_live != 0 ? found->route_why : POSTING_APPROVAL_OK;
}

static uint8_t pc_phase(const posting_send_facts *facts, const posting_book_post *post, const posting_event_book_event *event,
                        const posting_content_approval *found) {
    const int64_t end_utc = event != NULL && event->has_core != 0 ? event->end_utc : 0;
    return posting_phase_of(pc_start_that_counts(post, found), end_utc, posting_event_times_now(facts->times));
}

static void pc_judge(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    const posting_event_book_event *event = posting_send_event_of(facts, post);
    if (event != NULL && event->has_core != 0) dest->event_start_utc = event->start_utc;
    dest->event_why = pc_event_why(facts, post, event);
    posting_send_judge_route(facts, post, dest);
    dest->phase = pc_phase(facts, post, event, dest);
    pc_judge_correction(dest);
    dest->edit_why = pc_edit_why(post, dest);
    dest->send_why = pc_send_why(facts, post, dest);
}

void posting_send_judge(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    posting_book_note_post(post, facts->channel.can_edit != 0, dest);
    pc_note_messages(facts, post, dest);
    dest->has_hash = posting_send_hash(facts, post, dest) ? 1u : 0u;
    pc_judge(facts, post, dest);
    pc_judge_parts(facts, post, dest);
}

bool posting_send_glance(const posting_send_facts *facts, const posting_book_post *post, posting_content_approval *dest) {
    if (post->kept.state == POSTING_BOOK_KEPT_NOT) return false;
    posting_book_note_post(post, facts->channel.can_edit != 0, dest);
    dest->older_live = 0;
    posting_send_note_button(facts, post, dest);
    dest->has_hash = post->kept.state == POSTING_BOOK_KEPT_HASH ? 1u : 0u;
    memcpy(dest->hash, post->kept.hash, sizeof dest->hash);
    memcpy(dest->around, post->kept.around, sizeof dest->around);
    pc_judge(facts, post, dest);
    return true;
}

static bool pc_has_its_pictures(const posting_send_facts *facts, const posting_book_post *post, const posting_content_approval *found) {
    return found->pictures_why == POSTING_APPROVAL_OK && facts->channel.is_known != 0 && post->image_count >= facts->channel.picture_min;
}

static bool pc_may_go_without_the_old(const posting_send_facts *facts, const posting_book_post *post) {
    posting_content_approval found;
    posting_send_judge(facts, post, &found);
    if (post->state != POSTING_BOOK_POST_APPROVED || found.send_why != POSTING_APPROVAL_OLD_ONLINE || found.phase != POSTING_PHASE_AHEAD) return false;
    found.older_live = 0;
    found.send_why = posting_send_new_why(facts, post, &found);
    pc_judge_button(facts, &found);
    return found.send_why == POSTING_APPROVAL_OK && pc_has_its_pictures(facts, post, &found);
}

bool posting_send_waits_only_for(const posting_send_facts *facts, const posting_book_post *post, const posting_book_pub *pub) {
    if (posting_book_online(facts->pubs, post->post_id) != pub) return false;
    if (posting_book_withdrawn_send(facts->pubs, post->post_id, post->revision)) return false;
    return pc_may_go_without_the_old(facts, post);
}
