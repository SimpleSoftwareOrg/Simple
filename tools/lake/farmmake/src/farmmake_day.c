#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/farmmake/src/farmmake_internal.h"

enum {
    DAY_MS = 86400000,
    MORNING_MS = 28800000,
    NOON_MS = 39600000,
    EIGHTHS = 8,
    WAVE_JOBS = 40,
    WAVE_STEP_MS = 250,
    WAVES = 2,
    PATTERNS = 3,
    LONG_KIND = FARMMAKE_KINDS - 1,
    SOFT_FIGURES = 5
};

typedef struct day_part {
    uint32_t first;
    uint32_t last;
    uint32_t from_ms;
    uint32_t until_ms;
} day_part;

typedef struct day_state {
    simrng_t random;
    simrng_t left_out;
    uint32_t job_class;
    uint32_t kind;
    uint32_t odd;
} day_state;

static const day_part parts[WAVES][3] = {{{0, 8, 0, DAY_MS}}, {{0, 1, 0, MORNING_MS}, {1, 5, MORNING_MS, NOON_MS}, {5, 8, NOON_MS, DAY_MS}}};

static uint64_t part_ms(simrng_t *random, const farmmake_request *request, uint32_t index) {
    const day_part *part = parts[request->seed % PATTERNS];
    uint32_t first;
    uint32_t slot;
    while (index >= request->jobs * part->last / EIGHTHS) part++;
    first = request->jobs * part->first / EIGHTHS;
    slot = (part->until_ms - part->from_ms) / (request->jobs * part->last / EIGHTHS - first);
    return part->from_ms + (uint64_t)(index - first) * slot + simrng_below(random, slot);
}

static uint64_t wave_ms(simrng_t *random, uint32_t jobs, uint32_t index) {
    uint32_t waves = (jobs + WAVE_JOBS - 1u) / WAVE_JOBS;
    return (uint64_t)(index / WAVE_JOBS) * (DAY_MS / waves) + index % WAVE_JOBS * WAVE_STEP_MS + simrng_below(random, WAVE_STEP_MS);
}

static void draw_kind(day_state *state, uint32_t classes) {
    bool is_short;
    state->job_class = farmmake_below(&state->random, classes);
    is_short = farmmake_below(&state->random, 100) < 90;
    state->kind = is_short ? farmmake_below(&state->random, LONG_KIND) : LONG_KIND;
}

static void draw_used(day_state *state, const farmmake_kind *usual, uint32_t memory_times, farmmake_kind *used) {
    *used = *usual;
    used->figures[FARMMAKE_MEMORY] *= memory_times;
    for (uint32_t figure = 0; figure < FARMMAKE_DRAWN; figure++) {
        if (figure == FARMMAKE_THREADS) continue;
        used->figures[figure] = used->figures[figure] * (75u + farmmake_below(&state->random, 51)) / 100u;
    }
}

static void put_soft_figures(core_buf_t *line, day_state *state, const uint32_t *used, uint32_t left_out_percent) {
    const uint32_t soft[SOFT_FIGURES] = {used[FARMMAKE_MEMORY], used[FARMMAKE_SPACE], used[FARMMAKE_DISK] / 32u + 1u, used[FARMMAKE_DISK],
                                         used[FARMMAKE_NETWORK]};
    for (uint32_t index = 0; index < SOFT_FIGURES; index++) {
        bool is_left_out = farmmake_below(&state->left_out, 100) < left_out_percent;
        core_buf_put_char(line, '\t');
        if (!is_left_out) core_buf_put_u64(line, soft[index]);
    }
}

static bool write_job(farmmake *work, const farmmake_request *request, day_state *state, uint32_t index) {
    bool is_waves = request->seed % PATTERNS == WAVES;
    uint64_t asked_ms = is_waves ? wave_ms(&state->random, request->jobs, index) : part_ms(&state->random, request, index);
    core_buf_t line = farmmake_new_line(work);
    farmmake_kind used;
    if (!is_waves || index % WAVE_JOBS == 0) draw_kind(state, request->classes);
    if (index % 50u == 0) state->odd = farmmake_below(&state->random, 50);
    draw_used(state, &work->kinds[state->job_class][state->kind], index % 50u == state->odd ? 4 : 1, &used);
    core_buf_put_u64(&line, asked_ms);
    core_buf_put_char(&line, '\t');
    core_buf_put_u64(&line, 1u + state->job_class * FARMMAKE_KINDS + state->kind);
    core_buf_put_char(&line, '\t');
    farmmake_put_name(&line, 'c', state->job_class + 1u);
    farmmake_put(&line, "\tm01\texit");
    farmmake_put_figures(&line, (const uint32_t[]){used.figures[FARMMAKE_RUN], used.figures[FARMMAKE_RUN] * used.figures[FARMMAKE_THREADS]}, 2);
    put_soft_figures(&line, state, used.figures, request->left_out_percent);
    return farmmake_send(work, &line);
}

bool farmmake_write_day(farmmake *work, const farmmake_request *request) {
    day_state state = {.random = farmmake_stream(request->seed, FARMMAKE_DRAW_JOBS), .left_out = farmmake_stream(request->seed, FARMMAKE_DRAW_LEFT_OUT)};
    core_buf_t line = farmmake_new_line(work);
    farmmake_put(&line, "asked_ms\tkind\tclass\tmachine\tend\trun_ms\tprocessor_ms\tmemory_kib\tspace_kib\tdisk_operations\tdisk_kib\tnetwork_kib");
    if (!farmmake_send(work, &line)) return false;
    farmmake_draw_kinds(work, request);
    for (uint32_t index = 0; index < request->jobs; index++) {
        if (!write_job(work, request, &state, index)) return false;
    }
    return true;
}
