#include <stdio.h>
#include <string.h>

#include "tools/design/step/src/designstep_internal.h"

void designstep_check_from(designstep_state *state) {
    const designform_line *from = designform_next(&state->result, DESIGNFORM_FROM, NULL);
    if (from == NULL) return;
    if (memcmp(from->hash, state->agreed_hash, DESIGNFORM_HASH_BYTES) == 0) return;
    designstep_add_find(state, (designstep_where){"result.design", from->number}, "wrong_from",
                        core_str_from_cstr("from hash does not match agreed.design"));
}

static const designform_line *find_rule_row(const designform *form, core_str_t name, uint32_t *out_index) {
    uint32_t index = 0u;
    designform_word word = form->kind == DESIGNFORM_RESULT ? DESIGNFORM_RULE_RESULT : DESIGNFORM_RULE;
    const designform_line *row = designform_next(form, word, NULL);
    while (row != NULL) {
        if (core_str_eq(row->name, name)) {
            if (out_index != NULL) *out_index = index;
            return row;
        }
        index++;
        row = designform_next(form, word, row);
    }
    return NULL;
}

_Static_assert(DESIGNFORM_RULES <= CHECKREPORT_RULE_MAX, "every agreed rule has a row in the report");
_Static_assert(DESIGNFORM_EXAMPLES <= CHECKREPORT_EXAMPLE_MAX, "every agreed example has a row in the report");

static void add_rule_to_report(checkreport *report, const designform_line *row) {
    uint32_t number = 0u;
    if (report->rule_count >= CHECKREPORT_RULE_MAX) return;
    if (!designstep_parse_number(row->name, 'R', &number)) return;
    report->rule[report->rule_count++] = (checkreport_rule){
        .text = row->text,
        .number = number,
        .line = row->number,
        .checked = row->answer == DESIGNFORM_YES,
    };
}

static void record_missing_rule(designstep_state *state, const designform_line *rule) {
    core_buf_t buf;
    (void)core_buf_init(&buf, state->note_buf, sizeof state->note_buf);
    core_buf_put_str(&buf, rule->name);
    core_buf_put_str(&buf, core_str_from_cstr(": "));
    size_t used = core_buf_len(&buf);
    size_t kept = designstep_sanitize(state->note_buf + used, sizeof state->note_buf - used, rule->text);
    designstep_add_find(state, (designstep_where){"agreed.design", rule->number}, "missing_rule",
                        (core_str_t){state->note_buf, used + kept});
}

static void record_unknown_rule(designstep_state *state, const designform_line *row) {
    core_buf_t buf;
    (void)core_buf_init(&buf, state->note_buf, sizeof state->note_buf);
    core_buf_put_str(&buf, row->name);
    core_buf_put_str(&buf, core_str_from_cstr(" is not in agreed.design"));
    designstep_add_find(state, (designstep_where){"result.design", row->number}, "unknown_rule", core_buf_str(&buf));
}

static void check_extra_rules(designstep_state *state) {
    uint32_t row_index = 0u;
    const designform_line *row = designform_next(&state->result, DESIGNFORM_RULE_RESULT, NULL);
    while (row != NULL) {
        if (!state->result_seen[row_index]) record_unknown_rule(state, row);
        row_index++;
        row = designform_next(&state->result, DESIGNFORM_RULE_RESULT, row);
    }
}

static void check_one_agreed(designstep_state *state, const designform_line *rule, uint32_t *covered_rules) {
    uint32_t row_index = 0u;
    const designform_line *row = find_rule_row(&state->result, rule->name, &row_index);
    if (row != NULL) {
        state->result_seen[row_index] = true;
        add_rule_to_report(&state->report, row);
        (*covered_rules)++;
    } else {
        record_missing_rule(state, rule);
    }
}

void designstep_check_rules(designstep_state *state) {
    uint32_t agreed_count = 0u;
    uint32_t covered_rules = 0u;
    const designform_line *rule = designform_next(&state->agreed, DESIGNFORM_RULE, NULL);
    while (rule != NULL) {
        check_one_agreed(state, rule, &covered_rules);
        agreed_count++;
        rule = designform_next(&state->agreed, DESIGNFORM_RULE, rule);
    }
    check_extra_rules(state);
    state->report.expected = agreed_count + 1u;
    state->report.covered = covered_rules + 1u;
}

static void copy_all_result_rules(designstep_state *state) {
    const designform_line *row = designform_next(&state->result, DESIGNFORM_RULE_RESULT, NULL);
    while (row != NULL) {
        add_rule_to_report(&state->report, row);
        row = designform_next(&state->result, DESIGNFORM_RULE_RESULT, row);
    }
}

static uint32_t count_agreed_examples(const designform *agreed) {
    uint32_t count = 0u;
    const designform_line *item = designform_next(agreed, DESIGNFORM_EXAMPLE, NULL);
    while (item != NULL) {
        count++;
        item = designform_next(agreed, DESIGNFORM_EXAMPLE, item);
    }
    return count;
}

static bool find_agreed_example(const designform *agreed, uint32_t number, uint32_t *out_index) {
    uint32_t index = 0u;
    const designform_line *item = designform_next(agreed, DESIGNFORM_EXAMPLE, NULL);
    while (item != NULL) {
        uint32_t parsed = 0u;
        if (designstep_parse_number(item->name, 'X', &parsed) && parsed == number) {
            *out_index = index;
            return true;
        }
        index++;
        item = designform_next(agreed, DESIGNFORM_EXAMPLE, item);
    }
    return false;
}

static bool parse_example_line(core_str_t line, uint32_t *number, checkreport_result *result) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(line, core_str_from_cstr(" "), &head, &tail)) return false;
    if (!designstep_parse_number(head, 'X', number)) return false;
    if (core_str_eq(tail, core_str_from_cstr("passed"))) {
        *result = CHECKREPORT_EXAMPLE_PASSED;
        return true;
    }
    if (core_str_eq(tail, core_str_from_cstr("failed"))) {
        *result = CHECKREPORT_EXAMPLE_FAILED;
        return true;
    }
    if (core_str_eq(tail, core_str_from_cstr("not run"))) {
        *result = CHECKREPORT_EXAMPLE_NOT_RUN;
        return true;
    }
    return false;
}

static void record_example_note(designstep_state *state, uint32_t line_no, const char *rule, core_str_t note) {
    designstep_add_find(state, (designstep_where){"examples.txt", line_no}, rule, note);
}

static void record_numbered_note(designstep_state *state, designstep_where where, const char *rule, uint32_t number) {
    const char *suffix = strcmp(rule, "unknown_example") == 0 ? " is not in agreed.design"
                         : strcmp(rule, "example_twice") == 0 ? " listed more than once"
                                                              : " failed";
    (void)snprintf(state->note_buf, sizeof state->note_buf, "X%lu%s", (unsigned long)number, suffix);
    record_example_note(state, where.line, rule, core_str_from_cstr(state->note_buf));
}

static void add_agreed_example(designstep_state *state, uint32_t index, uint32_t number, checkreport_result result) {
    state->example_seen[index] = true;
    if (state->report.example_count < CHECKREPORT_EXAMPLE_MAX) {
        state->report.example[state->report.example_count++] = (checkreport_example){number, result, state->error.line};
    }
    state->report.covered++;
}

static bool admit_example(designstep_state *state, designstep_where where, uint32_t number, checkreport_result result) {
    uint32_t index = 0u;
    if (!find_agreed_example(&state->agreed, number, &index)) {
        record_numbered_note(state, where, "unknown_example", number);
        return false;
    }
    if (state->example_seen[index]) {
        record_numbered_note(state, where, "example_twice", number);
        return false;
    }
    state->error.line = where.line;
    add_agreed_example(state, index, number, result);
    state->error.line = 0u;
    return true;
}

static void handle_example_line(designstep_state *state, core_str_t line, uint32_t line_no) {
    uint32_t number = 0u;
    checkreport_result result = CHECKREPORT_EXAMPLE_PASSED;
    designstep_where where = {"examples.txt", line_no};
    if (!parse_example_line(line, &number, &result)) {
        record_example_note(state, line_no, "bad_line", line.len == 0u ? core_str_from_cstr("empty line") : line);
        return;
    }
    if (!admit_example(state, where, number, result)) return;
    if (result == CHECKREPORT_EXAMPLE_FAILED) record_numbered_note(state, where, "example_failed", number);
}

static void record_unterminated(designstep_state *state, core_str_t line, uint32_t line_no) {
    core_buf_t buf;
    (void)core_buf_init(&buf, state->note_buf, sizeof state->note_buf);
    core_buf_put_str(&buf, core_str_from_cstr("unterminated line: "));
    size_t used = core_buf_len(&buf);
    size_t kept = designstep_sanitize(state->note_buf + used, sizeof state->note_buf - used, line);
    record_example_note(state, line_no, "bad_line", (core_str_t){state->note_buf, used + kept});
}

void designstep_check_examples(designstep_state *state, core_str_t examples) {
    copy_all_result_rules(state);
    state->report.expected = count_agreed_examples(&state->agreed);
    core_str_t rest = examples;
    uint32_t line_no = 0u;
    while (rest.len > 0u) {
        core_str_t line;
        bool ended = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        line_no++;
        if (!ended) {
            record_unterminated(state, line, line_no);
            break;
        }
        handle_example_line(state, line, line_no);
    }
}
