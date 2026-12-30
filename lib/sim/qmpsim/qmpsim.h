#ifndef LIB_SIM_QMPSIM_QMPSIM_H
#define LIB_SIM_QMPSIM_QMPSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/qmp/qmp_io.h"

typedef enum qmpsim_step_kind {
    QMPSIM_STEP_LINE = 0,
    QMPSIM_STEP_AGAIN,
    QMPSIM_STEP_CLOSE,
    QMPSIM_STEP_NET_ERR
} qmpsim_step_kind;

typedef struct qmpsim_step {
    qmpsim_step_kind kind;
    core_str_t line;
} qmpsim_step;

typedef struct qmpsim_config {
    const qmpsim_step *steps;
    size_t step_count;
    char *record_buf;
    size_t record_cap;
    size_t max_send_chunk;
    qmp_io_rc connect_result;
} qmpsim_config;

typedef struct qmpsim {
    qmpsim_config config;
    size_t step_pos;
    size_t record_len;
    size_t last_path_len;
    uint32_t connect_calls;
    uint32_t send_calls;
    uint32_t recv_calls;
    uint32_t close_calls;
    bool record_overflow;
    bool open;
    bool peer_closed;
    char last_path[QMP_SOCKET_PATH_MAX + 1u];
} qmpsim;

__attribute__((warn_unused_result)) bool qmpsim_init(qmpsim *sim, const qmpsim_config *config);
__attribute__((warn_unused_result)) qmp_port qmpsim_port(qmpsim *sim);
__attribute__((warn_unused_result)) core_str_t qmpsim_recorded(const qmpsim *sim);
__attribute__((warn_unused_result)) bool qmpsim_record_overflow(const qmpsim *sim);
__attribute__((warn_unused_result)) core_str_t qmpsim_last_path(const qmpsim *sim);
__attribute__((warn_unused_result)) bool qmpsim_is_open(const qmpsim *sim);
__attribute__((warn_unused_result)) size_t qmpsim_step_index(const qmpsim *sim);

__attribute__((warn_unused_result)) qmp_io_rc qmpsim_connect(qmpsim *sim, core_str_t socket_path);
__attribute__((warn_unused_result)) qmp_io_rc qmpsim_send(qmpsim *sim, const void *buf, size_t len, size_t *sent);
__attribute__((warn_unused_result)) qmp_io_rc qmpsim_recv_line(qmpsim *sim, char *out_buf, size_t out_cap, size_t *out_len);
__attribute__((warn_unused_result)) qmp_io_rc qmpsim_close(qmpsim *sim);

#endif
