#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_MAX_STORED = 12, FUZZ_MAX_EVENTS = 4, FUZZ_PAYLOAD_MAX = 512, FUZZ_STEP_BYTES = 16 };

static _Alignas(8) unsigned char fuzz_area[262144];
static drafting_state fuzz_state;
static posting_content_state fuzz_content_state;
static drafting_scratch fuzz_scratch;
static evtest fuzz_bench;
static unsigned char fuzz_payload[FUZZ_PAYLOAD_MAX];
static char fuzz_text[EDITORIAL_TEXT_MAX];
static char fuzz_suffix[256];
static uint8_t fuzz_image_order[CALENDAR_IMAGES_MAX];
static char fuzz_images[EDITORIAL_IMAGES_BYTES];
static bool fuzz_opened;

static const ev_instance fuzz_instances[] = {
    {.module = &drafting_module, .state = &fuzz_state, .state_bytes = sizeof fuzz_state},
};

static const ev_instance fuzz_shared[] = {
    {.module = &posting_content_module, .state = &fuzz_content_state, .state_bytes = sizeof fuzz_content_state},
};

static const ev_subsystem fuzz_subsystem = {
    .name = "editorial", .catalog = &editorial_catalog, .instances = fuzz_instances, .instance_count = 1,
};

static void require(bool holds) {
    if (!holds) abort();
}

static void open_bench(void) {
    evtest_config config = {
        .system_name = "posting", .subsystem = &fuzz_subsystem, .foreign = &posting_foreign,
        .shared = fuzz_shared, .shared_count = 1,
        .module = "editorial.drafting", .area = fuzz_area, .area_bytes = sizeof fuzz_area,
        .scratch = &fuzz_scratch, .scratch_bytes = sizeof fuzz_scratch, .system_number = 7};
    if (!fuzz_opened) {
        require(evtest_open(&fuzz_bench, &config, NULL) == EVTEST_OK);
        fuzz_opened = true;
    }
    memset(&fuzz_content_state, 0, sizeof fuzz_content_state);
    drafting_init(&fuzz_state);
}

static uint16_t pick_kind(uint8_t selector) {
    static const uint16_t kinds[] = {
        POSTING_FOREIGN_CALENDAR_EVENT_SET, POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
        POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED,
        POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET,
        POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, EDITORIAL_ROUTE_SET,
        EDITORIAL_CHANNEL_SET,
        EDITORIAL_PLANNING_WINDOW_SET, EDITORIAL_POST_DRAFTED, EDITORIAL_POST_STALE,
        EDITORIAL_POST_APPROVED, EDITORIAL_POST_SCHEDULED, EDITORIAL_POST_REJECTED,
        EDITORIAL_POST_WITHDRAWN, EDITORIAL_PUB_DUE, EDITORIAL_PUB_LIVE,
        EDITORIAL_PUB_ATTENTION_NEEDED, EDITORIAL_CLOCK_TICK, EDITORIAL_CLOCK_WAKE, 0xFFFF};
    return kinds[selector % (sizeof kinds / sizeof kinds[0])];
}

static void check_invariants(void) {
    uint16_t window = drafting_window_days(&fuzz_state);
    require(window >= 1u && window <= 365u);
    require(fuzz_state.event_count <= DRAFTING_EVENTS_CAP);
    require(fuzz_state.post_count <= DRAFTING_POSTS_CAP);
    require(fuzz_state.pub_count <= DRAFTING_PUBS_CAP);
    require(fuzz_state.route_count <= DRAFTING_ROUTES_CAP);
    (void)drafting_waiting_count(&fuzz_state);
    (void)drafting_live_changed_count(&fuzz_state);
    (void)drafting_attention_count(&fuzz_state);
    for (size_t index = 0; index < DRAFTING_EVENTS_CAP; index++) {
        if (fuzz_state.events[index].used == 0) continue;
        require(drafting_assemble_text(&fuzz_state.events[index], "en", fuzz_text, fuzz_suffix) <= 8192u);
        require(drafting_select_images(&fuzz_state.events[index], fuzz_images, fuzz_image_order) <= 4u);
    }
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
    head.time_us = (int64_t)seed[4] * 1000000;
    if (head.len > FUZZ_PAYLOAD_MAX) head.len = 0;
    (void)drafting_fold(&fuzz_state, &head, fuzz_payload);
}

static void deliver_event(const uint8_t *seed) {
    calendar_event_set event;
    clock_tick tick;
    evtest_event wrapped;
    memset(&wrapped, 0, sizeof wrapped);
    wrapped.stored = true;
    wrapped.time_us = (seed[1] & 1u) != 0 ? INT64_MAX / 2 : (int64_t)seed[2] * 1000000;
    if ((seed[0] % 2u) == 0) {
        memset(&event, 0, sizeof event);
        event.event_id[0] = seed[3];
        event.start_utc = (int64_t)seed[4] * 86400;
        event.end_utc = event.start_utc + (int64_t)seed[5] * 60;
        event.brand = (uint8_t)((seed[6] % 8u) + 1u);
        event.status = (uint8_t)(seed[7] % 5u);
        event.kind = (uint8_t)(seed[8] % 4u);
        wrapped.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET;
        wrapped.len = sizeof event;
        wrapped.payload = &event;
    } else {
        memset(&tick, 0, sizeof tick);
        tick.at_s = seed[4];
        wrapped.kind = EDITORIAL_CLOCK_TICK;
        wrapped.len = sizeof tick;
        wrapped.payload = &tick;
    }
    (void)evtest_deliver(&fuzz_bench, &wrapped);
    (void)evtest_fold(&fuzz_bench, &wrapped);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t stored_count = size == 0 ? 0 : data[0] % (FUZZ_MAX_STORED + 1u);
    size_t event_count = size < 2 ? 0 : data[1] % (FUZZ_MAX_EVENTS + 1u);
    size_t offset = 2;
    open_bench();
    for (size_t index = 0; index < stored_count && offset + FUZZ_STEP_BYTES <= size; index++) {
        fold_arbitrary(data + offset, size - offset, (uint64_t)index + 1u);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    for (size_t index = 0; index < event_count && offset + FUZZ_STEP_BYTES <= size; index++) {
        deliver_event(data + offset);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    return 0;
}
