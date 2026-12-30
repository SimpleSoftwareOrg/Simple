#ifndef SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_APPROVAL_H
#define SYSTEMS_POSTING_SHARED_POSTING_APPROVAL_POSTING_APPROVAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_approval/posting_content_digest.h"

enum {
    POSTING_APPROVAL_HASH_BYTES = 32,
    POSTING_APPROVAL_HALF_BYTES = 16,
    POSTING_APPROVAL_ID_BYTES = 16,
    POSTING_APPROVAL_MARK_BYTES = 8,
    POSTING_APPROVAL_TITLE_MAX = 56,
    POSTING_APPROVAL_ANY_PICTURES = 255
};

typedef enum posting_approval_why {
    POSTING_APPROVAL_OK = 0,
    POSTING_APPROVAL_NOT_APPROVED = 1,
    POSTING_APPROVAL_OLD_FORM = 2,
    POSTING_APPROVAL_EVENT_GONE = 3,
    POSTING_APPROVAL_EVENT_CANCELLED = 4,
    POSTING_APPROVAL_EVENT_NOT_PUBLIC = 5,
    POSTING_APPROVAL_EVENT_OVER = 6,
    POSTING_APPROVAL_EVENT_MOVED = 7,
    POSTING_APPROVAL_BUTTON_CHANGED = 8,
    POSTING_APPROVAL_BUTTON_UNUSABLE = 9,
    POSTING_APPROVAL_CONTENT_CHANGED = 10,
    POSTING_APPROVAL_EDIT_ONLY = 11,
    POSTING_APPROVAL_PICTURE_UNUSABLE = 12,
    POSTING_APPROVAL_PICTURES_OVER = 13,
    POSTING_APPROVAL_NO_ROUTE = 14,
    POSTING_APPROVAL_SETUP_CHANGED = 15,
    POSTING_APPROVAL_OTHER_BRANDS = 16,
    POSTING_APPROVAL_EVENT_NO_ROOM = 17,
    POSTING_APPROVAL_EVENT_UNKNOWN = 18,
    POSTING_APPROVAL_UNCLEAR = 19,
    POSTING_APPROVAL_EVENT_BEGUN = 20,
    POSTING_APPROVAL_NO_NUMBER = 21,
    POSTING_APPROVAL_NO_TEXT = 22,
    POSTING_APPROVAL_OLD_ONLINE = 23,
    POSTING_APPROVAL_OLD_CAME = 24
} posting_approval_why;

typedef struct posting_approval_pictures {
    uint8_t named;
    uint8_t ready;
    uint8_t service;
    uint8_t is_story;
    uint8_t set_max;
    uint8_t reserved[3];
} posting_approval_pictures;

typedef struct posting_approval_facts {
    const uint8_t *content;
    core_str_t button;
    core_str_t title;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t button_status;
    uint8_t has_event;
    uint8_t sends_event;
    uint8_t reserved[5];
} posting_approval_facts;

__attribute__((warn_unused_result)) bool posting_approval_hash(const posting_approval_facts *facts, uint8_t out[POSTING_APPROVAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_approval_around(const posting_approval_facts *facts, uint8_t out[POSTING_APPROVAL_HALF_BYTES]);
__attribute__((warn_unused_result)) bool posting_approval_covers_content(const uint8_t hash[POSTING_APPROVAL_HASH_BYTES],
                                                                         const uint8_t content[POSTING_APPROVAL_CONTENT_BYTES]);
__attribute__((warn_unused_result)) uint8_t posting_approval_pictures_max(const posting_approval_pictures *pictures);
__attribute__((warn_unused_result)) uint8_t posting_approval_pictures_why(const posting_approval_pictures *pictures);
void posting_approval_mark_no_event(uint8_t event_id[POSTING_APPROVAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_approval_has_no_event(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES]);

#endif
