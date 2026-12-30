#ifndef LIB_FMT_LANDMARK_LANDMARK_H
#define LIB_FMT_LANDMARK_LANDMARK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    LANDMARK_MESSAGE_BYTES = 65536,
    LANDMARK_CHANGES_MOST = 16,
    LANDMARK_BREAKS_MOST = 32,
    LANDMARK_QUESTION_HEX = 64,
    LANDMARK_PATH_BYTES = 4096
};

typedef enum landmark_fault {
    LANDMARK_FINE = 0,
    LANDMARK_BAD_ARGUMENT,
    LANDMARK_TOO_LONG,
    LANDMARK_NO_ROOM,
    LANDMARK_MESSAGE_HAS_LANDING,
    LANDMARK_NO_BLOCK,
    LANDMARK_UNKNOWN_LINE,
    LANDMARK_MISSING_LANDING,
    LANDMARK_MISSING_CHANGE,
    LANDMARK_MISSING_QUESTION,
    LANDMARK_LANDING_TWICE,
    LANDMARK_QUESTION_TWICE,
    LANDMARK_TAKES_BACK_TWICE,
    LANDMARK_CHANGE_TWICE,
    LANDMARK_BREAK_TWICE,
    LANDMARK_TOO_MANY_CHANGES,
    LANDMARK_TOO_MANY_BREAKS,
    LANDMARK_BAD_LANDING,
    LANDMARK_BAD_CHANGE,
    LANDMARK_BAD_QUESTION,
    LANDMARK_BAD_TAKES_BACK,
    LANDMARK_BAD_BREAK
} landmark_fault;

typedef struct landmark_refusal {
    landmark_fault fault;
    uint32_t line;
} landmark_refusal;

typedef struct landmark_change {
    uint32_t change;
    uint32_t version;
} landmark_change;

typedef struct landmark_mark {
    uint32_t landing;
    uint32_t place;
    uint32_t total;
    uint32_t change_count;
    landmark_change changes[LANDMARK_CHANGES_MOST];
    core_str_t question;
    uint32_t takes_back;
    uint32_t break_count;
    core_str_t breaks[LANDMARK_BREAKS_MOST];
} landmark_mark;

__attribute__((warn_unused_result)) landmark_refusal landmark_write(core_str_t message, const landmark_mark *mark, core_buf_t *into);
__attribute__((warn_unused_result)) landmark_refusal landmark_read(core_str_t message, landmark_mark *mark);
__attribute__((warn_unused_result)) landmark_refusal landmark_read_offer(core_str_t message, landmark_mark *mark, core_buf_t *author);
__attribute__((warn_unused_result)) const char *landmark_fault_text(landmark_fault fault);

#endif
