#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_PUB_FOLLOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    PUB_FOLLOW_ACTION_CAP = 4096,
    PUB_FOLLOW_OFFERS_MAX = 16,
    PUB_FOLLOW_MARK_CAP = 4096,
    PUB_FOLLOW_ACTION_BYTES = 216,
    PUB_FOLLOW_MARK_BYTES = 32,
    PUB_FOLLOW_STATE_BYTES = 1015824,
    PUB_FOLLOW_SCRATCH_BYTES = 8872
};

enum {
    PUB_FOLLOW_STATUS_NONE = 0,
    PUB_FOLLOW_STATUS_PENDING = 1,
    PUB_FOLLOW_STATUS_IN_FLIGHT = 2,
    PUB_FOLLOW_STATUS_APPLIED = 3,
    PUB_FOLLOW_STATUS_FAILED = 4,
    PUB_FOLLOW_STATUS_UNKNOWN = 5,
    PUB_FOLLOW_STATUS_MANUAL = 6,
    PUB_FOLLOW_STATUS_WITHDRAWN = 7
};

enum {
    PUB_FOLLOW_MARK_NONE = 0,
    PUB_FOLLOW_MARK_SUPERSEDED = 1,
    PUB_FOLLOW_MARK_WITHDRAWN = 2
};

typedef enum pub_follow_hold {
    PUB_FOLLOW_HOLD_NONE = 0,
    PUB_FOLLOW_HOLD_TYPED = 1,
    PUB_FOLLOW_HOLD_CHANNEL = 2,
    PUB_FOLLOW_HOLD_PLACE = 3
} pub_follow_hold;

enum {
    PUB_FOLLOW_STEP_LEAVE = 0,
    PUB_FOLLOW_STEP_CLOSE = 1,
    PUB_FOLLOW_STEP_WAITS = 2,
    PUB_FOLLOW_STEP_ASK = 3,
    PUB_FOLLOW_STEP_MOVED = 4,
    PUB_FOLLOW_STEP_LEFT = 5,
    PUB_FOLLOW_STEP_TYPED = 6,
    PUB_FOLLOW_STEPS = 7
};

typedef struct pub_follow_action {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t old_pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    char remote_id[EDITORIAL_REMOTE_ID_MAX];
    uint32_t revision;
    uint8_t channel;
    uint8_t operation;
    uint8_t status;
    uint8_t reason;
    int64_t changed_us;
    uint16_t remote_id_bytes;
    uint8_t asked_again;
    uint8_t reserved[5];
} pub_follow_action;

typedef struct pub_follow_mark {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    int64_t changed_us;
    uint8_t channel;
    uint8_t state;
    uint8_t used;
    uint8_t reserved[5];
} pub_follow_mark;

typedef struct pub_follow_state {
    pub_follow_action actions[PUB_FOLLOW_ACTION_CAP];
    pub_follow_mark marks[PUB_FOLLOW_MARK_CAP];
    uint32_t action_count;
    uint32_t mark_count;
    uint32_t dropped;
    uint32_t reserved;
} pub_follow_state;

_Static_assert(sizeof(pub_follow_action) == PUB_FOLLOW_ACTION_BYTES, "an action is 216 bytes");
_Static_assert(sizeof(pub_follow_mark) == PUB_FOLLOW_MARK_BYTES, "a mark is 32 bytes");
_Static_assert(sizeof(pub_follow_state) == PUB_FOLLOW_STATE_BYTES, "pub_follow state is 1,015,824 bytes");
_Static_assert(PUB_FOLLOW_STATE_BYTES <= EV_MAX_STATE_BYTES, "pub_follow state fits the runtime cap");

typedef struct pub_follow_facts {
    const pub_follow_state *follow;
    const publications_book *pubs;
    const posting_content_state *content;
} pub_follow_facts;

extern const ev_module pub_follow_module;

void pub_follow_init(pub_follow_state *state);
bool pub_follow_fold(pub_follow_state *state, const ev_head *head, const void *payload);
uint32_t pub_follow_count(const pub_follow_state *state);
uint32_t pub_follow_mark_count(const pub_follow_state *state);
uint32_t pub_follow_dropped(const pub_follow_state *state);
const pub_follow_action *pub_follow_action_for(const pub_follow_state *state,
                                               const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
const pub_follow_action *pub_follow_action_for_old(const pub_follow_state *state,
                                                   const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                                   uint8_t channel);
const publications_record *pub_follow_open_loss(const pub_follow_state *state, const publications_book *book,
                                                const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool pub_follow_waits_for_a_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
const publications_record *pub_follow_open_refusal(const pub_follow_state *state, const publications_book *book,
                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);
bool pub_follow_deletion_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
bool pub_follow_may_ask_again(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
bool pub_follow_deletion_waits(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
bool pub_follow_change_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
bool pub_follow_deletion_lost(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
const pub_follow_mark *pub_follow_mark_for(const pub_follow_state *state,
                                           const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
pub_follow_hold pub_follow_deletion_hold(const pub_follow_state *state, const publications_book *book, const posting_content_state *content,
                                         const publications_record *record);
pub_follow_hold pub_follow_change_hold(const pub_follow_state *state, const publications_book *book, const posting_content_state *content,
                                       const publications_record *record);
uint32_t pub_follow_step_of(const pub_follow_facts *facts, const posts_entry *entry, const publications_record *record);
bool pub_follow_number_is_typed(const pub_follow_state *state, const publications_book *book, const publications_record *record);
bool pub_follow_newer_is_out(const pub_follow_state *state, const publications_book *book, const publications_record *old);
const publications_record *pub_follow_left_online(const pub_follow_state *state, const publications_book *book,
                                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]);
core_str_t pub_follow_typed_number_of(const pub_follow_state *state, const publications_book *book, const publications_record *record);
core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES]);
const char *pub_follow_word(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
const publications_record *pub_follow_number_owner(const pub_follow_state *state, const publications_book *book,
                                                   const publications_record *record, core_str_t number);
core_str_t pub_follow_number_before(const publications_book *book, const publications_record *record);

#endif
