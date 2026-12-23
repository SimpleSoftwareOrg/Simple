#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static pub_follow_state fuzz_state;
static unsigned char fuzz_payload[256];
static const uint16_t FUZZ_KINDS[] = {
    EDITORIAL_PUB_FOLLOW_OP, EDITORIAL_PUB_FOLLOW_ALERT, EDITORIAL_PUB_FOLLOW_CLOSED,
    CHANNELS_STARTED, CHANNELS_ENDED, EDITORIAL_PUB_LIVE, EDITORIAL_PUB_FAILED, EDITORIAL_PUB_UNKNOWN
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ev_head head;
    uint8_t identifier[EDITORIAL_ID_BYTES];
    uint32_t length = size > sizeof fuzz_payload ? (uint32_t)sizeof fuzz_payload : (uint32_t)size;
    if (length > 0) memcpy(fuzz_payload, data, length);
    if (size > 0 && (data[0] & 1u) == 0u) pub_follow_init(&fuzz_state);
    memset(&head, 0, sizeof head);
    head.kind = FUZZ_KINDS[(size > 1 ? data[1] : 0u) % (sizeof FUZZ_KINDS / sizeof FUZZ_KINDS[0])];
    head.len = length;
    head.seq = 1u;
    head.time_us = 1800000000000000;
    (void)pub_follow_fold(&fuzz_state, &head, fuzz_payload);
    memset(identifier, 0, sizeof identifier);
    if (length > 0) memcpy(identifier, fuzz_payload, length < sizeof identifier ? length : sizeof identifier);
    (void)pub_follow_action_for(&fuzz_state, identifier, fuzz_payload[0] % 17u);
    (void)pub_follow_action_for_old(&fuzz_state, identifier, fuzz_payload[0] % 17u);
    (void)pub_follow_mark_for(&fuzz_state, identifier, fuzz_payload[0] % 17u);
    (void)pub_follow_deletion_lost(&fuzz_state, identifier, fuzz_payload[0] % 17u);
    (void)pub_follow_count(&fuzz_state);
    (void)pub_follow_mark_count(&fuzz_state);
    (void)pub_follow_dropped(&fuzz_state);
    return 0;
}
