/* Test scaffolding for posix_unix: a scripted seam with an event log. Test code, not product. */
#ifndef POSIX_UNIX_TESTS_KIT_H
#define POSIX_UNIX_TESTS_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_unix/posix_unix.h"

enum {
    KU_SOCKET = 1,
    KU_BIND,
    KU_LISTEN,
    KU_CONNECT,
    KU_LSTAT,
    KU_MKDIR,
    KU_CHMOD,
    KU_RENAME,
    KU_RENAME_MOVE,
    KU_UNLINK,
    KU_RMDIR,
    KU_ACCEPT,
    KU_RECV,
    KU_SEND,
    KU_CLOSE,
    KU_WAIT,
    KU_WAITFD
};

typedef struct ukev_t {
    int kind;
    int64_t a;
    int64_t b;
    char path[PUNIX_PATH_MAX + 1u];
    char path2[PUNIX_PATH_MAX + 1u];
} ukev_t;

#define KU_EV_MAX 128
#define KU_SCRIPT_MAX 16
#define KU_CAP_MAX 512
#define KU_LFD 9
#define KU_WAIT_FDS 16

typedef struct ukscript_t {
    int64_t v[KU_SCRIPT_MAX];
    size_t n;
    size_t calls;
} ukscript_t;

typedef struct ukit_t {
    ukev_t ev[KU_EV_MAX];
    size_t nev;
    int bad_ctx;
    ukscript_t sock, bind, listen, connect, lstat, mkdir_priv, chmod, rename, rename_move, unlink, rmdir;
    ukscript_t accept, recv, send, close, wait, waitfd;
    int wait_fds[KU_WAIT_FDS];
    size_t wait_n;
    int waitfd_write;
    uint32_t chmod_mode;
    unsigned char sent[KU_CAP_MAX];
    size_t nsent;
    unsigned char next_byte;
} ukit_t;

ukit_t *posix_unix_kit_state(void);
int *posix_unix_kit_token_ptr(void);
#define UK (*posix_unix_kit_state())
#define uk_token (*posix_unix_kit_token_ptr())
extern const punix_sys_t posix_unix_k_sys;

void posix_unix_kit_reset(void);
void posix_unix_kit_set(ukscript_t *s, const int64_t *v, size_t n);
size_t posix_unix_kit_count(int kind);
int posix_unix_kit_matches(const int *kinds, size_t n);
size_t ukit_closed(int64_t *out, size_t cap);

#define UKIT_SET(script, ...)                                                 \
    do {                                                                      \
        static const int64_t kv_[] = {__VA_ARGS__};                           \
        posix_unix_kit_set(&UK.script, kv_, sizeof kv_ / sizeof kv_[0]);      \
    } while (0)

#define UKIT_SEQ(t, ...)                                                      \
    do {                                                                      \
        static const int ks_[] = {__VA_ARGS__};                               \
        CHECK((t), posix_unix_kit_matches(ks_, sizeof ks_ / sizeof ks_[0]));  \
    } while (0)

#define UKIT_NOSEQ(t) CHECK_EQ_U64((t), UK.nev, 0)

#endif
