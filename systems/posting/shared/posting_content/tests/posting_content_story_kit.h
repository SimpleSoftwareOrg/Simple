#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_STORY_KIT_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_TESTS_POSTING_CONTENT_STORY_KIT_H

#include "systems/posting/shared/posting_content/posting_content.h"

enum { STORY_KIT_POSTS = 90, STORY_KIT_CHANNELS = 3, STORY_KIT_START = 1800000000 };

typedef enum story_kit_step {
    STORY_KIT_TEXT = 0,
    STORY_KIT_APPROVE = 1,
    STORY_KIT_EVENT = 2,
    STORY_KIT_NAME = 3,
    STORY_KIT_SLUG = 4,
    STORY_KIT_EVENT_PICTURES = 5,
    STORY_KIT_REMOVE = 6,
    STORY_KIT_RULE = 7,
    STORY_KIT_PLACE = 8,
    STORY_KIT_CHANNEL = 9,
    STORY_KIT_POST_PICTURES = 10,
    STORY_KIT_OTHER = 11,
    STORY_KIT_MESSAGE = 12,
    STORY_KIT_DROP = 13,
    STORY_KIT_STEPS = 14
} story_kit_step;

void story_kit_open(uint64_t seed);
__attribute__((warn_unused_result)) story_kit_step story_kit_next(void);
__attribute__((warn_unused_result)) uint32_t story_kit_below(uint32_t count);
__attribute__((warn_unused_result)) int64_t story_kit_now_utc(void);
void story_kit_fold(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) uint32_t story_kit_number(const uint8_t post_id[EDITORIAL_ID_BYTES]);
void story_kit_post_id(uint32_t number, uint8_t out[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_content_state *story_kit_state(void);

#endif
