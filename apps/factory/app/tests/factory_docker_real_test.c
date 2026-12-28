#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "apps/factory/container/container.h"

enum { REAL_MOUNTS = 4, ARGV_MAX = 24, WAIT_ROUNDS = 80, WAIT_MS = 100, DRAIN_BYTES = 4096, PATH_BYTES = 256 };

static const char docker_path[] = "/usr/bin/docker";
static char image_ref[] = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static char *inspect_words[] = {"docker", "image", "inspect", "--format", "x", image_ref, NULL};
static char removal_name[64];
static char *removal_words[] = {"docker", "rm", "-f", removal_name, NULL};
static char *const environment[] = {"LANG=C", NULL};
static const char *const true_word[] = {"true"};
static const char *const check_words[] = {"sh", "/work/repo/check.sh"};
static const char planted_key[] = "fake-model-key-0123456789abcdef-not-real";
static const char check_script[] = "[ \"$(id -u)\" != 0 ] || exit 3\n"
                                   "[ ! -e /var/run/docker.sock ] || exit 4\n"
                                   "[ ! -e /run/docker.sock ] || exit 5\n"
                                   "if touch /probe 2> /dev/null; then exit 6; fi\n"
                                   "touch /tmp/probe || exit 7\n"
                                   "[ \"$(cat /run/factory/model.key)\" = fake-model-key-0123456789abcdef-not-real ] || exit 8\n"
                                   "if env | grep -q fake-model-key; then exit 9; fi\n"
                                   "if touch /run/factory/model.key 2> /dev/null; then exit 10; fi\n"
                                   "exit 0\n";
static char clone_root[PATH_BYTES];
static char runs_dir[PATH_BYTES];
static char run_dir[PATH_BYTES];
static char script_path[PATH_BYTES];
static char key_path[PATH_BYTES];
static char way_dir[PATH_BYTES];
static char place_dir[PATH_BYTES];
static char box_dir[PATH_BYTES];
static char hosts_path[PATH_BYTES];
static container_list list;
static char text[CONTAINER_TEXT_BYTES];
static char *child_words[ARGV_MAX];
static char drained[DRAIN_BYTES];

static void drain(pproc_t *proc) {
    size_t count = 0;
    pproc_buffer_t buffer = {drained, sizeof drained};
    (void)pproc_read(proc, PPROC_STDOUT, buffer, &count);
    (void)pproc_read(proc, PPROC_STDERR, buffer, &count);
}

static pproc_rc_t start_wait(pproc_t *proc) {
    for (int round = 0; round < WAIT_ROUNDS; round++) {
        pproc_rc_t result = pproc_start_poll(proc);
        if (result != PPROC_AGAIN) return result;
        (void)poll(NULL, 0, 1);
    }
    return PPROC_ERR;
}

static bool wait_exit(pproc_t *proc, pproc_exit_t *info) {
    for (int round = 0; round < WAIT_ROUNDS; round++) {
        drain(proc);
        pproc_rc_t result = pproc_poll_exit(proc, info);
        if (result == PPROC_OK) return true;
        if (result != PPROC_AGAIN) return false;
        (void)poll(NULL, 0, WAIT_MS);
    }
    return false;
}

static bool run_child(char *const *words, pproc_exit_t *info) {
    pproc_t proc;
    int cwd = open("/", O_RDONLY);
    pproc_start_t spec = {docker_path, words, environment, cwd, {0u, 0u, 0u}};
    bool done = false;
    if (cwd >= 0 && pproc_init_real(&proc)) {
        done = pproc_start(&proc, &spec) == PPROC_OK && start_wait(&proc) == PPROC_OK && wait_exit(&proc, info);
        (void)pproc_close(&proc);
    }
    if (cwd >= 0) (void)close(cwd);
    return done;
}

static bool runtime_ready(void) {
    pproc_exit_t info = {0};
    if (access(docker_path, X_OK) != 0) {
        (void)fprintf(stderr, "factory_docker_real_test: skipped, no container runtime at %s\n", docker_path);
        return false;
    }
    if (!run_child(inspect_words, &info) || info.status != 0 || info.signal_number != 0) {
        (void)fprintf(stderr, "factory_docker_real_test: skipped, no daemon or %s is not pulled\n", image_ref);
        return false;
    }
    return true;
}

static size_t split(char *bytes, size_t len) {
    size_t count = 0;
    size_t start = 0;
    for (size_t index = 0; index < len && count + 1u < ARGV_MAX; index++) {
        if (bytes[index] != '\0') continue;
        child_words[count++] = bytes + start;
        start = index + 1u;
    }
    child_words[count] = NULL;
    return count;
}

static void remove_run(uint64_t run_id, const pproc_exit_t *info) {
    pproc_exit_t removed = {0};
    if (info->status != 0 || info->signal_number != 0) return;
    (void)snprintf(removal_name, sizeof removal_name, "factory-%llu", (unsigned long long)run_id);
    (void)run_child(removal_words, &removed);
}

static void t_a_small_image_runs_by_digest_and_exits_zero(ctest_t *test) {
    container_spec spec = {.docker = docker_path, .prefix = "factory", .image = image_ref, .command = true_word,
                           .memory_bytes = 67108864u, .command_count = 1, .cpu_millis = 1000, .pids = 64};
    pproc_exit_t info = {0};
    size_t len;
    if (!runtime_ready()) {
        CHECK(test, true);
        return;
    }
    CHECK(test, container_run_list(&spec, &list));
    len = container_render(&list, (container_fill){.run_id = (uint64_t)getpid()}, text, sizeof text);
    CHECK(test, len > 0u);
    CHECK_EQ_U64(test, split(text, len), list.count);
    CHECK(test, run_child(child_words, &info));
    CHECK_EQ_I64(test, info.status, 0);
    CHECK_EQ_I64(test, info.signal_number, 0);
    remove_run((uint64_t)getpid(), &info);
}

static bool write_file(const char *path, const char *bytes) {
    FILE *file = fopen(path, "w");
    if (file == NULL) return false;
    (void)fputs(bytes, file);
    return fclose(file) == 0 && chmod(path, 0644) == 0;
}

static bool make_way(void) {
    (void)snprintf(way_dir, sizeof way_dir, "%s/out", clone_root);
    (void)snprintf(place_dir, sizeof place_dir, "%s/out/1", clone_root);
    (void)snprintf(box_dir, sizeof box_dir, "%s/out/1/box", clone_root);
    (void)snprintf(key_path, sizeof key_path, "%s/out/1/box/model.key", clone_root);
    (void)snprintf(hosts_path, sizeof hosts_path, "%s/out/1/box/hosts", clone_root);
    if (mkdir(way_dir, 0755) != 0 || mkdir(place_dir, 0755) != 0 || mkdir(box_dir, 0755) != 0) return false;
    return write_file(key_path, planted_key) && write_file(hosts_path, "127.0.0.1 localhost\n");
}

static bool make_clone(uint64_t run_id) {
    (void)snprintf(clone_root, sizeof clone_root, "/tmp/factory-real-%llu", (unsigned long long)run_id);
    if (mkdir(clone_root, 0755) != 0 || chmod(clone_root, 0755) != 0) return false;
    (void)snprintf(runs_dir, sizeof runs_dir, "%s/runs", clone_root);
    (void)snprintf(run_dir, sizeof run_dir, "%s/%llu", runs_dir, (unsigned long long)run_id);
    (void)snprintf(script_path, sizeof script_path, "%s/check.sh", run_dir);
    if (mkdir(runs_dir, 0755) != 0 || chmod(runs_dir, 0755) != 0) return false;
    if (mkdir(run_dir, 0755) != 0 || chmod(run_dir, 0755) != 0) return false;
    return write_file(script_path, check_script) && make_way();
}

static void remove_clone(void) {
    (void)unlink(script_path);
    (void)unlink(key_path);
    (void)unlink(hosts_path);
    (void)rmdir(box_dir);
    (void)rmdir(place_dir);
    (void)rmdir(way_dir);
    (void)rmdir(run_dir);
    (void)rmdir(runs_dir);
    (void)rmdir(clone_root);
}

static bool holds(const char *bytes, size_t len, const char *needle) {
    size_t most = strlen(needle);
    for (size_t index = 0; index + most <= len; index++) {
        if (memcmp(bytes + index, needle, most) == 0) return true;
    }
    return false;
}

static void t_inside_the_container_the_agent_is_not_root_and_has_no_socket(ctest_t *test) {
    container_mount mounts[REAL_MOUNTS] = {{.source = runs_dir, .target = "/work/repo", .per_run = true},
                                 {.source = key_path, .target = "/run/factory/model.key", .read_only = true},
                                 {.source = box_dir, .target = "/run/factory/out", .read_only = true},
                                 {.source = hosts_path, .target = "/etc/hosts", .read_only = true}};
    container_spec spec = {.docker = docker_path, .prefix = "factory", .image = image_ref, .command = check_words,
                           .mounts = mounts, .memory_bytes = 67108864u, .command_count = 2, .mount_count = REAL_MOUNTS,
                           .cpu_millis = 1000, .pids = 64, .offline = true};
    uint64_t run_id = (uint64_t)getpid();
    pproc_exit_t info = {0};
    size_t len;
    if (!runtime_ready()) {
        CHECK(test, true);
        return;
    }
    CHECK(test, make_clone(run_id));
    CHECK(test, container_run_list(&spec, &list));
    len = container_render(&list, (container_fill){.run_id = run_id}, text, sizeof text);
    CHECK(test, !holds(text, len, planted_key));
    CHECK_EQ_U64(test, split(text, len), list.count);
    CHECK(test, run_child(child_words, &info));
    CHECK_EQ_I64(test, info.status, 0);
    CHECK_EQ_I64(test, info.signal_number, 0);
    remove_run(run_id, &info);
    remove_clone();
}

CTEST_SUITE("factory_docker_real",
            {"a_small_image_runs_by_digest_and_exits_zero", t_a_small_image_runs_by_digest_and_exits_zero},
            {"inside_the_container_the_agent_is_not_root_and_has_no_socket",
             t_inside_the_container_the_agent_is_not_root_and_has_no_socket})
