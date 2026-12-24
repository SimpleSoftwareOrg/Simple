#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/placereplay/src/placereplay_internal.h"

static const char *const figure_names[COSTBOOK_ANSWERS] = {"run_ms",    "processor_ms", "memory_kib",      "space_kib",     "disk_operations",
                                                           "disk_kib",  "network_kib",  "safe_memory_kib", "safe_space_kib"};

static void put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void put_field(core_buf_t *line, bool known, uint64_t number) {
    core_buf_put_char(line, '\t');
    if (known) core_buf_put_u64(line, number);
}

static void put_signed(core_buf_t *line, int64_t number) {
    put(line, number < 0 ? "\t-" : "\t");
    core_buf_put_u64(line, number < 0 ? 0u - (uint64_t)number : (uint64_t)number);
}

static core_buf_t new_line(placereplay *work) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    return line;
}

static bool send(core_buf_t *line, const placereplay_out *out) {
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line) && out->write(out->context, core_buf_cstr(line), core_buf_len(line));
}

static void put_figures(core_buf_t *line, const demand *job, uint32_t count) {
    uint32_t figures[COSTBOOK_ANSWERS];
    memcpy(figures, job, sizeof figures);
    for (uint32_t index = 0; index < count; index++) put_field(line, figures[index] != DEMAND_UNKNOWN, figures[index]);
}

static void put_names(core_buf_t *line, const char *before, const char *after, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        put(line, before);
        put(line, figure_names[index]);
        put(line, after);
    }
}

bool placereplay_write_decision_head(placereplay *work) {
    core_buf_t line = new_line(work);
    put(&line, "job\tkind\tclass\tmachine\tforecast\tallowed_memory_kib\tallowed_space_kib");
    put_names(&line, "\t", "", COSTBOOK_ANSWERS);
    put_names(&line, "\t", "_from", COSTBOOK_ANSWERS);
    put_names(&line, "\ttrue_", "", COSTBOOK_FIGURES);
    return send(&line, work->decisions);
}

bool placereplay_write_decision(placereplay *work, const placesim_end *end) {
    static const char *const sources[] = {"\tnothing", "\tkind", "\tclass", "\tfirst", "\tstop"};
    const placereplay_laid *laid = &work->laid[end->job];
    const placereplay_answer *answer = &work->answers[end->job];
    core_buf_t line = new_line(work);
    core_buf_put_u64(&line, laid->row + 1u);
    put_field(&line, laid->kind != 0, laid->kind);
    core_buf_put_char(&line, '\t');
    core_buf_put_str(&line, work->input->classes->rows[work->input->jobs->rows[laid->row].job_class].name);
    core_buf_put_char(&line, '\t');
    core_buf_put_str(&line, work->input->machines->rows[end->machine].name);
    put(&line, "\t0");
    put_field(&line, answer->allowed_memory_kib != DEMAND_UNKNOWN, answer->allowed_memory_kib);
    put_field(&line, answer->allowed_space_kib != DEMAND_UNKNOWN, answer->allowed_space_kib);
    put_figures(&line, &answer->value, COSTBOOK_ANSWERS);
    for (uint32_t index = 0; index < COSTBOOK_ANSWERS; index++) put(&line, sources[answer->source.of[index]]);
    put_figures(&line, &work->jobs[end->job].truth, COSTBOOK_FIGURES);
    return send(&line, work->decisions);
}

static bool write_input(placereplay *work, const placereplay_out *out) {
    static const char *const names[] = {"jobs in the file: ", "left out, without run time or processor time: ", "copies: ", "seeds: "};
    const placereplay_input *input = work->input;
    uint32_t numbers[] = {input->jobs->count, work->left_out, input->copies, input->seeds};
    core_buf_t line = new_line(work);
    for (uint32_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) {
        put(&line, index == 0 ? "" : "\n");
        put(&line, names[index]);
        core_buf_put_u64(&line, numbers[index]);
    }
    return send(&line, out);
}

static bool write_known(placereplay *work, const placereplay_out *out) {
    static const char *const lacks[COSTBOOK_FIGURES] = {"run time: missing for ",    "processor time: missing for ", "memory: assumed for ",
                                                        "disk space: assumed for ",  "disk operations: unknown for ", "disk KiB: unknown for ",
                                                        "network KiB: unknown for "};
    const placereplay_jobs *jobs = work->input->jobs;
    for (uint32_t index = 0; index < COSTBOOK_FIGURES; index++) {
        core_buf_t line = new_line(work);
        put(&line, lacks[index]);
        core_buf_put_u64(&line, (uint64_t)jobs->count - jobs->known[index]);
        put(&line, " of ");
        core_buf_put_u64(&line, jobs->count);
        put(&line, index < COSTBOOK_DISK_OPERATIONS ? " jobs" : " jobs; an unknown figure claims 0");
        if (!send(&line, out)) return false;
    }
    return true;
}

static const char *const guess_names[PLACEREPLAY_GUESSES] = {"fixed", "statistics", "true memory and disk space", "all true"};

static bool write_result(placereplay *work, const placereplay_out *out, uint32_t line_number) {
    static const char *const rules[PLACEREPLAY_RULES] = {"arrival, first fit\t", "placerule\t"};
    uint32_t guess = line_number / PLACEREPLAY_RULES;
    uint32_t rule = line_number % PLACEREPLAY_RULES;
    uint64_t seeds = work->input->seeds;
    core_buf_t line = new_line(work);
    put(&line, rules[rule]);
    put(&line, guess_names[guess]);
    for (uint32_t index = 0; index < PLACEREPLAY_RESULTS; index++) {
        put_field(&line, true, (work->totals[guess][rule].figures[index] + seeds - 1u) / seeds);
    }
    return send(&line, out);
}

static bool write_goal(placereplay *work, const placereplay_out *out, uint32_t guess) {
    const placereplay_total *totals = work->totals[guess];
    placereplay_goal goal = placereplay_goal_of(&totals[PLACEREPLAY_FIRST_FIT], &totals[PLACEREPLAY_LEAST_LOADED]);
    core_buf_t line = new_line(work);
    put(&line, guess_names[guess]);
    put_signed(&line, goal.faster_percent);
    put_signed(&line, goal.more_stopped);
    put_field(&line, true, work->slower[guess]);
    put(&line, goal.reached ? "\treached" : "\tnot reached");
    return send(&line, out);
}

static bool write_text(placereplay *work, const placereplay_out *out, const char *text) {
    core_buf_t line = new_line(work);
    put(&line, text);
    return send(&line, out);
}

bool placereplay_write_table(placereplay *work, const placereplay_out *out) {
    bool sent = write_input(work, out) && write_known(work, out) && write_text(work, out,
                              "\nrule\tprognosis\tmean_ms\tninety_ms\tninety_nine_ms\tshort_ninety_ms\tlongest_wait_ms\tended\tstopped\t"
                              "never_fits\tleft_waiting\tprocessor_permille\tbooked_above_size\tidle_while_fitting_ms\tpushed_out");
    for (uint32_t index = 0; index < (uint32_t)PLACEREPLAY_GUESSES * PLACEREPLAY_RULES && sent; index++) sent = write_result(work, out, index);
    sent = sent && write_text(work, out, "\nprognosis\tfaster_percent\tmore_stopped\tslower_seeds\tgoal");
    for (uint32_t guess = 0; guess < PLACEREPLAY_GUESSES && sent; guess++) sent = write_goal(work, out, guess);
    return sent;
}
