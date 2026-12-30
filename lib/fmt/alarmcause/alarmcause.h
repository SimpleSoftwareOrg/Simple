#ifndef LIB_FMT_ALARMCAUSE_ALARMCAUSE_H
#define LIB_FMT_ALARMCAUSE_ALARMCAUSE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/alarmline/alarmline.h"
#include "lib/fmt/nameno/nameno.h"

enum {
    ALARMCAUSE_KEY_HEX = NAMENO_HEX_DIGITS,
    ALARMCAUSE_PROOF_MOST = 1024
};

typedef enum alarmcause_action {
    ALARMCAUSE_NOTICE_ONLY = 0,
    ALARMCAUSE_WORK = 1
} alarmcause_action;

typedef enum alarmcause_reason {
    ALARMCAUSE_OK = 0,
    ALARMCAUSE_BAD_INPUT = 1,
    ALARMCAUSE_BAD_LINE = 2,
    ALARMCAUSE_NO_VALUE = 3,
    ALARMCAUSE_BAD_LIMIT = 4,
    ALARMCAUSE_BAD_VERSION = 5,
    ALARMCAUSE_NO_QUESTION = 6,
    ALARMCAUSE_BAD_ORDER = 7,
    ALARMCAUSE_TOO_LONG = 8
} alarmcause_reason;

typedef struct alarmcause_report {
    uint64_t key;
    uint64_t version;
    uint64_t since_ms;
    alarmcause_action action;
    core_str_t kind;
    core_str_t subject;
    core_str_t title;
    core_str_t value;
    core_str_t limit;
    core_str_t question;
    core_str_t note;
} alarmcause_report;

__attribute__((warn_unused_result)) bool alarmcause_key(core_str_t kind, core_str_t subject, uint64_t *key);
__attribute__((warn_unused_result)) alarmcause_action alarmcause_action_of(core_str_t kind);
__attribute__((warn_unused_result)) bool alarmcause_read(core_str_t line, alarmcause_report *report, alarmcause_reason *reason);
__attribute__((warn_unused_result)) bool alarmcause_from_alarm(const alarmline *alarm, alarmcause_report *report, alarmcause_reason *reason);
__attribute__((warn_unused_result)) bool alarmcause_is_call_like(core_str_t text);
__attribute__((warn_unused_result)) bool alarmcause_quote_text(core_str_t text, core_buf_t *into);
__attribute__((warn_unused_result)) bool alarmcause_write_proof(const alarmcause_report *report, core_buf_t *into, alarmcause_reason *reason);
__attribute__((warn_unused_result)) core_str_t alarmcause_reason_text(alarmcause_reason reason);

#endif
