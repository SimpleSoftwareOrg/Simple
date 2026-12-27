#include "lib/drv/boxrun/tests/runkit.h"

#include <errno.h>
#include <fcntl.h>
#include <asm/unistd.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/drv/boxrun/boxrun.h"
#include "lib/fmt/boxorder/boxorder.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { RUNKIT_NAME = 64, RUNKIT_STEP_US = 2000, RUNKIT_MS = 1000, RUNKIT_OWNER_ONLY = 0700, RUNKIT_DECIMAL = 10, RUNKIT_NOBODY = 99, RUNKIT_FAR_FD = 40 };

extern long syscall(long number, ...);

static runkit kit;

static uint64_t kit_microseconds(void) {
    int64_t seconds = 0;
    int64_t rest_ns = 0;
    (void)posix_clock_sys_libc.gettime(NULL, POSIX_CLOCK_MONOTONIC, &seconds, &rest_ns);
    return (uint64_t)seconds * RUNKIT_MS * RUNKIT_MS + (uint64_t)rest_ns / RUNKIT_MS;
}

uint64_t runkit_time(void) {
    return kit_microseconds() / RUNKIT_MS;
}

void runkit_pause(uint32_t microseconds) {
    uint64_t until = kit_microseconds() + microseconds;
    (void)poll(NULL, 0, (int32_t)(microseconds / RUNKIT_MS));
    while (kit_microseconds() < until) {
        continue;
    }
}

int64_t runkit_kill(pid_t process, int32_t signal_number) {
    return pproc_sys_libc.kill(NULL, process, signal_number);
}

static const char *kit_path(const char *name) {
    static char path[RUNKIT_PATH + RUNKIT_NAME];
    (void)snprintf(path, sizeof path, "%s/%s", kit.folder, name);
    return path;
}

static const char *kit_name(const char *word, const char *ending) {
    static char name[RUNKIT_NAME];
    (void)snprintf(name, sizeof name, "%s.%s", word, ending);
    return name;
}

runkit *runkit_begin(ctest_t *test) {
    const char *own = getenv("TMPDIR");
    CHECK(test, own != NULL && snprintf(kit.folder, sizeof kit.folder, "%s/box", own) < RUNKIT_PATH);
    CHECK_EQ_I64(test, mkdir(kit.folder, RUNKIT_OWNER_ONLY), 0);
    CHECK_EQ_I64(test, prctl(PR_SET_CHILD_SUBREAPER, 1), 0);
    return &kit;
}

void runkit_finish(ctest_t *test) {
    CHECK(test, runkit_all_gone());
}

void runkit_put(ctest_t *test, const char *name, const void *bytes, size_t count) {
    FILE *file = fopen(kit_path(name), "wb");
    CHECK(test, file != NULL && fwrite(bytes, 1, count, file) == count);
    if (file != NULL) {
        (void)fclose(file);
    }
}

void runkit_put_number(ctest_t *test, const char *name, uint64_t number) {
    char text[RUNKIT_NAME];
    int32_t count = snprintf(text, sizeof text, "%llu\n", (unsigned long long)number);
    runkit_put(test, name, text, (size_t)count);
}

void runkit_remove(const char *name) {
    (void)unlink(kit_path(name));
}

bool runkit_there(const char *name) {
    return access(kit_path(name), F_OK) == 0;
}

const char *runkit_read(const char *name) {
    FILE *file = fopen(kit_path(name), "rb");
    size_t bytes = 0;
    if (file != NULL) {
        bytes = fread(kit.text, 1, sizeof kit.text - 1u, file);
        (void)fclose(file);
    }
    kit.text[bytes] = '\0';
    return kit.text;
}

bool runkit_wait_for(const char *name) {
    uint64_t until_ms = runkit_time() + RUNKIT_LONG_MS;
    while (runkit_read(name)[0] == '\0' && runkit_time() < until_ms) {
        runkit_pause(RUNKIT_STEP_US);
    }
    return kit.text[0] != '\0';
}

bool runkit_end(const char *word, attemptfile_end *end) {
    char bytes[ATTEMPTFILE_END_BYTES];
    size_t count = 0;
    FILE *file;
    if (!runkit_wait_for(kit_name(word, "end"))) {
        return false;
    }
    file = fopen(kit_path(kit_name(word, "end")), "rb");
    if (file != NULL) {
        count = fread(bytes, 1, sizeof bytes, file);
        (void)fclose(file);
    }
    return attemptfile_end_read((core_str_t){bytes, count}, end);
}

int32_t runkit_hold(const char *name) {
    int file = open(kit_path(name), O_RDONLY);
    int far = fcntl(file, F_DUPFD, RUNKIT_FAR_FD);
    (void)close(file);
    return far;
}

bool runkit_lock_is_free(const char *word) {
    int file = open(kit_path(kit_name(word, "hold")), O_RDWR);
    bool is_free = file >= 0 && flock(file, LOCK_EX | LOCK_NB) == 0;
    if (file >= 0) {
        (void)close(file);
    }
    return is_free;
}

static size_t kit_order_text(char *text, const char *script) {
    static char words[5][RUNKIT_TEXT / 4] = {"", "ONLY=this", "/bin/sh", "-c", ""};
    static boxorder order;
    (void)snprintf(words[0], sizeof words[0], "%s", kit.folder);
    (void)snprintf(words[4], sizeof words[4], "%s", script);
    order.cwd = words[0];
    order.environment[0] = words[1];
    order.arguments[0] = words[2];
    order.arguments[1] = words[3];
    order.arguments[2] = words[4];
    return boxorder_write(text, &order);
}

void runkit_order(ctest_t *test, const char *word, const char *script) {
    static char text[BOXORDER_TEXT_BYTES];
    uint8_t bytes[ATTEMPTFILE_SPEC_BYTES];
    attemptfile_spec spec = {.job = 1, .wall_limit_ms = RUNKIT_WALL_MS};
    attemptfile_kind kind;
    size_t count = kit_order_text(text, script);
    CHECK(test, count > 0u && attemptfile_name_read(core_str_from_cstr(kit_name(word, "spec")), &spec.key, &kind));
    CHECK(test, sha256_of(text, count, spec.spec_digest));
    runkit_put(test, kit_name(word, "order"), text, count);
    CHECK(test, attemptfile_spec_write(bytes, &spec));
    runkit_put(test, kit_name(word, "spec"), bytes, sizeof bytes);
}

static void kit_be_rude(void) {
    static const uint64_t all = UINT64_MAX;
    (void)signal(SIGCHLD, SIG_IGN);
    (void)syscall(__NR_rt_sigprocmask, 0L, &all, NULL, sizeof all);
}

int32_t runkit_run(const char *call, const char *word) {
    static char words[4][RUNKIT_PATH] = {"boxkeep"};
    char *const list[] = {words[0], words[1], words[2], words[3], NULL};
    (void)snprintf(words[1], sizeof words[1], "%s", call);
    (void)snprintf(words[2], sizeof words[2], "%s", kit.folder);
    (void)snprintf(words[3], sizeof words[3], "%s", word);
    kit_be_rude();
    return boxrun_main(4, list);
}

pid_t runkit_caller(const char *call, const char *word, int32_t *code) {
    int32_t ends[2];
    uint8_t byte = RUNKIT_NOBODY;
    pid_t child = pproc_sys_libc.pipe2(NULL, ends, 0) == 0 ? fork() : -1;
    if (child == 0) {
        (void)setpgid(0, 0);
        byte = runkit_run(call, word) & UINT8_MAX;
        (void)write(ends[1], &byte, 1);
        (void)pause();
        _exit(0);
    }
    (void)setpgid(child, child);
    (void)close(ends[1]);
    if (code != NULL) {
        (void)read(ends[0], &byte, 1);
        *code = byte;
    }
    (void)close(ends[0]);
    return child;
}

int32_t runkit_call(const char *call, const char *word) {
    int32_t status = 0;
    pid_t child = fork();
    if (child == 0) {
        _exit(runkit_run(call, word));
    }
    return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : RUNKIT_NOBODY;
}

bool runkit_all_gone(void) {
    uint64_t until_ms = runkit_time() + RUNKIT_LONG_MS;
    pid_t child = 0;
    while (child >= 0 && runkit_time() < until_ms) {
        child = waitpid(-1, NULL, WNOHANG);
        if (child == 0) {
            runkit_pause(RUNKIT_STEP_US);
        }
    }
    return child < 0 && errno == ECHILD;
}

pid_t runkit_child_of(pid_t process) {
    char path[RUNKIT_NAME];
    char text[RUNKIT_NAME] = "";
    uint64_t until_ms = runkit_time() + RUNKIT_LONG_MS;
    (void)snprintf(path, sizeof path, "/proc/%d/task/%d/children", process, process);
    while (text[0] == '\0' && runkit_time() < until_ms) {
        FILE *file = fopen(path, "rb");
        if (file != NULL) {
            (void)fgets(text, sizeof text, file);
            (void)fclose(file);
        }
    }
    return (pid_t)strtol(text, NULL, RUNKIT_DECIMAL);
}

const char *runkit_path(const char *name) {
    return kit_path(name);
}
