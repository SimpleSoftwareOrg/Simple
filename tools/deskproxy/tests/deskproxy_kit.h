#ifndef TOOLS_DESKPROXY_TESTS_DESKPROXY_KIT_H
#define TOOLS_DESKPROXY_TESTS_DESKPROXY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/deskproxy/deskproxy.h"

enum {
    DESKPROXY_KIT_OUTPUT = 300000,
    DESKPROXY_KIT_GUEST = 5,
    DESKPROXY_KIT_OUTSIDE = 20,
    DESKPROXY_KIT_LOCAL = 40,
    DESKPROXY_KIT_TRIES = 4
};

typedef struct deskproxy_kit_end {
    const char *input;
    size_t input_length;
    size_t input_used;
    size_t take;
    uint64_t readable_at;
    uint64_t read_pause;
    int64_t last_result;
    bool silent_after;
    uint64_t gone_at;
    char output[DESKPROXY_KIT_OUTPUT];
    size_t output_used;
    size_t accept;
    uint64_t writable_at;
    uint64_t write_pause;
    size_t send_breaks_at;
    uint32_t finished_count;
    uint64_t finished_at;
    size_t other_output_at_finish;
} deskproxy_kit_end;

typedef struct deskproxy_kit_net {
    deskproxy_found found;
    uint32_t resolve_calls;
    char resolved[DESKPROXY_HOST_BYTES + 1];
    int64_t connect_result[DESKPROXY_KIT_TRIES];
    pnet_addr_t connected[DESKPROXY_KIT_TRIES];
    uint16_t ports[DESKPROXY_KIT_TRIES];
    uint32_t connect_calls;
    bool connect_hangs;
    int64_t late_result;
    int64_t socket_result;
    int32_t open_sockets;
    int64_t local_socket;
    int64_t local_result;
    char local_path[PUNIX_PATH_MAX + 1];
    uint32_t local_calls;
} deskproxy_kit_net;

typedef struct deskproxy_kit_world {
    deskproxy_kit_end guest;
    deskproxy_kit_end outside;
    deskproxy_kit_net net;
    uint64_t now;
    uint32_t waits;
    int64_t nonblocking_result;
    int64_t wait_result;
    uint32_t interrupts;
    uint32_t record_count;
    deskproxy_verdict verdict;
    char record_line[DESKPROXY_LINE_BYTES];
    size_t guest_output_at_record;
} deskproxy_kit_world;

deskproxy_kit_world *deskproxy_kit_state(void);
deskproxy_work *deskproxy_kit_work(void);
void deskproxy_kit_reset(const char *hosts);
void deskproxy_kit_input(deskproxy_kit_end *end, const char *text);
void deskproxy_kit_address(const uint8_t *bytes, uint8_t family);
void deskproxy_kit_v4(uint32_t word);
deskproxy_verdict deskproxy_kit_serve(void);
bool deskproxy_kit_said(const deskproxy_kit_end *end, const char *text);
bool deskproxy_kit_refused(const char *line);
bool deskproxy_kit_left_unanswered(const char *line);

#endif
