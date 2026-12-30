#include "lib/sim/placesim/tests/placesim_kit.h"

#include <string.h>

static placesim g_sim;
static placesim_machine g_machines[PLACESIM_MACHINES];
static placesim_job g_jobs[KIT_JOBS];
static placesim_plan g_plan;
static kit_news g_news;

static void note_question(kit_news *news, const placesim_question *question) {
    news->last_question = *question;
    news->questions[question->job]++;
    news->heard_when_asked[question->job] = news->heard;
}

static demand expect_the_truth(void *context, const placesim_question *question) {
    demand expected = g_jobs[question->job].truth;
    note_question(context, question);
    expected.safe_memory_kib = expected.memory_kib == DEMAND_UNKNOWN ? 1 : expected.memory_kib;
    expected.safe_space_kib = expected.space_kib == DEMAND_UNKNOWN ? 1 : expected.space_kib;
    return expected;
}

demand placesim_kit_expect_100(void *context, const placesim_question *question) {
    demand expected = g_jobs[question->job].truth;
    note_question(context, question);
    expected.safe_memory_kib = 100;
    expected.safe_space_kib = 100;
    return expected;
}

static void hear(void *context, const placesim_end *end) {
    kit_news *news = context;
    uint64_t least_ms = g_jobs[end->job].asked_ms + g_jobs[end->job].truth.run_ms / 2u;
    news->heard++;
    if (end->now_ms < least_ms || end->machine >= g_plan.machine_count) news->early = true;
    if (end->stop != PLACESIM_ENDED) {
        news->stops[end->job]++;
        return;
    }
    news->ends[end->job]++;
    news->ended_ms[end->job] = end->now_ms;
}

placesim_plan *placesim_kit_begin(void) {
    memset(&g_news, 0, sizeof g_news);
    g_plan = (placesim_plan){.machines = g_machines,
                             .jobs = g_jobs,
                             .rule = {placerule_before, placerule_least_loaded},
                             .prognosis = {&g_news, expect_the_truth, hear}};
    return &g_plan;
}

placesim_machine *placesim_kit_machine(uint32_t processor_milli, uint32_t speed_milli) {
    placesim_machine *machine = &g_machines[g_plan.machine_count++];
    *machine = (placesim_machine){.size = {processor_milli, KIT_MEMORY, KIT_SPACE, 100, 100, 0}, .speed_milli = speed_milli};
    return machine;
}

placesim_job *placesim_kit_job(uint64_t asked_ms, uint32_t run_ms, uint32_t processor_ms) {
    placesim_job *job = &g_jobs[g_plan.job_count++];
    *job = (placesim_job){asked_ms, {.run_ms = run_ms, .processor_ms = processor_ms, .memory_kib = 100, .space_kib = 10}};
    return job;
}

placesim_rc placesim_kit_run(placesim_result *result) {
    memset(&g_news, 0, sizeof g_news);
    return placesim_run(&g_sim, &g_plan, result);
}

const kit_news *placesim_kit_heard(void) {
    return &g_news;
}

placesim_plan *placesim_kit_plan(void) {
    return &g_plan;
}
