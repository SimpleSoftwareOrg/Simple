#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/crew/dispatch/dispatch_count.h"

enum { LINE_BYTES = 256, TOTALS = 5 };

static void put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void put_field(core_buf_t *line, uint64_t number) {
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, number);
}

static bool send(core_buf_t *line, const dispatch_out *out) {
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line) && out->write(out->context, core_buf_cstr(line), core_buf_len(line));
}

static bool write_text(const dispatch_out *out, const char *text) {
    char storage[LINE_BYTES];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    put(&line, text);
    return send(&line, out);
}

static bool write_difference(const dispatchrule_table *table, const dispatch_day *day, uint32_t index, const dispatch_out *out) {
    char storage[LINE_BYTES];
    char date[EUTIME_DAY_TEXT_BYTES + 1];
    const dispatch_case *row = &day->rows[index];
    dispatchrule_decision decision = dispatchrule_decide(table, &row->event);
    core_buf_t line;
    if (dispatch_compare(table, decision.rule, row) != DISPATCH_DIFFERENT) return true;
    (void)core_buf_init(&line, storage, sizeof storage);
    core_buf_put(&line, date, eutime_day_to_text(day->date, date, sizeof date));
    put_field(&line, (uint64_t)index + DISPATCH_FIRST_LINE);
    put_field(&line, decision.rule);
    core_buf_put_char(&line, '\t');
    put(&line, dispatch_answer_name(decision.answer));
    core_buf_put_char(&line, '\t');
    put(&line, dispatch_answer_name(row->did));
    return send(&line, out);
}

static bool write_rule(const dispatchrule_table *table, const dispatch_count *count, uint32_t rule, const dispatch_out *out) {
    char storage[LINE_BYTES];
    const dispatchrule_rule *row = &table->rows[rule - 1u];
    const dispatch_score *score = &count->rules[rule - 1u];
    core_buf_t line;
    (void)core_buf_init(&line, storage, sizeof storage);
    core_buf_put_u64(&line, rule);
    core_buf_put_char(&line, '\t');
    put(&line, dispatch_what_name(row->what));
    core_buf_put_char(&line, '\t');
    put(&line, dispatch_answer_name(row->answer));
    put_field(&line, score->same);
    put_field(&line, score->different);
    put_field(&line, score->not_decided);
    put_field(&line, score->cases);
    put(&line, dispatch_ready(count, rule) ? "\tready" : "\tnot ready");
    return send(&line, out);
}

static bool write_totals(const dispatch_count *count, const dispatch_out *out) {
    static const char *const names[TOTALS] = {"\ndays: ", "whole days: ", "events: ", "answered by a rule: ", "left to the lead: "};
    uint64_t numbers[TOTALS] = {count->days, count->whole_days, count->events, count->by_rule, count->events - count->by_rule};
    for (uint32_t index = 0; index < TOTALS; index++) {
        char storage[LINE_BYTES];
        core_buf_t line;
        (void)core_buf_init(&line, storage, sizeof storage);
        put(&line, names[index]);
        core_buf_put_u64(&line, numbers[index]);
        if (!send(&line, out)) return false;
    }
    return true;
}

bool dispatch_write_head(const dispatch_out *out) {
    return write_text(out, "day\tline\trule\tanswer\tdid");
}

bool dispatch_write_differences(const dispatchrule_table *table, const dispatch_day *day, const dispatch_out *out) {
    for (uint32_t index = 0; index < day->count; index++) {
        if (!write_difference(table, day, index, out)) return false;
    }
    return true;
}

bool dispatch_write_count(const dispatchrule_table *table, const dispatch_count *count, const dispatch_out *out) {
    if (!write_text(out, "\nrule\twhat\tanswer\tsame\tdifferent\tnot_decided\tcases\tready")) return false;
    for (uint32_t rule = 1; rule <= table->count && rule <= DISPATCHRULE_RULES_MOST; rule++) {
        if (!write_rule(table, count, rule, out)) return false;
    }
    return write_totals(count, out);
}
