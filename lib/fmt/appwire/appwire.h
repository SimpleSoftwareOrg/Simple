#ifndef LIB_FMT_APPWIRE_APPWIRE_H
#define LIB_FMT_APPWIRE_APPWIRE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    APPWIRE_USERS = 4,
    APPWIRE_EXCHANGES = 1024,
    APPWIRE_WAIT_MOST_MS = 86400000,
    APPWIRE_WORD_BYTES = 80,
    APPWIRE_TEXT_BYTES = 1024,
    APPWIRE_SAY_BYTES = 16384,
    APPWIRE_OUT_BYTES = 65536,
    APPWIRE_ORDER_BYTES = 6 + APPWIRE_SAY_BYTES + 1,
    APPWIRE_ANSWER_BYTES = 6 + APPWIRE_OUT_BYTES + 1
};

static const uint64_t APPWIRE_NUMBER_MOST = 9007199254740991u;
static const uint64_t APPWIRE_SECONDS_MOST = 253402300799u;

typedef enum appwire_side { APPWIRE_TO_APP = 0, APPWIRE_FROM_APP } appwire_side;

typedef enum appwire_kind {
    APPWIRE_NO_KIND = 0,
    APPWIRE_OPEN,
    APPWIRE_LOAD,
    APPWIRE_START,
    APPWIRE_USER,
    APPWIRE_LEAVE,
    APPWIRE_SAY,
    APPWIRE_WAIT,
    APPWIRE_OUTSIDE,
    APPWIRE_AGAIN,
    APPWIRE_CRASH,
    APPWIRE_WALL,
    APPWIRE_JUDGE,
    APPWIRE_END,
    APPWIRE_OUT,
    APPWIRE_SEEN,
    APPWIRE_FOUND,
    APPWIRE_JUDGED,
    APPWIRE_STOPPED,
    APPWIRE_DONE,
    APPWIRE_KINDS
} appwire_kind;

typedef enum appwire_reason {
    APPWIRE_FINE = 0,
    APPWIRE_NO_LINE_FEED,
    APPWIRE_BAD_BYTE,
    APPWIRE_UNKNOWN_WORD,
    APPWIRE_MISSING,
    APPWIRE_TOO_MANY,
    APPWIRE_BAD_NUMBER,
    APPWIRE_OUT_OF_RANGE,
    APPWIRE_BAD_WORD,
    APPWIRE_TOO_LONG,
    APPWIRE_REASONS
} appwire_reason;

typedef struct appwire_line {
    core_str_t word;
    core_str_t place;
    core_str_t text;
    uint64_t number;
    uint32_t user;
    uint32_t count;
    appwire_kind kind;
    bool unchecked;
} appwire_line;

__attribute__((warn_unused_result)) appwire_reason appwire_read(core_str_t text, appwire_side side, appwire_line *line);
__attribute__((warn_unused_result)) bool appwire_write(core_buf_t *into, const appwire_line *line);
__attribute__((warn_unused_result)) const char *appwire_reason_text(appwire_reason reason);

#endif
