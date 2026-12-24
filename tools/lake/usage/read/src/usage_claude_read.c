#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/read/src/usage_reading.h"

enum { USAGE_MS_PER_SECOND = 1000 };

typedef enum {
    CLAUDE_TYPE = 0,
    CLAUDE_TIME,
    CLAUDE_SESSION,
    CLAUDE_AGENT,
    CLAUDE_AGENT_TYPE,
    CLAUDE_ID,
    CLAUDE_MODEL,
    CLAUDE_USAGE,
    CLAUDE_FRESH,
    CLAUDE_CACHE_READ,
    CLAUDE_WRITES,
    CLAUDE_WRITE_5M,
    CLAUDE_WRITE_1H,
    CLAUDE_OUTPUT,
    CLAUDE_THINKING,
    CLAUDE_SPEED,
    CLAUDE_TIER,
    CLAUDE_QUOTA,
    CLAUDE_WINDOW,
    CLAUDE_RESET,
    CLAUDE_FIELDS
} claude_field;

static const char *const claude_paths[] = {
    [CLAUDE_TYPE] = "type",
    [CLAUDE_TIME] = "timestamp",
    [CLAUDE_SESSION] = "sessionId",
    [CLAUDE_AGENT] = "agentId",
    [CLAUDE_AGENT_TYPE] = "attributionAgent",
    [CLAUDE_ID] = "message.id",
    [CLAUDE_MODEL] = "message.model",
    [CLAUDE_USAGE] = "message.usage",
    [CLAUDE_FRESH] = "message.usage.input_tokens",
    [CLAUDE_CACHE_READ] = "message.usage.cache_read_input_tokens",
    [CLAUDE_WRITES] = "message.usage.cache_creation_input_tokens",
    [CLAUDE_WRITE_5M] = "message.usage.cache_creation.ephemeral_5m_input_tokens",
    [CLAUDE_WRITE_1H] = "message.usage.cache_creation.ephemeral_1h_input_tokens",
    [CLAUDE_OUTPUT] = "message.usage.output_tokens",
    [CLAUDE_THINKING] = "message.usage.output_tokens_details.thinking_tokens",
    [CLAUDE_SPEED] = "message.usage.speed",
    [CLAUDE_TIER] = "message.usage.service_tier",
    [CLAUDE_QUOTA] = "quotaLimits",
    [CLAUDE_WINDOW] = "quotaLimits.rateLimitType",
    [CLAUDE_RESET] = "quotaLimits.resetsAt",
};

_Static_assert((int)CLAUDE_FIELDS == (int)USAGE_READING_FIELDS, "the reading holds one field for each path");
_Static_assert(sizeof claude_paths / sizeof claude_paths[0] == CLAUDE_FIELDS, "each field has a path");

static bool take_time(const usage_field *field, int64_t *time_ms) {
    return field->kind == USAGE_FIELD_TEXT && usage_time_read(core_str_from_cstr(field->text), time_ms);
}

static void take_writes(usage_reading *reading) {
    usage_reading_tokens(reading, CLAUDE_WRITE_5M, USAGE_WRITE_5M);
    usage_reading_tokens(reading, CLAUDE_WRITE_1H, USAGE_WRITE_1H);
    if (usage_reading_known(reading, USAGE_WRITE_5M) && usage_reading_known(reading, USAGE_WRITE_1H)) return;
    reading->odd = true;
    if (usage_reading_known(reading, USAGE_WRITE_5M) || usage_reading_known(reading, USAGE_WRITE_1H)) return;
    usage_reading_tokens(reading, CLAUDE_WRITES, USAGE_WRITE_5M);
}

static void take_output(usage_reading *reading) {
    usage_reading_tokens(reading, CLAUDE_OUTPUT, USAGE_OUT_TEXT);
    usage_reading_tokens(reading, CLAUDE_THINKING, USAGE_OUT_THINK);
    usage_reading_split_thinking(reading);
}

static bool add_word(const usage_field *field, core_buf_t *model) {
    if (usage_field_absent(field) || usage_field_is(field, "standard")) return true;
    if (field->kind != USAGE_FIELD_TEXT) return false;
    core_buf_put_char(model, '+');
    core_buf_put_str(model, core_str_from_cstr(field->text));
    return true;
}

static bool take_model(usage_reading *reading) {
    const usage_field *field = &reading->fields[CLAUDE_MODEL];
    core_buf_t model;
    if (!core_buf_init(&model, reading->answer.model, sizeof reading->answer.model)) return false;
    if (!usage_field_filled(field)) return false;
    core_buf_put_str(&model, core_str_from_cstr(field->text));
    if (!add_word(&reading->fields[CLAUDE_SPEED], &model) || !add_word(&reading->fields[CLAUDE_TIER], &model))
        return false;
    return !core_buf_overflow(&model);
}

static bool take_names(usage_reading *reading) {
    usage_answer *answer = &reading->answer;
    if (!usage_field_filled(&reading->fields[CLAUDE_ID])) return false;
    return usage_field_text(&reading->fields[CLAUDE_ID], answer->answer_id) &&
           usage_field_text(&reading->fields[CLAUDE_SESSION], answer->session) &&
           usage_field_text(&reading->fields[CLAUDE_AGENT], answer->agent) &&
           usage_field_text(&reading->fields[CLAUDE_AGENT_TYPE], answer->agent_type) &&
           take_time(&reading->fields[CLAUDE_TIME], &answer->time_ms) && take_model(reading);
}

static usage_line_kind read_answer(usage_reading *reading) {
    if (usage_field_absent(&reading->fields[CLAUDE_USAGE])) return USAGE_LINE_NOTHING;
    if (reading->fields[CLAUDE_USAGE].kind != USAGE_FIELD_OBJECT || !take_names(reading)) return usage_reading_odd(reading);
    reading->answer.harness = USAGE_CLAUDE;
    reading->answer.time_from = USAGE_TIME_OF_RECORD;
    usage_reading_tokens(reading, CLAUDE_FRESH, USAGE_FRESH);
    usage_reading_tokens(reading, CLAUDE_CACHE_READ, USAGE_CACHE_READ);
    take_writes(reading);
    take_output(reading);
    return USAGE_LINE_ANSWER;
}

static void take_reset(usage_reading *reading) {
    uint64_t seconds = 0;
    if (!usage_field_number(reading, CLAUDE_RESET, &seconds)) return;
    if (seconds > INT64_MAX / USAGE_MS_PER_SECOND) {
        reading->odd = true;
        return;
    }
    reading->limit.reset_known = true;
    reading->limit.reset_ms = (int64_t)seconds * USAGE_MS_PER_SECOND;
}

static usage_line_kind read_refusal(usage_reading *reading) {
    static const char source[] = "transcript";
    usage_limit *limit = &reading->limit;
    if (usage_field_absent(&reading->fields[CLAUDE_QUOTA])) return USAGE_LINE_NOTHING;
    if (!usage_field_text(&reading->fields[CLAUDE_WINDOW], limit->window) || limit->window[0] == '\0')
        return usage_reading_odd(reading);
    if (!usage_field_text(&reading->fields[CLAUDE_SESSION], limit->session)) return usage_reading_odd(reading);
    if (!take_time(&reading->fields[CLAUDE_TIME], &limit->time_ms)) return usage_reading_odd(reading);
    memcpy(limit->source, source, sizeof source);
    limit->refused = true;
    take_reset(reading);
    return USAGE_LINE_LIMIT;
}

usage_line_kind usage_claude_read(usage_reading *reading, core_str_t line) {
    usage_field_table table = {claude_paths, reading->fields, CLAUDE_FIELDS};
    usage_reading_clear(reading);
    if (!usage_fields_read(&reading->work, line, &table)) return USAGE_LINE_MALFORMED;
    if (!usage_field_is(&reading->fields[CLAUDE_TYPE], "assistant")) return USAGE_LINE_NOTHING;
    if (usage_field_is(&reading->fields[CLAUDE_MODEL], "<synthetic>")) return read_refusal(reading);
    return read_answer(reading);
}
