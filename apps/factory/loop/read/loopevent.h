#ifndef APPS_FACTORY_LOOP_READ_LOOPEVENT_H
#define APPS_FACTORY_LOOP_READ_LOOPEVENT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LOOPEVENT_LINE_BYTES = 65536 };

typedef enum loopevent_what {
    LOOPEVENT_ASKED = 0,
    LOOPEVENT_STARTED,
    LOOPEVENT_ENDED,
    LOOPEVENT_ASKED_READING,
    LOOPEVENT_ASIDE,
    LOOPEVENT_DONE,
    LOOPEVENT_YES,
    LOOPEVENT_NO,
    LOOPEVENT_PRESSED,
    LOOPEVENT_QUEUED,
    LOOPEVENT_PULL,
    LOOPEVENT_RERUN,
    LOOPEVENT_STOPPING,
    LOOPEVENT_RETRY,
    LOOPEVENT_LABELS,
    LOOPEVENT_LABELLED,
    LOOPEVENT_WORD,
    LOOPEVENT_HALT,
    LOOPEVENT_GO,
    LOOPEVENT_REST,
    LOOPEVENT_TIDIED,
    LOOPEVENT_REFUSED,
    LOOPEVENT_PUBLISHED,
    LOOPEVENT_DISCARDED,
    LOOPEVENT_RED,
    LOOPEVENT_LEAVES,
    LOOPEVENT_LEFT,
    LOOPEVENT_BESIDE,
    LOOPEVENT_KEPT,
    LOOPEVENT_TAKEN_BACK,
    LOOPEVENT_WHATS
} loopevent_what;

typedef enum loopevent_text {
    LOOPEVENT_WORD_TEXT = 0,
    LOOPEVENT_KIND,
    LOOPEVENT_THEN,
    LOOPEVENT_STATE,
    LOOPEVENT_CAUSE,
    LOOPEVENT_WHY,
    LOOPEVENT_DIGEST,
    LOOPEVENT_TREE,
    LOOPEVENT_BASE,
    LOOPEVENT_HEAD,
    LOOPEVENT_NOTE,
    LOOPEVENT_NAMES,
    LOOPEVENT_WORDS,
    LOOPEVENT_BY,
    LOOPEVENT_TEXTS
} loopevent_text;

typedef enum loopevent_number {
    LOOPEVENT_ISSUE = 0,
    LOOPEVENT_FOR,
    LOOPEVENT_RUN,
    LOOPEVENT_WAIT,
    LOOPEVENT_SECONDS,
    LOOPEVENT_READERS,
    LOOPEVENT_PULL_NUMBER,
    LOOPEVENT_UNTIL,
    LOOPEVENT_BYTES,
    LOOPEVENT_NUMBERS
} loopevent_number;

typedef enum loopevent_answer { LOOPEVENT_NOT_SAID = 0, LOOPEVENT_FALSE, LOOPEVENT_TRUE } loopevent_answer;

typedef enum loopevent_flag { LOOPEVENT_BAD = 0, LOOPEVENT_CLOSES, LOOPEVENT_ON, LOOPEVENT_FOUND, LOOPEVENT_AGENT, LOOPEVENT_FLAGS } loopevent_flag;

typedef struct loopevent {
    loopevent_what what;
    int64_t when;
    int64_t number[LOOPEVENT_NUMBERS];
    core_str_t text[LOOPEVENT_TEXTS];
    loopevent_answer flag[LOOPEVENT_FLAGS];
} loopevent;

__attribute__((warn_unused_result)) const char *loopevent_name(loopevent_what what);
__attribute__((warn_unused_result)) loopevent_answer loopevent_flag_of(bool value);
__attribute__((warn_unused_result)) bool loopevent_read(core_arena_t *arena, core_str_t line, loopevent *event);
__attribute__((warn_unused_result)) bool loopevent_read_order(core_arena_t *arena, core_str_t line, loopevent *event);
__attribute__((warn_unused_result)) bool loopevent_write(const loopevent *event, core_buf_t *into);
void loopevent_print(const loopevent *event, core_buf_t *into);

#endif
