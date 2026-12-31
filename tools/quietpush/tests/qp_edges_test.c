#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/quietpush/tests/qp_kit.h"

static qp_kit_room edge_room;
static char edge_status[QP_STATUS_BYTES];
static char edge_path[QP_PATH_BYTES];
static char edge_err[QP_STATUS_BYTES];
static char edge_long[QP_LINE_BYTES + 32];
static const char edge_rules[] = "line alarm\nhost 127[.]0[.]0[.]1\n";

static int32_t run_capture_err(const qp_run_cfg *cfg) {
    int32_t saved, err_fd, code;
    (void)snprintf(edge_path, sizeof edge_path, "%s/stderr", edge_room.root);
    (void)fflush(stderr);
    saved = dup(2);
    err_fd = open(edge_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (saved >= 0 && err_fd >= 0) (void)dup2(err_fd, 2);
    if (err_fd >= 0) (void)close(err_fd);
    code = qp_run(&qp_kit_state, cfg);
    (void)fflush(stderr);
    if (saved >= 0) { (void)dup2(saved, 2); (void)close(saved); }
    (void)qp_kit_read(edge_path, edge_err, sizeof edge_err);
    return code;
}

static void check_stderr_case(ctest_t *test, const qp_run_cfg *cfg, int32_t want_rc) {
    CHECK_EQ_I64(test, run_capture_err(cfg), want_rc);
    CHECK(test, edge_err[0] != '\0');
}

static void test_corrupt_place_and_last(ctest_t *test) {
    static char place_path[QP_PATH_BYTES], last_path[QP_PATH_BYTES], text[64];
    struct stat before, after;
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "corrupt");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, false};
    (void)snprintf(place_path, sizeof place_path, "%s/place", edge_room.home);
    (void)snprintf(last_path, sizeof last_path, "%s/last", edge_room.home);
    qp_kit_append(edge_room.log, "alarm\n", 6);
    qp_kit_write(place_path, "notanumber", 10);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_USAGE);
    CHECK(test, strstr(edge_err, "place") != NULL);
    (void)qp_kit_read(place_path, text, sizeof text);
    CHECK_EQ_STR(test, text, "notanumber");
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 0);
    qp_kit_write(place_path, "00000000000000000000", 20);
    CHECK_EQ_I64(test, stat(place_path, &before), 0);
    qp_kit_write(last_path, "badlast", 7);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_DONE);
    CHECK(test, strstr(edge_err, "last") != NULL);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 1);
    CHECK_EQ_I64(test, stat(place_path, &after), 0);
    CHECK_EQ_U64(test, before.st_ino, after.st_ino);
    qp_kit_clean(&edge_room);
}

static void test_place_that_is_a_pipe(ctest_t *test) {
    static char place_path[QP_PATH_BYTES];
    qp_kit_init(&edge_room, "pipe");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, edge_rules);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_DONE);
    (void)snprintf(place_path, sizeof place_path, "%s/place", edge_room.home);
    CHECK_EQ_I64(test, unlink(place_path), 0);
    CHECK_EQ_I64(test, mkfifo(place_path, 0600), 0);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_USAGE);
    qp_kit_clean(&edge_room);
}

static int32_t run_fsize_zero(const qp_run_cfg *cfg) {
    pid_t pid = fork();
    int32_t status = 0;
    if (pid == 0) {
        struct rlimit lim = {0, 0};
        (void)signal(SIGXFSZ, SIG_IGN);
        (void)setrlimit(RLIMIT_FSIZE, &lim);
        _exit(qp_run(&qp_kit_state, cfg));
    }
    if (pid < 0 || waitpid(pid, &status, 0) != pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void test_unwritable_21b_and_next_cleanup(ctest_t *test) {
    static char place_path[QP_PATH_BYTES], last_path[QP_PATH_BYTES], next_path[QP_PATH_BYTES];
    struct stat info;
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "ro21");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, false};
    (void)snprintf(place_path, sizeof place_path, "%s/place", edge_room.home);
    (void)snprintf(last_path, sizeof last_path, "%s/last", edge_room.home);
    (void)snprintf(next_path, sizeof next_path, "%s/place.next", edge_room.home);
    qp_kit_write(place_path, "+00000000000000000010", 21);
    (void)chmod(place_path, 0400);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_USAGE);
    CHECK(test, stat(next_path, &info) != 0);
    (void)chmod(place_path, 0600);
    qp_kit_write(last_path, "00000000000000000000", 20);
    qp_kit_append(edge_room.log, "note\n", 5);
    CHECK_EQ_I64(test, run_fsize_zero(&cfg), QP_USAGE);
    CHECK(test, stat(next_path, &info) != 0);
    qp_kit_append(edge_room.log, "alarm\n", 6);
    qp_kit_write(last_path, "+00000000000000000000", 21);
    (void)chmod(last_path, 0400);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_USAGE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 0);
    (void)chmod(last_path, 0600);
    qp_kit_clean(&edge_room);
}

static void test_phones_missing_and_empty(ctest_t *test) {
    static char bak_path[QP_PATH_BYTES];
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "phoneserr");
    qp_kit_make_key(&edge_room);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, true};
    (void)snprintf(bak_path, sizeof bak_path, "%s/phones.bak", edge_room.home);
    CHECK_EQ_I64(test, rename(edge_room.phones, bak_path), 0);
    check_stderr_case(test, &cfg, QP_FAILED);
    CHECK(test, strstr(edge_err, "cannot read phones:") != NULL);
    CHECK_EQ_I64(test, rename(bak_path, edge_room.phones), 0);
    (void)chmod(edge_room.phones, 0000);
    check_stderr_case(test, &cfg, QP_FAILED);
    CHECK(test, strstr(edge_err, "Permission denied") != NULL);
    (void)chmod(edge_room.phones, 0700);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, true, QP_KIT_NOW), QP_DONE);
    qp_kit_status(&edge_room, edge_status, sizeof edge_status);
    CHECK(test, strncmp(edge_status, "nobody ", 7) == 0);
    qp_kit_clean(&edge_room);
}

static void test_status_and_lock_reason(ctest_t *test) {
    static char lock_path[QP_PATH_BYTES], next_dir[QP_PATH_BYTES];
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "statlock");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, true};
    (void)snprintf(lock_path, sizeof lock_path, "%s/lock", edge_room.home);
    (void)snprintf(next_dir, sizeof next_dir, "%s/STATUS.next", edge_room.home);
    CHECK_EQ_I64(test, mkdir(next_dir, 0700), 0);
    check_stderr_case(test, &cfg, QP_DONE);
    CHECK(test, strstr(edge_err, "cannot write STATUS:") != NULL);
    (void)rmdir(next_dir);
    (void)chmod(lock_path, 0000);
    check_stderr_case(test, &cfg, QP_USAGE);
    CHECK(test, strstr(edge_err, "cannot lock home:") != NULL);
    (void)chmod(lock_path, 0600);
    qp_kit_clean(&edge_room);
}

static void test_exact_line_crlf_boundary(ctest_t *test) {
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "crlf");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, false};
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_DONE);
    memset(edge_long, 'a', QP_LINE_BYTES);
    memcpy(edge_long + QP_LINE_BYTES, "\r\n", 2);
    qp_kit_append(edge_room.log, edge_long, QP_LINE_BYTES + 2);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 0);
    CHECK_EQ_STR(test, edge_err, "");
    memcpy(edge_long + QP_LINE_BYTES - 5, "alarm\r\n", 7);
    qp_kit_append(edge_room.log, edge_long, QP_LINE_BYTES + 2);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 1);
    CHECK_EQ_STR(test, edge_err, "");
    memset(edge_long, 'a', QP_LINE_BYTES);
    memcpy(edge_long + QP_LINE_BYTES, "\rX\n", 3);
    qp_kit_append(edge_room.log, edge_long, QP_LINE_BYTES + 3);
    cfg.now_s = QP_KIT_NOW + 700;
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 2);
    CHECK(test, strstr(edge_err, "longer than") != NULL);
    qp_kit_clean(&edge_room);
}

static void test_inner_cr_at_the_limit(ctest_t *test) {
    static const char rules[] = "line b$\nhost 127[.]0[.]0[.]1\n";
    qp_kit_init(&edge_room, "innercr");
    qp_kit_make_key(&edge_room);
    qp_kit_phone(&edge_room, "one", NULL);
    qp_kit_write_settings(&edge_room, rules);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_DONE);
    memset(edge_long, 'a', QP_LINE_BYTES);
    memcpy(edge_long + QP_LINE_BYTES - 2, "b\r\r\n", 4);
    qp_kit_append(edge_room.log, edge_long, QP_LINE_BYTES + 2);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 0);
    qp_kit_clean(&edge_room);
}

static pid_t start_lock_holder(const char *lock_path, int32_t ready_fd, int32_t go_fd) {
    pid_t pid = fork();
    if (pid == 0) {
        int32_t lock_fd = open(lock_path, O_RDONLY | O_CREAT, 0400);
        char byte = 'R';
        if (lock_fd < 0 || flock(lock_fd, LOCK_EX | LOCK_NB) != 0) _exit(2);
        (void)write(ready_fd, &byte, 1);
        (void)read(go_fd, &byte, 1);
        (void)close(lock_fd);
        _exit(0);
    }
    return pid;
}

static void write_sync_curl(ctest_t *test, const char *fake, const char *ready, const char *go_path) {
    static char body[QP_WORK_BYTES];
    CHECK_EQ_I64(test, mkfifo(ready, 0600), 0);
    CHECK_EQ_I64(test, mkfifo(go_path, 0600), 0);
    (void)snprintf(body, sizeof body, "#!/bin/sh\nprintf 'R\\n' > '%s'\nread line < '%s'\nprintf '201'\n", ready, go_path);
    qp_kit_write(fake, body, strlen(body));
    (void)chmod(fake, 0755);
}

static bool came(ctest_t *test, int32_t ready_fd) {
    char byte = 0;
    bool good = ready_fd >= 0 && fcntl(ready_fd, F_SETFL, 0) == 0 && read(ready_fd, &byte, 1) == 1;
    CHECK(test, good);
    (void)close(ready_fd);
    return good;
}

static void verify_lock_busy(ctest_t *test, int32_t ready_fd, int32_t go_fd, const char *lock_path) {
    if (!came(test, ready_fd)) return;
    int32_t lock_fd = open(lock_path, O_RDONLY);
    CHECK(test, lock_fd >= 0);
    CHECK(test, flock(lock_fd, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK);
    (void)close(lock_fd);
    CHECK_EQ_I64(test, write(go_fd, "G\n", 2), 2);
}

static void check_qp_holds_ro_lock(ctest_t *test, const char *lock_path) {
    static char fake[QP_PATH_BYTES], ready[QP_PATH_BYTES], go_path[QP_PATH_BYTES];
    int32_t status = 0;
    (void)snprintf(fake, sizeof fake, "%s/ro_curl", edge_room.root);
    (void)snprintf(ready, sizeof ready, "%s/ready.fifo", edge_room.root);
    (void)snprintf(go_path, sizeof go_path, "%s/go.fifo", edge_room.root);
    write_sync_curl(test, fake, ready, go_path);
    qp_kit_phone(&edge_room, "one", NULL);
    int32_t ready_fd = open(ready, O_RDONLY | O_NONBLOCK), held = open(ready, O_WRONLY), go_fd = open(go_path, O_RDWR);
    pid_t child = fork();
    if (child == 0) {
        qp_run_cfg cfg = {edge_room.openssl_bin, fake, edge_room.settings, edge_room.root, QP_KIT_NOW, true};
        _exit(qp_run(&qp_kit_state, &cfg));
    }
    CHECK(test, child > 0 && held >= 0 && go_fd >= 0);
    (void)close(held);
    verify_lock_busy(test, ready_fd, go_fd, lock_path);
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    (void)close(go_fd);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == QP_DONE);
}

static void test_readonly_lock_two_processes(ctest_t *test) {
    static char lock_path[QP_PATH_BYTES];
    int32_t ready_pipe[2], go_pipe[2], status = 0;
    struct stat info;
    char byte = 0;
    qp_kit_init(&edge_room, "rolock");
    qp_kit_make_key(&edge_room);
    qp_kit_write_settings(&edge_room, edge_rules);
    (void)snprintf(lock_path, sizeof lock_path, "%s/lock", edge_room.home);
    CHECK_EQ_I64(test, pipe(ready_pipe), 0);
    CHECK_EQ_I64(test, pipe(go_pipe), 0);
    pid_t holder = start_lock_holder(lock_path, ready_pipe[1], go_pipe[0]);
    (void)close(ready_pipe[1]);
    CHECK(test, holder > 0 && read(ready_pipe[0], &byte, 1) == 1);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, true, QP_KIT_NOW), QP_LOCKED);
    CHECK_EQ_I64(test, write(go_pipe[1], "D", 1), 1);
    CHECK_EQ_I64(test, waitpid(holder, &status, 0), holder);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == 0);
    (void)close(ready_pipe[0]);
    (void)close(go_pipe[0]); (void)close(go_pipe[1]);
    check_qp_holds_ro_lock(test, lock_path);
    CHECK_EQ_I64(test, stat(lock_path, &info), 0);
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0400);
    qp_kit_clean(&edge_room);
}

static void test_follow_checks_phones_at_start(ctest_t *test) {
    qp_run_cfg cfg;
    qp_kit_init(&edge_room, "chkphone");
    qp_kit_make_key(&edge_room);
    qp_kit_write_settings(&edge_room, edge_rules);
    cfg = (qp_run_cfg){edge_room.openssl_bin, edge_room.curl_bin, edge_room.settings, edge_room.root, QP_KIT_NOW, false};
    qp_kit_phone_raw(&edge_room, "dup", "{\"endpoint\":\"https://fcm.googleapis.com/secret-a\",\"endpoint\":\"https://fcm.googleapis.com/secret-b\"}");
    qp_kit_phone_raw(&edge_room, "nul", "{\"endpoint\":\"http://127.0.0.1/box\\u0000x\"}");
    qp_kit_phone(&edge_room, "good", NULL);
    CHECK_EQ_I64(test, run_capture_err(&cfg), QP_DONE);
    CHECK(test, strstr(edge_err, "dup.json") != NULL);
    CHECK(test, strstr(edge_err, "nul.json") != NULL);
    CHECK(test, strstr(edge_err, "secret-a") == NULL && strstr(edge_err, "good.json") == NULL);
    qp_kit_append(edge_room.log, "alarm\n", 6);
    CHECK_EQ_I64(test, qp_kit_run(&edge_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&edge_room), 1);
    qp_kit_clean(&edge_room);
}

CTEST_SUITE("qp_edges",
    {"corrupt_place_and_last", test_corrupt_place_and_last},
    {"place_that_is_a_pipe", test_place_that_is_a_pipe},
    {"unwritable_21b_and_next_cleanup", test_unwritable_21b_and_next_cleanup},
    {"phones_missing_and_empty", test_phones_missing_and_empty},
    {"status_and_lock_reason", test_status_and_lock_reason},
    {"exact_line_crlf_boundary", test_exact_line_crlf_boundary},
    {"inner_cr_at_the_limit", test_inner_cr_at_the_limit},
    {"readonly_lock_two_processes", test_readonly_lock_two_processes},
    {"follow_checks_phones_at_start", test_follow_checks_phones_at_start})
