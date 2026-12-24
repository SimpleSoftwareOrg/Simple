#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/placereplay/src/placereplay_internal.h"

enum { WHOLE_SPEED = 1000 };

static uint32_t known_or(uint32_t truth, uint32_t guess) {
    return truth == DEMAND_UNKNOWN ? guess : truth;
}

static void take_true_space(demand *value, const demand *truth) {
    value->memory_kib = known_or(truth->memory_kib, value->memory_kib);
    value->space_kib = known_or(truth->space_kib, value->space_kib);
    value->safe_memory_kib = known_or(truth->memory_kib, value->safe_memory_kib);
    value->safe_space_kib = known_or(truth->space_kib, value->safe_space_kib);
}

static void take_the_rest(demand *value, const demand *truth) {
    value->run_ms = known_or(truth->run_ms, value->run_ms);
    value->processor_ms = known_or(truth->processor_ms, value->processor_ms);
    value->disk_operations = known_or(truth->disk_operations, value->disk_operations);
    value->disk_kib = known_or(truth->disk_kib, value->disk_kib);
    value->network_kib = known_or(truth->network_kib, value->network_kib);
}

static bool is_first_value(costbook_from from) {
    return from == COSTBOOK_FROM_FIRST || from == COSTBOOK_FROM_NOTHING;
}

static void note(placereplay_answer *answer, const placesim_question *question, placereplay_guess guess) {
    answer->allowed_memory_kib = question->allowed_memory_kib;
    answer->allowed_space_kib = question->allowed_space_kib;
    answer->guessed = guess != PLACEREPLAY_ALL_TRUE && is_first_value(answer->source.of[COSTBOOK_PROCESSOR]);
}

demand placereplay_expect(void *context, const placesim_question *question) {
    placereplay *work = context;
    const placereplay_laid *laid = &work->laid[question->job];
    placereplay_answer *answer = &work->answers[question->job];
    const demand *truth = &work->jobs[question->job].truth;
    uint32_t job_class = work->input->jobs->rows[laid->row].job_class;
    costbook_question asked = {.kind = laid->kind,
                               .job_class = job_class,
                               .stopped_at_memory_kib = question->allowed_memory_kib,
                               .stopped_at_space_kib = question->allowed_space_kib,
                               .largest_memory_kib = work->largest.memory_kib,
                               .largest_space_kib = work->largest.space_kib,
                               .first = work->input->classes->rows[job_class].first};
    answer->source = costbook_expect(work->rows, work->guess == PLACEREPLAY_FIXED ? 0 : PLACEREPLAY_ROWS, &asked, &answer->value);
    note(answer, question, work->guess);
    if (work->guess >= PLACEREPLAY_TRUE_SPACE) take_true_space(&answer->value, truth);
    if (work->guess == PLACEREPLAY_ALL_TRUE) take_the_rest(&answer->value, truth);
    return answer->value;
}

void placereplay_ended(void *context, const placesim_end *end) {
    static const costbook_stop stops[] = {COSTBOOK_NOT_STOPPED, COSTBOOK_STOPPED_FOR_MEMORY, COSTBOOK_STOPPED_FOR_SPACE};
    placereplay *work = context;
    const placereplay_laid *laid = &work->laid[end->job];
    costbook_end news = {.kind = laid->kind,
                         .job_class = work->input->jobs->rows[laid->row].job_class,
                         .speed_milli = WHOLE_SPEED,
                         .ended_at = work->ends,
                         .stop = stops[end->stop],
                         .used = work->jobs[end->job].truth};
    work->ends++;
    if (work->decisions != NULL && !placereplay_write_decision(work, end)) work->written = false;
    if (costbook_add(work->rows, PLACEREPLAY_ROWS, &news)) work->pushed_out++;
}
