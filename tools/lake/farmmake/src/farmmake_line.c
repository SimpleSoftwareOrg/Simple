#include <stdbool.h>
#include <stdint.h>

#include "tools/lake/farmmake/src/farmmake_internal.h"

simrng_t farmmake_stream(uint64_t seed, farmmake_draws label) {
    simrng_t parent;
    simrng_t child;
    simrng_seed(&parent, seed);
    simrng_split(&parent, label, &child);
    return child;
}

uint32_t farmmake_below(simrng_t *random, uint32_t count) {
    return simrng_below(random, count) & UINT32_MAX;
}

core_buf_t farmmake_new_line(farmmake *work) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    return line;
}

void farmmake_put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

void farmmake_put_name(core_buf_t *line, char letter, uint32_t number) {
    core_buf_put_char(line, letter);
    if (number < 10) core_buf_put_char(line, '0');
    core_buf_put_u64(line, number);
}

void farmmake_put_figures(core_buf_t *line, const uint32_t *figures, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_char(line, '\t');
        core_buf_put_u64(line, figures[index]);
    }
}

bool farmmake_send(farmmake *work, core_buf_t *line) {
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line) && work->out->write(work->out->context, core_buf_cstr(line), core_buf_len(line));
}
