#ifndef TOOLS_LAKE_FARMMAKE_SRC_FARMMAKE_INTERNAL_H
#define TOOLS_LAKE_FARMMAKE_SRC_FARMMAKE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/lake/farmmake/farmmake.h"

typedef enum { FARMMAKE_DRAW_MACHINES = 1, FARMMAKE_DRAW_KINDS, FARMMAKE_DRAW_JOBS, FARMMAKE_DRAW_LEFT_OUT } farmmake_draws;

simrng_t farmmake_stream(uint64_t seed, farmmake_draws label);
uint32_t farmmake_below(simrng_t *random, uint32_t count);

core_buf_t farmmake_new_line(farmmake *work);
void farmmake_put(core_buf_t *line, const char *text);
void farmmake_put_name(core_buf_t *line, char letter, uint32_t number);
void farmmake_put_figures(core_buf_t *line, const uint32_t *figures, uint32_t count);
bool farmmake_send(farmmake *work, core_buf_t *line);

void farmmake_draw_kinds(farmmake *work, const farmmake_request *request);
bool farmmake_is_allowed(const farmmake_request *request);
bool farmmake_write_machines(farmmake *work, const farmmake_request *request);
bool farmmake_write_classes(farmmake *work, const farmmake_request *request);
bool farmmake_write_day(farmmake *work, const farmmake_request *request);

#endif
