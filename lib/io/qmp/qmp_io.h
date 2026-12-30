#ifndef LIB_IO_QMP_QMP_IO_H
#define LIB_IO_QMP_QMP_IO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/qmp/qmp.h"

enum {
    QMP_SOCKET_PATH_MAX = 107
};

typedef enum qmp_io_rc {
    QMP_IO_OK = 0,
    QMP_IO_AGAIN,
    QMP_IO_ARG,
    QMP_IO_OPEN,
    QMP_IO_CLOSED,
    QMP_IO_NET,
    QMP_IO_TOO_LONG,
    QMP_IO_BAD_MSG
} qmp_io_rc;

typedef struct qmp_port_ops {
    qmp_io_rc (*connect)(void *context, core_str_t socket_path);
    qmp_io_rc (*send)(void *context, const void *buf, size_t len, size_t *sent);
    qmp_io_rc (*recv_line)(void *context, char *out_buf, size_t out_cap, size_t *out_len);
    qmp_io_rc (*close)(void *context);
} qmp_port_ops;

typedef struct qmp_port {
    const qmp_port_ops *ops;
    void *context;
} qmp_port;

typedef struct qmp_msg_buf {
    char *line_buf;
    size_t line_cap;
    qmp_codec_scratch *scratch;
} qmp_msg_buf;

typedef struct qmp_sys {
    int32_t (*socket)(void *context);
    int64_t (*connect)(void *context, int32_t descriptor, const char *socket_path);
    int64_t (*poll_out)(void *context, int32_t descriptor);
    int64_t (*so_error)(void *context, int32_t descriptor);
    int64_t (*send)(void *context, int32_t descriptor, const void *buf, size_t len);
    int64_t (*recv)(void *context, int32_t descriptor, void *buf, size_t cap);
    int64_t (*close)(void *context, int32_t descriptor);
} qmp_sys;

extern const qmp_sys qmp_sys_libc;

typedef enum qmp_io_state {
    QMP_STATE_CLOSED = 0,
    QMP_STATE_CONNECTING,
    QMP_STATE_OPEN
} qmp_io_state;

typedef struct qmp_io_config {
    const qmp_sys *sys;
    void *sys_ctx;
    char *rx_buf;
    size_t rx_cap;
} qmp_io_config;

typedef struct qmp_io {
    const qmp_sys *sys;
    void *sys_ctx;
    char *rx_buf;
    size_t rx_cap;
    size_t rx_len;
    int32_t descriptor;
    qmp_io_state state;
    bool rx_discarding;
} qmp_io;

__attribute__((warn_unused_result)) bool qmp_io_init(qmp_io *client, const qmp_io_config *config);
__attribute__((warn_unused_result)) bool qmp_io_init_real(qmp_io *client, char *rx_buf, size_t rx_cap);
__attribute__((warn_unused_result)) bool qmp_io_is_open(const qmp_io *client);
__attribute__((warn_unused_result)) int32_t qmp_io_fd(const qmp_io *client);

__attribute__((warn_unused_result)) qmp_io_rc qmp_io_connect(qmp_io *client, core_str_t socket_path);
__attribute__((warn_unused_result)) qmp_io_rc qmp_io_send(qmp_io *client, const void *buf, size_t len, size_t *sent);
__attribute__((warn_unused_result)) qmp_io_rc qmp_io_recv_line(qmp_io *client, char *out_buf, size_t out_cap, size_t *out_len);
__attribute__((warn_unused_result)) qmp_io_rc qmp_io_close(qmp_io *client);
void qmp_io_drop(qmp_io *client);

__attribute__((warn_unused_result)) qmp_port qmp_io_port(qmp_io *client);
__attribute__((warn_unused_result)) qmp_io_rc qmp_port_recv_msg(qmp_port port, qmp_msg_buf work, qmp_message *out_msg);

typedef struct qmp_msg_id {
    uint64_t value;
    bool present;
} qmp_msg_id;

__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_capabilities(core_buf_t *out, uint64_t cmd_id);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_abs_move(core_buf_t *out, uint64_t cmd_id, uint16_t pos_x, uint16_t pos_y);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_button(core_buf_t *out, uint64_t cmd_id, qmp_button button, bool down);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_key(core_buf_t *out, uint64_t cmd_id, core_str_t qcode, bool down);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_ups(core_buf_t *out, uint64_t cmd_id, const qmp_ups *ups);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_cmd_screendump(core_buf_t *out, uint64_t cmd_id, core_str_t filename);

__attribute__((warn_unused_result)) qmp_codec_rc qmp_parse_line_id(qmp_codec_scratch *scratch, core_str_t line, qmp_message *out_msg, qmp_msg_id *out_id);
__attribute__((warn_unused_result)) qmp_io_rc qmp_port_recv_msg_id(qmp_port port, qmp_msg_buf work, qmp_message *out_msg, qmp_msg_id *out_id);

#endif
