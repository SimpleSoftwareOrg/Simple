#ifndef APPS_FACTORY_RELAY_TESTS_FACTORY_RELAY_KIT_H
#define APPS_FACTORY_RELAY_TESTS_FACTORY_RELAY_KIT_H

#include "apps/factory/relay/factory_relay.h"

enum {
    FACTORY_RELAY_KIT_DATA = 20000,
    FACTORY_RELAY_KIT_TRACE = 256,
    FACTORY_RELAY_KIT_SLOTS = 64,
    FACTORY_RELAY_KIT_BUSY = 96,
    FACTORY_RELAY_KIT_CLOSED = 128
};

typedef struct factory_relay_kit_end {
    unsigned char input[FACTORY_RELAY_KIT_DATA];
    size_t input_len;
    size_t input_pos;
    unsigned char output[FACTORY_RELAY_KIT_DATA];
    size_t output_len;
    size_t read_chunk;
    size_t write_chunk;
    uint32_t read_eintr;
    uint32_t read_eagain;
    uint32_t write_eintr;
    uint32_t write_eagain;
    uint32_t write_zero;
    int64_t read_error;
    int64_t write_error;
    uint32_t finish_count;
    uint32_t recv_calls;
    uint32_t send_calls;
    bool pending_write;
    bool recv_while_pending;
} factory_relay_kit_end;

typedef struct factory_relay_kit_state {
    factory_relay_world world;
    char trace[FACTORY_RELAY_KIT_TRACE];
    size_t trace_len;
    char stderr_buf[FACTORY_RELAY_KIT_TRACE];
    size_t stderr_len;
    uint8_t bind_ip[4];
    uint16_t bind_port;
    int32_t backlog;
    int32_t listen_fd;
    int32_t unix_fd;
    int32_t devnull_fd;
    int64_t socket_result;
    int64_t reuse_result;
    int64_t bind_result;
    int64_t listen_result;
    int64_t daemon_fork_result;
    int64_t unix_socket_result;
    int64_t unix_connect_result;
    char unix_connect_path[FACTORY_RELAY_KIT_CLOSED];
    int64_t accept_results[FACTORY_RELAY_KIT_SLOTS];
    size_t accept_count;
    size_t accept_pos;
    int64_t conn_fork_results[FACTORY_RELAY_KIT_SLOTS];
    size_t conn_fork_count;
    size_t conn_fork_pos;
    int64_t wait4_results[FACTORY_RELAY_KIT_SLOTS];
    size_t wait4_count;
    size_t wait4_pos;
    uint32_t accept_calls;
    uint32_t conn_fork_calls;
    uint32_t wait4_calls;
    int64_t last_wait4_pid;
    int32_t last_wait4_opts;
    uint32_t fork_calls;
    uint32_t setpgid_calls;
    int64_t setpgid_pid;
    int64_t setpgid_pgid;
    uint32_t open_calls;
    char open_path[FACTORY_RELAY_KIT_SLOTS];
    int32_t open_flags;
    int64_t dup2_targets[8];
    size_t dup2_count;
    int32_t closed_fds[FACTORY_RELAY_KIT_CLOSED];
    size_t closed_count;
    int32_t exits[FACTORY_RELAY_KIT_SLOTS];
    size_t exit_count;
    unsigned char busy_buf[FACTORY_RELAY_KIT_SLOTS][FACTORY_RELAY_KIT_BUSY];
    size_t busy_len[FACTORY_RELAY_KIT_SLOTS];
    factory_relay_kit_end client_end;
    factory_relay_kit_end unix_end;
    uint32_t wait_eintr;
    uint32_t wait_zero;
    int64_t wait_error;
    int32_t last_wait_timeout;
    bool pump_mode;
    bool listener_closed;
    uint32_t listen_wait_calls;
    uint32_t listen_wait_limit;
    int64_t listen_wait_error;
} factory_relay_kit_state;

factory_relay_kit_state *factory_relay_kit_reset(void);
bool factory_relay_kit_closed_fd(const factory_relay_kit_state *state, int32_t target_fd);
void factory_relay_kit_fill(factory_relay_kit_end *end, const unsigned char *data, size_t length);

#endif
