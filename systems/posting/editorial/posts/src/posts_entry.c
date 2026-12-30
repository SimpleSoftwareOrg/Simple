#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts/src/posts_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

_Static_assert((int)POSTS_CAP == (int)POSTING_CONTENT_POSTS_CAP, "posting.content has a row for every post");

static bool actor_matches_origin(uint8_t actor, const editorial_post_drafted *draft, uint8_t *reason) {
    if (actor != POSTS_ACTOR_SYSTEM && actor != POSTS_ACTOR_PERSON) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    if (draft->origin != actor) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (actor == POSTS_ACTOR_SYSTEM && draft->editor != 0) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (actor == POSTS_ACTOR_PERSON && draft->editor == 0) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

static bool same_identity_fields(const posts_entry *entry, const editorial_post_drafted *draft) {
    if (memcmp(entry->event_id, draft->event_id, EDITORIAL_ID_BYTES) != 0) return false;
    if (entry->channel != draft->channel) return false;
    return entry->lang[0] == draft->lang[0] && entry->lang[1] == draft->lang[1];
}

static bool check_draft_common(const posts_draft_req *request, uint8_t *reason) {
    if (!actor_matches_origin(request->actor, &request->fact, reason)) return false;
    if (!posts_is_zero(request->reserved, sizeof request->reserved)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return posts_valid_draft_fields(&request->fact, request->text, reason);
}

bool posts_create(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                  editorial_rejected *rejected) {
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!check_draft_common(request, &reason)) {
        return posts_reject_with(rejected, request->fact.post_id, reason);
    }
    if (posts_find_slot(state, request->fact.post_id).found) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    }
    if (state->count >= POSTS_CAP || !posts_find_free(state).found) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_FULL);
    }
    if (request->fact.revision != 1) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_RULE);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool check_edit_target(const posts_entry *entry, const posts_draft_req *request, uint8_t *reason) {
    bool goes_stale = request->corrects_live != 0 && posts_can_stale(entry->state, POSTS_ACTOR_SYSTEM);
    if (!posts_can_draft(goes_stale ? EDITORIAL_POST_STALE_STATE : entry->state, request->actor)) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    if (!same_identity_fields(entry, &request->fact)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (entry->revision == UINT32_MAX || request->fact.revision != entry->revision + 1u) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

bool posts_edit(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                editorial_rejected *rejected) {
    posts_slot slot;
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!check_draft_common(request, &reason)) {
        return posts_reject_with(rejected, request->fact.post_id, reason);
    }
    slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    }
    if (!check_edit_target(&state->entries[slot.index], request, &reason)) {
        return posts_reject_with(rejected, request->fact.post_id, reason);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool check_approve_hash(const posts_state *state, size_t slot, const uint8_t asked[EDITORIAL_HASH_BYTES]) {
    uint8_t expected[EDITORIAL_HASH_BYTES];
    if (!posts_entry_hash(state, slot, expected)) return false;
    if (memcmp(expected, state->entries[slot].content_hash, EDITORIAL_HASH_BYTES) != 0) return false;
    return posting_approval_covers_content(asked, expected);
}

static bool may_be_approved(const posts_entry *entry, const posts_approve_req *request) {
    if (request->again == 0) return posts_can_approve(entry->state, request->actor) && request->fact.revision == entry->revision;
    return entry->state == EDITORIAL_POST_STALE_STATE && request->fact.revision > 1u && request->fact.revision - 1u == entry->revision;
}

static bool check_approve_state(const posts_state *state, posts_slot slot, const posts_approve_req *request,
                                uint8_t *reason) {
    const posts_entry *entry = &state->entries[slot.index];
    posts_cut_check cut = {.cut_mask = request->cut_mask, .used_fields = request->used_fields,
                           .has_used_fields = request->has_used_fields};
    if (!may_be_approved(entry, request)) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    if (posts_cut_blocks_entry(entry, &cut)) {
        *reason = EDITORIAL_REJECTED_CUT_FIELD;
        return false;
    }
    if (!check_approve_hash(state, slot.index, request->fact.content_hash)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

static bool valid_approve_req(const posts_approve_req *request, uint8_t *reason) {
    if (!posts_is_zero(request->reserved, sizeof request->reserved) || request->fact.person == 0) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (request->actor != POSTS_ACTOR_PERSON) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    return true;
}

bool posts_approve(const posts_state *state, const posts_approve_req *request, editorial_post_approved *fact,
                   editorial_rejected *rejected) {
    posts_slot slot;
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!valid_approve_req(request, &reason)) return posts_reject_with(rejected, request->fact.post_id, reason);
    slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found) return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    if (!check_approve_state(state, slot, request, &reason)) {
        return posts_reject_with(rejected, request->fact.post_id, reason);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool valid_note_actor(uint8_t req_actor, uint8_t fact_actor, uint32_t person, uint8_t *reason) {
    if (req_actor != POSTS_ACTOR_SYSTEM && req_actor != POSTS_ACTOR_PERSON) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    if (fact_actor != req_actor) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if ((req_actor == POSTS_ACTOR_PERSON) != (person != 0)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

static bool valid_note_fields(uint16_t note_bytes, const char *note, const uint8_t reserved[POSTS_NOTE_RESERVED_BYTES], uint8_t *reason) {
    if (note_bytes > EDITORIAL_NOTE_MAX) {
        *reason = EDITORIAL_REJECTED_TOO_LONG;
        return false;
    }
    if ((note_bytes > 0 && note == NULL) || !posts_is_zero(reserved, POSTS_NOTE_RESERVED_BYTES)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

static bool valid_reject_req(const posts_reject_req *request, uint8_t *reason) {
    if (!posts_is_zero(request->reserved, sizeof request->reserved)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (!valid_note_actor(request->actor, request->fact.actor, request->fact.person, reason)) return false;
    if (!valid_note_fields(request->fact.note_bytes, request->note, request->fact.reserved, reason)) return false;
    if (request->fact.reason < EDITORIAL_POST_REJECT_DECLINED ||
        request->fact.reason > EDITORIAL_POST_REJECT_CADENCE_LIMIT) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

static bool may_be_rejected(const posts_entry *entry, const posts_reject_req *request) {
    if (entry->revision != request->fact.revision) return false;
    if (posts_can_reject(entry->state, request->actor)) return true;
    return request->is_held_back == 1u && posts_can_drop(entry->state, request->actor);
}

bool posts_reject(const posts_state *state, const posts_reject_req *request, editorial_post_rejected *fact,
                  editorial_rejected *rejected) {
    posts_slot slot;
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!valid_reject_req(request, &reason)) return posts_reject_with(rejected, request->fact.post_id, reason);
    slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found || !may_be_rejected(&state->entries[slot.index], request)) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool valid_withdraw_req(const posts_withdraw_req *request, uint8_t *reason) {
    if (!posts_is_zero(request->reserved, sizeof request->reserved)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (!valid_note_actor(request->actor, request->fact.actor, request->fact.person, reason)) return false;
    if (!valid_note_fields(request->fact.note_bytes, request->note, request->fact.reserved, reason)) return false;
    if (request->fact.reason < EDITORIAL_WITHDRAW_PERSON ||
        request->fact.reason > EDITORIAL_WITHDRAW_SUPERSEDED) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

bool posts_withdraw(const posts_state *state, const posts_withdraw_req *request, editorial_post_withdrawn *fact,
                    editorial_rejected *rejected) {
    posts_slot slot;
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!valid_withdraw_req(request, &reason)) return posts_reject_with(rejected, request->fact.post_id, reason);
    slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found || !posts_can_withdraw(state->entries[slot.index].state, request->actor) ||
        state->entries[slot.index].revision != request->fact.revision) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool valid_stale_req(const posts_stale_req *request) {
    if (!posts_is_zero(request->reserved, sizeof request->reserved)) return false;
    if (!posts_is_zero(request->fact.reserved, sizeof request->fact.reserved)) return false;
    return request->fact.reason >= EDITORIAL_STALE_EVENT_CHANGED &&
           request->fact.reason <= EDITORIAL_STALE_CHANNEL_DISABLED;
}

bool posts_mark_stale(const posts_state *state, const posts_stale_req *request, editorial_post_stale *fact,
                      editorial_rejected *rejected) {
    posts_slot slot;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!valid_stale_req(request)) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_RULE);
    }
    slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found || !posts_can_stale(state->entries[slot.index].state, request->actor) ||
        state->entries[slot.index].revision != request->fact.revision) {
        return posts_reject_with(rejected, request->fact.post_id, EDITORIAL_REJECTED_BAD_TRANSITION);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}

static bool check_schedule_fields(const posts_schedule_req *request, uint8_t *reason) {
    if (!posts_is_zero(request->reserved, sizeof request->reserved) ||
        !posts_is_zero(request->fact.reserved, sizeof request->fact.reserved)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    if (request->fact.channel < 1 || request->fact.channel > EDITORIAL_CHANNELS_MAX) {
        *reason = EDITORIAL_REJECTED_BAD_CHANNEL;
        return false;
    }
    return true;
}

static bool check_schedule_target(const posts_state *state, const posts_schedule_req *request, uint8_t *reason) {
    posts_slot slot = posts_find_slot(state, request->fact.post_id);
    if (!slot.found || !posts_can_schedule(state->entries[slot.index].state, request->actor) ||
        state->entries[slot.index].revision != request->fact.revision) {
        *reason = EDITORIAL_REJECTED_BAD_TRANSITION;
        return false;
    }
    if (state->entries[slot.index].channel != request->fact.channel ||
        state->entries[slot.index].hash_version != POSTS_HASH_V3 || !posts_approval_intact(state, slot.index)) {
        *reason = EDITORIAL_REJECTED_BAD_RULE;
        return false;
    }
    return true;
}

bool posts_schedule(const posts_state *state, const posts_schedule_req *request, editorial_post_scheduled *fact,
                    editorial_rejected *rejected) {
    uint8_t reason = POSTS_NO_REASON;
    if (state == NULL || request == NULL || fact == NULL || rejected == NULL) return false;
    if (!check_schedule_fields(request, &reason) || !check_schedule_target(state, request, &reason)) {
        return posts_reject_with(rejected, request->fact.post_id, reason);
    }
    memcpy(fact, &request->fact, sizeof *fact);
    memset(rejected, 0, sizeof *rejected);
    return true;
}
