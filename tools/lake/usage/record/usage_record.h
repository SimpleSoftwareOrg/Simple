#ifndef TOOLS_LAKE_USAGE_RECORD_USAGE_RECORD_H
#define TOOLS_LAKE_USAGE_RECORD_USAGE_RECORD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

typedef enum {
    USAGE_FRESH = 0,
    USAGE_CACHE_READ,
    USAGE_WRITE_5M,
    USAGE_WRITE_1H,
    USAGE_OUT_TEXT,
    USAGE_OUT_THINK,
    USAGE_KINDS
} usage_kind;

typedef enum { USAGE_CLAUDE = 1, USAGE_AGY, USAGE_OPENCODE } usage_harness;

typedef enum { USAGE_TIME_OF_RECORD = 1, USAGE_TIME_OF_FILE } usage_time_from;

enum {
    USAGE_TEXT_BYTES = 64,
    USAGE_ACCOUNT_BYTES = 32,
    USAGE_WHOLE_PPM = 1000000,
    USAGE_ANSWER_LINE_BYTES = 519,
    USAGE_LIMIT_LINE_BYTES = 280
};

typedef struct usage_answer {
    char answer_id[USAGE_TEXT_BYTES + 1];
    char session[USAGE_TEXT_BYTES + 1];
    char agent[USAGE_TEXT_BYTES + 1];
    char agent_type[USAGE_TEXT_BYTES + 1];
    char model[USAGE_TEXT_BYTES + 1];
    char account[USAGE_ACCOUNT_BYTES + 1];
    uint8_t harness;
    uint8_t time_from;
    uint8_t known;
    int64_t time_ms;
    uint64_t tokens[USAGE_KINDS];
} usage_answer;

typedef struct usage_limit {
    char account[USAGE_ACCOUNT_BYTES + 1];
    char session[USAGE_TEXT_BYTES + 1];
    char window[USAGE_TEXT_BYTES + 1];
    char source[USAGE_TEXT_BYTES + 1];
    bool used_known;
    bool reset_known;
    bool refused;
    uint32_t used_ppm;
    int64_t time_ms;
    int64_t reset_ms;
} usage_limit;

bool usage_answer_write(const usage_answer *answer, core_buf_t *line);
bool usage_answer_read(usage_answer *answer, core_str_t line);
bool usage_limit_write(const usage_limit *limit, core_buf_t *line);
bool usage_limit_read(usage_limit *limit, core_str_t line);

#endif
