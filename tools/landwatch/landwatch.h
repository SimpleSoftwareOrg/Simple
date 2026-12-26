#ifndef TOOLS_LANDWATCH_LANDWATCH_H
#define TOOLS_LANDWATCH_LANDWATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { LANDWATCH_TREES = 8192, LANDWATCH_SLOTS = 16384, LANDWATCH_WANTED = 100 };
enum { LANDWATCH_CHECK_MOST = 255, LANDWATCH_SENTENCE_MOST = 400, LANDWATCH_LINE_BYTES = 640 };

typedef enum { LANDWATCH_HERE = 0, LANDWATCH_THERE, LANDWATCH_SIDES } landwatch_side;

typedef enum { LANDWATCH_NOT_TOLD = 0, LANDWATCH_NONE, LANDWATCH_GREEN, LANDWATCH_RED } landwatch_said;

typedef enum {
    LANDWATCH_NO_REASON = 0,
    LANDWATCH_UNSTEADY,
    LANDWATCH_THEIR_MACHINE,
    LANDWATCH_OUR_MACHINE,
    LANDWATCH_NOT_ASKED,
    LANDWATCH_OUR_FAULT
} landwatch_reason;

typedef enum {
    LANDWATCH_GOOD = 0,
    LANDWATCH_CUT,
    LANDWATCH_BAD_FIELDS,
    LANDWATCH_BAD_TREE,
    LANDWATCH_BAD_WORD,
    LANDWATCH_BAD_SECONDS,
    LANDWATCH_BAD_CHECK,
    LANDWATCH_BAD_SENTENCE,
    LANDWATCH_TWICE,
    LANDWATCH_TOO_MANY
} landwatch_fault;

typedef struct landwatch_refusal {
    landwatch_fault fault;
    uint32_t line;
} landwatch_refusal;

typedef struct landwatch_answer {
    core_str_t check;
    uint32_t seconds;
    landwatch_said said;
} landwatch_answer;

typedef struct landwatch_row {
    core_str_t tree;
    landwatch_answer answers[LANDWATCH_SIDES];
    core_str_t sentence;
    landwatch_reason reason;
} landwatch_row;

typedef struct landwatch {
    uint32_t count;
    uint32_t idle;
    uint32_t slots[LANDWATCH_SLOTS];
    uint32_t times[LANDWATCH_TREES];
    landwatch_row rows[LANDWATCH_TREES];
    char line[LANDWATCH_LINE_BYTES];
} landwatch;

typedef struct landwatch_sum {
    uint32_t pairs[2][2];
    uint32_t compared;
    uint32_t only[LANDWATCH_SIDES];
    uint32_t neither;
    uint32_t idle;
    uint32_t unexplained;
    uint32_t wrong_greens;
    uint32_t middle_s[LANDWATCH_SIDES];
    uint32_t longest_s[LANDWATCH_SIDES];
    bool reached;
} landwatch_sum;

typedef struct landwatch_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} landwatch_out;

landwatch_refusal landwatch_read_answers(landwatch *watch, landwatch_side side, core_str_t text);
landwatch_refusal landwatch_read_reasons(landwatch *watch, core_str_t text);
landwatch_sum landwatch_add_up(landwatch *watch);
bool landwatch_write(landwatch *watch, const landwatch_sum *sum, const landwatch_out *out);
const char *landwatch_fault_text(landwatch_fault fault);

#endif
