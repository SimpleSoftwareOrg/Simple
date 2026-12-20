#ifndef LIB_IO_QMP_TESTS_KIT_H
#define LIB_IO_QMP_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/qmp/qmp_io.h"

enum {
    QMP_KIT_RX_CAP = 512,
    QMP_KIT_TX_CAP = 512,
    QMP_KIT_PATH_CAP = 128
};

typedef struct qmp_kit {
    int32_t next_fd;
    int32_t socket_ret;
    int64_t connect_ret;
    int64_t poll_ret;
    int64_t so_error_ret;
    int64_t send_ret;
    size_t send_chunk;
    int64_t recv_err;
    bool recv_eof;
    char rx_data[QMP_KIT_RX_CAP];
    size_t rx_len;
    size_t rx_pos;
    size_t recv_chunk;
    char tx_data[QMP_KIT_TX_CAP];
    size_t tx_len;
    char last_path[QMP_KIT_PATH_CAP];
    uint32_t socket_calls;
    uint32_t connect_calls;
    uint32_t poll_calls;
    uint32_t so_error_calls;
    uint32_t send_calls;
    uint32_t recv_calls;
    uint32_t close_calls;
} qmp_kit;

extern const qmp_sys qmp_kit_sys;

void qmp_kit_init(qmp_kit *kit);
void qmp_kit_push_rx(qmp_kit *kit, const char *text);

#endif
