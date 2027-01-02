#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_SHORTEST = 28, COSTS_FILL_REFUSED_LEN = 9 };

static const int64_t costs_fill_seen_max = INT64_C(9007199254740991);

static int32_t month_last(int32_t first) {
    int32_t next = first + COSTS_FILL_SHORTEST;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

static bool flag(costs_fill_call *call, const char *name) {
    args_field field = {.name = name, .wrong = "confirm and usual are true or false."};
    bool value = false;
    return args_bool(call->work.input->reader, &field, &value) == ARGS_GIVEN && value;
}

static void refuse_gap_line(costs_fill_call *call, uint32_t index, uint32_t line, const char *words) {
    costs_ask_refuse(&call->work, "");
    core_buf_put_str(call->work.text, costs_words_name(call->work.input->book, line));
    if (index < call->count && call->state->rows[index].how != MONEY_COSTS_PER_MONTH) {
        costs_words_text(call->work.text, " on ");
        costs_words_day(call->work.text, call->state->rows[index].day);
    }
    costs_words_text(call->work.text, ": ");
    costs_words_text(call->work.text, words);
    costs_words_text(call->work.text, " Nothing changed.");
}

void costs_fill_refuse_row(costs_fill_call *call, uint32_t index, uint32_t line, const char *words) {
    if (call->is_gap && line != 0u) {
        refuse_gap_line(call, index, line, words);
        return;
    }
    costs_ask_refuse(&call->work, "row ");
    costs_words_number(call->work.text, index + 1u);
    if (line != 0u) {
        costs_words_text(call->work.text, " (\"");
        core_buf_put_str(call->work.text, costs_words_name(call->work.input->book, line));
        costs_words_text(call->work.text, "\")");
    }
    costs_words_text(call->work.text, ": ");
    costs_words_text(call->work.text, words);
    costs_words_text(call->work.text, " Nothing changed.");
}

static size_t copy_saved_error(costs_fill_call *call) {
    size_t len = core_buf_len(call->work.text);
    if (len >= COSTS_FILL_ERR_BYTES) len = COSTS_FILL_ERR_BYTES - 1u;
    if (len > 0u) memcpy(call->state->err_saved, call->work.text->data, len);
    call->state->err_saved[len] = '\0';
    return len;
}

static void put_row_label(core_buf_t *text, uint32_t index, core_str_t line_name, bool raw_name) {
    costs_words_text(text, "row ");
    costs_words_number(text, index + 1u);
    if (line_name.len > 0u) {
        costs_words_text(text, " (\"");
        if (raw_name) args_put_shown(text, line_name, ARGS_ECHO_QUESTION);
        else core_buf_put_str(text, line_name);
        costs_words_text(text, "\")");
    }
    costs_words_text(text, ": ");
}

void costs_fill_prefix_error(costs_fill_call *call, uint32_t index, core_str_t line_name, bool raw_name) {
    static const char prefix[] = "Refused: ";
    static const char no_line[] = "there is no cost line ";
    size_t len = copy_saved_error(call);
    const char *rest = call->state->err_saved;
    bool refused = len >= COSTS_FILL_REFUSED_LEN && memcmp(rest, prefix, COSTS_FILL_REFUSED_LEN) == 0;
    core_buf_truncate(call->work.text, 0);
    if (refused) {
        costs_words_text(call->work.text, prefix);
        rest += COSTS_FILL_REFUSED_LEN;
    }
    put_row_label(call->work.text, index, line_name, raw_name);
    if (line_name.len > 0u && strncmp(rest, no_line, sizeof no_line - 1u) == 0) {
        costs_words_text(call->work.text, "there is no such cost line. Nothing changed.");
        return;
    }
    costs_words_text(call->work.text, rest);
}

bool costs_fill_read_month(costs_fill_call *call) {
    args_field month = {.name = "month", .missing = "month: required, as YYYY-MM.",
                        .wrong = "a month as YYYY-MM, between 2000-01 and 2099-12."};
    if (argday_month(call->work.input->reader, &month, &call->first) != ARGS_GIVEN) return false;
    if (call->first < MONEY_NIGHT_MIN || call->first > MONEY_NIGHT_MAX) {
        args_fail(call->work.input->reader, month.wrong);
        return false;
    }
    call->last = month_last(call->first);
    return true;
}

static bool read_vat(costs_fill_call *call) {
    int64_t vat = 0;
    if (args_value(call->work.input->reader, "vat") == NULL) return true;
    if (!costs_ask_hundredths(&call->work, "vat", MONEY_COSTS_VAT_MAX, &vat)) return false;
    call->vat = core_at_most_u16((uint64_t)vat, MONEY_COSTS_VAT_MAX);
    call->has_vat = true;
    return true;
}

bool costs_fill_read_common(costs_fill_call *call) {
    args_field seen = {.name = "seen", .wrong = "seen: a whole number.", .low = 0, .high = costs_fill_seen_max};
    call->work.confirmed = flag(call, "confirm");
    call->work.has_seen = args_i64(call->work.input->reader, &seen, &call->work.seen) == ARGS_GIVEN;
    if (!costs_fill_read_month(call) || !read_vat(call)) return false;
    if (args_value(call->work.input->reader, "reason") != NULL) {
        if (!costs_ask_words(&call->work, "reason", MONEY_COSTS_REASON_MAX, &call->reason)) return false;
    }
    return !args_failing(call->work.input->reader);
}

void costs_fill_finish(costs_fill_call *call) {
    int64_t current = 0;
    if (!costs_fill_settle_rows(call)) return;
    if (call->write_count == 0u) {
        costs_ask_unchanged(&call->work);
        return;
    }
    if (!costs_fill_seen_of(call, &current)) {
        costs_ask_refuse(&call->work, "this cannot be worked out now. Nothing changed.");
        return;
    }
    costs_fill_settle(call, current);
}

static void plan_fill(costs_fill_call *call) {
    static const char *const names[] = {"month", "rows", "vat", "reason", "confirm", "seen"};
    if (!costs_ask_known(&call->work, names, sizeof names / sizeof names[0])) return;
    if (!costs_fill_read_common(call) || !costs_fill_read_rows(call)) return;
    costs_fill_finish(call);
}

static void plan_gap(costs_fill_call *call) {
    static const char *const names[] = {"month", "gap", "usual", "answers", "vat", "reason", "confirm", "seen"};
    costs_fill_gap_answer answer = {0};
    if (!costs_ask_known(&call->work, names, sizeof names / sizeof names[0])) return;
    if (!costs_fill_read_common(call) || !costs_fill_read_gap(call, &answer)) return;
    if (!costs_fill_expand_gap(call, &answer)) return;
    costs_fill_finish(call);
}

void costs_fill_plan_tool(const costs_ask_in *input, costs_ask_plan *plan) {
    costs_fill_call call = {.work = {.input = input, .plan = plan, .text = input->reader->text}};
    *plan = (costs_ask_plan){.outcome = MONEY_OUTCOME_BAD_ARGUMENTS};
    call.state = core_arena_alloc(input->reader->arena, sizeof *call.state, _Alignof(costs_fill_state));
    if (call.state == NULL) {
        costs_ask_refuse(&call.work, "this cannot be worked out now. Nothing changed.");
        return;
    }
    call.state->enter = NULL;
    if (input->tool == MONEY_TOOL_FILL_COSTS) plan_fill(&call);
    else if (input->tool == MONEY_TOOL_ANSWER_COST_GAP) plan_gap(&call);
}
