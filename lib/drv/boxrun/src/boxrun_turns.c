#include <poll.h>

#include "lib/drv/boxrun/src/boxrun_parts.h"

enum { BOXRUN_WATCHES = 3, BOXRUN_LOCK_WAIT_MS = 2000, BOXRUN_LOCK_STEP_MS = 10 };

static void boxrun_watch(struct pollfd *watches, uint32_t *count, int64_t descriptor) {
    int32_t number = 0;
    if (descriptor >= 0 && pproc_int32_of(descriptor, &number)) {
        watches[*count] = (struct pollfd){.fd = number, .events = POLLIN};
        (*count)++;
    }
}

static uint32_t boxrun_watches(const boxkeep *keep, struct pollfd watches[BOXRUN_WATCHES]) {
    const int32_t streams[BOXOUT_STREAMS] = {keep->program.out_fd, keep->program.err_fd};
    uint32_t count = 0;
    if (keep->phase == BOXKEEP_CLEARING && keep->clear.runs) {
        boxrun_watch(watches, &count, keep->clear.command.pidfd);
    }
    if (keep->phase != BOXKEEP_RUNNING) {
        return count;
    }
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        if (!keep->closed[stream] && boxout_room(&keep->out, stream) > 0u) {
            boxrun_watch(watches, &count, streams[stream]);
        }
    }
    if (!keep->exited) {
        boxrun_watch(watches, &count, keep->program.pidfd);
    }
    return count;
}

static boxkeep_rc boxrun_try(boxrun *run, const boxkeep_config *config) {
    return run->word == BOXRUN_SETTLE ? boxkeep_settle(&run->keep, config, &run->key) : boxkeep_begin(&run->keep, config, &run->key);
}

int32_t boxrun_begin(boxrun *run) {
    boxkeep_config config;
    boxkeep_rc said;
    int32_t code = boxrun_open(run, &config);
    if (code != BOXRUN_OK) {
        return code;
    }
    said = boxrun_try(run, &config);
    for (uint32_t waited_ms = 0; said == BOXKEEP_LOCK_BUSY && waited_ms < BOXRUN_LOCK_WAIT_MS; waited_ms += BOXRUN_LOCK_STEP_MS) {
        (void)poll(NULL, 0, BOXRUN_LOCK_STEP_MS);
        if (boxrun_halted(run)) {
            return BOXRUN_HALTED;
        }
        said = boxrun_try(run, &config);
    }
    return said == BOXKEEP_RUNS ? BOXRUN_OK : BOXRUN_REFUSED + (int32_t)said;
}

int32_t boxrun_turns(boxrun *run) {
    struct pollfd watches[BOXRUN_WATCHES];
    uint32_t wait_ms = 0;
    boxkeep_rc said = boxkeep_turn(&run->keep, &wait_ms);
    while (said == BOXKEEP_RUNS) {
        (void)poll(watches, boxrun_watches(&run->keep, watches), (int32_t)wait_ms);
        run->turns++;
        said = boxkeep_turn(&run->keep, &wait_ms);
    }
    return said == BOXKEEP_ENDED ? BOXRUN_OK : BOXRUN_REFUSED + (int32_t)said;
}
