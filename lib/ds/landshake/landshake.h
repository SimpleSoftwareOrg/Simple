#ifndef LIB_DS_LANDSHAKE_LANDSHAKE_H
#define LIB_DS_LANDSHAKE_LANDSHAKE_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDSHAKE_GREENS = 60, LANDSHAKE_GREENS_SLOW = 20, LANDSHAKE_SLOW_MS = 10000, LANDSHAKE_REDS = 3 };

typedef struct landshake_counts {
    uint32_t reds;
    uint32_t greens;
} landshake_counts;

typedef struct landshake_question {
    landshake_counts change;
    landshake_counts ahead;
    uint32_t run_ms;
    bool unsteady_before;
    bool touched;
} landshake_question;

typedef enum {
    LANDSHAKE_NO_QUESTION = 0,
    LANDSHAKE_RUN_AHEAD,
    LANDSHAKE_OLD,
    LANDSHAKE_NEW_HERE,
    LANDSHAKE_RED_AHEAD
} landshake_kind;

typedef struct landshake_answer {
    landshake_counts change;
    landshake_counts ahead;
    landshake_kind kind;
} landshake_answer;

__attribute__((warn_unused_result)) landshake_answer landshake_next(const landshake_question *question);

#endif
