#ifndef SYSTEMS_POSTING_EDITORIAL_CHANGE_HELD_CHANGE_HELD_H
#define SYSTEMS_POSTING_EDITORIAL_CHANGE_HELD_CHANGE_HELD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef enum change_held_why {
    CHANGE_HELD_NOT = 0,
    CHANGE_HELD_OFF = 1,
    CHANGE_HELD_STOPPED = 2,
    CHANGE_HELD_PAUSED = 3,
    CHANGE_HELD_DISABLED = 4,
    CHANGE_HELD_QUEUED = 5,
    CHANGE_HELD_NO_KEY = 6,
    CHANGE_HELD_KEY_LOCKED = 7,
    CHANGE_HELD_KEY_AWAY = 8
} change_held_why;

typedef struct change_held_facts {
    const posting_alerts_state *alerts;
    const pub_follow_state *follow;
    const publications_channel *channels;
    int64_t now_utc;
} change_held_facts;

typedef struct change_held_change {
    const uint8_t *pub_id;
    uint8_t channel;
    uint8_t operation;
} change_held_change;

__attribute__((warn_unused_result)) change_held_why change_held_by_channel(const change_held_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) change_held_why change_held_of(const change_held_facts *facts, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                                                   uint8_t operation);
__attribute__((warn_unused_result)) bool change_held_for_a_key(change_held_why why);
__attribute__((warn_unused_result)) change_held_why change_held_by_key(const change_held_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) change_held_why change_held_or_locked(const change_held_facts *facts, const change_held_change *change);
__attribute__((warn_unused_result)) const char *change_held_words(change_held_why why);

#endif
