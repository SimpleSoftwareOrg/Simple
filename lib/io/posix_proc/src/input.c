#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include "lib/io/posix_proc/src/internal.h"

static bool input_open(const pproc_t *proc) {
    return proc != NULL && proc->sys != NULL && proc->pid >= 0 && proc->in_fd >= 0;
}

static pproc_rc_t write_failed(pproc_t *proc, int64_t error) {
    if (error == EAGAIN || error == EWOULDBLOCK || error == EINTR) {
        return PPROC_AGAIN;
    }
    if (error == EPIPE) {
        pproc_close_fd(proc->sys, proc->sys_ctx, &proc->in_fd);
    }
    proc->error_number = error;
    return PPROC_ERR;
}

pproc_rc_t pproc_write(pproc_t *proc, pproc_piece_t piece, size_t *written) {
    if (!input_open(proc) || piece.memory == NULL || piece.length == 0u || written == NULL) {
        return PPROC_ARG;
    }
    proc->error_number = 0;
    int64_t result = proc->sys->write(proc->sys_ctx, proc->in_fd, piece.memory, piece.length);
    if (result < 0) {
        return write_failed(proc, pproc_error_of(result));
    }
    if ((uint64_t)result > piece.length) {
        return write_failed(proc, EIO);
    }
    *written = (size_t)result;
    return PPROC_OK;
}

void pproc_drop_input(pproc_t *proc) {
    if (!input_open(proc)) {
        return;
    }
    proc->error_number = 0;
    pproc_close_fd(proc->sys, proc->sys_ctx, &proc->in_fd);
}

pproc_rc_t pproc_end_input(pproc_t *proc) {
    if (!input_open(proc)) {
        return PPROC_ARG;
    }
    pproc_drop_input(proc);
    return PPROC_OK;
}
