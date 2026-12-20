#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/io/posix_unix/tests/kit.h"

static void start(ctest_t *test, punix_t *listener, punix_slots_t slots) {
    posix_unix_kit_reset();
    CHECK(test, punix_init(listener, &posix_unix_k_sys, &uk_token, slots));
}

static punix_sys_t table_without(int index) {
    punix_sys_t table = posix_unix_k_sys;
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
    memset((char *)&table + offs[index], 0, sizeof(void *));
    return table;
}

static void t_init_null_args(ctest_t *test) {
    posix_unix_kit_reset();
    punix_t listener;
    int32_t fds[6];
    int wfds[7];
    punix_slots_t slots = {fds, wfds, 6};
    CHECK(test, !punix_init(NULL, &posix_unix_k_sys, &uk_token, slots));
    CHECK(test, !punix_init(&listener, NULL, &uk_token, slots));
    CHECK(test, !punix_init(&listener, &posix_unix_k_sys, &uk_token, (punix_slots_t){NULL, wfds, 6}));
    CHECK(test, !punix_init(&listener, &posix_unix_k_sys, &uk_token, (punix_slots_t){fds, NULL, 6}));
    CHECK(test, !punix_init(&listener, &posix_unix_k_sys, &uk_token, (punix_slots_t){fds, wfds, 0}));
    UKIT_NOSEQ(test);
    CHECK(test, punix_init(&listener, &posix_unix_k_sys, &uk_token, slots));
    CHECK(test, !punix_is_listening(&listener));
    CHECK_EQ_U64(test, punix_max_conn(&listener), 6);
    CHECK(test, sizeof(punix_t) <= 128u);
    CHECK(test, punix_init_real(&listener, slots));
}

static void t_init_max_conn_bounds(ctest_t *test) {
    posix_unix_kit_reset();
    punix_t listener;
    static int32_t max_fds[PUNIX_MAX_CONN];
    static int max_wfds[PUNIX_MAX_CONN + 1u];
    CHECK(test, punix_init(&listener, &posix_unix_k_sys, &uk_token, (punix_slots_t){max_fds, max_wfds, PUNIX_MAX_CONN}));
    CHECK_EQ_U64(test, punix_max_conn(&listener), PUNIX_MAX_CONN);
    CHECK(test, !punix_init(&listener, &posix_unix_k_sys, &uk_token, (punix_slots_t){max_fds, max_wfds, PUNIX_MAX_CONN + 1u}));
}

static void t_init_rejects_incomplete_seam(ctest_t *test) {
    posix_unix_kit_reset();
    punix_t listener;
    int32_t fds[4];
    int wfds[5];
    punix_slots_t slots = {fds, wfds, 4};
    memset(&listener, 0xA5, sizeof listener);
    punix_t before = listener;
    for (int index = 0; index < 17; index++) {
        punix_sys_t bad = table_without(index);
        CHECK(test, !punix_init(&listener, &bad, &uk_token, slots));
        CHECK_EQ_MEM(test, &listener, sizeof listener, &before, sizeof before);
    }
    UKIT_NOSEQ(test);
}

static void t_listen_path_and_mode_validation(ctest_t *test) {
    punix_t listener;
    int32_t fds[4];
    int wfds[5];
    start(test, &listener, (punix_slots_t){fds, wfds, 4});
    CHECK_EQ_I64(test, punix_listen(NULL, "/tmp/a.sock", 0600), PUNIX_ARG);
    CHECK_EQ_I64(test, punix_listen(&listener, NULL, 0600), PUNIX_ARG);
    CHECK_EQ_I64(test, punix_listen(&listener, "", 0600), PUNIX_ARG);
    CHECK_EQ_I64(test, punix_listen(&listener, "rel.sock", 0600), PUNIX_ARG);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/dir/", 0600), PUNIX_ARG);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/a.sock", 01000), PUNIX_ARG);
    char longp[PUNIX_PATH_MAX + 2u];
    memset(longp, 'a', sizeof longp);
    longp[0] = '/';
    longp[PUNIX_PATH_MAX + 1u] = '\0';
    CHECK_EQ_I64(test, punix_listen(&listener, longp, 0600), PUNIX_ARG);
    UKIT_NOSEQ(test);
    CHECK(test, !punix_is_listening(&listener));
}

static void fill_parent_path(char out[PUNIX_PATH_MAX + 1u], size_t parent_len) {
    memset(out, 'd', parent_len);
    out[0] = '/';
    out[parent_len] = '/';
    out[parent_len + 1u] = 's';
    out[parent_len + 2u] = '\0';
}

static void t_listen_stage_path_length_bounds(ctest_t *test) {
    punix_t listener;
    int32_t fds[4];
    int wfds[5];
    start(test, &listener, (punix_slots_t){fds, wfds, 4});
    char path[PUNIX_PATH_MAX + 1u];
    fill_parent_path(path, PUNIX_PATH_MAX - PUNIX_STAGE_EXTRA + 1u);
    CHECK(test, strlen(path) <= PUNIX_PATH_MAX);
    CHECK_EQ_I64(test, punix_listen(&listener, path, 0600), PUNIX_ARG);
    UKIT_NOSEQ(test);
    CHECK(test, !punix_is_listening(&listener));

    fill_parent_path(path, PUNIX_PATH_MAX - PUNIX_STAGE_EXTRA);
    CHECK_EQ_I64(test, punix_listen(&listener, path, 0600), PUNIX_OK);
    CHECK(test, punix_is_listening(&listener));
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void t_listen_private_stage_chmod_rename_sequence(ctest_t *test) {
    punix_t listener;
    int32_t fds[4];
    int wfds[5];
    start(test, &listener, (punix_slots_t){fds, wfds, 4});
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/app/srv.sock", 0600), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_U64(test, (uint64_t)UK.events[2].arg_a, 0700);
    CHECK_EQ_STR(test, UK.events[2].path, UK.events[1].path);
    CHECK_EQ_U64(test, UK.chmod_mode, 0600);
    CHECK_EQ_STR(test, UK.events[7].path2, "/run/app/srv.sock");
    CHECK_EQ_STR(test, UK.events[4].path, UK.events[5].path);
    CHECK_EQ_STR(test, UK.events[5].path, UK.events[7].path);
    CHECK_EQ_I64(test, UK.events[6].arg_b, PUNIX_BACKLOG);
    CHECK_EQ_I64(test, UK.bad_ctx, 0);
    CHECK(test, punix_is_listening(&listener));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/app/srv.sock", 0600), PUNIX_ARG);
}

static void t_listen_refuses_non_socket_without_unlink(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_OTHER);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/reg", 0600), PUNIX_NOTSOCK);
    UKIT_SEQ(test, KU_LSTAT);
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_refuses_live_socket_without_unlink(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, 0);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/live.sock", 0600), PUNIX_INUSE);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, !punix_is_listening(&listener));

    posix_unix_kit_reset();
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)EAGAIN);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/busy.sock", 0600), PUNIX_INUSE);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
}

static void t_listen_replaces_stale_socket_after_refused_connect(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/stale.sock", 0660), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_SOCKET,
             KU_CONNECT, KU_CLOSE, KU_UNLINK, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[6].path, "/tmp/stale.sock");
    CHECK_EQ_STR(test, UK.events[11].path, UK.events[6].path2);
    CHECK(test, strcmp(UK.events[11].path, "/tmp/stale.sock") != 0);
    CHECK_EQ_U64(test, UK.chmod_mode, 0660);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_race_stale_moved_by_other_never_unlinks_live(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    UKIT_SET(rename_move, -(int64_t)ENOENT);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/race2.sock", 0600), PUNIX_INUSE);
    for (size_t index = 0; index < UK.num_events; index++) {
        if (UK.events[index].kind == KU_UNLINK) {
            CHECK(test, strcmp(UK.events[index].path, "/tmp/race2.sock") != 0);
        }
    }
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_swapped_nonsocket_restored_never_unlinked(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_OTHER);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/swap.sock", 0600), PUNIX_NOTSOCK);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_RENAME,
             KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[8].path, UK.events[6].path2);
    CHECK_EQ_STR(test, UK.events[8].path2, "/tmp/swap.sock");
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_swapped_directory_restored_by_fallback(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_OTHER, -(int64_t)ENOENT);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    UKIT_SET(rename, -(int64_t)EPERM);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/dir.sock", 0600), PUNIX_NOTSOCK);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_RENAME,
             KU_LSTAT, KU_RENAME_MOVE, KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[10].path, UK.events[6].path2);
    CHECK_EQ_STR(test, UK.events[10].path2, "/tmp/dir.sock");
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_swapped_live_socket_restored_never_unlinked(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED, 0);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/live2.sock", 0600), PUNIX_INUSE);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_SOCKET,
             KU_CONNECT, KU_CLOSE, KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[11].path, UK.events[6].path2);
    CHECK_EQ_STR(test, UK.events[11].path2, "/tmp/live2.sock");
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_first_probe_enoent_proceeds_to_bind(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ENOENT);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/gone-first.sock", 0600), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD,
             KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_RENAME_MOVE), 0);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_probe_enoent_on_old_proceeds_to_bind(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_SOCK);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED, -(int64_t)ENOENT);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/gone.sock", 0600), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_SOCKET,
             KU_CONNECT, KU_CLOSE, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_RMDIR);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_restore_conflict_preserves_file_in_stage(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(lstat, PUNIX_KIND_SOCK, PUNIX_KIND_OTHER);
    UKIT_SET(connect, -(int64_t)ECONNREFUSED);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/keep.sock", 0600), PUNIX_NET);
    UKIT_SEQ(test, KU_LSTAT, KU_SOCKET, KU_CONNECT, KU_CLOSE, KU_MKDIR, KU_CHMOD, KU_RENAME_MOVE, KU_LSTAT, KU_RENAME,
             KU_LSTAT);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_UNLINK), 0);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_RMDIR), 0);
    CHECK(test, !punix_is_listening(&listener));
}

static void t_listen_failure_cleans_up_stage(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(chmod, 0, -(int64_t)EPERM);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/x.sock", 0600), PUNIX_NET);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_CLOSE, KU_UNLINK, KU_RMDIR);
    CHECK(test, !punix_is_listening(&listener));

    posix_unix_kit_reset();
    UKIT_SET(rename, -(int64_t)EXDEV);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/x.sock", 0600), PUNIX_NET);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_CLOSE,
             KU_UNLINK, KU_RMDIR);
    CHECK(test, !punix_is_listening(&listener));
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

static void check_collision_case(ctest_t *test, punix_t *listener, int64_t second_lstat, punix_rc_t want) {
    posix_unix_kit_reset();
    int64_t seq[2] = {-(int64_t)ENOENT, second_lstat};
    posix_unix_kit_set(&UK.lstat, seq, 2);
    UKIT_SET(rename, -(int64_t)EEXIST);
    CHECK_EQ_I64(test, punix_listen(listener, "/tmp/race.sock", 0600), want);
    CHECK(test, !punix_is_listening(listener));
}

static void t_listen_rename_eexist_rechecks_lstat(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    check_collision_case(test, &listener, PUNIX_KIND_OTHER, PUNIX_NOTSOCK);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN, KU_RENAME, KU_CLOSE,
             KU_UNLINK, KU_RMDIR, KU_LSTAT);
    check_collision_case(test, &listener, PUNIX_KIND_SOCK, PUNIX_INUSE);
    check_collision_case(test, &listener, -(int64_t)ENOENT, PUNIX_NET);
}

static void t_listen_retries_mkdir_past_36_leftovers(ctest_t *test) {
    posix_unix_kit_reset();
    punix_sys_t custom = posix_unix_k_sys;
    custom.mkdir_priv = mkdir_eexist_many;
    UKIT_SET(rmdir, -(int64_t)ENOTEMPTY);
    g_eexist_left = 40;
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&listener, &custom, &uk_token, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/crowded.sock", 0600), PUNIX_OK);
    CHECK_EQ_I64(test, g_eexist_left, 0);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_retries_mkdir_on_eexist(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(mkdir_priv, -(int64_t)EEXIST, 0);
    UKIT_SET(rmdir, -(int64_t)ENOTEMPTY, 0);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/x.sock", 0600), PUNIX_OK);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_MKDIR), 2);
    CHECK(test, strcmp(UK.events[1].path, UK.events[3].path) != 0);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_reuses_empty_leftover_stage_dir(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(mkdir_priv, -(int64_t)EEXIST, 0);
    UKIT_SET(rmdir, 0);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/x.sock", 0600), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_RMDIR, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN,
             KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[1].path, UK.events[2].path);
    CHECK_EQ_STR(test, UK.events[1].path, UK.events[3].path);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_skips_nonempty_leftover_stage_dir(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    UKIT_SET(mkdir_priv, -(int64_t)EEXIST, 0);
    UKIT_SET(rmdir, -(int64_t)ENOTEMPTY, 0);
    CHECK_EQ_I64(test, punix_listen(&listener, "/tmp/x.sock", 0600), PUNIX_OK);
    UKIT_SEQ(test, KU_LSTAT, KU_MKDIR, KU_RMDIR, KU_MKDIR, KU_CHMOD, KU_SOCKET, KU_BIND, KU_CHMOD, KU_LISTEN,
             KU_RENAME, KU_RMDIR);
    CHECK_EQ_STR(test, UK.events[1].path, UK.events[2].path);
    CHECK(test, strcmp(UK.events[1].path, UK.events[3].path) != 0);
    CHECK(test, punix_is_listening(&listener));
}

static void t_listen_skips_stage_matching_target_name(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start(test, &listener, (punix_slots_t){fds, wfds, 2});
    CHECK_EQ_I64(test, punix_listen(&listener, "/a/.56", 0600), PUNIX_OK);
    CHECK_EQ_U64(test, posix_unix_kit_count(KU_MKDIR), 1);
    CHECK(test, strcmp(UK.events[1].path, "/a/.56") != 0);
    CHECK(test, punix_is_listening(&listener));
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
    {"listen_swapped_directory_restored_by_fallback", t_listen_swapped_directory_restored_by_fallback},
    {"listen_swapped_live_socket_restored_never_unlinked", t_listen_swapped_live_socket_restored_never_unlinked},
    {"listen_first_probe_enoent_proceeds_to_bind", t_listen_first_probe_enoent_proceeds_to_bind},
    {"listen_probe_enoent_on_old_proceeds_to_bind", t_listen_probe_enoent_on_old_proceeds_to_bind},
    {"listen_restore_conflict_preserves_file_in_stage", t_listen_restore_conflict_preserves_file_in_stage},
    {"listen_failure_cleans_up_stage", t_listen_failure_cleans_up_stage},
    {"listen_rename_eexist_rechecks_lstat", t_listen_rename_eexist_rechecks_lstat},
    {"listen_retries_mkdir_past_36_leftovers", t_listen_retries_mkdir_past_36_leftovers},
    {"listen_retries_mkdir_on_eexist", t_listen_retries_mkdir_on_eexist},
    {"listen_reuses_empty_leftover_stage_dir", t_listen_reuses_empty_leftover_stage_dir},
    {"listen_skips_nonempty_leftover_stage_dir", t_listen_skips_nonempty_leftover_stage_dir},
    {"listen_skips_stage_matching_target_name", t_listen_skips_stage_matching_target_name})
