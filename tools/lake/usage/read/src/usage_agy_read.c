#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/read/src/usage_reading.h"

typedef enum {
    AGY_EVENT = 0,
    AGY_MODEL,
    AGY_STATE,
    AGY_CONVERSATION,
    AGY_STEP,
    AGY_USAGE,
    AGY_FRESH,
    AGY_CACHE_READ,
    AGY_OUTPUT,
    AGY_THINKING,
    AGY_FIELDS
} agy_field;

static const char *const agy_paths[] = {
    [AGY_EVENT] = "event",
    [AGY_MODEL] = "init.model",
    [AGY_STATE] = "step_update.state",
    [AGY_CONVERSATION] = "step_update.conversation_id",
    [AGY_STEP] = "step_update.step_index",
    [AGY_USAGE] = "step_update.usage",
    [AGY_FRESH] = "step_update.usage.input_tokens",
    [AGY_CACHE_READ] = "step_update.usage.cache_read_tokens",
    [AGY_OUTPUT] = "step_update.usage.output_tokens",
    [AGY_THINKING] = "step_update.usage.thinking_tokens",
};

_Static_assert((int)AGY_FIELDS <= (int)USAGE_READING_FIELDS, "the reading holds one field for each path");
_Static_assert(sizeof agy_paths / sizeof agy_paths[0] == AGY_FIELDS, "each field has a path");

static usage_line_kind read_init(usage_reading *reading) {
    const usage_field *model = &reading->fields[AGY_MODEL];
    memset(reading->file.model, 0, sizeof reading->file.model);
    if (usage_field_text(model, reading->file.model)) return USAGE_LINE_NOTHING;
    return usage_reading_odd(reading);
}

static bool take_names(usage_reading *reading) {
    usage_answer *answer = &reading->answer;
    const usage_field *conversation = &reading->fields[AGY_CONVERSATION];
    core_buf_t answer_id;
    uint64_t step = 0;
    if (!usage_field_filled(conversation) || !usage_field_number(reading, AGY_STEP, &step)) return false;
    if (!core_buf_init(&answer_id, answer->answer_id, sizeof answer->answer_id)) return false;
    core_buf_put_str(&answer_id, core_str_from_cstr(conversation->text));
    core_buf_put_char(&answer_id, '/');
    core_buf_put_u64(&answer_id, step);
    return !core_buf_overflow(&answer_id) && usage_field_text(conversation, answer->session);
}

static void take_usage(usage_reading *reading) {
    memcpy(reading->answer.model, reading->file.model, sizeof reading->answer.model);
    reading->answer.harness = USAGE_AGY;
    reading->answer.time_from = USAGE_TIME_OF_FILE;
    reading->answer.time_ms = reading->file.time_ms;
    usage_reading_tokens(reading, AGY_FRESH, USAGE_FRESH);
    usage_reading_tokens(reading, AGY_CACHE_READ, USAGE_CACHE_READ);
    usage_reading_tokens(reading, AGY_OUTPUT, USAGE_OUT_TEXT);
    usage_reading_tokens(reading, AGY_THINKING, USAGE_OUT_THINK);
    usage_reading_split_thinking(reading);
}

usage_line_kind usage_agy_read(usage_reading *reading, core_str_t line) {
    const usage_field_table table = {agy_paths, reading->fields, AGY_FIELDS};
    usage_reading_clear(reading);
    if (!usage_fields_read(&reading->work, line, &table)) return USAGE_LINE_MALFORMED;
    if (usage_field_is(&reading->fields[AGY_EVENT], "init")) return read_init(reading);
    if (!usage_field_is(&reading->fields[AGY_EVENT], "step_update")) return USAGE_LINE_NOTHING;
    if (!usage_field_is(&reading->fields[AGY_STATE], "DONE")) return USAGE_LINE_NOTHING;
    if (usage_field_absent(&reading->fields[AGY_USAGE])) return USAGE_LINE_NOTHING;
    if (reading->fields[AGY_USAGE].kind != USAGE_FIELD_OBJECT || !take_names(reading)) return usage_reading_odd(reading);
    take_usage(reading);
    return USAGE_LINE_ANSWER;
}
