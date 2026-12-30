#ifndef SYSTEMS_POSTING_SHARED_POSTING_MISSED_POSTING_MISSED_H
#define SYSTEMS_POSTING_SHARED_POSTING_MISSED_POSTING_MISSED_H

#include <stdbool.h>
#include <stdint.h>

enum {
    POSTING_MISSED_DEFAULT_S = 21600,
    POSTING_MISSED_MIN_S = 60,
    POSTING_MISSED_MAX_S = 604800
};

__attribute__((warn_unused_result)) bool posting_missed_limit_valid(uint32_t limit_s);
__attribute__((warn_unused_result)) uint32_t posting_missed_limit(uint32_t stored_s);
__attribute__((warn_unused_result)) int64_t posting_missed_last(int64_t due_utc, uint32_t stored_s);
__attribute__((warn_unused_result)) bool posting_missed_is_late(int64_t due_utc, int64_t now_utc, uint32_t stored_s);
__attribute__((warn_unused_result)) bool posting_missed_begun(int64_t start_utc, int64_t now_utc);
__attribute__((warn_unused_result)) bool posting_missed_past_start(int64_t due_utc, int64_t start_utc, int64_t now_utc);

#endif
