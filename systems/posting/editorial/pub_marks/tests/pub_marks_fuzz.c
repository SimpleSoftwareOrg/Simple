#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/pub_marks/pub_marks.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PUB_MARKS_FUZZ_STEP = 34, PUB_MARKS_FUZZ_MAX_STEPS = 64 };

static pub_marks_state pub_marks_fuzz_state;

static void pub_marks_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void pub_marks_fuzz_fold_step(const uint8_t *step) {
    editorial_pub_live live;
    channels_gone event;
    ev_head head;
    uint8_t mode = (uint8_t)(step[32] % 5u);
    memset(&event, 0, sizeof event);
    memcpy(&event, step, sizeof event);
    event.absent_count = (uint8_t)(1u + (step[32] % 16u));
    if ((step[33] & 1u) != 0u) event.channel = (uint8_t)(1u + (step[33] % 16u));
    memset(&head, 0, sizeof head);
    head.kind = CHANNELS_GONE;
    head.len = (uint32_t)sizeof event;
    head.time_us = (int64_t)step[33] * 1000000;
    if (mode == 3u) {
        memset(&live, 0, sizeof live);
        memcpy(live.pub_id, event.pub_id, EDITORIAL_ID_BYTES);
        live.channel = event.channel;
        live.actor = (step[33] & 2u) != 0u ? EDITORIAL_PUB_ACTOR_PERSON : EDITORIAL_PUB_ACTOR_SYSTEM;
        head.kind = EDITORIAL_PUB_LIVE;
        head.len = EDITORIAL_PUB_LIVE_BYTES;
        (void)pub_marks_fold(&pub_marks_fuzz_state, &head, &live);
        return;
    }
    if (mode == 0u) head.len = 31u;
    else if (mode == 1u) head.len = 33u;
    else if (mode == 2u) head.kind = CHANNELS_CONFIRMED;
    (void)pub_marks_fold(&pub_marks_fuzz_state, &head, &event);
}

static void pub_marks_fuzz_check(void) {
    uint32_t count = pub_marks_count(&pub_marks_fuzz_state);
    pub_marks_fuzz_require(count <= 4096u);
    for (uint32_t index = 0; index < count; index++) {
        const pub_marks_record *record = pub_marks_at(&pub_marks_fuzz_state, index);
        const pub_marks_record *found;
        int64_t gone_utc = 0;
        if (record == NULL) continue;
        pub_marks_fuzz_require(record->used == 1u);
        pub_marks_fuzz_require(record->channel >= 1u && record->channel <= 16u);
        found = pub_marks_find(&pub_marks_fuzz_state, record->pub_id, record->channel);
        pub_marks_fuzz_require(found == record);
        pub_marks_fuzz_require(pub_marks_gone_utc(&pub_marks_fuzz_state, record->pub_id, record->channel, &gone_utc));
        pub_marks_fuzz_require(gone_utc == record->gone_utc);
    }
    pub_marks_fuzz_require(pub_marks_at(&pub_marks_fuzz_state, count) == NULL);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t steps = size / PUB_MARKS_FUZZ_STEP;
    pub_marks_init(&pub_marks_fuzz_state);
    if (steps > PUB_MARKS_FUZZ_MAX_STEPS) steps = PUB_MARKS_FUZZ_MAX_STEPS;
    for (size_t index = 0; index < steps; index++) {
        pub_marks_fuzz_fold_step(data + index * PUB_MARKS_FUZZ_STEP);
        pub_marks_fuzz_check();
    }
    pub_marks_fuzz_check();
    return 0;
}
