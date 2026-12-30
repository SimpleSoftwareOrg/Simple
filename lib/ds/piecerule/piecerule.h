#ifndef LIB_DS_PIECERULE_PIECERULE_H
#define LIB_DS_PIECERULE_PIECERULE_H

#include <stdbool.h>
#include <stdint.h>

enum { PIECERULE_STOP_DAYS = 12, PIECERULE_SOON_DAYS = 9, PIECERULE_STOP_MILLI = 1500 };

static const uint32_t PIECERULE_NO_DAY = UINT32_MAX;

typedef enum { PIECERULE_GOES_ON = 0, PIECERULE_SOON, PIECERULE_STOP_AND_ASK, PIECERULE_MAY_NOT_START } piecerule_verdict;

typedef enum { PIECERULE_NO_REASON = 0, PIECERULE_NO_FIRST_USE, PIECERULE_LARGE, PIECERULE_NO_SIZE } piecerule_reason;

typedef struct piecerule_piece {
    uint32_t agreed_lines;
    uint32_t lines;
    uint32_t start_day;
    uint32_t used_day;
} piecerule_piece;

typedef struct piecerule_limits {
    uint32_t stop_days;
    uint32_t soon_days;
    uint32_t stop_milli;
} piecerule_limits;

typedef struct piecerule_answer {
    piecerule_verdict verdict;
    piecerule_reason reason;
} piecerule_answer;

__attribute__((warn_unused_result)) piecerule_limits piecerule_usual(void);

__attribute__((warn_unused_result)) bool piecerule_judge(const piecerule_piece *piece, const piecerule_limits *limits, uint32_t today,
                                                         piecerule_answer *answer);

#endif
