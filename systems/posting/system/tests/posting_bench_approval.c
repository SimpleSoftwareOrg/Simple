#include "systems/posting/system/tests/posting_bench_approval.h"

#include <string.h>

#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { BENCH_RULE = 60 };

bool posting_bench_hold_event(posting_bench *bench, const uint8_t event_id[EDITORIAL_ID_BYTES], int64_t start_utc) {
    calendar_event_set event = posting_content_kit_event_fact(event_id, start_utc);
    return posting_bench_routed(bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event) == EVSTEP_DONE;
}

bool posting_bench_hold_rule(posting_bench *bench, uint8_t channel) {
    editorial_route_set rule = {.route_id = BENCH_RULE, .channel = channel, .kind_mask = 15u, .enabled = 1u, .lang = {'e', 'n'}};
    return posting_bench_step(bench, EDITORIAL_ROUTE_SET, &rule, sizeof rule) == EVSTEP_DONE;
}

static bool bench_has_no_rule(posting_bench *bench, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    static posting_content_approval found;
    if (!posting_content_approval_of(posting_bench_content(bench), post_id, &found)) return false;
    return found.route_why == POSTING_APPROVAL_NO_ROUTE;
}

bool posting_bench_approval_hash(posting_bench *bench, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                 uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    const posts_entry *entry = posts_find(posting_bench_posts(bench), post_id);
    memset(out_hash, 0, EDITORIAL_HASH_BYTES);
    if (entry == NULL) return true;
    if (posting_content_kit_misses_event(posting_bench_content(bench), post_id) &&
        !posting_bench_hold_event(bench, entry->event_id, entry->event_start_utc)) return false;
    if (bench_has_no_rule(bench, post_id) && !posting_bench_hold_rule(bench, entry->channel)) return false;
    return posting_content_kit_hash(posting_bench_content(bench), post_id, out_hash);
}
