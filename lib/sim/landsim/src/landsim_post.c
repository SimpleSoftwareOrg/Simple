#include "lib/sim/landsim/src/landsim_internal.h"

static bool is_awaited(const landsim_state *state, const landsim_job *job) {
    return job->times > 0 && state->is_busy[job->run.machine] && state->last_jobs[job->run.machine] == job->run.number;
}

landsim_job *landsim_new_job(landsim *sim) {
    landsim_job *oldest = NULL;
    for (uint32_t index = 0; index < LANDSIM_JOBS; index++) {
        landsim_job *job = &sim->jobs[index];
        if (job->times == 0) return job;
        if (is_awaited(&sim->state, job)) continue;
        if (oldest == NULL || job->run.number < oldest->run.number) oldest = job;
    }
    return oldest;
}

static bool is_late(const landsim_post *post, uint32_t number) {
    simrng_t random;
    simrng_seed(&random, number);
    return post->late_one_in != 0 && simrng_below(&random, post->late_one_in) == 0;
}

void landsim_open_job(landsim *sim, landsim_job *job, landworld_rc rc) {
    const landsim_post *post = &sim->setup->post;
    job->comes_s = sim->world->now_s + (job->answer.time_s == 0 ? 1u : job->answer.time_s) + (is_late(post, job->run.number) ? post->late_s : 0);
    job->times = job->answer.end == LANDWORLD_NO_END ? 0 : 1u + post->repeats;
    if (rc != LANDWORLD_OK) sim->stuck = true;
}

static void say_build(landsim *sim, const landsim_job *job) {
    const landworld_answer *answer = &job->answer;
    const landline_how how = answer->end == LANDWORLD_DONE ? LANDLINE_DONE : LANDLINE_MACHINE_FAILED;
    landline_fact *fact = &sim->next.fact;
    sim->next = (landsim_record){.kind = LANDSIM_FACT, .fact = {.kind = LANDLINE_BUILD_ENDED, .how = how}};
    fact->build = job->run.number;
    fact->machine = job->run.machine;
    fact->required = answer->required;
    fact->seen = answer->seen;
    fact->reds = answer->reds;
    for (uint32_t index = 0; index < fact->reds && index < LANDLINE_NAMED_REDS; index++) {
        fact->named_reds[index] = answer->red[index];
        sim->next.red_trees[index] = answer->keys[sim->world->plan->checks[answer->red[index]].package];
    }
    if (landsim_put(sim) && how == LANDLINE_DONE) landworld_keep(sim->world, answer);
}

static void say_run(landsim *sim, const landsim_job *job) {
    sim->next = (landsim_record){.kind = LANDSIM_RUN_ANSWERED, .run = job->run};
    if (job->answer.end == LANDWORLD_DONE) sim->next.run.said = job->answer.reds > 0 ? LANDBOOK_RED : LANDBOOK_GREEN;
    landsim_note(sim);
}

void landsim_take_answers(landsim *sim) {
    for (uint32_t index = 0; index < LANDSIM_JOBS; index++) {
        landsim_job *job = &sim->jobs[index];
        if (job->times == 0 || job->comes_s > sim->world->now_s || sim->stopped) continue;
        if (job->is_build) say_build(sim, job);
        else say_run(sim, job);
        if (sim->stopped) continue;
        job->times--;
        job->comes_s = sim->world->now_s + sim->setup->post.again_s;
    }
}
