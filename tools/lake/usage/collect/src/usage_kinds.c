#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/collect/src/usage_collect_parts.h"

typedef enum {
    USAGE_FILE_CLAUDE = 0,
    USAGE_FILE_ROWS,
    USAGE_FILE_AGY,
    USAGE_FILE_OPENCODE,
    USAGE_FILE_KINDS
} usage_file_kind_place;

static usage_line_kind read_row(usage_reading *reading, core_str_t line) {
    reading->odd = !usage_answer_read(&reading->answer, line);
    return reading->odd ? USAGE_LINE_ODD : USAGE_LINE_ANSWER;
}

static const usage_list_kind usage_kind_words[USAGE_FILE_KINDS] = {
    [USAGE_FILE_CLAUDE] = {"claude", 1},
    [USAGE_FILE_ROWS] = {"rows", 0},
    [USAGE_FILE_AGY] = {"agy-stream", 1},
    [USAGE_FILE_OPENCODE] = {"opencode-stream", 1},
};

static const usage_file_kind usage_kind_readers[USAGE_FILE_KINDS] = {
    [USAGE_FILE_CLAUDE] = {{"\"usage\"", 7}, usage_claude_read, true},
    [USAGE_FILE_ROWS] = {{"", 0}, read_row, false},
    [USAGE_FILE_AGY] = {{"", 0}, usage_agy_read, false},
    [USAGE_FILE_OPENCODE] = {{"\"step_finish\"", 13}, usage_opencode_read, false},
};

const usage_list_kinds *usage_collect_kinds(void) {
    static const usage_list_kinds kinds = {usage_kind_words, USAGE_FILE_KINDS};
    return &kinds;
}

const usage_file_kind *usage_file_kind_of(uint32_t kind) {
    return &usage_kind_readers[kind];
}
