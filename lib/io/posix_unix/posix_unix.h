#ifndef POSIX_UNIX_POSIX_UNIX_H
#define POSIX_UNIX_POSIX_UNIX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    PUNIX_PATH_MAX = 107,
    PUNIX_STAGE_EXTRA = 6,
    PUNIX_MAX_CONN = 31,
    PUNIX_BACKLOG = 4,
    PUNIX_WATCH_LISTENER_BIT = 63
};

#define PUNIX_WATCH_LISTENER ((uint64_t)1u << PUNIX_WATCH_LISTENER_BIT)

enum {
    PUNIX_KIND_SOCK = 1,
    PUNIX_KIND_OTHER = 2
};

typedef struct punix_sys_t {
    int64_t (*socket)(void *ctx);
    int64_t (*bind)(void *ctx, int sock_fd, const char *path);
    int64_t (*listen)(void *ctx, int sock_fd, int backlog);
    int64_t (*connect)(void *ctx, int sock_fd, const char *path);
    int64_t (*lstat_kind)(void *ctx, const char *path);
    int64_t (*mkdir_priv)(void *ctx, const char *path);
    int64_t (*chmod)(void *ctx, const char *path, uint32_t mode);
    int64_t (*rename)(void *ctx, const char *old_path, const char *new_path);
    int64_t (*rename_move)(void *ctx, const char *old_path, const char *new_path);
    int64_t (*unlink)(void *ctx, const char *path);
    int64_t (*rmdir)(void *ctx, const char *path);
    int64_t (*accept)(void *ctx, int sock_fd);
    int64_t (*recv)(void *ctx, int sock_fd, void *buf, size_t cap);
    int64_t (*send)(void *ctx, int sock_fd, const void *buf, size_t len);
    int64_t (*close)(void *ctx, int sock_fd);
    int64_t (*wait_readable)(void *ctx, const int *fds, size_t count, uint32_t timeout_ms);
    int64_t (*wait_fd)(void *ctx, int sock_fd, bool want_write, uint32_t timeout_ms);
} punix_sys_t;

extern const punix_sys_t punix_sys_libc;

typedef enum {
    PUNIX_OK = 0,
    PUNIX_AGAIN,
    PUNIX_NET,
    PUNIX_ARG,
    PUNIX_INUSE,
    PUNIX_NOTSOCK
} punix_rc_t;

typedef enum {
    PUNIX_READABLE = 1,
    PUNIX_WRITABLE = 2
} punix_want_t;

typedef struct punix_t {
    const punix_sys_t *sys;
    void *sys_ctx;
    int32_t lfd;
    int32_t *fd;
    int *wait_fds;
    uint32_t max_conn;
    uint32_t stage_seq;
} punix_t;

typedef struct punix_slots_t {
    int32_t *fds;
    int *wait_fds;
    uint32_t count;
} punix_slots_t;

typedef struct punix_buf_t {
    void *ptr;
    size_t len;
} punix_buf_t;

typedef struct punix_cbuf_t {
    const void *ptr;
    size_t len;
} punix_cbuf_t;

__attribute__((warn_unused_result)) bool punix_init(punix_t *listener, const punix_sys_t *sys, void *sys_ctx, punix_slots_t slots);
__attribute__((warn_unused_result)) bool punix_init_real(punix_t *listener, punix_slots_t slots);
__attribute__((warn_unused_result)) bool punix_is_listening(const punix_t *listener);
__attribute__((warn_unused_result)) bool punix_conn_open(const punix_t *listener, uint32_t conn);
__attribute__((warn_unused_result)) uint32_t punix_max_conn(const punix_t *listener);
__attribute__((warn_unused_result)) punix_rc_t punix_listen(punix_t *listener, const char *path, uint32_t mode);
__attribute__((warn_unused_result)) punix_rc_t punix_accept(punix_t *listener, uint32_t *conn);
__attribute__((warn_unused_result)) punix_rc_t punix_recv(punix_t *listener, uint32_t conn, punix_buf_t buf, size_t *out_len);
__attribute__((warn_unused_result)) punix_rc_t punix_send(punix_t *listener, uint32_t conn, punix_cbuf_t buf, size_t *out_len);
__attribute__((warn_unused_result)) punix_rc_t punix_close_conn(punix_t *listener, uint32_t conn);
void punix_drop_conn(punix_t *listener, uint32_t conn);
__attribute__((warn_unused_result)) punix_rc_t punix_wait(punix_t *listener, uint32_t timeout_ms);
__attribute__((warn_unused_result)) punix_rc_t punix_wait_some(punix_t *listener, uint64_t watch, uint32_t timeout_ms);
__attribute__((warn_unused_result)) punix_rc_t punix_wait_conn(punix_t *listener, uint32_t conn, punix_want_t want, uint32_t timeout_ms);
__attribute__((warn_unused_result)) punix_rc_t punix_close(punix_t *listener);

#endif
