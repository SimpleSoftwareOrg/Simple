#ifndef LIB_FMT_ALARMLINE_ALARMLINE_H
#define LIB_FMT_ALARMLINE_ALARMLINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    ALARMLINE_NAME_MOST = 32,
    ALARMLINE_SUBJECT_MOST = 64,
    ALARMLINE_TITLE_MOST = 96,
    ALARMLINE_WORDS_MOST = 480,
    ALARMLINE_ALARMS_MOST = 256,
    ALARMLINE_CAUSE_BYTES = 16,
    ALARMLINE_LONGEST = 747,
    ALARMLINE_HEAD_LONGEST = 65,
    ALARMLINE_LOOK_LONGEST = ALARMLINE_HEAD_LONGEST + ALARMLINE_ALARMS_MOST * ALARMLINE_LONGEST
};

typedef struct alarmline {
    core_str_t kind;
    core_str_t subject;
    core_str_t title;
    core_str_t words;
    uint64_t since_ms;
    uint64_t until_ms;
    uint64_t run;
} alarmline;

typedef struct alarmline_look {
    core_str_t watcher;
    core_str_t alarms;
    uint64_t at_ms;
    uint32_t count;
} alarmline_look;

__attribute__((warn_unused_result)) bool alarmline_read(core_str_t text, alarmline *alarm);
__attribute__((warn_unused_result)) bool alarmline_read_look(core_str_t text, alarmline_look *look);
__attribute__((warn_unused_result)) bool alarmline_next(core_str_t *rest, alarmline *alarm);
__attribute__((warn_unused_result)) bool alarmline_write(core_buf_t *into, const alarmline *alarm);
__attribute__((warn_unused_result)) bool alarmline_write_head(core_buf_t *into, const alarmline_look *look);
__attribute__((warn_unused_result)) bool alarmline_cause(core_str_t kind, core_str_t subject, uint8_t cause[ALARMLINE_CAUSE_BYTES]);

#endif
