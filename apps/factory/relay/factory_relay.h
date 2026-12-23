#ifndef APPS_FACTORY_RELAY_FACTORY_RELAY_H
#define APPS_FACTORY_RELAY_FACTORY_RELAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_listen/posix_listen.h"
#include "lib/io/posix_net/posix_net_pair.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    FACTORY_RELAY_BUF_BYTES = 16384,
    FACTORY_RELAY_BACKLOG = 64,
    FACTORY_RELAY_MAX_CHILDREN = 40,
    FACTORY_RELAY_PATH_MAX = 107,
    FACTORY_RELAY_PORT_MAX = 65535,
    FACTORY_RELAY_EXIT_OK = 0,
    FACTORY_RELAY_EXIT_USAGE = 64,
    FACTORY_RELAY_EXIT_SOFTWARE = 70
};

typedef struct factory_relay_options {
    uint16_t port;
    const char *socket_path;
} factory_relay_options;

typedef struct factory_relay_world {
    const plis_sys_t *listen;
    const punix_sys_t *unix_net;
    const pnet_pair_sys_t *pair;
    const pproc_sys_t *proc;
    void *ctx;
} factory_relay_world;

bool factory_relay_parse(int32_t count, char **arguments, factory_relay_options *out);
bool factory_relay_pump(const factory_relay_world *world, int32_t client_fd, int32_t unix_fd);
int32_t factory_relay_run(const factory_relay_world *world, int32_t count, char **arguments);
int32_t factory_relay_start(int32_t count, char **arguments);

#endif
