#include <dirent.h>
extern int setenv(const char *name, const char *value, int overwrite);
extern int unsetenv(const char *name);
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/quietpush/tests/qp_kit.h"

static qp_kit_room flow_room;
static char flow_status[QP_STATUS_BYTES];
static char flow_rec[QP_KIT_BUF];
static char flow_path[QP_PATH_BYTES];
static char flow_err[QP_STATUS_BYTES];
static char flow_big[81920];
static char flow_long[QP_LINE_BYTES + 32];
static const char flow_rules[] = "line alarm\nhost 127[.]0[.]0[.]1\n";

static int32_t run_capture_err(const qp_run_cfg *cfg, bool use_main, int argc, char **argv) {
    int32_t saved, err_fd, code;
    (void)snprintf(flow_path, sizeof flow_path, "%s/stderr", flow_room.root);
    (void)fflush(stderr);
    saved = dup(2);
    err_fd = open(flow_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (saved >= 0 && err_fd >= 0) (void)dup2(err_fd, 2);
    if (err_fd >= 0) (void)close(err_fd);
    code = use_main ? qp_main_run(argc, argv, &qp_kit_state) : qp_run(&qp_kit_state, cfg);
    (void)fflush(stderr);
    if (saved >= 0) { (void)dup2(saved, 2); (void)close(saved); }
    (void)qp_kit_read(flow_path, flow_err, sizeof flow_err);
    return code;
}

static void test_one_message_and_headers(ctest_t *test) {
    qp_kit_init(&flow_room, "basic");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    qp_kit_append(flow_room.log, "a note\n", 7);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 0);
    qp_kit_append(flow_room.log, "alarm one\nalarm two\n", 20);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    (void)qp_kit_read(flow_room.rec, flow_rec, sizeof flow_rec);
    CHECK(test, strstr(flow_rec, "REQ /box/one\n") != NULL);
    CHECK(test, strstr(flow_rec, "\r\nTTL: 3600\r\n") != NULL);
    CHECK(test, strstr(flow_rec, "\r\nUrgency: high\r\n") != NULL);
    CHECK(test, strstr(flow_rec, "\r\nContent-Length: 0\r\n") != NULL);
    CHECK(test, strstr(flow_rec, "\r\n\r\n\nEND\n") != NULL);
    CHECK(test, strstr(flow_rec, "vapid t=eyJ0eXAiOiJKV1QiLCJhbGciOiJFUzI1NiJ9.") != NULL);
    CHECK(test, strstr(flow_rec, "alarm") == NULL);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK_EQ_STR(test, flow_status, "ok at=2027-01-15T08:00:00Z phones=1 reached=1\n");
    qp_kit_clean(&flow_room);
}

static void test_rate_limit_and_retry(ctest_t *test) {
    static const int32_t mins[] = {0, 5, 11, 12, 30};
    static const uint32_t want[] = {1, 1, 2, 2, 2};
    size_t idx;
    qp_kit_init(&flow_room, "rate");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    for (idx = 0; idx < 5; idx += 1) {
        if (mins[idx] < 6) qp_kit_append(flow_room.log, "alarm\n", 6);
        CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, (double)(QP_KIT_NOW + 60 * mins[idx])), QP_DONE);
        CHECK_EQ_U64(test, qp_kit_heard(&flow_room), want[idx]);
    }
    qp_kit_append(flow_room.log, "alarm\n", 6);
    qp_kit_set_code(&flow_room, 500);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, (double)(QP_KIT_NOW + 2000)), QP_FAILED);
    qp_kit_set_code(&flow_room, 201);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, (double)(QP_KIT_NOW + 2000)), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 4);
    qp_kit_clean(&flow_room);
}

static void test_one_phone_enough_and_unknown_host(ctest_t *test) {
    qp_kit_init(&flow_room, "enough");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "bad_dir", "https://evil.example/secret-box");
    qp_kit_write_settings(&flow_room, "line x\n");
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strstr(flow_status, "secret-box") == NULL);
    qp_kit_phone_raw(&flow_room, "num", "{\"endpoint\":5}");
    qp_kit_phone(&flow_room, "utf", "https://fcm.googleapis.com/\xc3\xbc" "ber");
    qp_kit_phone(&flow_room, "good", NULL);
    qp_kit_write_settings(&flow_room, "line x\nhost .*\n");
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    qp_kit_clean(&flow_room);
}

static void test_full_disk_and_unwritable_last(ctest_t *test) {
    struct stat before_place, after_place;
    static char place_path[QP_PATH_BYTES];
    static char last_path[QP_PATH_BYTES];
    qp_kit_init(&flow_room, "disk");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    (void)snprintf(place_path, sizeof place_path, "%s/place", flow_room.home);
    (void)snprintf(last_path, sizeof last_path, "%s/last", flow_room.home);
    qp_kit_append(flow_room.log, "alarm\n", 6);
    (void)chmod(last_path, 0400);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_USAGE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 0);
    (void)chmod(last_path, 0600);
    CHECK_EQ_I64(test, stat(place_path, &before_place), 0);
    (void)chmod(flow_room.home, 0500);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_I64(test, stat(place_path, &after_place), 0);
    CHECK_EQ_U64(test, before_place.st_ino, after_place.st_ino);
    CHECK_EQ_I64(test, after_place.st_size, 20);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    (void)chmod(flow_room.home, 0700);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    qp_kit_clean(&flow_room);
}

static void test_gone_nobody_and_unmovable(ctest_t *test) {
    static char gone_path[QP_PATH_BYTES];
    static char url[QP_PATH_BYTES];
    struct stat info;
    qp_kit_init(&flow_room, "gone");
    qp_kit_make_key(&flow_room);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    qp_kit_append(flow_room.log, "alarm\n", 6);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strncmp(flow_status, "nobody ", 7) == 0);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_set_code(&flow_room, 410);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    (void)snprintf(gone_path, sizeof gone_path, "%s/one.gone", flow_room.phones);
    CHECK_EQ_I64(test, stat(gone_path, &info), 0);
    qp_kit_set_code(&flow_room, 201);
    qp_kit_phone(&flow_room, "keep", NULL);
    (void)snprintf(url, sizeof url, "http://127.0.0.1:%u/gone", flow_room.port);
    qp_kit_phone(&flow_room, "left", url);
    qp_kit_append(flow_room.log, "alarm\n", 6);
    (void)chmod(flow_room.phones, 0500);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW + 700), QP_DONE);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW + 700), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 3);
    qp_kit_clean(&flow_room);
}

static void test_big_log_unreadable_and_half_line(ctest_t *test) {
    qp_kit_init(&flow_room, "log");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    qp_kit_append(flow_room.log, "alar", 4);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 0);
    qp_kit_append(flow_room.log, "m\n", 2);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    memset(flow_big, 'x', sizeof flow_big);
    memcpy(flow_big + 32, "\nalarm\n", 7);
    flow_big[sizeof flow_big - 1] = '\n';
    qp_kit_write(flow_room.log, flow_big, sizeof flow_big);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW + 700), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 2);
    (void)chmod(flow_room.log, 0000);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW + 1400), QP_USAGE);
    (void)chmod(flow_room.log, 0600);
    qp_kit_clean(&flow_room);
}

static void test_lock_redirect_glob_and_upper(ctest_t *test) {
    static char url[QP_PATH_BYTES];
    static char curlrc[QP_PATH_BYTES];
    int32_t lock_fd;
    qp_kit_init(&flow_room, "lock");
    qp_kit_make_key(&flow_room);
    (void)snprintf(flow_path, sizeof flow_path, "%s/lock", flow_room.home);
    lock_fd = open(flow_path, O_RDONLY | O_CREAT, 0600);
    CHECK(test, lock_fd >= 0);
    CHECK_EQ_I64(test, flock(lock_fd, LOCK_EX | LOCK_NB), 0);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_LOCKED);
    (void)close(lock_fd);
    (void)snprintf(curlrc, sizeof curlrc, "%s/.curlrc", flow_room.root);
    qp_kit_write(curlrc, "location\n", 9);
    (void)snprintf(url, sizeof url, "http://127.0.0.1:%u/redir", flow_room.port);
    qp_kit_phone(&flow_room, "one", url);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    (void)snprintf(url, sizeof url, "HTTP://127.0.0.1:%u/box/[a]/{b,c}", flow_room.port);
    qp_kit_phone(&flow_room, "one", url);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_DONE);
    (void)qp_kit_read(flow_room.rec, flow_rec, sizeof flow_rec);
    CHECK(test, strstr(flow_rec, "REQ /box/[a]/{b,c}\n") != NULL);
    qp_kit_clean(&flow_room);
}

static void test_dir_phone_and_max_eight(ctest_t *test) {
    char name[16];
    static char dir_phone[QP_PATH_BYTES];
    size_t idx;
    qp_kit_init(&flow_room, "eight");
    qp_kit_make_key(&flow_room);
    qp_kit_write_settings(&flow_room, flow_rules);
    (void)snprintf(dir_phone, sizeof dir_phone, "%s/e.json", flow_room.phones);
    (void)mkdir(dir_phone, 0700);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strstr(flow_status, "IsADirectoryError") != NULL);
    (void)rmdir(dir_phone);
    for (idx = 0; idx < 10; idx += 1) {
        (void)snprintf(name, sizeof name, "p%zu", idx);
        qp_kit_phone(&flow_room, name, NULL);
    }
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 8);
    qp_kit_clean(&flow_room);
}

static void test_missing_key_and_https_argv(ctest_t *test) {
    static char fake_curl[QP_PATH_BYTES], rec_path[QP_PATH_BYTES], script[QP_WORK_BYTES];
    char *newline;
    qp_run_cfg cfg;
    qp_kit_init(&flow_room, "https");
    qp_kit_write_settings(&flow_room, flow_rules);
    qp_kit_phone(&flow_room, "one", NULL);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strstr(flow_status, "openssl cannot use the key") != NULL);
    qp_kit_make_key(&flow_room);
    (void)snprintf(fake_curl, sizeof fake_curl, "%s/fake_curl", flow_room.root);
    (void)snprintf(rec_path, sizeof rec_path, "%s/curl_argv", flow_room.root);
    (void)snprintf(script, sizeof script, "#!/bin/sh\nprintf '%%s\\n' \"$*\" > '%s'\ncat >> '%s'\nprintf '201'\n", rec_path, rec_path);
    qp_kit_write(fake_curl, script, strlen(script));
    (void)chmod(fake_curl, 0755);
    qp_kit_phone(&flow_room, "one", "https://fcm.googleapis.com/secret-tok");
    qp_kit_write_settings(&flow_room, "line alarm\n");
    cfg = (qp_run_cfg){flow_room.openssl_bin, fake_curl, flow_room.settings, flow_room.root, QP_KIT_NOW, true};
    CHECK_EQ_I64(test, qp_run(&qp_kit_state, &cfg), QP_DONE);
    (void)qp_kit_read(rec_path, flow_rec, sizeof flow_rec);
    newline = strchr(flow_rec, '\n');
    CHECK(test, newline != NULL);
    if (newline != NULL) *newline = '\0';
    CHECK(test, strstr(flow_rec, "-q --noproxy * --proto =https -g") != NULL);
    CHECK(test, strstr(flow_rec, "secret-tok") == NULL && strstr(flow_rec, "vapid t=") == NULL);
    if (newline != NULL) CHECK(test, strstr(newline + 1, "url = \"https://fcm.googleapis.com/secret-tok\"") != NULL);
    qp_kit_clean(&flow_room);
}

static void test_http_404_413_429(ctest_t *test) {
    static char gone_path[QP_PATH_BYTES], json_path[QP_PATH_BYTES];
    struct stat info;
    qp_kit_init(&flow_room, "codes");
    qp_kit_make_key(&flow_room);
    qp_kit_write_settings(&flow_room, flow_rules);
    qp_kit_phone(&flow_room, "four", NULL);
    qp_kit_set_code(&flow_room, 413);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strstr(flow_status, "the push service answers 413") != NULL);
    qp_kit_set_code(&flow_room, 429);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    qp_kit_status(&flow_room, flow_status, sizeof flow_status);
    CHECK(test, strstr(flow_status, "the push service answers 429") != NULL);
    (void)snprintf(json_path, sizeof json_path, "%s/four.json", flow_room.phones);
    CHECK_EQ_I64(test, stat(json_path, &info), 0);
    qp_kit_set_code(&flow_room, 404);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW), QP_FAILED);
    (void)snprintf(gone_path, sizeof gone_path, "%s/four.gone", flow_room.phones);
    CHECK_EQ_I64(test, stat(gone_path, &info), 0);
    qp_kit_clean(&flow_room);
}

static void set_proxy_env(bool enable) {
    static const char *const names[] = {"http_proxy", "https_proxy", "all_proxy", "HTTP_PROXY", "ALL_PROXY"};
    size_t idx;
    for (idx = 0; idx < sizeof names / sizeof names[0]; idx += 1) {
        if (enable) (void)setenv(names[idx], "http://127.0.0.1:1", 1);
        else (void)unsetenv(names[idx]);
    }
}

static void test_long_lines_and_proxy(ctest_t *test) {
    qp_run_cfg cfg;
    qp_kit_init(&flow_room, "long");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    memset(flow_long, 'x', 5000);
    memcpy(flow_long + 5000, "alarm\n", 6);
    qp_kit_append(flow_room.log, flow_long, 5006);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 1);
    memset(flow_long, 'x', QP_LINE_BYTES + 16);
    flow_long[QP_LINE_BYTES + 16] = '\n';
    qp_kit_append(flow_room.log, flow_long, QP_LINE_BYTES + 17);
    cfg = (qp_run_cfg){flow_room.openssl_bin, flow_room.curl_bin, flow_room.settings, flow_room.root, QP_KIT_NOW + 700, false};
    CHECK_EQ_I64(test, run_capture_err(&cfg, false, 0, NULL), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 2);
    CHECK(test, flow_err[0] != '\0');
    set_proxy_env(true);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, true, QP_KIT_NOW + 1400), QP_DONE);
    CHECK_EQ_U64(test, qp_kit_heard(&flow_room), 3);
    set_proxy_env(false);
    qp_kit_clean(&flow_room);
}

static void check_stderr_case(ctest_t *test, const qp_run_cfg *cfg, int32_t want_rc) {
    CHECK_EQ_I64(test, run_capture_err(cfg, false, 0, NULL), want_rc);
    CHECK(test, flow_err[0] != '\0');
}

static void test_stderr_io_and_place(ctest_t *test) {
    static char place_path[QP_PATH_BYTES], last_path[QP_PATH_BYTES], place_text[32];
    qp_run_cfg cfg;
    qp_kit_init(&flow_room, "stderrio");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    qp_kit_write_settings(&flow_room, flow_rules);
    cfg = (qp_run_cfg){flow_room.openssl_bin, flow_room.curl_bin, flow_room.settings, flow_room.root, QP_KIT_NOW, false};
    (void)snprintf(place_path, sizeof place_path, "%s/place", flow_room.home);
    (void)snprintf(last_path, sizeof last_path, "%s/last", flow_room.home);
    qp_kit_write(flow_room.log, "0123456789\n", 11);
    qp_kit_write(place_path, "+00000000000000000001", 21);
    CHECK_EQ_I64(test, qp_kit_run(&flow_room, false, QP_KIT_NOW), QP_DONE);
    (void)qp_kit_read(place_path, place_text, sizeof place_text);
    CHECK_EQ_STR(test, place_text, "00000000000000000011");
    (void)chmod(place_path, 0400); check_stderr_case(test, &cfg, QP_USAGE); (void)chmod(place_path, 0600);
    qp_kit_append(flow_room.log, "alarm\n", 6);
    (void)chmod(last_path, 0400); check_stderr_case(test, &cfg, QP_USAGE); (void)chmod(last_path, 0600);
    (void)chmod(flow_room.log, 0000); check_stderr_case(test, &cfg, QP_USAGE); (void)chmod(flow_room.log, 0600);
    qp_kit_set_code(&flow_room, 500); check_stderr_case(test, &cfg, QP_FAILED);
    qp_kit_clean(&flow_room);
}

static void test_stderr_settings_and_home(ctest_t *test) {
    static char bad_cfg[QP_PATH_BYTES], big_home[QP_PATH_BYTES];
    qp_run_cfg cfg;
    qp_kit_init(&flow_room, "stderrcfg");
    cfg = (qp_run_cfg){flow_room.openssl_bin, flow_room.curl_bin, bad_cfg, flow_room.root, QP_KIT_NOW, false};
    (void)snprintf(bad_cfg, sizeof bad_cfg, "%s/bad", flow_room.root);
    check_stderr_case(test, &cfg, QP_USAGE);
    qp_kit_write(bad_cfg, "home ~/sub\ncontact https://example.org\nline a\n", 46);
    memset(big_home, 'h', QP_PATH_BYTES - 2);
    big_home[QP_PATH_BYTES - 2] = '\0';
    cfg.home_env = big_home;
    check_stderr_case(test, &cfg, QP_USAGE);
    (void)snprintf(bad_cfg, sizeof bad_cfg, "%s/file_home", flow_room.root);
    qp_kit_write(bad_cfg, "x", 1);
    (void)snprintf(flow_big, sizeof flow_big, "home %s\ncontact https://example.org\nline a\n", bad_cfg);
    qp_kit_write(flow_room.settings, flow_big, strlen(flow_big));
    cfg.settings_path = flow_room.settings;
    cfg.home_env = flow_room.root;
    check_stderr_case(test, &cfg, QP_USAGE);
    (void)snprintf(flow_big, sizeof flow_big, "home %s\ncontact https://example.org\nline a\n", flow_room.home);
    qp_kit_write(flow_room.settings, flow_big, strlen(flow_big));
    check_stderr_case(test, &cfg, QP_USAGE);
    qp_kit_clean(&flow_room);
}

static int32_t run_main_child(int argc, char **argv, const char *now_val) {
    pid_t pid = fork();
    int32_t status = 0;
    if (pid == 0) {
        if (now_val != NULL) (void)setenv("QUIETPUSH_NOW", now_val, 1);
        else (void)unsetenv("QUIETPUSH_NOW");
        _exit(run_capture_err(NULL, true, argc, argv));
    }
    if (pid < 0 || waitpid(pid, &status, 0) != pid) return -1;
    (void)snprintf(flow_path, sizeof flow_path, "%s/stderr", flow_room.root);
    (void)qp_kit_read(flow_path, flow_err, sizeof flow_err);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void test_main_now_and_umask(ctest_t *test) {
    static char prog[] = "quietpush", mode[] = "follow", one_arg[] = "bad";
    char *good_argv[] = {prog, mode, flow_room.settings, NULL};
    char *bad_argv[] = {prog, one_arg, NULL};
    struct stat info;
    qp_kit_init(&flow_room, "main");
    qp_kit_make_key(&flow_room);
    qp_kit_phone(&flow_room, "one", NULL);
    (void)setenv("PATH", flow_room.root, 1);
    qp_kit_write_settings(&flow_room, flow_rules);
    CHECK_EQ_I64(test, run_main_child(2, bad_argv, "1800000000"), QP_USAGE);
    CHECK(test, strstr(flow_err, "usage:") != NULL);
    CHECK_EQ_I64(test, run_main_child(3, good_argv, "1e30"), QP_USAGE);
    CHECK(test, strstr(flow_err, "QUIETPUSH_NOW") != NULL);
    CHECK_EQ_I64(test, run_main_child(3, good_argv, "9223372036854775800"), QP_USAGE);
    CHECK(test, strstr(flow_err, "QUIETPUSH_NOW") != NULL);
    CHECK_EQ_I64(test, run_main_child(3, good_argv, "1800000000"), QP_DONE);
    qp_kit_append(flow_room.log, "alarm\n", 6);
    CHECK_EQ_I64(test, run_main_child(3, good_argv, "1800000000"), QP_DONE);
    (void)snprintf(flow_path, sizeof flow_path, "%s/STATUS", flow_room.home);
    CHECK_EQ_I64(test, stat(flow_path, &info), 0);
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0600);
    (void)snprintf(flow_path, sizeof flow_path, "%s/last", flow_room.home);
    CHECK_EQ_I64(test, stat(flow_path, &info), 0);
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0600);
    (void)snprintf(flow_path, sizeof flow_path, "%s/place", flow_room.home);
    CHECK_EQ_I64(test, stat(flow_path, &info), 0);
    CHECK_EQ_U64(test, (uint64_t)(info.st_mode & 0777), 0600);
    qp_kit_clean(&flow_room);
}

CTEST_SUITE("qp_flow",
    {"one_message_and_headers", test_one_message_and_headers},
    {"rate_limit_and_retry", test_rate_limit_and_retry},
    {"one_phone_enough_and_unknown_host", test_one_phone_enough_and_unknown_host},
    {"full_disk_and_unwritable_last", test_full_disk_and_unwritable_last},
    {"gone_nobody_and_unmovable", test_gone_nobody_and_unmovable},
    {"big_log_unreadable_and_half_line", test_big_log_unreadable_and_half_line},
    {"lock_redirect_glob_and_upper", test_lock_redirect_glob_and_upper},
    {"dir_phone_and_max_eight", test_dir_phone_and_max_eight},
    {"missing_key_and_https_argv", test_missing_key_and_https_argv},
    {"http_404_413_429", test_http_404_413_429},
    {"long_lines_and_proxy", test_long_lines_and_proxy},
    {"stderr_io_and_place", test_stderr_io_and_place},
    {"stderr_settings_and_home", test_stderr_settings_and_home},
    {"main_now_and_umask", test_main_now_and_umask})
