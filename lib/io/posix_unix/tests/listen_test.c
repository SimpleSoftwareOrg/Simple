/* posix_unix: init, listen (mode, path validation, stale/live/non-socket), close over scripted seam. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/io/posix_unix/tests/kit.h"

static void start(ctest_t *t, punix_t *p, punix_slots_t slots) {
    posix_unix_kit_reset();
    CHECK(t, punix_init(p, &posix_unix_k_sys, &uk_token, slots));
}

static punix_sys_t table_without(int i) {
    punix_sys_t s = posix_unix_k_sys;
    size_t offs[17] = {
        offsetof(punix_sys_t, socket),        offsetof(punix_sys_t, bind),
        offsetof(punix_sys_t, listen),        offsetof(punix_sys_t, connect),
        offsetof(punix_sys_t, lstat_kind),    offsetof(punix_sys_t, mkdir_priv),
        offsetof(punix_sys_t, chmod),         offsetof(punix_sys_t, rename),
        offsetof(punix_sys_t, rename_move),   offsetof(punix_sys_t, unlink),
        offsetof(punix_sys_t, rmdir),         offsetof(punix_sys_t, accept),
        offsetof(punix_sys_t, recv),          offsetof(punix_sys_t, send),
        offsetof(punix_sys_t, close),         offsetof(punix_sys_t, wait_readable),
        offsetof(punix_sys_t, wait_fd),
    };
    memset((char *)&s + offs[i], 0, sizeof(void *));
    return s;
}

static void t_init_null_args(ctest_t *t) {
    posix_unix_kit_reset();
    punix_t p;
    int32_t fds[6];
    int wfds[7];
    punix_slots_t sl = {fds, wfds, 6};
    CHECK(t, !punix_init(NULL, &posix_unix_k_sys, &uk_token, sl));
    CHECK(t, !punix_init(&p, NULL, &uk_token, sl));
    CHECK(t, !punix_init(&p, &posix_unix_k_sys, &uk_token, (punix_slots_t){NULL, wfds, 6}));
    CHECK(t, !punix_init(&p, &posix_unix_k_sys, &uk_token, (punix_slots_t){fds, NULL, 6}));
    CHECK(t, !punix_init(&p, &posix_unix_k_sys, &uk_token, (punix_slots_t){fds, wfds, 0}));
    UKIT_NOSEQ(t);
    CHECK(t, punix_init(&p, &posix_unix_k_sys, &uk_token, sl));
    CHECK(t, !punix_is_listening(&p));
    CHECK_EQ_U64(t, punix_max_conn(&p), 6);
    CHECK(t, sizeof(punix_t) <= 128u);
    CHECK(t, punix_init_real(&p, sl));
}

static void t_init_max_conn_bounds(ctest_t *t) {
    posix_unix_kit_reset();
    punix_t p;
    static int32_t max_fds[PUNIX_MAX_CONN];
    static int max_wfds[PUNIX_MAX_CONN + 1u];
    CHECK(t, punix_init(&p, &posix_unix_k_sys, &uk_token, (punix_slots_t){max_fds, max_wfds, PUNIX_MAX_CONN}));
    CHECK_EQ_U64(t, punix_max_conn(&p), PUNIX_MAX_CONN);
    CHECK(t, !punix_init(&p, &posix_unix_k_sys, &uk_token, (punix_slots_t){max_fds, max_wfds, PUNIX_MAX_CONN + 1u}));
}

static void t_init_rejects_incomplete_seam(ctest_t *t) {
    posix_unix_kit_reset();
    punix_t p;
    int32_t fds[4];
    int wfds[5];
    punix_slots_t sl = {fds, wfds, 4};
    memset(&p, 0xA5, sizeof p);
    punix_t before = p;
    for (int i = 0; i < 17; i++) {
        punix_sys_t bad = table_without(i);
        CHECK(t, !punix_init(&p, &bad, &uk_token, sl));
        CHECK_EQ_MEM(t, &p, sizeof p, &before, sizeof before);
    }
    UKIT_NOSEQ(t);
}

static void t_listen_path_and_mode_validation(ctest_t *t) {
    punix_t p;
    int32_t fds[4];
    int wfds[5];
    start(t, &p, (punix_slots_t){fds, wfds, 4});
    CHECK_EQ_I64(t, punix_listen(NULL, "/tmp/a.sock", 0600), PUNIX_ARG);
    CHECK_EQ_I64(t, punix_listen(&p, NULL, 0600), PUNIX_ARG);
    CHECK_EQ_I64(t, punix_listen(&p, "", 0600), PUNIX_ARG);
    CHECK_EQ_I64(t, punix_listen(&p, "rel.sock", 0600), PUNIX_ARG);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/dir/", 0600), PUNIX_ARG);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/a.sock", 01000), PUNIX_ARG);
    char longp[PUNIX_PATH_MAX + 2u];
    memset(longp, 'a', sizeof longp);
    longp[0] = '/';
    longp[PUNIX_PATH_MAX + 1u] = '\0';
    CHECK_EQ_I64(t, punix_listen(&p, longp, 0600), PUNIX_ARG);
    UKIT_NOSEQ(t);
    CHECK(t, !punix_is_listening(&p));
}

static void fill_parent_path(char out[PUNIX_PATH_MAX + 1u], size_t parent_len) {
    memset(out, 'd', parent_len);
    out[0] = '/';
    out[parent_len] = '/';
    out[parent_len + 1u] = 's';
    out[parent_len + 2u] = '\0';
}

static void t_listen_stage_path_length_bounds(ctest_t *t) {
    punix_t p;
    int32_t fds[4];
    int wfds[5];
    start(t, &p, (punix_slots_t){fds, wfds, 4});
    char path[PUNIX_PATH_MAX + 1u];
    fill_parent_path(path, PUNIX_PATH_MAX - PUNIX_STAGE_EXTRA + 1u);
    CHECK(t, strlen(path) <= PUNIX_PATH_MAX);
    CHECK_EQ_I64(t, punix_listen(&p, path, 0600), PUNIX_ARG);
    UKIT_NOSEQ(t);
    CHECK(t, !punix_is_listening(&p));

    fill_parent_path(path, PUNIX_PATH_MAX - PUNIX_STAGE_EXTRA);
    CHECK_EQ_I64(t, punix_listen(&p, path, 0600), PUNIX_OK);
    CHECK(t, punix_is_listening(&p));
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

static void t_listen_private_stage_chmod_rename_sequence(ctest_t *t) {
    punix_t p;
    int32_t fds[4];
    int wfds[5];
    start(t, &p, (punix_slots_t){fds, wfds, 4});
    CHECK_EQ_I64(t, punix_listen(&p, "/run/app/srv.sock", 0600), PUNIX_OK);
    UKIT_SEQ(t, KU_LSTAT, KU_MKDIR, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_U64(t, UK.chmod_mode, 0600);
    CHECK_EQ_STR(t, UK.ev[6].path2, "/run/app/srv.sock");
    CHECK_EQ_STR(t, UK.ev[3].path, UK.ev[4].path);
    CHECK_EQ_STR(t, UK.ev[4].path, UK.ev[6].path);
    CHECK_EQ_I64(t, UK.ev[5].b, PUNIX_BACKLOG);
    CHECK_EQ_I64(t, UK.bad_ctx, 0);
    CHECK(t, punix_is_listening(&p));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/app/srv.sock", 0600), PUNIX_ARG);
}

static void t_listen_refuses_non_socket_without_unlink(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_OTHER);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/reg", 0600), PUNIX_NOTSOCK);
    UKIT_SEQ(t, KU_LSTAT);
    CHECK(t, !punix_is_listening(&p));
}

static void t_listen_refuses_live_socket_without_unlink(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, 0);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/live.sock", 0600), PUNIX_INUSE);
    UKIT_SEQ(t, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE);
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(t, !punix_is_listening(&p));

    posix_unix_kit_reset();
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)EAGAIN);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/busy.sock", 0600), PUNIX_INUSE);
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_UNLINK), 0);
}

static void t_listen_replaces_stale_socket_after_refused_connect(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/stale.sock", 0660), PUNIX_OK);
    UKIT_SEQ(t, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_RENAME_MOVE, KU_LSTAT, KU_SOCKET, KU_CONNECT,
             KU_CLOSE, KU_UNLINK, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(t, UK.ev[5].path, "/tmp/stale.sock");
    CHECK_EQ_STR(t, UK.ev[10].path, UK.ev[5].path2);
    CHECK(t, strcmp(UK.ev[10].path, "/tmp/stale.sock") != 0);
    CHECK_EQ_U64(t, UK.chmod_mode, 0660);
    CHECK(t, punix_is_listening(&p));
}

static void t_listen_race_stale_moved_by_other_never_unlinks_live(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    UKIT_SET(rename_move, -(int64_t)ENOENT);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/race2.sock", 0600), PUNIX_INUSE);
    for (size_t i = 0; i < UK.nev; i++) {
        if (UK.ev[i].kind == KU_UNLINK) {
            CHECK(t, strcmp(UK.ev[i].path, "/tmp/race2.sock") != 0);
        }
    }
    CHECK(t, !punix_is_listening(&p));
}

static void t_listen_swapped_nonsocket_restored_never_unlinked(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_OTHER);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/swap.sock", 0600), PUNIX_NOTSOCK);
    UKIT_SEQ(t, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_RENAME_MOVE, KU_LSTAT, KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(t, UK.ev[7].path, UK.ev[5].path2);
    CHECK_EQ_STR(t, UK.ev[7].path2, "/tmp/swap.sock");
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(t, !punix_is_listening(&p));
}

static void t_listen_swapped_live_socket_restored_never_unlinked(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED, 0);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/live2.sock", 0600), PUNIX_INUSE);
    UKIT_SEQ(t, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_RENAME_MOVE, KU_LSTAT, KU_SOCKET, KU_CONNECT,
             KU_CLOSE, KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(t, UK.ev[10].path, UK.ev[5].path2);
    CHECK_EQ_STR(t, UK.ev[10].path2, "/tmp/live2.sock");
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(t, !punix_is_listening(&p));
}

static void t_listen_restore_conflict_preserves_file_in_stage(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_OTHER);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/keep.sock", 0600), PUNIX_NET);
    UKIT_SEQ(t, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_RENAME_MOVE, KU_LSTAT, KU_RENAME);
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_RMDIR), 0);
    CHECK(t, !punix_is_listening(&p));
}

static void t_listen_failure_cleans_up_stage(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(chmod, -(int64_t)EPERM);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/x.sock", 0600), PUNIX_NET);
    UKIT_SEQ(t, KU_LSTAT, KU_MKDIR, KU_SOCKET, KU_BIND, KU_CHMOD, KU_CLOSE, KU_UNLINK, KU_RMDIR);
    CHECK(t, !punix_is_listening(&p));

    posix_unix_kit_reset();
    UKIT_SET(rename, -(int64_t)EXDEV);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/x.sock", 0600), PUNIX_NET);
    UKIT_SEQ(t, KU_LSTAT, KU_MKDIR, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_CLOSE, KU_UNLINK, KU_RMDIR);
    CHECK(t, !punix_is_listening(&p));
}

static int g_eexist_left;

static int64_t mkdir_eexist_many(void *ctx, const char *path) {
    (void)ctx;
    (void)path;
    if (g_eexist_left > 0) {
        g_eexist_left--;
        return -(int64_t)EEXIST;
    }
    return 0;
}

static void check_collision_case(ctest_t *t, punix_t *p, int64_t second_lstat, punix_rc_t want) {
    posix_unix_kit_reset();
    int64_t seq[2] = {-(int64_t)ENOENT, second_lstat};
    posix_unix_kit_set(&UK.lstat, seq, 2);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(t, punix_listen(p, "/tmp/race.sock", 0600), want);
    CHECK(t, !punix_is_listening(p));
}

static void t_listen_rename_eexist_rechecks_lstat(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    check_collision_case(t, &p, PUNIX_KIND_OTHER, PUNIX_NOTSOCK);
    UKIT_SEQ(t, KU_LSTAT, KU_MKDIR, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_CLOSE, KU_UNLINK, KU_RMDIR,
             KU_LSTAT);
    check_collision_case(t, &p, PUNIX_KIND_SOCK, PUNIX_INUSE);
    check_collision_case(t, &p, -(int64_t)ENOENT, PUNIX_NET);
}

static void t_listen_retries_mkdir_past_36_leftovers(ctest_t *t) {
    posix_unix_kit_reset();
    punix_sys_t custom = posix_unix_k_sys;
    custom.mkdir_priv = mkdir_eexist_many;
    g_eexist_left = 40;
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&p, &custom, &uk_token, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/crowded.sock", 0600), PUNIX_OK);
    CHECK_EQ_I64(t, g_eexist_left, 0);
    CHECK(t, punix_is_listening(&p));
}

static void t_listen_retries_mkdir_on_eexist(ctest_t *t) {
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    start(t, &p, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(mkdir_priv, -(int64_t)EEXIST, 0);
    CHECK_EQ_I64(t, punix_listen(&p, "/tmp/x.sock", 0600), PUNIX_OK);
    CHECK_EQ_U64(t, posix_unix_kit_count(KU_MKDIR), 2);
    CHECK(t, strcmp(UK.ev[1].path, UK.ev[2].path) != 0);
    CHECK(t, punix_is_listening(&p));
}

CTEST_SUITE("posix_unix_listen",
    {"init_null_args", t_init_null_args},
    {"init_max_conn_bounds", t_init_max_conn_bounds},
    {"init_rejects_incomplete_seam", t_init_rejects_incomplete_seam},
    {"listen_path_and_mode_validation", t_listen_path_and_mode_validation},
    {"listen_stage_path_length_bounds", t_listen_stage_path_length_bounds},
    {"listen_private_stage_chmod_rename_sequence", t_listen_private_stage_chmod_rename_sequence},
    {"listen_refuses_non_socket_without_unlink", t_listen_refuses_non_socket_without_unlink},
    {"listen_refuses_live_socket_without_unlink", t_listen_refuses_live_socket_without_unlink},
    {"listen_replaces_stale_socket_after_refused_connect", t_listen_replaces_stale_socket_after_refused_connect},
    {"listen_race_stale_moved_by_other_never_unlinks_live", t_listen_race_stale_moved_by_other_never_unlinks_live},
    {"listen_swapped_nonsocket_restored_never_unlinked", t_listen_swapped_nonsocket_restored_never_unlinked},
    {"listen_swapped_live_socket_restored_never_unlinked", t_listen_swapped_live_socket_restored_never_unlinked},
    {"listen_restore_conflict_preserves_file_in_stage", t_listen_restore_conflict_preserves_file_in_stage},
    {"listen_failure_cleans_up_stage", t_listen_failure_cleans_up_stage},
    {"listen_rename_eexist_rechecks_lstat", t_listen_rename_eexist_rechecks_lstat},
    {"listen_retries_mkdir_past_36_leftovers", t_listen_retries_mkdir_past_36_leftovers},
    {"listen_retries_mkdir_on_eexist", t_listen_retries_mkdir_on_eexist})
