#include "systems/posting/system/tests/posting_bench_approval.h"

#include <string.h>

#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

bool posting_bench_hold_event(posting_bench *bench, const uint8_t event_id[EDITORIAL_ID_BYTES], int64_t start_utc) {
    calendar_event_set event = posting_content_kit_event_fact(event_id, start_utc);
    return posting_bench_routed(bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event) == EVSTEP_DONE;
}

bool posting_bench_approval_hash(posting_bench *bench, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    const posts_entry *entry = posts_find(posting_bench_posts(bench), post_id);
    memset(out_hash, 0, EDITORIAL_HASH_BYTES);
    if (entry == NULL) return true;
    if (posting_content_kit_misses_event(posting_bench_content(bench), post_id) &&
        !posting_bench_hold_event(bench, entry->event_id, entry->event_start_utc)) return false;
    return posting_content_kit_hash(posting_bench_content(bench), post_id, out_hash);
}
