#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static void note_unapplied(posts_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1;
}

static void clear_approval(posts_entry *entry) {
    entry->approver = 0;
    entry->due_utc = 0;
    entry->hash_version = POSTS_HASH_V2;
    memset(entry->approved_hash, 0, EDITORIAL_HASH_BYTES);
}

static void copy_draft_meta(posts_entry *entry, const editorial_post_drafted *draft) {
    entry->event_start_utc = draft->event_start_utc;
    entry->revision = draft->revision;
    entry->editor = draft->editor;
    entry->text_bytes = draft->text_bytes;
    entry->state = EDITORIAL_POST_DRAFT;
    entry->channel = draft->channel;
    entry->brand = draft->brand;
    entry->kind = draft->kind;
    entry->image_count = draft->image_count;
    entry->origin = draft->origin;
    entry->hash_version = POSTS_HASH_V2;
    entry->lang[0] = draft->lang[0];
    entry->lang[1] = draft->lang[1];
    memcpy(entry->post_id, draft->post_id, EDITORIAL_ID_BYTES);
    memcpy(entry->event_id, draft->event_id, EDITORIAL_ID_BYTES);
    memcpy(entry->source_hash, draft->source_hash, EDITORIAL_HASH_BYTES);
    memcpy(entry->images, draft->images, EDITORIAL_IMAGES_BYTES);
}

static void write_draft_entry(posts_entry *entry, const editorial_post_drafted *draft, const ev_head *head,
                              bool is_new) {
    int64_t created_us = is_new ? head->time_us : entry->created_us;
    uint64_t created_seq = is_new ? head->seq : entry->created_seq;
    uint32_t wanted_revision = is_new ? 0 : entry->wanted_revision;
    memset(entry, 0, sizeof *entry);
    entry->wanted_revision = wanted_revision;
    entry->created_us = created_us;
    entry->created_seq = created_seq;
    entry->updated_us = head->time_us;
    entry->updated_seq = head->seq;
    copy_draft_meta(entry, draft);
}

static bool can_fold_draft(const posts_state *state, posts_slot slot, const editorial_post_drafted *draft) {
    const posts_entry *entry;
    if (!slot.found) return draft->revision == 1 && state->count < POSTS_CAP;
    entry = &state->entries[slot.index];
    if (!posts_can_draft(entry->state, draft->origin)) return false;
    if (memcmp(entry->event_id, draft->event_id, EDITORIAL_ID_BYTES) != 0) return false;
    if (entry->channel != draft->channel) return false;
    if (entry->lang[0] != draft->lang[0] || entry->lang[1] != draft->lang[1]) return false;
    return entry->revision < UINT32_MAX && draft->revision == entry->revision + 1u;
}

static bool valid_draft_actor(const editorial_post_drafted *draft) {
    if (draft->origin == EDITORIAL_ORIGIN_SYSTEM) return draft->editor == 0;
    if (draft->origin == EDITORIAL_ORIGIN_PERSON) return draft->editor != 0;
    return false;
}

static bool apply_draft(posts_state *state, size_t slot, const editorial_post_drafted *draft, const ev_head *head) {
    bool is_new = state->entries[slot].state == 0;
    write_draft_entry(&state->entries[slot], draft, head, is_new);
    if (!posts_entry_hash(state, slot, state->entries[slot].content_hash)) {
        memset(&state->entries[slot], 0, sizeof state->entries[slot]);
        memset(state->texts[slot], 0, EDITORIAL_TEXT_MAX);
        return false;
    }
    if (is_new && state->count < POSTS_CAP) state->count += 1;
    return true;
}

static bool apply_draft_parts(posts_state *state, const ev_head *head, const editorial_post_drafted *draft,
                              ev_bytes tail) {
    uint8_t reason = POSTS_NO_REASON;
    posts_slot existing;
    posts_slot target;
    if (tail.len != draft->text_bytes || (tail.len > 0 && tail.bytes == NULL)) return false;
    if (!posts_valid_draft_fields(draft, "", &reason) || !valid_draft_actor(draft)) return false;
    existing = posts_find_slot(state, draft->post_id);
    if (!can_fold_draft(state, existing, draft)) return false;
    target = existing.found ? existing : posts_find_free(state);
    if (!target.found) return false;
    memset(state->texts[target.index], 0, EDITORIAL_TEXT_MAX);
    memset(state->notes[target.index], 0, EDITORIAL_NOTE_MAX);
    if (draft->text_bytes > 0) memcpy(state->texts[target.index], tail.bytes, draft->text_bytes);
    return apply_draft(state, target.index, draft, head);
}

static bool fold_drafted(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_drafted draft;
    ev_bytes tail;
    if (head->len < sizeof draft) return false;
    memcpy(&draft, payload, sizeof draft);
    tail = (ev_bytes){.bytes = payload + sizeof draft, .len = head->len - EDITORIAL_POST_DRAFTED_BYTES};
    return apply_draft_parts(state, head, &draft, tail);
}

static void mark_stale_entry(posts_entry *entry, const editorial_post_stale *stale, const ev_head *head) {
    clear_approval(entry);
    entry->state = EDITORIAL_POST_STALE_STATE;
    entry->cause_event_seq = stale->cause_event_seq;
    entry->reason = stale->reason;
    entry->updated_us = head->time_us;
    entry->updated_seq = head->seq;
}

static bool fold_stale(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_stale stale;
    posts_slot slot;
    if (head->len != sizeof stale) return false;
    memcpy(&stale, payload, sizeof stale);
    if (!posts_is_zero(stale.reserved, sizeof stale.reserved)) return false;
    if (stale.reason < EDITORIAL_STALE_EVENT_CHANGED || stale.reason > EDITORIAL_STALE_PERSON_EDITS) return false;
    slot = posts_find_slot(state, stale.post_id);
    if (!slot.found) return false;
    if (!posts_can_stale(state->entries[slot.index].state, POSTS_ACTOR_SYSTEM)) return false;
    if (state->entries[slot.index].revision != stale.revision) return false;
    mark_stale_entry(&state->entries[slot.index], &stale, head);
    return true;
}

static uint8_t match_approved_hash_version(const posts_state *state, size_t slot,
                                           const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    uint8_t computed[EDITORIAL_HASH_BYTES];
    if (posts_entry_hash(state, slot, computed) &&
        memcmp(computed, state->entries[slot].content_hash, EDITORIAL_HASH_BYTES) == 0) {
        if (posting_approval_covers_content(asked, computed)) return POSTS_HASH_V3;
        if (memcmp(computed, asked, EDITORIAL_HASH_BYTES) == 0) return POSTS_HASH_V2;
    }
    if (posts_entry_hash_legacy(state, slot, computed) &&
        memcmp(computed, asked, EDITORIAL_HASH_BYTES) == 0) {
        return POSTS_HASH_V1;
    }
    return 0;
}

static void mark_approved_entry(posts_entry *entry, const editorial_post_approved *approved,
                                const ev_head *head, uint8_t hash_version) {
    entry->state = EDITORIAL_POST_APPROVED_STATE;
    entry->wanted_revision = approved->revision;
    entry->approver = approved->person;
    entry->yes_person = approved->person;
    entry->yes_us = head->time_us;
    entry->hash_version = hash_version;
    memcpy(entry->approved_hash, approved->content_hash, EDITORIAL_HASH_BYTES);
    entry->updated_us = head->time_us;
    entry->updated_seq = head->seq;
}

static bool fold_approved(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_approved approved;
    posts_slot slot;
    uint8_t hash_version;
    if (head->len != sizeof approved) return false;
    memcpy(&approved, payload, sizeof approved);
    if (approved.person == 0) return false;
    slot = posts_find_slot(state, approved.post_id);
    if (!slot.found) return false;
    if (!posts_can_approve(state->entries[slot.index].state, POSTS_ACTOR_PERSON)) return false;
    if (state->entries[slot.index].revision != approved.revision) return false;
    hash_version = match_approved_hash_version(state, slot.index, approved.content_hash);
    if (hash_version == 0) return false;
    mark_approved_entry(&state->entries[slot.index], &approved, head, hash_version);
    return true;
}

static void mark_scheduled_entry(posts_entry *entry, int64_t due_utc, const ev_head *head) {
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    entry->due_utc = due_utc;
    entry->updated_us = head->time_us;
    entry->updated_seq = head->seq;
}

static bool fold_scheduled(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_scheduled scheduled;
    posts_slot slot;
    if (head->len != sizeof scheduled) return false;
    memcpy(&scheduled, payload, sizeof scheduled);
    if (!posts_is_zero(scheduled.reserved, sizeof scheduled.reserved)) return false;
    if (scheduled.channel < 1 || scheduled.channel > EDITORIAL_CHANNELS_MAX) return false;
    slot = posts_find_slot(state, scheduled.post_id);
    if (!slot.found) return false;
    if (!posts_can_schedule(state->entries[slot.index].state, POSTS_ACTOR_PERSON)) return false;
    if (state->entries[slot.index].revision != scheduled.revision) return false;
    if (state->entries[slot.index].channel != scheduled.channel || !posts_approval_intact(state, slot.index)) {
        return false;
    }
    mark_scheduled_entry(&state->entries[slot.index], scheduled.due_utc, head);
    return true;
}

static bool valid_note_head(uint8_t actor, uint32_t person, uint16_t note_bytes, const uint8_t reserved[POSTS_NOTE_RESERVED_BYTES]) {
    if (note_bytes > EDITORIAL_NOTE_MAX || !posts_is_zero(reserved, POSTS_NOTE_RESERVED_BYTES)) return false;
    if (actor != EDITORIAL_ORIGIN_SYSTEM && actor != EDITORIAL_ORIGIN_PERSON) return false;
    return (actor == EDITORIAL_ORIGIN_PERSON) == (person != 0);
}

static void store_note(posts_state *state, size_t slot, const unsigned char *tail, uint16_t note_bytes) {
    memset(state->notes[slot], 0, EDITORIAL_NOTE_MAX);
    if (note_bytes > 0) memcpy(state->notes[slot], tail, note_bytes);
    state->entries[slot].note_bytes = note_bytes;
}

static void apply_closed_meta(posts_entry *entry, uint8_t next_state, uint32_t person, uint8_t actor) {
    clear_approval(entry);
    entry->state = next_state;
    entry->actor_person = person;
    entry->actor = actor;
}

static void finish_closed_note(posts_state *state, size_t slot, uint8_t reason, const ev_head *head) {
    state->entries[slot].reason = reason;
    state->entries[slot].updated_us = head->time_us;
    state->entries[slot].updated_seq = head->seq;
}

static bool is_rejectable(uint8_t state, uint8_t actor) {
    return posts_can_reject(state, actor) || posts_can_drop(state, actor);
}

static bool apply_rejected_parts(posts_state *state, const ev_head *head, const editorial_post_rejected *rejected,
                                 ev_bytes tail) {
    posts_slot slot;
    if (tail.len != rejected->note_bytes || (tail.len > 0 && tail.bytes == NULL)) return false;
    if (!valid_note_head(rejected->actor, rejected->person, rejected->note_bytes, rejected->reserved)) return false;
    if (rejected->reason < EDITORIAL_POST_REJECT_DECLINED ||
        rejected->reason > EDITORIAL_POST_REJECT_CADENCE_LIMIT) return false;
    slot = posts_find_slot(state, rejected->post_id);
    if (!slot.found || !is_rejectable(state->entries[slot.index].state, rejected->actor)) return false;
    if (state->entries[slot.index].revision != rejected->revision) return false;
    apply_closed_meta(&state->entries[slot.index], EDITORIAL_POST_REJECTED_STATE, rejected->person, rejected->actor);
    finish_closed_note(state, slot.index, rejected->reason, head);
    store_note(state, slot.index, tail.bytes, rejected->note_bytes);
    return true;
}

static bool fold_rejected(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_rejected rejected;
    ev_bytes tail;
    if (head->len < sizeof rejected) return false;
    memcpy(&rejected, payload, sizeof rejected);
    tail = (ev_bytes){.bytes = payload + sizeof rejected, .len = head->len - EDITORIAL_POST_REJECTED_BYTES};
    return apply_rejected_parts(state, head, &rejected, tail);
}

static bool apply_withdrawn_parts(posts_state *state, const ev_head *head, const editorial_post_withdrawn *withdrawn,
                                  ev_bytes tail) {
    posts_slot slot;
    if (tail.len != withdrawn->note_bytes || (tail.len > 0 && tail.bytes == NULL)) return false;
    if (!valid_note_head(withdrawn->actor, withdrawn->person, withdrawn->note_bytes, withdrawn->reserved)) return false;
    if (withdrawn->reason < EDITORIAL_WITHDRAW_PERSON ||
        withdrawn->reason > EDITORIAL_WITHDRAW_SUPERSEDED) return false;
    slot = posts_find_slot(state, withdrawn->post_id);
    if (!slot.found || !posts_can_withdraw(state->entries[slot.index].state, withdrawn->actor)) return false;
    if (state->entries[slot.index].revision != withdrawn->revision) return false;
    apply_closed_meta(&state->entries[slot.index], EDITORIAL_POST_WITHDRAWN_STATE, withdrawn->person,
                      withdrawn->actor);
    state->entries[slot.index].wanted_revision = 0;
    finish_closed_note(state, slot.index, withdrawn->reason, head);
    store_note(state, slot.index, tail.bytes, withdrawn->note_bytes);
    return true;
}

static bool fold_withdrawn(posts_state *state, const ev_head *head, const unsigned char *payload) {
    editorial_post_withdrawn withdrawn;
    ev_bytes tail;
    if (head->len < sizeof withdrawn) return false;
    memcpy(&withdrawn, payload, sizeof withdrawn);
    tail = (ev_bytes){.bytes = payload + sizeof withdrawn, .len = head->len - EDITORIAL_POST_WITHDRAWN_BYTES};
    return apply_withdrawn_parts(state, head, &withdrawn, tail);
}

static bool dispatch_fold(posts_state *state, const ev_head *head, const unsigned char *bytes) {
    switch (head->kind) {
    case EDITORIAL_POST_DRAFTED:
        return fold_drafted(state, head, bytes);
    case EDITORIAL_POST_STALE:
        return fold_stale(state, head, bytes);
    case EDITORIAL_POST_APPROVED:
        return fold_approved(state, head, bytes);
    case EDITORIAL_POST_SCHEDULED:
        return fold_scheduled(state, head, bytes);
    case EDITORIAL_POST_REJECTED:
        return fold_rejected(state, head, bytes);
    case EDITORIAL_POST_WITHDRAWN:
        return fold_withdrawn(state, head, bytes);
    case EDITORIAL_POST_IMAGES_SET:
        return posts_fold_post_images(state, head, bytes);
    default:
        return posts_fold_calendar(state, head, bytes);
    }
}

static bool fold_known(posts_state *state, const ev_head *head, const void *payload) {
    if (!dispatch_fold(state, head, payload)) return false;
    posting_event_times_see(&state->times, head->time_us);
    return true;
}

static void fold_or_note(posts_state *state, const ev_head *head, const void *payload) {
    if (state == NULL || head == NULL || payload == NULL) return;
    if (!fold_known(state, head, payload)) note_unapplied(state);
}

void posts_posts_on_post_drafted(posts_state *state, const ev_head *head, const editorial_post_drafted *event,
                                 ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (apply_draft_parts(state, head, event, tail)) posting_event_times_see(&state->times, head->time_us);
    else note_unapplied(state);
}

void posts_posts_on_post_stale(posts_state *state, const ev_head *head, const editorial_post_stale *event) {
    fold_or_note(state, head, event);
}

void posts_posts_on_post_approved(posts_state *state, const ev_head *head, const editorial_post_approved *event) {
    fold_or_note(state, head, event);
}

void posts_posts_on_post_scheduled(posts_state *state, const ev_head *head, const editorial_post_scheduled *event) {
    fold_or_note(state, head, event);
}

void posts_posts_on_post_rejected(posts_state *state, const ev_head *head, const editorial_post_rejected *event,
                                  ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!apply_rejected_parts(state, head, event, tail)) note_unapplied(state);
}

void posts_posts_on_post_withdrawn(posts_state *state, const ev_head *head, const editorial_post_withdrawn *event,
                                   ev_bytes tail) {
    if (state == NULL || head == NULL || event == NULL) return;
    if (!apply_withdrawn_parts(state, head, event, tail)) note_unapplied(state);
}

bool posts_fold(posts_state *state, const ev_head *head, const void *payload) {
    if (state == NULL || head == NULL || payload == NULL) return false;
    if (fold_known(state, head, payload)) return true;
    note_unapplied(state);
    return false;
}
