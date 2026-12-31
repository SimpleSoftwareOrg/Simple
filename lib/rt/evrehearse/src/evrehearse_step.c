#include <string.h>

#include "lib/rt/evrehearse/src/evrehearse_internal.h"

static uint64_t step_now(const evrehearse *run) {
    return run->config.now_ns == NULL ? 0 : run->config.now_ns(run->config.clock_context);
}

static evrehearse_rc step_failed(evrehearse *run, evdry_rc tried, const rawfile_record *record) {
    run->report.dry = tried;
    return evrehearse_stop(run, EVREHEARSE_TRY, record);
}

static evdry_rc step_run(evrehearse *run, const rawfile_record *record, evstep_result *result) {
    bool received = record->type == RAWFILE_RECEIVED;
    evstep_input input = {.system = run->step.place.system, .stored = received, .origin = received ? &record->origin : NULL,
                          .head = record->head, .payload = record->payload};
    evstep_area area = {.bytes = evrehearse_tried(run), .used = 0, .cap = run->slot_bytes};
    uint64_t before = step_now(run);
    evdry_rc tried = evdry_try(run->config.systems[input.system], &input, &area, result);
    uint64_t after = step_now(run);
    run->took_ns = after > before ? after - before : 0;
    return tried;
}

static evrehearse_rc step_unrouted(evrehearse *run) {
    run->judged = false;
    run->report.counts.unrouted++;
    evrehearse_at(run, run->step.place.system, run->step.place.kind)->counts.unrouted++;
    return EVREHEARSE_DONE;
}

evrehearse_rc evrehearse_try(evrehearse *run, const rawfile_record *record) {
    evstep_result result = {0};
    evdry_rc tried = step_run(run, record, &result);
    if (tried == EVDRY_NOT_INPUT && record->type == RAWFILE_RECEIVED) return step_unrouted(run);
    if (tried == EVDRY_NOT_INPUT || tried == EVDRY_INVALID || tried == EVDRY_NO_ROOM) {
        run->step.place.why = EVREHEARSE_NO_INPUT;
        return EVREHEARSE_DONE;
    }
    if (tried != EVDRY_OK && tried != EVDRY_REFUSED) return step_failed(run, tried, record);
    run->tried_bytes = result.bytes;
    run->made_refused = tried == EVDRY_REFUSED;
    if (result.start != 0 || !evrehearse_version(run, result.bytes)) return step_failed(run, tried, record);
    return EVREHEARSE_DONE;
}

static uint32_t step_slot(uint64_t took_ns) {
    uint32_t slot = 0;
    while (slot + 1 < EVREHEARSE_TIME_SLOTS && took_ns >> (slot + 1) != 0) slot++;
    return slot;
}

static void step_count(evrehearse_counts *counts, const evrehearse *run, bool wanted) {
    bool same = run->step.place.why == EVREHEARSE_SAME;
    counts->steps++;
    counts->same += same ? 1 : 0;
    counts->wanted += !same && wanted ? 1 : 0;
    counts->wrong += !same && !wanted ? 1 : 0;
    counts->refused += run->made_refused ? 1 : 0;
}

static void step_places(evrehearse *run, bool wanted) {
    evrehearse_report *report = &run->report;
    if (run->step.place.why == EVREHEARSE_SAME || wanted) {
        report->after_wrong++;
        return;
    }
    if (report->counts.wrong == 0) report->first_wrong = run->step.place;
    report->last_wrong = run->step.place;
    report->after_wrong = 0;
}

static bool step_asks(const evrehearse *run) {
    evrehearse_why why = run->step.place.why;
    return run->config.judge != NULL && run->config.judge->judge != NULL &&
           why != EVREHEARSE_SAME && why != EVREHEARSE_NO_ANSWER;
}

static void step_judge(evrehearse *run) {
    evrehearse_row *row = evrehearse_at(run, run->step.place.system, run->step.place.kind);
    bool wanted = false;
    evrehearse_compare(run);
    if (!evrehearse_talk(run)) {
        run->report.unanswered++;
        if (run->step.place.why != EVREHEARSE_SAME) run->step.place.why = EVREHEARSE_NO_ANSWER;
    }
    if (step_asks(run)) wanted = run->config.judge->judge(run->config.judge_context, &run->step);
    step_places(run, wanted);
    step_count(&run->report.counts, run, wanted);
    step_count(&row->counts, run, wanted);
    if (run->config.now_ns != NULL) row->times[step_slot(run->took_ns)]++;
}

void evrehearse_end_step(evrehearse *run) {
    if (!run->in_step) return;
    memset(evrehearse_tried(run), 0, run->tried_bytes);
    run->tried_bytes = 0;
    if (run->judged) step_judge(run);
    run->in_step = false;
    run->asker = 0;
}
