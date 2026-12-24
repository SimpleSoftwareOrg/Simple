#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/read/src/usage_reading.h"

typedef enum {
    OPENCODE_TYPE = 0,
    OPENCODE_TIME,
    OPENCODE_SESSION,
    OPENCODE_ID,
    OPENCODE_TOKENS,
    OPENCODE_FRESH,
    OPENCODE_CACHE_READ,
    OPENCODE_CACHE_WRITE,
    OPENCODE_OUTPUT,
    OPENCODE_THINKING,
    OPENCODE_FIELDS
} opencode_field;

static const char *const opencode_paths[] = {
    [OPENCODE_TYPE] = "type",
    [OPENCODE_TIME] = "timestamp",
    [OPENCODE_SESSION] = "sessionID",
    [OPENCODE_ID] = "part.messageID",
    [OPENCODE_TOKENS] = "part.tokens",
    [OPENCODE_FRESH] = "part.tokens.input",
    [OPENCODE_CACHE_READ] = "part.tokens.cache.read",
    [OPENCODE_CACHE_WRITE] = "part.tokens.cache.write",
    [OPENCODE_OUTPUT] = "part.tokens.output",
    [OPENCODE_THINKING] = "part.tokens.reasoning",
};

_Static_assert((int)OPENCODE_FIELDS <= (int)USAGE_READING_FIELDS, "the reading holds one field for each path");
_Static_assert(sizeof opencode_paths / sizeof opencode_paths[0] == OPENCODE_FIELDS, "each field has a path");

static bool take_names(usage_reading *reading) {
    usage_answer *answer = &reading->answer;
    uint64_t time_ms = 0;
    if (!usage_field_filled(&reading->fields[OPENCODE_ID])) return false;
    if (!usage_field_number(reading, OPENCODE_TIME, &time_ms) || time_ms > INT64_MAX) return false;
    answer->time_ms = (int64_t)time_ms;
    return usage_field_text(&reading->fields[OPENCODE_ID], answer->answer_id) &&
           usage_field_text(&reading->fields[OPENCODE_SESSION], answer->session);
}

static void take_writes(usage_reading *reading) {
    usage_reading_tokens(reading, OPENCODE_CACHE_WRITE, USAGE_WRITE_5M);
    if (reading->answer.tokens[USAGE_WRITE_5M] == 0) {
        usage_reading_tokens(reading, OPENCODE_CACHE_WRITE, USAGE_WRITE_1H);
    }
}

static void take_usage(usage_reading *reading) {
    memcpy(reading->answer.model, reading->file.model, sizeof reading->answer.model);
    reading->answer.harness = USAGE_OPENCODE;
    reading->answer.time_from = USAGE_TIME_OF_RECORD;
    usage_reading_tokens(reading, OPENCODE_FRESH, USAGE_FRESH);
    usage_reading_tokens(reading, OPENCODE_CACHE_READ, USAGE_CACHE_READ);
    take_writes(reading);
    usage_reading_tokens(reading, OPENCODE_OUTPUT, USAGE_OUT_TEXT);
    usage_reading_tokens(reading, OPENCODE_THINKING, USAGE_OUT_THINK);
    if (!usage_reading_known(reading, USAGE_OUT_TEXT)) reading->odd = true;
}

usage_line_kind usage_opencode_read(usage_reading *reading, core_str_t line) {
    const usage_field_table table = {opencode_paths, reading->fields, OPENCODE_FIELDS};
    usage_reading_clear(reading);
    if (!usage_fields_read(&reading->work, line, &table)) return USAGE_LINE_MALFORMED;
    if (!usage_field_is(&reading->fields[OPENCODE_TYPE], "step_finish")) return USAGE_LINE_NOTHING;
    if (usage_field_absent(&reading->fields[OPENCODE_TOKENS])) return USAGE_LINE_NOTHING;
    if (reading->fields[OPENCODE_TOKENS].kind != USAGE_FIELD_OBJECT || !take_names(reading)) {
        return usage_reading_odd(reading);
    }
    take_usage(reading);
    return USAGE_LINE_ANSWER;
}
