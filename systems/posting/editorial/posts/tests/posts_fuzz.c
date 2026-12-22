#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/foreign/posting_foreign.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_MAX_STORED = 12, FUZZ_MAX_REQS = 8, FUZZ_PAYLOAD_MAX = 256 + 1024, FUZZ_STEP_BYTES = 16 };

static posts_state fuzz_state;
static unsigned char fuzz_payload[FUZZ_PAYLOAD_MAX];

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t pick_kind(uint8_t selector) {
    static const uint16_t kinds[] = {
        EDITORIAL_POST_DRAFTED,
        EDITORIAL_POST_STALE,
        EDITORIAL_POST_APPROVED,
        EDITORIAL_POST_SCHEDULED,
        EDITORIAL_POST_REJECTED,
        EDITORIAL_POST_WITHDRAWN,
        EDITORIAL_REJECTED,
        POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
        POSTING_FOREIGN_CALENDAR_EVENT_SET,
        0xFFFF,
    };
    return kinds[selector % (sizeof kinds / sizeof kinds[0])];
}

static void check_entry_invariant(size_t slot) {
    const posts_entry *entry = &fuzz_state.entries[slot];
    uint8_t digest[EDITORIAL_HASH_BYTES];
    require(entry->state >= 1 && entry->state <= 6);
    require(entry->text_bytes <= EDITORIAL_TEXT_MAX);
    require(entry->note_bytes <= EDITORIAL_NOTE_MAX);
    require(entry->image_count <= EDITORIAL_IMAGES_MAX);
    require(entry->channel >= 1 && entry->channel <= EDITORIAL_CHANNELS_MAX);
    if (entry->state != 3 && entry->state != 4) return;
    require(entry->approver >= 1);
    if (entry->hash_version == POSTS_HASH_V1) return;
    require(posts_post_content_hash(&fuzz_state, entry->post_id, digest));
    require(memcmp(digest, entry->content_hash, EDITORIAL_HASH_BYTES) == 0);
}

static void check_row_invariant(size_t slot) {
    const posts_event_images *row = &fuzz_state.events[slot];
    require(row->used <= 1 && row->count <= CALENDAR_IMAGES_MAX);
    require(row->reserved[0] == 0 && row->reserved[1] == 0);
    require(row->used == 1 || (row->event_end_s == 0 && row->order == 0));
    for (size_t other = slot + 1u; row->used == 1 && other < POSTS_EVENTS_CAP; other++) {
        if (fuzz_state.events[other].used == 0) continue;
        require(memcmp(fuzz_state.events[other].event_id, row->event_id, EDITORIAL_ID_BYTES) != 0);
    }
}

static void check_invariants(void) {
    uint32_t used = 0;
    for (size_t slot = 0; slot < POSTS_EVENTS_CAP; slot++) check_row_invariant(slot);
    require(fuzz_state.count <= POSTS_CAP);
    for (size_t slot = 0; slot < POSTS_CAP; slot++) {
        if (fuzz_state.entries[slot].state == 0) continue;
        used += 1;
        check_entry_invariant(slot);
    }
    require(used == fuzz_state.count);
}

static void reset_touched(void) {
    for (size_t slot = 0; slot < POSTS_CAP; slot++) {
        if (fuzz_state.entries[slot].state == 0) continue;
        memset(&fuzz_state.entries[slot], 0, sizeof fuzz_state.entries[slot]);
        memset(fuzz_state.texts[slot], 0, EDITORIAL_TEXT_MAX);
        memset(fuzz_state.notes[slot], 0, EDITORIAL_NOTE_MAX);
    }
    for (size_t slot = 0; slot < POSTS_EVENTS_CAP; slot++) {
        if (fuzz_state.events[slot].used == 0) continue;
        memset(&fuzz_state.events[slot], 0, sizeof fuzz_state.events[slot]);
    }
    fuzz_state.next_image_order = 0;
    fuzz_state.count = 0;
    fuzz_state.unapplied = 0;
}

static void fold_arbitrary(const uint8_t *seed, size_t avail, uint64_t seq) {
    ev_head head;
    uint32_t length = avail < FUZZ_PAYLOAD_MAX ? (uint32_t)avail : FUZZ_PAYLOAD_MAX;
    memset(fuzz_payload, 0, sizeof fuzz_payload);
    if (length > 0) memcpy(fuzz_payload, seed, length);
    head.kind = pick_kind(seed[0]);
    head.len = (seed[1] & 1u) != 0 ? (((uint32_t)seed[2] << 8) | seed[3]) : length;
    head.reserved = 0;
    head.seq = seq;
    head.cause = 0;
    head.time_us = (int64_t)seed[4] * 1000;
    if (head.len <= FUZZ_PAYLOAD_MAX) {
        (void)posts_fold(&fuzz_state, &head, fuzz_payload);
    } else {
        head.len = 0;
        (void)posts_fold(&fuzz_state, &head, fuzz_payload);
    }
}

static posts_draft_req fuzz_draft;
static editorial_post_drafted fuzz_out_draft;

static void run_draft_req(const uint8_t *seed, uint8_t choice) {
    editorial_rejected rej;
    memset(&fuzz_draft, 0, sizeof fuzz_draft);
    fuzz_draft.actor = seed[0] % 4u;
    fuzz_draft.fact.origin = fuzz_draft.actor;
    fuzz_draft.fact.channel = seed[1] % 20u;
    fuzz_draft.fact.brand = seed[2] % 10u;
    fuzz_draft.fact.kind = seed[3] % 5u;
    fuzz_draft.fact.image_count = seed[4] % 6u;
    fuzz_draft.fact.revision = seed[5];
    fuzz_draft.fact.post_id[0] = seed[6];
    fuzz_draft.fact.event_id[0] = seed[7];
    fuzz_draft.fact.lang[0] = 'e';
    fuzz_draft.fact.lang[1] = 'n';
    fuzz_draft.fact.editor = fuzz_draft.actor == POSTS_ACTOR_PERSON ? 1 : 0;
    fuzz_draft.text = "fuzz";
    fuzz_draft.fact.text_bytes = seed[8] & 3u;
    if (choice == 0) (void)posts_create(&fuzz_state, &fuzz_draft, &fuzz_out_draft, &rej);
    else (void)posts_edit(&fuzz_state, &fuzz_draft, &fuzz_out_draft, &rej);
}

static void run_note_req(const uint8_t *seed, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t choice) {
    editorial_rejected rej;
    if (choice == 3) {
        posts_reject_req req = {.note = "no", .actor = seed[0] % 4u};
        editorial_post_rejected out_rej;
        memcpy(req.fact.post_id, post_id, EDITORIAL_ID_BYTES);
        req.fact.revision = seed[5];
        req.fact.person = req.actor == POSTS_ACTOR_PERSON ? 1 : 0;
        req.fact.actor = req.actor;
        req.fact.reason = seed[3] % 6u;
        req.fact.note_bytes = 2;
        (void)posts_reject(&fuzz_state, &req, &out_rej, &rej);
        return;
    }
    posts_withdraw_req req = {.note = "go", .actor = seed[0] % 4u};
    editorial_post_withdrawn out_wdr;
    memcpy(req.fact.post_id, post_id, EDITORIAL_ID_BYTES);
    req.fact.revision = seed[5];
    req.fact.person = req.actor == POSTS_ACTOR_PERSON ? 1 : 0;
    req.fact.actor = req.actor;
    req.fact.reason = seed[3] % 6u;
    req.fact.note_bytes = 2;
    (void)posts_withdraw(&fuzz_state, &req, &out_wdr, &rej);
}

static void run_state_req(const uint8_t *seed, uint8_t choice) {
    editorial_rejected rej;
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    post_id[0] = seed[6];
    if (choice == 2) {
        posts_approve_req req = {.cut_mask = seed[4], .actor = seed[0] % 4u};
        editorial_post_approved out_app;
        memcpy(req.fact.post_id, post_id, EDITORIAL_ID_BYTES);
        req.fact.revision = seed[5];
        req.fact.person = seed[2];
        (void)posts_approve(&fuzz_state, &req, &out_app, &rej);
        (void)posts_why_not_approvable(&fuzz_state, post_id, seed[4]);
        return;
    }
    run_note_req(seed, post_id, choice);
}

static void run_request(const uint8_t *seed) {
    uint8_t choice = seed[9] % 7u;
    editorial_rejected rej;
    if (choice <= 1) {
        run_draft_req(seed, choice);
    } else if (choice <= 4) {
        run_state_req(seed, choice);
    } else if (choice == 5) {
        posts_stale_req req = {.actor = seed[0] % 4u};
        editorial_post_stale out_stl;
        req.fact.post_id[0] = seed[6];
        req.fact.revision = seed[5];
        req.fact.reason = seed[3] % 7u;
        (void)posts_mark_stale(&fuzz_state, &req, &out_stl, &rej);
    } else {
        posts_schedule_req req = {.actor = seed[0] % 4u};
        editorial_post_scheduled out_sch;
        req.fact.post_id[0] = seed[6];
        req.fact.revision = seed[5];
        req.fact.channel = seed[1] % 20u;
        (void)posts_schedule(&fuzz_state, &req, &out_sch, &rej);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t stored_count = size == 0 ? 0 : data[0] % (FUZZ_MAX_STORED + 1u);
    size_t req_count = size < 2 ? 0 : data[1] % (FUZZ_MAX_REQS + 1u);
    size_t offset = 2;
    reset_touched();
    for (size_t idx = 0; idx < stored_count && offset + FUZZ_STEP_BYTES <= size; idx++) {
        fold_arbitrary(data + offset, size - offset, (uint64_t)idx + 1u);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    for (size_t idx = 0; idx < req_count && offset + FUZZ_STEP_BYTES <= size; idx++) {
        run_request(data + offset);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    return 0;
}
