#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/record/src/usage_fields.h"
#include "tools/lake/usage/record/usage_record.h"

static const char *const usage_harness_words[] = {"", "claude", "agy", "opencode"};
static const char *const usage_time_words[] = {"", "record", "file"};

enum {
    USAGE_HARNESS_WORDS = sizeof usage_harness_words / sizeof usage_harness_words[0],
    USAGE_TIME_WORDS = sizeof usage_time_words / sizeof usage_time_words[0]
};

static bool texts_fit(const usage_answer *answer) {
    return answer->answer_id[0] != '\0' && usage_text_fits(answer->answer_id, USAGE_TEXT_BYTES) &&
           usage_text_fits(answer->account, USAGE_ACCOUNT_BYTES) && usage_text_fits(answer->session, USAGE_TEXT_BYTES) &&
           usage_text_fits(answer->agent, USAGE_TEXT_BYTES) && usage_text_fits(answer->agent_type, USAGE_TEXT_BYTES) &&
           usage_text_fits(answer->model, USAGE_TEXT_BYTES);
}

static bool codes_fit(const usage_answer *answer) {
    if (answer->harness == 0 || answer->harness >= USAGE_HARNESS_WORDS) return false;
    if (answer->time_from == 0 || answer->time_from >= USAGE_TIME_WORDS) return false;
    return answer->time_ms >= 0 && answer->known < (1u << USAGE_KINDS);
}

bool usage_answer_write(const usage_answer *answer, core_buf_t *line) {
    size_t start = core_buf_len(line);
    uint32_t kind;
    if (answer == NULL || line == NULL || !texts_fit(answer) || !codes_fit(answer)) return false;
    core_buf_put_str(line, core_str_from_cstr(answer->answer_id));
    usage_put_text(line, usage_harness_words[answer->harness]);
    usage_put_number(line, true, (uint64_t)answer->time_ms);
    usage_put_text(line, usage_time_words[answer->time_from]);
    usage_put_text(line, answer->account);
    usage_put_text(line, answer->session);
    usage_put_text(line, answer->agent);
    usage_put_text(line, answer->agent_type);
    usage_put_text(line, answer->model);
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        usage_put_number(line, ((answer->known >> kind) & 1u) != 0, answer->tokens[kind]);
    }
    return usage_put_end(line, start);
}

static void take_tokens(usage_fields *fields, usage_answer *answer) {
    uint32_t kind;
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        bool known = usage_take_number(fields, UINT64_MAX, &answer->tokens[kind]);
        if (known) answer->known = (uint8_t)(answer->known | (1u << kind));
    }
}

static bool take_answer(usage_fields *fields, usage_answer *answer) {
    bool timed;
    usage_take_text(fields, answer->answer_id, USAGE_TEXT_BYTES);
    answer->harness = usage_take_word(fields, usage_harness_words, USAGE_HARNESS_WORDS);
    timed = usage_take_time(fields, &answer->time_ms);
    answer->time_from = usage_take_word(fields, usage_time_words, USAGE_TIME_WORDS);
    usage_take_text(fields, answer->account, USAGE_ACCOUNT_BYTES);
    usage_take_text(fields, answer->session, USAGE_TEXT_BYTES);
    usage_take_text(fields, answer->agent, USAGE_TEXT_BYTES);
    usage_take_text(fields, answer->agent_type, USAGE_TEXT_BYTES);
    usage_take_text(fields, answer->model, USAGE_TEXT_BYTES);
    take_tokens(fields, answer);
    return timed && answer->answer_id[0] != '\0' && usage_fields_done(fields);
}

bool usage_answer_read(usage_answer *answer, core_str_t line) {
    usage_fields fields;
    if (answer == NULL) return false;
    memset(answer, 0, sizeof *answer);
    usage_fields_start(&fields, line);
    if (take_answer(&fields, answer)) return true;
    memset(answer, 0, sizeof *answer);
    return false;
}
