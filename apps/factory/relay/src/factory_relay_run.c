#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/wait.h>

#include "apps/factory/relay/factory_relay.h"

static const char factory_relay_usage[] =
    "usage: factory-relay --port PORT --socket PATH\n";

static const char factory_relay_listen_err[] =
    "factory-relay: listen failed\n";

static const char factory_relay_busy_reply[] =
    "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";

static const uint8_t factory_relay_loopback[4] = {127u, 0u, 0u, 1u};

static void factory_relay_write_err(const factory_relay_world *world, const char *text, size_t len) {
    (void)world->proc->write(world->ctx, 2, text, len);
}

static void factory_relay_send_busy(const factory_relay_world *world, int32_t client_fd) {
    size_t sent = 0u;
    size_t total = sizeof factory_relay_busy_reply - 1u;
    while (sent < total) {
        int64_t put = world->listen->send(world->ctx, client_fd, factory_relay_busy_reply + sent, total - sent);
        if (put == -(int64_t)EINTR) {
            continue;
        }
        if (put <= 0 || (size_t)put > total - sent) {
            return;
        }
        sent += (size_t)put;
    }
}

static int32_t factory_relay_open_listener(const factory_relay_world *world, uint16_t port) {
    int32_t listen_fd = -1;
    if (!pproc_int32_of(world->listen->socket(world->ctx), &listen_fd) || listen_fd < 0) {
        return -1;
    }
    bool ready = world->listen->reuse_addr(world->ctx, listen_fd) == 0;
    ready = ready && world->listen->bind(world->ctx, listen_fd, factory_relay_loopback, port) == 0;
    ready = ready && world->listen->listen(world->ctx, listen_fd, FACTORY_RELAY_BACKLOG) == 0;
    if (!ready) {
        (void)world->listen->close(world->ctx, listen_fd);
        return -1;
    }
    return listen_fd;
}

static void factory_relay_daemon_stdio(const factory_relay_world *world) {
    (void)world->proc->setpgid(world->ctx, 0, 0);
    int64_t null_fd = world->proc->open(world->ctx, "/dev/null", O_RDWR, 0);
    if (null_fd < 0) {
        return;
    }
    (void)world->proc->dup2(world->ctx, null_fd, 0);
    (void)world->proc->dup2(world->ctx, null_fd, 1);
    (void)world->proc->dup2(world->ctx, null_fd, 2);
    if (null_fd > 2) {
        (void)world->proc->close(world->ctx, null_fd);
    }
}

static void factory_relay_reap(const factory_relay_world *world, uint32_t *active) {
    while (true) {
        pproc_wait_t waited = {0, 0u, 0u, 0u};
        int64_t done = world->proc->wait4(world->ctx, -1, WNOHANG, &waited);
        if (done <= 0) {
            return;
        }
        if (*active > 0u) {
            (*active)--;
        }
    }
}

static void factory_relay_handle_client(const factory_relay_world *world, int32_t client_fd, const char *path) {
    int32_t unix_fd = -1;
    if (!pproc_int32_of(world->unix_net->socket(world->ctx), &unix_fd) || unix_fd < 0) {
        factory_relay_send_busy(world, client_fd);
        return;
    }
    if (world->unix_net->connect(world->ctx, unix_fd, path) != 0) {
        (void)world->unix_net->close(world->ctx, unix_fd);
        factory_relay_send_busy(world, client_fd);
        return;
    }
    (void)factory_relay_pump(world, client_fd, unix_fd);
    (void)world->unix_net->close(world->ctx, unix_fd);
}

static void factory_relay_spawn_client(const factory_relay_world *world, int32_t listen_fd,
                                       int32_t client_fd, const factory_relay_options *options) {
    (void)world->listen->close(world->ctx, listen_fd);
    factory_relay_handle_client(world, client_fd, options->socket_path);
    (void)world->listen->close(world->ctx, client_fd);
    (void)world->proc->exit(world->ctx, FACTORY_RELAY_EXIT_OK);
}

static void factory_relay_reject(const factory_relay_world *world, int32_t client_fd) {
    factory_relay_send_busy(world, client_fd);
    (void)world->listen->close(world->ctx, client_fd);
}

static bool factory_relay_fork_client(const factory_relay_world *world, int32_t client_fd, uint32_t *active) {
    int64_t pid = world->proc->fork(world->ctx);
    if (pid == 0) {
        return true;
    }
    if (pid < 0) {
        factory_relay_reject(world, client_fd);
        return false;
    }
    (*active)++;
    (void)world->listen->close(world->ctx, client_fd);
    return false;
}

static void factory_relay_accept_one(const factory_relay_world *world, int32_t listen_fd,
                                     const factory_relay_options *options, uint32_t *active) {
    int32_t client_fd = -1;
    if (!pproc_int32_of(world->listen->accept(world->ctx, listen_fd), &client_fd) || client_fd < 0) {
        return;
    }
    factory_relay_reap(world, active);
    if (*active >= FACTORY_RELAY_MAX_CHILDREN) {
        factory_relay_reject(world, client_fd);
        return;
    }
    if (factory_relay_fork_client(world, client_fd, active)) {
        factory_relay_spawn_client(world, listen_fd, client_fd, options);
    }
}

static void factory_relay_serve(const factory_relay_world *world, int32_t listen_fd,
                                const factory_relay_options *options) {
    uint32_t active = 0u;
    int wait_fds[1] = {listen_fd};
    factory_relay_daemon_stdio(world);
    while (true) {
        factory_relay_reap(world, &active);
        int64_t ready = world->listen->wait_readable(world->ctx, wait_fds, 1u, (uint32_t)INT_MAX);
        if (ready == 0 || ready == -(int64_t)EINTR) {
            continue;
        }
        if (ready < 0) {
            break;
        }
        factory_relay_accept_one(world, listen_fd, options, &active);
    }
    (void)world->listen->close(world->ctx, listen_fd);
    (void)world->proc->exit(world->ctx, FACTORY_RELAY_EXIT_OK);
}

static bool factory_relay_world_ok(const factory_relay_world *world) {
    return world != NULL && world->listen != NULL && world->unix_net != NULL &&
           world->pair != NULL && world->proc != NULL;
}

static int32_t factory_relay_daemonize(const factory_relay_world *world, int32_t listen_fd,
                                       const factory_relay_options *options) {
    int64_t pid = world->proc->fork(world->ctx);
    if (pid < 0) {
        (void)world->listen->close(world->ctx, listen_fd);
        factory_relay_write_err(world, factory_relay_listen_err, sizeof factory_relay_listen_err - 1u);
        return FACTORY_RELAY_EXIT_SOFTWARE;
    }
    if (pid == 0) {
        factory_relay_serve(world, listen_fd, options);
    }
    return FACTORY_RELAY_EXIT_OK;
}

int32_t factory_relay_run(const factory_relay_world *world, int32_t count, char **arguments) {
    if (!factory_relay_world_ok(world)) {
        return FACTORY_RELAY_EXIT_SOFTWARE;
    }
    factory_relay_options options = {0u, NULL};
    if (!factory_relay_parse(count, arguments, &options)) {
        factory_relay_write_err(world, factory_relay_usage, sizeof factory_relay_usage - 1u);
        return FACTORY_RELAY_EXIT_USAGE;
    }
    int32_t listen_fd = factory_relay_open_listener(world, options.port);
    if (listen_fd < 0) {
        factory_relay_write_err(world, factory_relay_listen_err, sizeof factory_relay_listen_err - 1u);
        return FACTORY_RELAY_EXIT_SOFTWARE;
    }
    return factory_relay_daemonize(world, listen_fd, &options);
}

int32_t factory_relay_start(int32_t count, char **arguments) {
    const factory_relay_world world = {
        &plis_sys_libc,
        &punix_sys_libc,
        &pnet_pair_sys_libc,
        &pproc_sys_libc,
        NULL
    };
    return factory_relay_run(&world, count, arguments);
}
