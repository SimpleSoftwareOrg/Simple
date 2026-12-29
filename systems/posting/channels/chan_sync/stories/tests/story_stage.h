#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_STORIES_TESTS_STORY_STAGE_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_STORIES_TESTS_STORY_STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct story_event {
    const void *payload;
    int64_t time_us;
    uint32_t bytes;
    uint16_t kind;
} story_event;

typedef struct story_output {
    const unsigned char *payload;
    uint32_t bytes;
    uint16_t kind;
} story_output;

__attribute__((warn_unused_result)) bool story_stage_open(void);
__attribute__((warn_unused_result)) bool story_stage_step(const story_event *event);
__attribute__((warn_unused_result)) bool story_stage_next(story_output *output);
__attribute__((warn_unused_result)) bool story_stage_refolds(void);
__attribute__((warn_unused_result)) const chan_sync_book *story_stage_book(void);
__attribute__((warn_unused_result)) posting_content_state *story_stage_content(void);

#endif
