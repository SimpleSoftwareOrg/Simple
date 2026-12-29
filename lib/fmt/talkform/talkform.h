#ifndef LIB_FMT_TALKFORM_TALKFORM_H
#define LIB_FMT_TALKFORM_TALKFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    TALKFORM_BYTES = 4096,
    TALKFORM_CHOICES_LEAST = 2,
    TALKFORM_CHOICES_MOST = 4,
    TALKFORM_MINUTES_LEAST = 5,
    TALKFORM_MINUTES_MOST = 10080
};

typedef enum talkform_kind {
    TALKFORM_NO_KIND = 0,
    TALKFORM_INTERFACE,
    TALKFORM_FINDING,
    TALKFORM_QUESTION,
    TALKFORM_ANSWER,
    TALKFORM_HANDOVER,
    TALKFORM_KINDS
} talkform_kind;

typedef enum talkform_field {
    TALKFORM_NO_FIELD = 0,
    TALKFORM_KIND,
    TALKFORM_WHERE,
    TALKFORM_NAME,
    TALKFORM_OLD,
    TALKFORM_NEW,
    TALKFORM_WHAT,
    TALKFORM_HOW,
    TALKFORM_CHOICE,
    TALKFORM_DEFAULT,
    TALKFORM_MINUTES,
    TALKFORM_UNDO,
    TALKFORM_ASKED,
    TALKFORM_DONE,
    TALKFORM_OPEN,
    TALKFORM_FAILED,
    TALKFORM_FIELDS
} talkform_field;

typedef enum talkform_undo { TALKFORM_UNDO_NOT_ASKED = 0, TALKFORM_UNDO_YES, TALKFORM_UNDO_NO } talkform_undo;

typedef enum talkform_reason {
    TALKFORM_OK = 0,
    TALKFORM_BAD_SIZE,
    TALKFORM_BAD_BYTE,
    TALKFORM_CUT,
    TALKFORM_BAD_LINE,
    TALKFORM_RECEIVER,
    TALKFORM_UNKNOWN_FIELD,
    TALKFORM_MISSING,
    TALKFORM_TOO_MANY,
    TALKFORM_EMPTY,
    TALKFORM_BAD_SPACE,
    TALKFORM_BAD_KIND,
    TALKFORM_BAD_PATH,
    TALKFORM_BAD_NUMBER,
    TALKFORM_BAD_VALUE,
    TALKFORM_SAME_CHOICE,
    TALKFORM_NO_SUCH_CHOICE,
    TALKFORM_DEFAULT_NOT_NO,
    TALKFORM_NO_TEXT,
    TALKFORM_NO_ANSWER
} talkform_reason;

typedef struct talkform {
    core_str_t values[TALKFORM_FIELDS];
    core_str_t choices[TALKFORM_CHOICES_MOST];
    core_str_t text;
    uint64_t question;
    talkform_kind kind;
    uint32_t choice_count;
    uint32_t default_choice;
    uint32_t minutes;
    talkform_undo undo;
} talkform;

typedef struct talkform_refusal {
    talkform_reason reason;
    talkform_field expected;
    uint32_t line;
    uint32_t column;
} talkform_refusal;

__attribute__((warn_unused_result)) bool talkform_read(core_str_t text, talkform *form, talkform_refusal *why);
__attribute__((warn_unused_result)) bool talkform_write(const talkform *form, core_buf_t *into);
__attribute__((warn_unused_result)) const char *talkform_field_word(talkform_field field);

#endif
