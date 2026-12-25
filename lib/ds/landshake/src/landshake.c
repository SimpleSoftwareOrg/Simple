#include "lib/ds/landshake/landshake.h"

#include <stdbool.h>
#include <stdint.h>

static bool is_question(const landshake_question *question) {
    return question->change.reds != 0 && question->change.greens != 0;
}

static uint32_t greens_needed(const landshake_question *question) {
    return question->run_ms > LANDSHAKE_SLOW_MS ? LANDSHAKE_GREENS_SLOW : LANDSHAKE_GREENS;
}

static landshake_kind judge(const landshake_question *question) {
    const landshake_counts *ahead = &question->ahead;
    if (!is_question(question)) return LANDSHAKE_NO_QUESTION;
    if (question->unsteady_before || !question->touched) return LANDSHAKE_OLD;
    if (ahead->reds != 0 && ahead->greens != 0) return LANDSHAKE_OLD;
    if (ahead->reds >= LANDSHAKE_REDS) return LANDSHAKE_RED_AHEAD;
    if (ahead->greens >= greens_needed(question)) return LANDSHAKE_NEW_HERE;
    return LANDSHAKE_RUN_AHEAD;
}

landshake_answer landshake_next(const landshake_question *question) {
    return (landshake_answer){.change = question->change, .ahead = question->ahead, .kind = judge(question)};
}
