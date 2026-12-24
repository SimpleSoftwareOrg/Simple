#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

_Static_assert(POSTING_CONTENT_ROUTE_ID_BYTES == POSTING_BUTTON_BASE_MAX, "a button base is one route id");
_Static_assert(POSTING_BOOK_AROUND_BYTES == POSTING_APPROVAL_HALF_BYTES, "a post keeps the whole half around its text");
_Static_assert(CALENDAR_TEXT_MAX == POSTING_APPROVAL_TITLE_MAX, "an approval covers the whole event title");

static uint8_t pc_missing_why(const posting_content_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    if (posting_approval_has_no_event(event_id)) return POSTING_APPROVAL_OK;
    if (posting_event_times_removed(&state->times, event_id)) return POSTING_APPROVAL_EVENT_GONE;
    return posting_event_times_holds(&state->times, event_id, POSTING_EVENT_CORE) ? POSTING_APPROVAL_EVENT_NO_ROOM
                                                                                  : POSTING_APPROVAL_EVENT_UNKNOWN;
}

static uint8_t pc_event_why(const posting_content_state *state, const posting_content_post *post,
                            const posting_content_event *event) {
    if (event == NULL || event->has_core == 0) return pc_missing_why(state, post->event_id);
    if (event->status == POSTING_CONTENT_STATUS_CANCELLED) return POSTING_APPROVAL_EVENT_CANCELLED;
    if (event->status == POSTING_CONTENT_STATUS_COMPLETED) return POSTING_APPROVAL_EVENT_OVER;
    if (event->status != POSTING_CONTENT_STATUS_PUBLISHED) return POSTING_APPROVAL_EVENT_NOT_PUBLIC;
    return event->start_utc == post->event_start_utc ? POSTING_APPROVAL_OK : POSTING_APPROVAL_EVENT_MOVED;
}

static bool pc_content_digest(const posting_content_state *state, const posting_content_post *post,
                              uint8_t out[POSTING_APPROVAL_CONTENT_BYTES]) {
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posting_approval_content content = {.text = post->text, .text_bytes = post->text_bytes, .image_count = post->image_count,
                                 .images = post->images, .image_urls = urls, .lang = {post->lang[0], post->lang[1]}};
    if (post->image_count > EDITORIAL_IMAGES_MAX) return false;
    posting_pictures_addresses(posting_content_pictures_of(state, post->event_id), post->images, post->image_count, urls);
    return posting_approval_content_hash(&content, out);
}

static const editorial_channel_desc *pc_desc_of(const posting_content_state *state, uint8_t channel) {
    if (channel < 1 || channel > POSTING_CONTENT_CHANNELS_CAP || state->channels[channel - 1u].has_desc == 0) return NULL;
    return &state->channels[channel - 1u].desc;
}

static bool pc_sends_event(const posting_content_state *state, uint8_t channel) {
    const editorial_channel_desc *desc = pc_desc_of(state, channel);
    return desc != NULL && desc->service == POSTING_CONTENT_SERVICE_WITH_EVENT;
}

bool pc_channel_has(const posting_content_state *state, uint8_t channel, uint16_t flag) {
    const editorial_channel_desc *desc = pc_desc_of(state, channel);
    return desc != NULL && (desc->flags & flag) != 0;
}

static bool pc_replaces_live(const posting_content_approval *found) {
    return found->older_live != 0 && found->older_live != POSTING_CONTENT_LIVE_LEAVING && found->can_edit != 0;
}

bool posting_content_is_beside_live(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    posting_book_answer answer;
    uint8_t older;
    if (slot == PC_NO_SLOT) return false;
    answer = posting_book_out_of_text(state->pubs, &state->posts[slot]);
    older = posting_book_older_live(state->pubs, &state->posts[slot], &answer);
    return older != 0 && older != POSTING_CONTENT_LIVE_LEAVING;
}

bool posting_content_stays_online(const posting_content_approval *found) {
    return found->is_live != 0 || (found->older_live != 0 && found->older_live != POSTING_CONTENT_LIVE_LEAVING);
}

static void pc_event_facts(const posting_content_event *event, posting_approval_facts *facts) {
    if (event == NULL) return;
    if (event->has_name != 0) facts->title = (core_str_t){event->name, event->name_len};
    if (event->has_core == 0) return;
    facts->start_utc = event->start_utc;
    facts->end_utc = event->end_utc;
    facts->has_event = 1u;
}

static const posting_content_event *pc_event_of(const posting_content_state *state, const posting_content_post *post) {
    const uint32_t slot = pc_find_event(state, post->event_id);
    return slot == PC_NO_SLOT ? NULL : &state->events[slot];
}

static void pc_note_button(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    const posting_content_event *event = pc_event_of(state, post);
    const posting_content_route_ids *ids = pc_route_ids_for(state, post);
    const core_str_t slug = event == NULL ? (core_str_t){NULL, 0} : (core_str_t){event->slug, event->slug_len};
    core_str_t base = {NULL, 0};
    if (!posting_approval_has_no_event(post->event_id)) base = posting_route_id_of(ids, EDITORIAL_ROUTE_ID_OTHER);
    posting_content_button_of(base, slug, &dest->current);
}

bool pc_fresh_hash(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    uint8_t content[POSTING_APPROVAL_CONTENT_BYTES];
    posting_approval_facts facts = {.content = content, .sends_event = pc_sends_event(state, post->channel) ? 1u : 0u};
    pc_note_button(state, post, dest);
    facts.button_status = dest->current.status;
    facts.button = (core_str_t){dest->current.address, dest->current.len};
    facts.has_event = posting_approval_has_no_event(post->event_id) ? 0u : 1u;
    pc_event_facts(pc_event_of(state, post), &facts);
    return pc_content_digest(state, post, content) && posting_approval_hash(&facts, dest->hash) &&
           posting_approval_around(&facts, dest->around);
}

const uint8_t *posting_content_unclear_pub(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                           uint32_t revision) {
    posting_book_send send = {.post_id = post_id, .revision = revision};
    return state == NULL || post_id == NULL ? NULL : posting_book_other_send(state->pubs, &send);
}

static const uint8_t *pc_without_number(const posting_content_state *state, const posting_content_post *post) {
    return pc_channel_has(state, post->channel, EDITORIAL_CHAN_CAN_EDIT) ? posting_book_without_number(state->pubs, post) : NULL;
}

const uint8_t *posting_content_without_number(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL || post_id == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    return slot == PC_NO_SLOT ? NULL : pc_without_number(state, &state->posts[slot]);
}

const posting_route_ids *posting_content_sent_place(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub = state == NULL || pub_id == NULL ? PC_NO_SLOT : posting_book_find_pub(state->pubs, pub_id);
    return pub == PC_NO_SLOT ? NULL : posting_book_sent_place(&state->pubs[pub]);
}

bool posting_content_place_held(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t pub = posting_book_find_pub(state->pubs, pub_id);
    uint32_t post = pub == PC_NO_SLOT ? PC_NO_SLOT : posting_book_find_post(state->posts, state->pubs[pub].post_id);
    return post != PC_NO_SLOT && pc_stands_here(state, &state->posts[post], &state->pubs[pub]);
}

static int64_t pc_start_that_counts(const posting_content_post *post, const posting_content_approval *found) {
    return posting_phase_start_of(post->event_id, posting_book_start_of(found));
}

static bool pc_begun(const posting_content_state *state, const posting_content_post *post, const posting_content_approval *found) {
    return posting_missed_begun(pc_start_that_counts(post, found), posting_event_times_now(&state->times));
}

bool pc_past_start(const posting_content_state *state, const posting_content_post *post, const posting_content_approval *found,
                   int64_t due_utc) {
    return found->is_live == 0 && posting_missed_past_start(due_utc, pc_start_that_counts(post, found), posting_event_times_now(&state->times));
}

static uint8_t pc_new_send_why(const posting_content_state *state, const posting_content_post *post,
                               const posting_content_approval *found) {
    if (found->older_live != 0) return POSTING_APPROVAL_OLD_ONLINE;
    if (post->sent_again != 0 && pc_begun(state, post, found)) return POSTING_APPROVAL_EVENT_BEGUN;
    if (found->route_why == POSTING_APPROVAL_NO_ROUTE) return POSTING_APPROVAL_NO_ROUTE;
    return found->marks != 0 ? POSTING_APPROVAL_SETUP_CHANGED : POSTING_APPROVAL_OK;
}

static uint8_t pc_send_why(const posting_content_state *state, const posting_content_post *post,
                           const posting_content_approval *found) {
    if (found->edit_why == POSTING_APPROVAL_NOT_APPROVED || found->edit_why == POSTING_APPROVAL_OLD_FORM) {
        return found->edit_why;
    }
    if (found->event_why != POSTING_APPROVAL_OK) return found->event_why;
    if (found->edit_why != POSTING_APPROVAL_OK) return found->edit_why;
    if (post->approval_form != PC_FORM_SEND) return POSTING_APPROVAL_EDIT_ONLY;
    if (pc_replaces_live(found)) return POSTING_APPROVAL_OLD_CAME;
    if (found->out == POSTING_BOOK_OUT_MAYBE && found->older_live == 0) return POSTING_APPROVAL_UNCLEAR;
    return post->is_live != 0 ? POSTING_APPROVAL_OK : pc_new_send_why(state, post, found);
}

static void pc_judge_pictures(const posting_content_state *state, const posting_content_post *post,
                              posting_content_approval *found) {
    const editorial_channel_desc *desc = pc_desc_of(state, post->channel);
    posting_content_pictures count = {.named = post->image_count};
    posting_approval_pictures pictures = {.is_story = posting_content_post_story_of(state, post->post_id, post->channel)};
    if (desc != NULL) pictures.service = desc->service;
    if (desc != NULL && (desc->flags & EDITORIAL_CHAN_IMAGE_UNLIMITED) == 0) pictures.set_max = desc->image_max;
    (void)posting_content_picture_count(state, post->post_id, &count);
    pictures.named = count.named;
    pictures.ready = count.ready;
    found->picture_count = pictures.named;
    found->picture_max = posting_approval_pictures_max(&pictures);
    if (found->edits_live == 0) found->pictures_why = posting_approval_pictures_why(&pictures);
}

static void pc_judge_button(const posting_content_state *state, uint8_t channel, posting_content_approval *found) {
    if (found->send_why != POSTING_APPROVAL_OK || !pc_sends_event(state, channel)) return;
    if (found->current.status > POSTING_CONTENT_BUTTON_ADDRESS) found->send_why = POSTING_APPROVAL_BUTTON_UNUSABLE;
}

static bool pc_would_go_out(uint8_t why) {
    return why == POSTING_APPROVAL_OK || why == POSTING_APPROVAL_EDIT_ONLY || why == POSTING_APPROVAL_OLD_CAME;
}

bool posting_content_goes_bare(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = state == NULL ? PC_NO_SLOT : pc_find_post(state, post_id);
    posting_route_form form;
    if (slot == PC_NO_SLOT) return false;
    const posting_content_post *post = &state->posts[slot];
    if (posting_utf8_says_something(post->text, post->text_bytes) || !pc_sends_event(state, post->channel)) return false;
    if (posting_approval_has_no_event(post->event_id)) return false;
    return posting_content_post_form_of(state, post_id, &form) && form.parts == 0u;
}

static void pc_judge_text(const posting_content_state *state, const posting_content_post *post, posting_content_approval *found) {
    if (posting_utf8_says_something(post->text, post->text_bytes) || posting_content_goes_bare(state, post->post_id)) return;
    if (found->route_why == POSTING_APPROVAL_OK && found->pictures_why == POSTING_APPROVAL_OK) {
        found->route_why = POSTING_APPROVAL_NO_TEXT;
    }
    if (found->edit_why == POSTING_APPROVAL_OK) found->edit_why = POSTING_APPROVAL_NO_TEXT;
    if (pc_would_go_out(found->send_why)) found->send_why = POSTING_APPROVAL_NO_TEXT;
}

static void pc_note_messages(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    const posting_book_answer answer = posting_book_out_of_text(state->pubs, post);
    dest->out = answer.out & UINT8_MAX;
    dest->older_live = posting_book_older_live(state->pubs, post, &answer);
    dest->without_number = pc_without_number(state, post) != NULL ? 1u : 0u;
}

static void pc_judge_parts(const posting_content_state *state, const posting_content_post *post, posting_content_approval *found) {
    pc_judge_button(state, post->channel, found);
    pc_judge_pictures(state, post, found);
    pc_judge_text(state, post, found);
}

static void pc_judge_correction(posting_content_approval *found) {
    if (!pc_replaces_live(found)) return;
    found->route_why = found->is_live == 0 && found->phase == POSTING_PHASE_OVER ? POSTING_APPROVAL_EVENT_OVER : POSTING_APPROVAL_OK;
    found->edits_live = 1;
}

static uint8_t pc_phase(const posting_content_state *state, const posting_content_post *post, const posting_content_event *event,
                        const posting_content_approval *found) {
    const int64_t end_utc = event != NULL && event->has_core != 0 ? event->end_utc : 0;
    return posting_phase_of(pc_start_that_counts(post, found), end_utc, posting_event_times_now(&state->times));
}

static void pc_judge(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    const posting_content_event *event = pc_event_of(state, post);
    if (event != NULL && event->has_core != 0) dest->event_start_utc = event->start_utc;
    dest->event_why = pc_event_why(state, post, event);
    pc_judge_route(state, post, dest);
    dest->phase = pc_phase(state, post, event, dest);
    pc_judge_correction(dest);
    dest->edit_why = posting_book_edit_why(post, dest);
    if (dest->edit_why == POSTING_APPROVAL_OK && dest->edits_live != 0) dest->edit_why = dest->route_why;
    dest->send_why = pc_send_why(state, post, dest);
}

void pc_check_approval(const posting_content_state *state, const posting_content_post *post,
                       posting_content_approval *dest) {
    posting_book_note_post(post, pc_channel_has(state, post->channel, EDITORIAL_CHAN_CAN_EDIT), dest);
    pc_note_messages(state, post, dest);
    dest->has_hash = pc_fresh_hash(state, post, dest) ? 1u : 0u;
    pc_judge(state, post, dest);
    pc_judge_parts(state, post, dest);
}

bool posting_content_glance(const posting_content_state *state, const posting_content_post *post, posting_content_approval *dest) {
    if (post->kept.state == POSTING_BOOK_KEPT_NOT) return false;
    posting_book_note_post(post, pc_channel_has(state, post->channel, EDITORIAL_CHAN_CAN_EDIT), dest);
    dest->older_live = 0;
    pc_note_button(state, post, dest);
    dest->has_hash = post->kept.state == POSTING_BOOK_KEPT_HASH ? 1u : 0u;
    memcpy(dest->hash, post->kept.hash, sizeof dest->hash);
    memcpy(dest->around, post->kept.around, sizeof dest->around);
    pc_judge(state, post, dest);
    return true;
}

bool posting_content_approval_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 posting_content_approval *dest) {
    uint32_t slot;
    if (state == NULL || post_id == NULL || dest == NULL) return false;
    slot = pc_find_post(state, post_id);
    if (slot == PC_NO_SLOT) return false;
    pc_check_approval(state, &state->posts[slot], dest);
    return true;
}

static bool pc_has_its_pictures(const posting_content_state *state, const posting_content_post *post, const posting_content_approval *found) {
    const editorial_channel_desc *desc = pc_desc_of(state, post->channel);
    return found->pictures_why == POSTING_APPROVAL_OK && desc != NULL && post->image_count >= desc->image_min;
}

static bool pc_may_go_without_the_old(const posting_content_state *state, const posting_content_post *post) {
    posting_content_approval found;
    pc_check_approval(state, post, &found);
    if (post->state != POSTING_BOOK_POST_APPROVED || found.send_why != POSTING_APPROVAL_OLD_ONLINE || found.phase != POSTING_PHASE_AHEAD) return false;
    found.older_live = 0;
    found.send_why = pc_new_send_why(state, post, &found);
    pc_judge_button(state, post->channel, &found);
    return found.send_why == POSTING_APPROVAL_OK && pc_has_its_pictures(state, post, &found);
}

bool posting_content_waits_only_for(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint32_t pub = posting_book_find_pub(state->pubs, pub_id);
    const uint32_t post = pub == PC_NO_SLOT ? PC_NO_SLOT : posting_book_find_post(state->posts, state->pubs[pub].post_id);
    if (post == PC_NO_SLOT || posting_book_online(state->pubs, state->posts[post].post_id) != &state->pubs[pub]) return false;
    if (posting_book_withdrawn_send(state->pubs, state->posts[post].post_id, state->posts[post].revision)) return false;
    return pc_may_go_without_the_old(state, &state->posts[post]);
}

static void pc_begin_approval(posting_content_post *post) {
    memset(post->approved_around, 0, sizeof post->approved_around);
    memset(&post->approved_button, 0, sizeof post->approved_button);
    post->approval_form = PC_FORM_OLD;
    post->button_known = 0;
    post->lost_why = 0;
}

bool pc_take_approval(posting_content_state *state, uint32_t slot, const uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_content_post *post = &state->posts[slot];
    posting_content_approval found;
    pc_check_approval(state, post, &found);
    pc_begin_approval(post);
    memcpy(post->approved_hash, hash, EDITORIAL_HASH_BYTES);
    post->has_approval = 1;
    pc_keep_hash(state, slot);
    post->state = EDITORIAL_POST_APPROVED_STATE;
    if (found.has_hash == 0 || memcmp(found.hash, hash, EDITORIAL_HASH_BYTES) != 0) return false;
    post->approval_form = pc_replaces_live(&found) ? PC_FORM_EDIT : PC_FORM_SEND;
    if (found.event_why != POSTING_APPROVAL_OK) post->approval_form = PC_FORM_EDIT_WITHOUT_EVENT;
    memcpy(post->approved_around, found.around, sizeof post->approved_around);
    post->approved_button = found.current;
    post->button_known = 1;
    post->setup = (posting_route_setup){.route = found.route, .counts = pc_counts_of(state, post->channel)};
    return pc_replaces_live(&found);
}

static uint8_t pc_lost_why(const posting_content_state *state, const posting_content_post *post, const posting_content_approval *found, uint8_t new_state) {
    if (post->approval_form > PC_FORM_SEND) return found->edit_why;
    if (new_state == EDITORIAL_POST_STALE_STATE && post->is_live != 0 && found->send_why == POSTING_APPROVAL_OK) return pc_new_send_why(state, post, found);
    return found->send_why;
}

void pc_drop_approval(posting_content_state *state, uint32_t slot, uint8_t new_state) {
    posting_content_post *post = &state->posts[slot];
    posting_content_approval found;
    if (post->has_approval == 0) return;
    pc_check_approval(state, post, &found);
    post->lost_why = pc_lost_why(state, post, &found, new_state);
    post->earlier_why = post->lost_why;
    post->has_approval = 0;
    post->approval_form = PC_FORM_OLD;
    memset(post->approved_hash, 0, EDITORIAL_HASH_BYTES);
    pc_keep_hash(state, slot);
}
