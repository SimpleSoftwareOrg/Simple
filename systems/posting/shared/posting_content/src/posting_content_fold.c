#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_calls/posting_calls.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { FOLD_MICROS_PER_S = 1000000 };

_Static_assert(POSTING_BOOK_ID_BYTES == EDITORIAL_ID_BYTES, "a row holds a whole id");
_Static_assert(POSTING_BOOK_HASH_BYTES == EDITORIAL_HASH_BYTES, "a row holds a whole hash");
_Static_assert(POSTING_BOOK_LANG_BYTES == EDITORIAL_LANG_BYTES, "a row holds a whole language");
_Static_assert(POSTING_BOOK_IMAGES_BYTES == EDITORIAL_IMAGES_BYTES, "a row holds every picture name");
_Static_assert(POSTING_BOOK_TEXT_MAX == EDITORIAL_TEXT_MAX, "a row holds the longest text");
_Static_assert(POSTING_BOOK_REMOTE_ID_MAX == EDITORIAL_REMOTE_ID_MAX, "a row holds the longest number");
_Static_assert(POSTING_BOOK_POST_DRAFT == EDITORIAL_POST_DRAFT, "the book knows a draft");
_Static_assert(POSTING_BOOK_POST_STALE == EDITORIAL_POST_STALE_STATE, "the book knows a stale post");
_Static_assert(POSTING_BOOK_POST_APPROVED == EDITORIAL_POST_APPROVED_STATE, "the book knows an approved post");
_Static_assert(POSTING_BOOK_POST_SCHEDULED == EDITORIAL_POST_SCHEDULED_STATE, "the book knows a scheduled post");
_Static_assert(POSTING_BOOK_POST_REJECTED == EDITORIAL_POST_REJECTED_STATE, "the book knows a rejected post");
_Static_assert(POSTING_BOOK_POST_WITHDRAWN == EDITORIAL_POST_WITHDRAWN_STATE, "the book knows a withdrawn post");
_Static_assert(POSTING_BOOK_PUB_DUE == EDITORIAL_PUB_DUE_STATE, "the book knows a planned send");
_Static_assert(POSTING_BOOK_PUB_IN_FLIGHT == EDITORIAL_PUB_IN_FLIGHT_STATE, "the book knows a send on its way");
_Static_assert(POSTING_BOOK_PUB_UNKNOWN == EDITORIAL_PUB_UNKNOWN_STATE, "the book knows a lost answer");
_Static_assert(POSTING_BOOK_PUB_WAITS == EDITORIAL_PUB_WAITS_PERSON_STATE, "the book knows a send that waits");
_Static_assert(POSTING_BOOK_WAIT_UNKNOWN == EDITORIAL_WAIT_UNKNOWN, "the book knows why a send waits");
_Static_assert(POSTING_BOOK_PUB_LIVE == EDITORIAL_PUB_LIVE_STATE, "the book knows a post that is online");
_Static_assert(POSTING_BOOK_MODE_API == EDITORIAL_MODE_API, "the book knows a send over the channel's own way");
_Static_assert(POSTING_BOOK_MODE_DESK == EDITORIAL_MODE_DESK, "the book knows a send by a worker");
_Static_assert(POSTING_BOOK_PUB_FAILED == EDITORIAL_PUB_FAILED_STATE, "the book knows a failed send");
_Static_assert((int)POSTING_CALLS_SEND == (int)CHANNELS_OP_SEND && (int)POSTING_CALLS_EDIT == (int)CHANNELS_OP_EDIT, "a call that sends or changes");
_Static_assert((int)POSTING_CALLS_DELETE == (int)CHANNELS_OP_DELETE && (int)POSTING_CALLS_PUBLISH == (int)CHANNELS_OP_PUBLISH_STEP, "or ends");
_Static_assert((int)POSTING_CALLS_LIVE == (int)CHANNELS_RESULT_LIVE && (int)POSTING_CALLS_UNKNOWN == (int)CHANNELS_RESULT_UNKNOWN, "its result");
_Static_assert((int)POSTING_CALLS_RATE_LIMITED == (int)CHANNELS_RESULT_RATE_LIMITED && (int)POSTING_CALLS_QUEUE_BUSY == (int)CHANNELS_RESULT_QUEUE_BUSY &&
                   (int)POSTING_CALLS_CONTENT_REFUSED == (int)CHANNELS_RESULT_CONTENT_REFUSED &&
                   (int)POSTING_CALLS_AUTH_REFUSED == (int)CHANNELS_RESULT_AUTH_REFUSED, "every refusal");
_Static_assert((int)POSTING_CALLS_CONTAINER == (int)CHANNELS_STEP_CONTAINER && (int)POSTING_CALLS_NOT_SENT == (int)OUTCALL_OUTCOME_REFUSED, "and its step");

void pc_bump_unapplied(posting_content_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

uint64_t pc_take_order(posting_content_state *state) {
    if (state->next_order < UINT64_MAX) state->next_order++;
    return state->next_order;
}

uint32_t pc_find_post(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = posting_book_find_post(state->posts, post_id);
    return slot < POSTING_CONTENT_POSTS_CAP ? slot : PC_NO_SLOT;
}

uint32_t pc_alloc_post(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    uint32_t slot = revision == 1u ? posting_book_place_post(state->posts, post_id) : pc_find_post(state, post_id);
    if (slot < POSTING_CONTENT_POSTS_CAP) return slot;
    if (state->posts_dropped < UINT32_MAX) state->posts_dropped++;
    return PC_NO_SLOT;
}

uint32_t pc_find_pub(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = posting_book_find_pub(state->pubs, pub_id);
    return slot < POSTING_CONTENT_PUBS_CAP ? slot : PC_NO_SLOT;
}

uint32_t pc_alloc_pub(posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = posting_book_place_pub(state->pubs, pub_id);
    if (slot < POSTING_CONTENT_PUBS_CAP) return slot;
    if (state->pubs_dropped < UINT32_MAX) state->pubs_dropped++;
    return PC_NO_SLOT;
}

uint32_t pc_find_event(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    return posting_event_book_find(state->events, event_id);
}

static bool draft_valid(const editorial_post_drafted *event, ev_bytes tail) {
    if (pc_all_zero(event->post_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (event->text_bytes > EDITORIAL_TEXT_MAX || event->text_bytes != tail.len) return false;
    if (event->image_count > EDITORIAL_IMAGES_MAX || !pc_valid_lang(event->lang)) return false;
    return pc_all_zero(event->reserved, sizeof event->reserved);
}

void posting_content_book_on_draft(void *raw, const ev_head *head, const editorial_post_drafted *event,
                                   ev_bytes tail) {
    posting_book_new_post draft = {.post_id = event->post_id, .event_id = event->event_id, .images = event->images, .lang = event->lang,
                                   .text = tail.bytes, .event_start_utc = event->event_start_utc, .revision = event->revision,
                                   .text_bytes = event->text_bytes, .channel = event->channel, .brand = event->brand,
                                   .kind = event->kind, .image_count = event->image_count};
    posting_content_state *state = raw;
    uint32_t slot;
    posting_event_times_see(&state->times, head->time_us);
    if (!draft_valid(event, tail)) { pc_bump_unapplied(state); return; }
    slot = pc_alloc_post(state, event->post_id, event->revision);
    if (slot == PC_NO_SLOT) return;
    draft.order = pc_take_order(state);
    posting_book_start_post(&state->posts[slot], &draft);
    pc_note_use(state, event->post_id);
    pc_note_set(state, &state->posts[slot], pc_seconds_of(head->time_us));
}

static void mark_post_inactive(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               uint32_t revision, uint8_t new_state) {
    uint32_t slot = posting_book_find_revision(state->posts, post_id, revision);
    if (slot == PC_NO_SLOT) return;
    pc_drop_approval(state, slot, new_state);
    state->posts[slot].state = new_state;
    pc_note_use(state, post_id);
}

void posting_content_book_on_stale(void *raw, const ev_head *head, const editorial_post_stale *event) {
    posting_content_state *state = raw;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_STALE_STATE);
}

void posting_content_book_on_appr(void *raw, const ev_head *head, const editorial_post_approved *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->revision == 0 || event->person == 0) { pc_bump_unapplied(state); return; }
    slot = posting_book_find_revision(state->posts, event->post_id, event->revision);
    if (slot == PC_NO_SLOT) return;
    posting_book_note_approved(state->pubs, event->post_id, pc_take_approval(state, slot, event->content_hash));
    state->posts[slot].picture_since_utc = state->posts[slot].pictures_utc;
    state->posts[slot].held = 0;
    pc_note_use(state, event->post_id);
    pc_note_held(state, event->post_id);
}

void posting_content_book_on_sched(void *raw, const ev_head *head, const editorial_post_scheduled *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    slot = posting_book_find_revision(state->posts, event->post_id, event->revision);
    if (slot == PC_NO_SLOT) return;
    posting_book_plan(&state->posts[slot], event->due_utc);
    state->posts[slot].order = pc_take_order(state);
    pc_note_use(state, event->post_id);
}

void posting_content_book_on_rej(void *raw, const ev_head *head, const editorial_post_rejected *event,
                                 ev_bytes tail) {
    posting_content_state *state = raw;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_REJECTED_STATE);
}

static bool stays_online(const posting_content_state *state, uint8_t channel) {
    return !pc_channel_has(state, channel, EDITORIAL_CHAN_CAN_DELETE);
}

void posting_content_book_on_wdr(void *raw, const ev_head *head, const editorial_post_withdrawn *event,
                                 ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    mark_post_inactive(state, event->post_id, event->revision, EDITORIAL_POST_WITHDRAWN_STATE);
    posting_book_note_withdrawn(state->pubs, &(posting_book_send){.post_id = event->post_id, .revision = event->revision}, event->reason);
    slot = posting_book_find_revision(state->posts, event->post_id, event->revision);
    if (event->reason != EDITORIAL_WITHDRAW_PERSON || slot == PC_NO_SLOT) return;
    posting_book_end_live(&state->posts[slot], stays_online(state, state->posts[slot].channel));
    posting_book_note_unwanted(state->pubs, event->post_id, !stays_online(state, state->posts[slot].channel));
}

static void note_sent(const posting_content_state *state, posting_content_pub *pub, bool again) {
    const posting_send_facts facts = pc_facts_of(state, pub->channel);
    posting_send_note_sent(&facts, pub, again);
}

static bool due_can_be_read(const editorial_pub_due *event) {
    if (pc_all_zero(event->pub_id, EDITORIAL_ID_BYTES) || event->revision == 0) return false;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    return event->mode >= EDITORIAL_MODE_API && event->mode <= EDITORIAL_MODE_DESK;
}

void posting_content_book_on_pdue(void *raw, const ev_head *head, const editorial_pub_due *event) {
    posting_book_new_pub send = {.pub_id = event->pub_id, .post_id = event->post_id, .due_utc = event->due_utc,
                                 .revision = event->revision, .channel = event->channel, .mode = event->mode};
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (!due_can_be_read(event)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_alloc_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT || (event->due_utc != 0 && posting_book_is_out(&state->pubs[slot]))) return;
    if (posting_book_is_unclear(&state->pubs[slot], false)) posting_book_note_again(state->posts, &state->pubs[slot]);
    send.order = pc_take_order(state);
    bool again = posting_book_start_pub(&state->pubs[slot], &send);
    note_sent(state, &state->pubs[slot], again);
    pc_note_use(state, event->post_id);
    state->pubs[slot].has_picture = posting_book_sends_picture(state->posts, event->post_id, event->revision);
}

void posting_content_book_on_pflt(void *raw, const ev_head *head, const editorial_pub_in_flight *event) {
    posting_content_state *state = raw;
    uint32_t slot = pc_find_pub(state, event->pub_id);
    (void)head;
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    state->pubs[slot].is_final = 0;
}

void posting_content_book_on_started(void *raw, const ev_head *head, const channels_started *event) {
    posting_content_state *state = raw;
    uint32_t slot = pc_find_pub(state, event->pub_id);
    (void)head;
    if (slot == PC_NO_SLOT) return;
    posting_calls_note_started(&state->pubs[slot], event->operation);
}

void posting_content_book_on_go(void *raw, const ev_head *head, const outcall_go *event) {
    posting_content_state *state = raw;
    channels_call_arg arg;
    uint32_t slot;
    (void)head;
    memcpy(&arg, event->arg, sizeof arg);
    slot = pc_find_pub(state, arg.pub_id);
    if (slot != PC_NO_SLOT) posting_calls_note_left(&state->pubs[slot], event->operation);
}

void posting_content_book_on_ended(void *raw, const ev_head *head, const channels_ended *event) {
    const posting_calls_end end = {.operation = event->operation, .http_status = event->http_status, .step = event->step,
                                   .result = event->result, .outcome = event->outcall_outcome};
    posting_content_state *state = raw;
    uint32_t slot = pc_find_pub(state, event->pub_id);
    (void)head;
    if (slot == PC_NO_SLOT) return;
    posting_calls_note_ended(&state->pubs[slot], &end);
    pc_note_held(state, state->pubs[slot].post_id);
}

static bool pub_live_valid(const editorial_pub_live *event, ev_bytes tail) {
    uint32_t sum = (uint32_t)event->remote_id_bytes + (uint32_t)event->url_bytes;
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) return false;
    return sum == tail.len && pc_all_zero(event->reserved, sizeof event->reserved);
}

static void note_live(posting_content_state *state, const posting_content_pub *pub) {
    posting_book_note_live(state->posts, pub);
    pc_note_use(state, pub->post_id);
}

void posting_content_book_on_plive(void *raw, const ev_head *head, const editorial_pub_live *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    posting_content_pub *pub;
    (void)head;
    if (!pub_live_valid(event, tail)) { pc_bump_unapplied(state); return; }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    pub = &state->pubs[slot];
    posting_book_note_arrived(pub);
    posting_book_note_late_change(state->pubs, pub);
    if (event->confirmed != 0 && event->actor == EDITORIAL_PUB_ACTOR_SYSTEM) pub->is_closed = 0;
    note_live(state, pub);
    pub->is_final = 1;
    if (event->remote_id_bytes > 0 && tail.bytes != NULL) posting_book_set_number(pub, tail.bytes, event->remote_id_bytes);
    pc_note_held(state, pub->post_id);
}

static uint8_t why_held(const posting_content_state *state, const posting_content_pub *pub, const editorial_pub_failed *event) {
    const uint32_t slot = posting_book_find_revision(state->posts, pub->post_id, pub->revision);
    posting_content_approval found;
    if (event->actor != EDITORIAL_PUB_ACTOR_SYSTEM || event->http_status != 0) return POSTING_CONTENT_NOT_HELD;
    if (event->outcome != OUTCALL_OUTCOME_REFUSED || event->error_bytes != 0) return POSTING_CONTENT_NOT_HELD;
    if (slot == PC_NO_SLOT) return POSTING_CONTENT_HELD_UNKNOWN;
    pc_check_approval(state, &state->posts[slot], &found);
    if (found.send_why == POSTING_APPROVAL_OK) return POSTING_CONTENT_HELD_UNKNOWN;
    return found.send_why;
}

uint8_t posting_content_held_why(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = pc_find_pub(state, pub_id);
    if (slot == PC_NO_SLOT) return POSTING_CONTENT_NOT_HELD;
    return state->pubs[slot].sent.held_why;
}

void posting_content_book_on_pfail(void *raw, const ev_head *head, const editorial_pub_failed *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->error_bytes != tail.len || event->retryable > 1 ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].sent.held_why = why_held(state, &state->pubs[slot], event);
    state->pubs[slot].state = EDITORIAL_PUB_FAILED_STATE;
    if (event->actor == EDITORIAL_PUB_ACTOR_SYSTEM) posting_book_note_given_up(&state->pubs[slot]);
    else posting_book_note_not_there(&state->pubs[slot]);
    posting_book_note_settled(&state->pubs[slot]);
    state->pubs[slot].retryable = event->retryable;
    state->pubs[slot].is_final = event->retryable == 0 ? 1u : 0u;
}

void posting_content_book_on_punk(void *raw, const ev_head *head, const editorial_pub_unknown *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (!pc_all_zero(event->reserved, sizeof event->reserved)) { pc_bump_unapplied(state); return; }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_UNKNOWN_STATE;
    state->pubs[slot].is_final = 0;
    pc_note_held(state, state->pubs[slot].post_id);
}

void posting_content_book_on_pwait(void *raw, const ev_head *head, const editorial_pub_waits_person *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (event->note_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = pc_find_pub(state, event->pub_id);
    if (slot == PC_NO_SLOT) return;
    state->pubs[slot].state = EDITORIAL_PUB_WAITS_PERSON_STATE;
    state->pubs[slot].wait_reason = event->reason;
    state->pubs[slot].is_final = 0;
}

static void count_mode(posting_content_state *state, const ev_head *head, uint8_t channel, uint8_t said) {
    posting_content_channel *slot = &state->channels[channel - 1u];
    posting_channel_mode_change change = {.was = slot->mode};
    slot->mode_said = said;
    slot->mode = posting_channel_mode_of(said);
    if (slot->has_desc != 0) slot->desc.mode = slot->mode;
    if (posting_channel_mode_hands_over(slot->mode)) posting_book_note_handed(state->pubs, channel);
    if (!ev_time_known(head)) return;
    change.now = slot->mode;
    change.now_utc = posting_zone_floor_div(head->time_us, FOLD_MICROS_PER_S);
    posting_book_keep_back(state->posts, channel, &change);
}

void posting_content_book_on_cset(void *raw, const ev_head *head, const editorial_channel_set *event,
                                  ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_channel *slot;
    posting_event_times_see(&state->times, head->time_us);
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1 ||
        event->name_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = &state->channels[event->channel - 1u];
    slot->has_set = 1;
    count_mode(state, head, event->channel, posting_channel_mode_by_setting(slot->mode_said, event->mode));
    slot->enabled = event->enabled;
    posting_last_look_enabled(&state->last_look, event->channel, event->enabled != 0);
}

void posting_content_book_on_cdesc(void *raw, const ev_head *head, const editorial_channel_desc *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_content_channel *slot;
    (void)head;
    if (event->channel < 1 || event->channel > EDITORIAL_CHANNELS_MAX || event->enabled > 1 ||
        event->name_bytes != tail.len || !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    slot = &state->channels[event->channel - 1u];
    slot->desc = *event;
    slot->has_desc = 1;
    count_mode(state, head, event->channel, posting_channel_mode_by_descriptor(slot->mode_said, event->mode));
    if (slot->has_set == 0) slot->enabled = event->enabled;
    posting_last_look_enabled(&state->last_look, event->channel, event->enabled != 0);
    pc_keep_hashes_of_channel(state, event->channel);
}

void posting_content_book_on_ibase(void *raw, const ev_head *head, const editorial_image_base_set *event,
                                   ev_bytes tail) {
    posting_content_state *state = raw;
    posting_pictures_base_rc taken;
    (void)head;
    if (event->base_bytes > POSTING_CONTENT_IMAGE_BASE_MAX || event->base_bytes != tail.len ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        pc_bump_unapplied(state);
        return;
    }
    taken = posting_pictures_take_base(state->image_base, &state->image_base_bytes, tail.bytes, event->base_bytes);
    state->has_image_base = state->image_base_bytes != 0 ? 1u : 0u;
    if (taken == POSTING_PICTURES_BASE_REFUSED) pc_bump_unapplied(state);
    if (taken == POSTING_PICTURES_BASE_CHANGED) state->changes.base += 1u;
}

void posting_content_book_on_zone(void *raw, const ev_head *head, const editorial_rule_zone_set *event) {
    posting_content_state *state = raw;
    posting_zone_setting setting = pc_zone_setting(event);
    (void)head;
    if (!posting_zone_valid(&setting)) { pc_bump_unapplied(state); return; }
    if (state->has_zone != 0 && memcmp(&state->zone, event, sizeof *event) == 0) return;
    state->zone = *event;
    state->has_zone = 1;
    state->changes.zone += 1u;
}
