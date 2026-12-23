#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_missed/posting_missed.h"

static uint64_t missed_age_s(int64_t later, int64_t earlier) {
    uint64_t high = 0;
    uint64_t low = 0;
    memcpy(&high, &later, sizeof high);
    memcpy(&low, &earlier, sizeof low);
    return high - low;
}

bool posting_missed_limit_valid(uint32_t limit_s) {
    return limit_s >= POSTING_MISSED_MIN_S && limit_s <= POSTING_MISSED_MAX_S;
}

uint32_t posting_missed_limit(uint32_t stored_s) {
    return posting_missed_limit_valid(stored_s) ? stored_s : POSTING_MISSED_DEFAULT_S;
}

bool posting_missed_is_late(int64_t due_utc, int64_t now_utc, uint32_t stored_s) {
    if (now_utc <= due_utc) return false;
    return missed_age_s(now_utc, due_utc) > posting_missed_limit(stored_s);
}

int64_t posting_missed_last(int64_t due_utc, uint32_t stored_s) {
    int64_t limit_s = posting_missed_limit(stored_s);
    return due_utc > INT64_MAX - limit_s ? INT64_MAX : due_utc + limit_s;
}

bool posting_missed_begun(int64_t start_utc, int64_t now_utc) {
    return start_utc != 0 && now_utc > start_utc;
}

bool posting_missed_past_start(int64_t due_utc, int64_t start_utc, int64_t now_utc) {
    return due_utc < start_utc && posting_missed_begun(start_utc, now_utc);
}
