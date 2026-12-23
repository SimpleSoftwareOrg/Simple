#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { APPROVAL_FUZZ_HEAD = 52 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    posting_approval_facts facts = {0};
    uint8_t hash[POSTING_APPROVAL_HASH_BYTES];
    size_t split;
    if (size < APPROVAL_FUZZ_HEAD) return 0;
    facts.content = data;
    facts.button_status = data[32];
    facts.has_event = data[33];
    facts.sends_event = data[34];
    memcpy(&facts.start_utc, data + 36, sizeof facts.start_utc);
    memcpy(&facts.end_utc, data + 44, sizeof facts.end_utc);
    split = data[35] < size - APPROVAL_FUZZ_HEAD ? data[35] : size - APPROVAL_FUZZ_HEAD;
    facts.button = (core_str_t){(const char *)data + APPROVAL_FUZZ_HEAD, split};
    facts.title = (core_str_t){(const char *)data + APPROVAL_FUZZ_HEAD + split, size - APPROVAL_FUZZ_HEAD - split};
    if (!posting_approval_hash(&facts, hash)) return 0;
    if (!posting_approval_covers_content(hash, data)) __builtin_trap();
    (void)posting_approval_has_no_event(data);
    return 0;
}
