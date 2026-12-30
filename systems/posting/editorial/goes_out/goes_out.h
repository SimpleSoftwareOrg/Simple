#ifndef SYSTEMS_POSTING_EDITORIAL_GOES_OUT_GOES_OUT_H
#define SYSTEMS_POSTING_EDITORIAL_GOES_OUT_GOES_OUT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum goes_out_why {
    GOES_OUT_BY_ITSELF = 0,
    GOES_OUT_DISABLED = 1,
    GOES_OUT_OFF = 2,
    GOES_OUT_STOPPED = 3,
    GOES_OUT_NO_PLACE = 4,
    GOES_OUT_OLD_ONLINE = 5,
    GOES_OUT_QUIET_DAY = 6,
    GOES_OUT_PAUSED = 7,
    GOES_OUT_NO_YES = 8,
    GOES_OUT_TOO_LONG = 9,
    GOES_OUT_NO_KEY = 10,
    GOES_OUT_BY_HAND = 11,
    GOES_OUT_AT_THE_DESK = 12,
    GOES_OUT_LATER = 13,
    GOES_OUT_NOT_ALLOWED = 14,
    GOES_OUT_HANDED_OVER = 15
} goes_out_why;

typedef enum goes_out_key {
    GOES_OUT_KEY_UNKNOWN = 0,
    GOES_OUT_KEY_THERE = 1,
    GOES_OUT_KEY_MISSING = 2,
    GOES_OUT_KEY_NOT_NEEDED = 3
} goes_out_key;

typedef enum goes_out_say {
    GOES_OUT_SAY_GOES = 0,
    GOES_OUT_SAY_PLANNED = 1,
    GOES_OUT_SAY_NOT = 2,
    GOES_OUT_SAY_UNCHECKED = 3
} goes_out_say;

enum { GOES_OUT_WHYS = 16 };

typedef struct goes_out_facts {
    const posting_content_state *content;
    const void *rules;
    bool (*refuses)(const void *rules, core_str_t text, uint8_t channel);
    change_held_facts held;
    uint32_t keys_gone;
    uint8_t reserved[4];
} goes_out_facts;

typedef struct goes_out_plan {
    const uint8_t *post_id;
    int64_t due_utc;
    uint8_t channel;
    uint8_t is_quiet;
    uint8_t all_quiet;
    uint8_t reserved[5];
} goes_out_plan;

__attribute__((warn_unused_result)) bool goes_out_is_change(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) bool goes_out_approval_is_stale(const goes_out_facts *facts, const goes_out_plan *plan, bool *is_change);
__attribute__((warn_unused_result)) goes_out_why goes_out_as_things_stand(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) goes_out_why goes_out_when_open(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) bool goes_out_is_handed_over(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) goes_out_key goes_out_key_of(const goes_out_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) bool goes_out_only_lacks_key(const goes_out_facts *facts, uint8_t channel);
__attribute__((warn_unused_result)) change_held_why goes_out_key_over_pause(const goes_out_facts *facts, uint8_t channel, change_held_why why);
__attribute__((warn_unused_result)) uint32_t goes_out_keys_gone(const posting_alerts_state *alerts);
__attribute__((warn_unused_result)) goes_out_say goes_out_promise(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) int64_t goes_out_pause_end(const goes_out_facts *facts, const goes_out_plan *plan);
__attribute__((warn_unused_result)) uint32_t goes_out_text_limit(const editorial_channel_desc *desc, bool has_picture);
__attribute__((warn_unused_result)) bool goes_out_text_fits(const editorial_channel_desc *desc, core_str_t text, bool has_picture);
__attribute__((warn_unused_result)) uint32_t goes_out_key_bit(uint32_t number);
__attribute__((warn_unused_result)) const char *goes_out_words(goes_out_why why);

#endif
