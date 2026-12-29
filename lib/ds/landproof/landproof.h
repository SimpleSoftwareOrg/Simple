#ifndef LIB_DS_LANDPROOF_LANDPROOF_H
#define LIB_DS_LANDPROOF_LANDPROOF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/landquestion/landquestion.h"

enum { LANDPROOF_ROWS = 128, LANDPROOF_MODES = BUILDASK_RELEASE | BUILDASK_SANITIZER, LANDPROOF_MODE_COUNT = 2 };

typedef enum { LANDPROOF_STANDS_GREEN = 1, LANDPROOF_STANDS_RED, LANDPROOF_STANDS_CLEARED } landproof_word;

typedef struct landproof_row {
    landquestion_digest question;
    uint64_t number;
    uint64_t word;
} landproof_row;

_Static_assert(sizeof(landproof_row) == 48, "a row is 48 bytes without a gap");

typedef struct landproof {
    uint64_t count;
    landproof_row rows[LANDPROOF_ROWS];
} landproof;

typedef enum { LANDPROOF_NO_WHY = 0, LANDPROOF_UNSTEADY, LANDPROOF_OWED_BY_LANDING, LANDPROOF_OWED_BY_AGREEMENT } landproof_why;

typedef struct landproof_line {
    core_str_t check;
    uint64_t number;
    buildask_digest tree;
    landproof_why why;
} landproof_line;

typedef struct landproof_ask {
    const landquestion *question;
    const buildask_order *order;
    const buildask_rules *rules;
    const buildask_answer *answer;
    uint64_t number;
    const landproof_line *lines;
    size_t line_count;
    buildask_level level;
} landproof_ask;

typedef enum {
    LANDPROOF_MISSING = 0,
    LANDPROOF_GREEN,
    LANDPROOF_RED_ALL_CLEARED,
    LANDPROOF_RED,
    LANDPROOF_OTHER_QUESTION,
    LANDPROOF_NOT_PROVEN,
    LANDPROOF_MACHINE_FAULT,
    LANDPROOF_LOWER_LEVEL
} landproof_result;

typedef enum {
    LANDPROOF_LINES_FINE = 0,
    LANDPROOF_NOT_RED,
    LANDPROOF_NO_REASON,
    LANDPROOF_OWN_ANSWER,
    LANDPROOF_OTHER_TREE,
    LANDPROOF_OWED_HOLDS_GOOD
} landproof_refusal;

typedef struct landproof_view {
    landproof_result result;
    buildask_reason reason;
    landproof_refusal refusal;
    size_t refused_line;
    uint64_t stands;
    bool differs;
    bool dropped;
    landquestion_digest dropped_question;
} landproof_view;

__attribute__((warn_unused_result)) bool landproof_order(core_buf_t *into, buildask_order *order, const landquestion *question);
__attribute__((warn_unused_result)) bool landproof_same(const buildask_order *order, const landquestion *question);
void landproof_judge(landproof *proof, const landproof_ask *ask, buildask_answer *room, landproof_view *view);
__attribute__((warn_unused_result)) bool landproof_may_land(const landquestion *question, const landproof_view *view);
__attribute__((warn_unused_result)) bool landproof_build_it(landproof_result result);

#endif
