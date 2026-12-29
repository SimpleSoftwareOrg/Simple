#ifndef LIB_DS_IDLERULE_IDLERULE_H
#define LIB_DS_IDLERULE_IDLERULE_H

#include <stdbool.h>
#include <stdint.h>

enum { IDLERULE_UNKNOWN = -1, IDLERULE_PIECE_MILLI = 1000, IDLERULE_RUNNING_A_STEP = 4 };

typedef struct idlerule_settings {
    int64_t kept_processor_milli;
    int64_t kept_memory_kib;
    int64_t piece_memory_kib;
    int64_t highest_heat;
    int64_t highest_wait_milli;
    uint32_t most_pieces;
    bool on;
} idlerule_settings;

typedef struct idlerule_now {
    int64_t free_processor_milli;
    int64_t free_memory_kib;
    int64_t processor_wait_milli;
    int64_t memory_wait_milli;
    int64_t heat;
    int64_t work_memory_kib;
    bool work_waits;
} idlerule_now;

typedef struct idlerule_answer {
    uint32_t start;
    uint32_t stop;
} idlerule_answer;

__attribute__((warn_unused_result)) idlerule_answer idlerule_next(const idlerule_settings *settings, const idlerule_now *now, uint32_t running);

#endif
