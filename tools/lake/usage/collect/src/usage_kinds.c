#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/usage/collect/src/usage_collect_parts.h"

typedef enum { USAGE_FILE_CLAUDE = 0, USAGE_FILE_KINDS } usage_file_kind_place;

static const usage_list_kind usage_kind_words[USAGE_FILE_KINDS] = {
    [USAGE_FILE_CLAUDE] = {"claude", 1},
};

static const usage_file_kind usage_kind_readers[USAGE_FILE_KINDS] = {
    [USAGE_FILE_CLAUDE] = {{"\"usage\"", 7}, usage_claude_read, true},
};

const usage_list_kinds *usage_collect_kinds(void) {
    static const usage_list_kinds kinds = {usage_kind_words, USAGE_FILE_KINDS};
    return &kinds;
}

const usage_file_kind *usage_file_kind_of(uint32_t kind) {
    return &usage_kind_readers[kind];
}
