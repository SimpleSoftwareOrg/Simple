#include "lib/ds/piecerule/piecerule.h"

#include <stdbool.h>
#include <stdint.h>

enum { WHOLE_MILLI = 1000 };

piecerule_limits piecerule_usual(void) {
    return (piecerule_limits){PIECERULE_STOP_DAYS, PIECERULE_SOON_DAYS, PIECERULE_STOP_MILLI};
}

static bool days_agree(const piecerule_piece *piece, uint32_t today) {
    if (today == PIECERULE_NO_DAY) return false;
    if (piece->start_day == PIECERULE_NO_DAY) return piece->used_day == PIECERULE_NO_DAY;
    if (piece->start_day > today) return false;
    if (piece->used_day == PIECERULE_NO_DAY) return true;
    return piece->used_day >= piece->start_day && piece->used_day <= today;
}

static bool unused_for(const piecerule_piece *piece, uint32_t today, uint32_t days) {
    bool open = piece->start_day != PIECERULE_NO_DAY && piece->used_day == PIECERULE_NO_DAY;
    return open && today - piece->start_day >= days;
}

static bool passes_size(const piecerule_piece *piece, uint32_t stop_milli) {
    return (uint64_t)piece->lines * WHOLE_MILLI > (uint64_t)piece->agreed_lines * stop_milli;
}

static piecerule_answer answer_of(const piecerule_piece *piece, const piecerule_limits *limits, uint32_t today) {
    if (piece->agreed_lines == 0) return (piecerule_answer){PIECERULE_MAY_NOT_START, PIECERULE_NO_SIZE};
    if (unused_for(piece, today, limits->stop_days)) return (piecerule_answer){PIECERULE_STOP_AND_ASK, PIECERULE_NO_FIRST_USE};
    if (passes_size(piece, limits->stop_milli)) return (piecerule_answer){PIECERULE_STOP_AND_ASK, PIECERULE_LARGE};
    if (unused_for(piece, today, limits->soon_days)) return (piecerule_answer){PIECERULE_SOON, PIECERULE_NO_FIRST_USE};
    if (piece->lines >= piece->agreed_lines) return (piecerule_answer){PIECERULE_SOON, PIECERULE_LARGE};
    return (piecerule_answer){PIECERULE_GOES_ON, PIECERULE_NO_REASON};
}

bool piecerule_judge(const piecerule_piece *piece, const piecerule_limits *limits, uint32_t today, piecerule_answer *answer) {
    if (!days_agree(piece, today)) return false;
    *answer = answer_of(piece, limits, today);
    return true;
}
