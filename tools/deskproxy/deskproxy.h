#ifndef TOOLS_DESKPROXY_DESKPROXY_H
#define TOOLS_DESKPROXY_DESKPROXY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/posix_net_pair.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    DESKPROXY_HEAD_BYTES = 8192,
    DESKPROXY_HOSTS_MAX = 256,
    DESKPROXY_HOST_BYTES = 128,
    DESKPROXY_HOSTS_FILE_BYTES = 33536,
    DESKPROXY_FLOW_BYTES = 65536,
    DESKPROXY_LINE_BYTES = 256,
    DESKPROXY_LOG_BYTES = 10485760,
    DESKPROXY_LOG_REFUSED_BYTES = 8388608,
    DESKPROXY_HEAD_MS = 10000,
    DESKPROXY_CONNECT_MS = 15000,
    DESKPROXY_ADDRESS_MS = 5000,
    DESKPROXY_IDLE_MS = 300000,
    DESKPROXY_ENDED_MS = 30000,
    DESKPROXY_LEAVE_MS = 1000,
    DESKPROXY_LEAVE_BYTES = 65536,
    DESKPROXY_TLS_PORT = 443,
    DESKPROXY_PLAIN_PORT = 80,
    DESKPROXY_EXIT_OK = 0,
    DESKPROXY_EXIT_USAGE = 2,
    DESKPROXY_EXIT_HOST = 3
};

typedef enum deskproxy_verdict {
    DESKPROXY_ALLOWED = 0,
    DESKPROXY_NO_REQUEST,
    DESKPROXY_SLOW_HEAD,
    DESKPROXY_LONG_HEAD,
    DESKPROXY_BAD_REQUEST,
    DESKPROXY_BAD_NAME,
    DESKPROXY_BAD_HOSTS,
    DESKPROXY_NOT_LISTED,
    DESKPROXY_PLAIN_HTTP,
    DESKPROXY_WRONG_PORT,
    DESKPROXY_NO_ADDRESS,
    DESKPROXY_CLOSED_ADDRESS,
    DESKPROXY_NO_ANSWER
} deskproxy_verdict;

typedef struct deskproxy_host {
    char name[DESKPROXY_HOST_BYTES];
    uint32_t length;
    bool below;
} deskproxy_host;

typedef struct deskproxy_hosts {
    deskproxy_host rows[DESKPROXY_HOSTS_MAX];
    uint32_t count;
} deskproxy_hosts;

typedef struct deskproxy_request {
    core_str_t host;
    uint16_t port;
    bool plain;
} deskproxy_request;

typedef struct deskproxy_options {
    const char *hosts_path;
    const char *log_path;
    const char *test_name;
    const char *test_path;
} deskproxy_options;

typedef struct deskproxy_record {
    core_str_t host;
    uint16_t port;
    deskproxy_verdict verdict;
} deskproxy_record;

typedef struct deskproxy_note {
    void *context;
    void (*write)(void *context, const deskproxy_record *record);
} deskproxy_note;

typedef struct deskproxy_found {
    pnet_addr_t rows[PNET_ADDR_MAX];
    size_t count;
} deskproxy_found;

typedef struct deskproxy_world {
    bool (*resolve)(void *ctx, const char *name, deskproxy_found *out);
    const pnet_sys_t *net;
    const pnet_pair_sys_t *pair;
    const punix_sys_t *local;
    void *ctx;
} deskproxy_world;

typedef struct deskproxy_flow {
    unsigned char bytes[DESKPROXY_FLOW_BYTES];
    size_t start;
    size_t end;
    bool finished;
} deskproxy_flow;

typedef struct deskproxy_work {
    deskproxy_world world;
    deskproxy_hosts hosts;
    deskproxy_options options;
    deskproxy_note note;
    char head[DESKPROXY_HEAD_BYTES];
    size_t head_used;
    size_t head_length;
    deskproxy_flow upward;
    deskproxy_flow downward;
    int32_t guest;
    int32_t outside;
} deskproxy_work;

bool deskproxy_address_open(const pnet_addr_t *address);
bool deskproxy_name_valid(core_str_t name);
bool deskproxy_hosts_read(deskproxy_hosts *hosts, core_str_t text);
bool deskproxy_hosts_allow(const deskproxy_hosts *hosts, core_str_t name);
bool deskproxy_request_read(core_str_t head, deskproxy_request *out);
bool deskproxy_options_read(int32_t count, char **arguments, deskproxy_options *out);
bool deskproxy_resolve(void *ctx, const char *name, deskproxy_found *out);
size_t deskproxy_line_write(const deskproxy_record *record, int64_t utc, char *out, size_t cap);
deskproxy_verdict deskproxy_serve(deskproxy_work *work, int32_t guest);
int32_t deskproxy_start(int32_t count, char **arguments);
int32_t deskproxy_run(int32_t count, char **arguments, int32_t guest);

#endif
