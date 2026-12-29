#include <stddef.h>
#include <stdint.h>

#include "apps/factory/out/out_allowed.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

enum { AGY_ROWS = 11, CLAUDE_ROWS = 1, OPENCODE_ROWS = 1 };

typedef struct out_count {
    uint32_t agy;
    uint32_t claude;
    uint32_t opencode;
    uint32_t other;
    core_str_t claude_row;
    core_str_t opencode_row;
} out_count;

static void count_row(out_count *count, core_str_t line) {
    core_str_t program;
    core_str_t row = {"", 0};
    if (!core_str_split_once(line, core_str_from_cstr(" "), &program, &row)) {
        count->other++;
    } else if (core_str_eq(program, core_str_from_cstr("agy"))) {
        count->agy++;
    } else if (core_str_eq(program, core_str_from_cstr("claude"))) {
        count->claude++;
        count->claude_row = row;
    } else if (core_str_eq(program, core_str_from_cstr("opencode"))) {
        count->opencode++;
        count->opencode_row = row;
    } else {
        count->other++;
    }
}

static out_count count_rows(void) {
    out_count count = {.claude_row = {"", 0}, .opencode_row = {"", 0}};
    core_str_t rest = {(const char *)factory_out_allowed, factory_out_allowed_len};
    core_str_t line;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) count_row(&count, line);
    count.other += rest.len == 0 ? 0u : 1u;
    return count;
}

static void t_every_row_names_its_program(ctest_t *test) {
    const out_count count = count_rows();
    CHECK_EQ_U64(test, count.other, 0);
    CHECK_EQ_U64(test, count.agy, AGY_ROWS);
}

static void t_claude_code_may_ask_the_model_and_nothing_else(ctest_t *test) {
    const out_count count = count_rows();
    CHECK_EQ_U64(test, count.claude, CLAUDE_ROWS);
    CHECK(test, core_str_eq(count.claude_row, core_str_from_cstr("POST api.anthropic.com /v1/messages")));
}

static void t_opencode_may_ask_the_model_and_nothing_else(ctest_t *test) {
    const out_count count = count_rows();
    CHECK_EQ_U64(test, count.opencode, OPENCODE_ROWS);
    CHECK(test, core_str_eq(count.opencode_row, core_str_from_cstr("POST opencode.ai /inference/go/openai/v1/chat/completions")));
}

CTEST_SUITE("factory_out_rows", {"every_row_names_its_program", t_every_row_names_its_program},
            {"claude_code_may_ask_the_model_and_nothing_else", t_claude_code_may_ask_the_model_and_nothing_else},
            {"opencode_may_ask_the_model_and_nothing_else", t_opencode_may_ask_the_model_and_nothing_else})
