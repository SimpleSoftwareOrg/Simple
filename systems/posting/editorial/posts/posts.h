#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_POSTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_POSTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    POSTS_CAP = 2048,
    POSTS_EVENTS_CAP = 64,
    POSTS_NO_REASON = 0,
    POSTS_ACTOR_SYSTEM = 1,
    POSTS_ACTOR_PERSON = 2,
    POSTS_ACTOR_WORKER = 3,
    POSTS_HASH_V1 = 1,
    POSTS_HASH_V2 = 2,
    POSTS_USED_FIELDS_KNOWN_MASK = 0x01FF,
    POSTS_ENTRY_BYTES = 352,
    POSTS_EVENT_IMAGES_BYTES = 4768,
    POSTS_STATE_BYTES = 18851856
};

typedef struct posts_entry {
    int64_t event_start_utc;
    int64_t due_utc;
    uint64_t cause_event_seq;
    int64_t created_us;
    uint64_t created_seq;
    int64_t updated_us;
    uint64_t updated_seq;
    uint32_t revision;
    uint32_t editor;
    uint32_t approver;
    uint32_t actor_person;
    uint16_t text_bytes;
    uint16_t note_bytes;
    uint16_t used_fields;
    uint8_t state;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    uint8_t image_count;
    uint8_t origin;
    uint8_t reason;
    uint8_t actor;
    uint8_t has_used_fields;
    uint8_t hash_version;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t reserved[6];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t source_hash[EDITORIAL_HASH_BYTES];
    uint8_t content_hash[EDITORIAL_HASH_BYTES];
    uint8_t approved_hash[EDITORIAL_HASH_BYTES];
    char images[EDITORIAL_IMAGES_BYTES];
} posts_entry;

typedef struct posts_event_images {
    uint64_t order;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t count;
    uint8_t used;
    uint8_t reserved[6];
    calendar_image_row images[CALENDAR_IMAGES_MAX];
} posts_event_images;

typedef struct posts_state {
    posts_entry entries[POSTS_CAP];
    char texts[POSTS_CAP][EDITORIAL_TEXT_MAX];
    char notes[POSTS_CAP][EDITORIAL_NOTE_MAX];
    posts_event_images events[POSTS_EVENTS_CAP];
    uint64_t next_image_order;
    uint32_t count;
    uint32_t unapplied;
} posts_state;

typedef struct posts_content_ref {
    const char *text;
    uint16_t text_bytes;
    uint8_t image_count;
    uint8_t reserved;
    const char *images;
    const core_str_t *image_urls;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t pad[6];
} posts_content_ref;

typedef struct posts_cut_check {
    uint16_t cut_mask;
    uint16_t used_fields;
    uint8_t has_used_fields;
    uint8_t reserved[3];
} posts_cut_check;

typedef struct posts_draft_req {
    editorial_post_drafted fact;
    const char *text;
    uint8_t actor;
    uint8_t reserved[7];
} posts_draft_req;

typedef struct posts_approve_req {
    editorial_post_approved fact;
    uint16_t cut_mask;
    uint16_t used_fields;
    uint8_t has_used_fields;
    uint8_t actor;
    uint8_t reserved[2];
} posts_approve_req;

typedef struct posts_reject_req {
    editorial_post_rejected fact;
    const char *note;
    uint8_t actor;
    uint8_t reserved[7];
} posts_reject_req;

typedef struct posts_withdraw_req {
    editorial_post_withdrawn fact;
    const char *note;
    uint8_t actor;
    uint8_t reserved[7];
} posts_withdraw_req;

typedef struct posts_stale_req {
    editorial_post_stale fact;
    uint8_t actor;
    uint8_t reserved[7];
} posts_stale_req;

typedef struct posts_schedule_req {
    editorial_post_scheduled fact;
    uint8_t actor;
    uint8_t reserved[7];
} posts_schedule_req;

typedef struct posts_page {
    size_t offset;
    size_t limit;
    const posts_entry **items;
} posts_page;

_Static_assert(sizeof(posts_entry) == POSTS_ENTRY_BYTES, "posts_entry is 352 bytes");
_Static_assert(sizeof(posts_event_images) == POSTS_EVENT_IMAGES_BYTES, "posts_event_images is 4,768 bytes");
_Static_assert(sizeof(posts_state) == POSTS_STATE_BYTES, "posts_state is 18,851,856 bytes");
_Static_assert(POSTS_STATE_BYTES <= EV_MAX_STATE_BYTES, "posts_state fits EV_MAX_STATE_BYTES");

extern const ev_module posts_module;

void posts_init(posts_state *state);
bool posts_content_hash(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_post_content_hash(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                             uint8_t out[EDITORIAL_HASH_BYTES]);
const char *posts_reason_text(uint8_t reason);

bool posts_create(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                  editorial_rejected *rejected);
bool posts_edit(const posts_state *state, const posts_draft_req *request, editorial_post_drafted *fact,
                editorial_rejected *rejected);
bool posts_approve(const posts_state *state, const posts_approve_req *request, editorial_post_approved *fact,
                   editorial_rejected *rejected);
bool posts_reject(const posts_state *state, const posts_reject_req *request, editorial_post_rejected *fact,
                  editorial_rejected *rejected);
bool posts_withdraw(const posts_state *state, const posts_withdraw_req *request, editorial_post_withdrawn *fact,
                    editorial_rejected *rejected);
bool posts_mark_stale(const posts_state *state, const posts_stale_req *request, editorial_post_stale *fact,
                      editorial_rejected *rejected);
bool posts_schedule(const posts_state *state, const posts_schedule_req *request, editorial_post_scheduled *fact,
                    editorial_rejected *rejected);

bool posts_fold(posts_state *state, const ev_head *head, const void *payload);

const posts_entry *posts_find(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
core_str_t posts_text_of(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
core_str_t posts_note_of(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
size_t posts_for_event(const posts_state *state, const uint8_t event_id[EDITORIAL_ID_BYTES], const posts_entry **out,
                       size_t cap);
size_t posts_waiting_approval(const posts_state *state, const posts_page *page, size_t *total);
size_t posts_approved_or_scheduled(const posts_state *state, const posts_page *page, size_t *total);
uint8_t posts_why_not_approvable(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint16_t cut_mask);
uint8_t posts_why_not_approvable_for(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     const posts_cut_check *check);

#endif
