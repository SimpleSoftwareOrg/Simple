#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simproc/tests/simkit.h"

bool simkit_init(simkit *kit, uint64_t seed) {
    memset(kit, 0, sizeof *kit);
    simclock_init(&kit->clock, SIMKIT_START_MS);
    if (!simproc_init(&kit->world, simclock_port(&kit->clock), seed)) {
        return false;
    }
    return pproc_init(&kit->proc, simproc_table(), &kit->world);
}

static pproc_rc_t start_mode(simkit *kit, const char *path, pproc_limits_t limits, bool input) {
    static char *const words[] = {"program", "one", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TAG=test", NULL};
    pproc_start_t spec = {path, words, environment, SIMKIT_CWD_FD, limits};
    kit->out_len = 0;
    kit->err_len = 0;
    kit->ended = false;
    kit->out_done = false;
    kit->err_done = false;
    pproc_rc_t result = input ? pproc_start_with_input(&kit->proc, &spec) : pproc_start(&kit->proc, &spec);
    return result == PPROC_OK ? pproc_start_poll(&kit->proc) : result;
}

pproc_rc_t simkit_start_with(simkit *kit, const char *path, pproc_limits_t limits) {
    return start_mode(kit, path, limits, false);
}

pproc_rc_t simkit_start_input(simkit *kit, const char *path) {
    return start_mode(kit, path, (pproc_limits_t){0u, 0u, 0u}, true);
}

pproc_rc_t simkit_start(simkit *kit, const char *path) {
    return simkit_start_with(kit, path, (pproc_limits_t){0u, 0u, 0u});
}

static bool read_stream(simkit *kit, pproc_stream_t stream, unsigned char *bytes, uint64_t *length) {
    while (*length < SIMKIT_OUT_BYTES) {
        size_t got = 0;
        pproc_buffer_t buffer = {bytes + *length, SIMKIT_OUT_BYTES - *length};
        if (pproc_read(&kit->proc, stream, buffer, &got) != PPROC_OK) {
            return false;
        }
        if (got == 0u) {
            return true;
        }
        *length += got;
        kit->reads++;
    }
    return false;
}

void simkit_drain(simkit *kit) {
    if (!kit->out_done) {
        kit->out_done = read_stream(kit, PPROC_STDOUT, kit->out, &kit->out_len);
    }
    if (!kit->err_done) {
        kit->err_done = read_stream(kit, PPROC_STDERR, kit->err, &kit->err_len);
    }
}

bool simkit_run(simkit *kit, uint64_t most_ms) {
    for (uint64_t waited = 0; waited <= most_ms; waited += SIMKIT_STEP_MS) {
        simkit_drain(kit);
        if (!kit->ended) {
            kit->ended = pproc_poll_exit(&kit->proc, &kit->exit_info) == PPROC_OK;
        }
        if (kit->ended && kit->out_done && kit->err_done) {
            return true;
        }
        simclock_advance(&kit->clock, SIMKIT_STEP_MS);
    }
    return false;
}

uint64_t simkit_now(simkit *kit) {
    ports_clock_t clock = simclock_port(&kit->clock);
    return clock.ops->now_ms(clock.ctx);
}

void simkit_advance(simkit *kit, uint64_t millis) {
    simclock_advance(&kit->clock, millis);
}
