#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_BOOK_PUB_FOLLOW_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    PUB_FOLLOW_ACTION_CAP = 4096,
    PUB_FOLLOW_MARK_CAP = 4096,
    PUB_FOLLOW_ACTION_BYTES = 216,
    PUB_FOLLOW_MARK_BYTES = 32,
    PUB_FOLLOW_STATE_BYTES = 1015824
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
    PUB_FOLLOW_REFUSED_BY_CHANNEL = 5
};

enum {
    PUB_FOLLOW_BACK = 1,
    PUB_FOLLOW_BACK_FOR_A_PAUSE = 2
};

enum {
    PUB_FOLLOW_MARK_NONE = 0,
    PUB_FOLLOW_MARK_SUPERSEDED = 1,
    PUB_FOLLOW_MARK_WITHDRAWN = 2,
    PUB_FOLLOW_MARK_SEEN = 3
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
    uint8_t withdrawn_for;
    uint8_t wanted_again;
    uint8_t changed_since;
    uint8_t reserved[2];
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

typedef enum pub_follow_hold {
    PUB_FOLLOW_HOLD_NONE = 0,
    PUB_FOLLOW_HOLD_TYPED = 1,
    PUB_FOLLOW_HOLD_CHANNEL = 2,
    PUB_FOLLOW_HOLD_PLACE = 3,
    PUB_FOLLOW_HOLD_HAND = 4,
    PUB_FOLLOW_HOLD_POSTED = 5
} pub_follow_hold;

typedef enum pub_follow_taken {
    PUB_FOLLOW_TAKEN_NOT = 0,
    PUB_FOLLOW_TAKEN_NEVER = 1,
    PUB_FOLLOW_TAKEN_SOON = 2,
    PUB_FOLLOW_TAKEN_REFUSED = 4,
    PUB_FOLLOW_TAKEN_UNKNOWN = 8
} pub_follow_taken;

typedef struct pub_follow_next {
    core_str_t typed;
    core_str_t own;
    core_str_t beside;
    pub_follow_hold hold;
    uint8_t is_moved;
    uint8_t is_withdrawn;
    uint8_t withdrawn_for;
    uint8_t is_for_a_person;
} pub_follow_next;

_Static_assert(sizeof(pub_follow_action) == PUB_FOLLOW_ACTION_BYTES, "an action is 216 bytes");
_Static_assert(sizeof(pub_follow_mark) == PUB_FOLLOW_MARK_BYTES, "a mark is 32 bytes");
_Static_assert(sizeof(pub_follow_state) == PUB_FOLLOW_STATE_BYTES, "pub_follow state is 1,015,824 bytes");
void pub_follow_init(pub_follow_state *state);
__attribute__((warn_unused_result)) uint32_t pub_follow_count(const pub_follow_state *state);
__attribute__((warn_unused_result)) uint32_t pub_follow_mark_count(const pub_follow_state *state);
__attribute__((warn_unused_result)) uint32_t pub_follow_dropped(const pub_follow_state *state);
__attribute__((warn_unused_result)) const pub_follow_action *pub_follow_action_for(const pub_follow_state *state,
                                                                                   const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) const pub_follow_action *pub_follow_action_for_old(const pub_follow_state *state,
                                                                                       const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                                                                       uint8_t channel);
__attribute__((warn_unused_result)) const pub_follow_mark *pub_follow_mark_for(const pub_follow_state *state,
                                                                               const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_deletion_lost(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_deletion_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_may_ask_again(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_ends_deletion(uint8_t reason);
__attribute__((warn_unused_result)) bool pub_follow_deletion_waits(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_waits_to_leave(const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_change_refused(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_waits_for_a_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                       uint8_t channel);
__attribute__((warn_unused_result)) const char *pub_follow_word(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) uint32_t pub_follow_find_action_key(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                        uint8_t channel);
__attribute__((warn_unused_result)) uint32_t pub_follow_find_action_old(const pub_follow_state *state, const uint8_t old_pub_id[EDITORIAL_ID_BYTES],
                                                                        uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_seen_by_person(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) uint32_t pub_follow_find_mark(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                  uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_left_to_person(const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_is_withdrawn(const pub_follow_action *action);
__attribute__((warn_unused_result)) bool pub_follow_withdrawal_stands(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) uint8_t pub_follow_withdrawn_for(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) int64_t pub_follow_wanted_since_us(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                       uint8_t channel);
__attribute__((warn_unused_result)) const pub_follow_action *pub_follow_open_deletion(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                                                      uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_stays_after_all(const pub_follow_state *state, const pub_follow_action *landed);
__attribute__((warn_unused_result)) bool pub_follow_is_overtaken(const pub_follow_state *state, const pub_follow_action *landed, core_str_t number);
__attribute__((warn_unused_result)) bool pub_follow_is_gone(const pub_follow_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
__attribute__((warn_unused_result)) bool pub_follow_message_is_gone(const pub_follow_state *state, const pub_follow_action *change);

#endif
