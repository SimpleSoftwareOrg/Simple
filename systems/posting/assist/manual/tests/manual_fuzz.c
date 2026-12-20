#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/assist/manual/manual.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_MAX_STORED = 12, FUZZ_MAX_REQS = 8, FUZZ_PAYLOAD_MAX = 640, FUZZ_STEP_BYTES = 20 };

static manual_state fuzz_state;
static unsigned char fuzz_payload[FUZZ_PAYLOAD_MAX];
static manual_outcome fuzz_outcome;
static manual_link_view fuzz_link_answer;
static manual_pack_summary fuzz_items[4];
static manual_history_view fuzz_history;
static char fuzz_url[520];

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t pick_kind(uint8_t selector) {
    static const uint16_t kinds[] = {
        ASSIST_MANUAL_OPENED,
        ASSIST_MANUAL_LINK_RECORDED,
        ASSIST_MANUAL_CLOSED,
        ASSIST_MANUAL_ALERTED,
        0xFFFF,
    };
    return kinds[selector % (sizeof kinds / sizeof kinds[0])];
}

static void check_invariants(void) {
    uint32_t open = manual_open_count(&fuzz_state);
    require(open <= MANUAL_OPEN_CAP);
    require(fuzz_state.history_count <= MANUAL_HISTORY_CAP);
    for (uint32_t slot = 0; slot < MANUAL_OPEN_CAP; slot++) {
        uint8_t status = fuzz_state.open_packs[slot].state;
        require(status == MANUAL_PACK_EMPTY || status == MANUAL_PACK_OPEN);
        if (status == MANUAL_PACK_EMPTY) continue;
        require(fuzz_state.open_packs[slot].channel >= 1 && fuzz_state.open_packs[slot].channel <= 16);
        require(fuzz_state.open_packs[slot].revision >= 1);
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
    head.time_us = (int64_t)seed[4] * 1000;
    if (head.len <= FUZZ_PAYLOAD_MAX) (void)manual_fold(&fuzz_state, &head, fuzz_payload);
}

static void deliver_open_or_close(const uint8_t *seed, uint8_t choice) {
    if (choice == 0) {
        manual_open_req req;
        memset(&req, 0, sizeof req);
        req.due.mode = seed[1] % 5u;
        req.due.channel = seed[2] % 20u;
        req.due.revision = seed[3];
        req.due.post_id[0] = seed[4];
        req.approval_hash[0] = seed[5];
        (void)manual_open(&fuzz_state, &req, &fuzz_outcome);
        return;
    }
    manual_close_req req;
    memset(&req, 0, sizeof req);
    req.pub_id[0] = seed[1];
    req.person = seed[2];
    req.close_reason = seed[3] % 8u;
    (void)manual_close_unposted(&fuzz_state, &req, &fuzz_outcome);
}

static void deliver_link_or_select(const uint8_t *seed, uint8_t choice) {
    manual_summary_page page = {.items = fuzz_items, .cap = 4};
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    if (choice == 2) {
        manual_link_req req;
        size_t len = seed[3];
        memset(fuzz_url, 'a', sizeof fuzz_url);
        memcpy(fuzz_url, "https://", 8);
        if (len > 515) len = 515;
        memset(&req, 0, sizeof req);
        req.pub_id[0] = seed[1];
        req.person = seed[2];
        req.url = fuzz_url;
        req.url_bytes = (uint16_t)len;
        (void)manual_record_link(&fuzz_state, &req, &fuzz_link_answer, &fuzz_outcome);
        return;
    }
    pub_id[0] = seed[1];
    (void)manual_open_list(&fuzz_state, &page);
    (void)manual_waiting_for_channel(&fuzz_state, seed[2] % 20u);
    (void)manual_history_of(&fuzz_state, pub_id, &fuzz_history);
}

static void deliver_request(const uint8_t *seed) {
    uint8_t choice = seed[0] % 4u;
    if (choice <= 1) deliver_open_or_close(seed, choice);
    else deliver_link_or_select(seed, choice);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t stored = size == 0 ? 0 : data[0] % (FUZZ_MAX_STORED + 1u);
    size_t reqs = size < 2 ? 0 : data[1] % (FUZZ_MAX_REQS + 1u);
    size_t offset = 2;
    manual_init(&fuzz_state);
    for (size_t idx = 0; idx < stored && offset + FUZZ_STEP_BYTES <= size; idx++) {
        fold_arbitrary(data + offset, size - offset, (uint64_t)idx + 1u);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    for (size_t idx = 0; idx < reqs && offset + FUZZ_STEP_BYTES <= size; idx++) {
        deliver_request(data + offset);
        offset += FUZZ_STEP_BYTES;
    }
    check_invariants();
    return 0;
}
