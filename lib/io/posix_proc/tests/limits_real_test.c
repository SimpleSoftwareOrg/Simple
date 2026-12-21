#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/prctl.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    LIMITS_BYTES = 8192,
    SPIN_TRIES = 7000,
    STOP_TRIES = 4000,
    MEMORY_LIMIT = 268435456,
    CPU_LIMIT_MS = 2500,
    CPU_LIMIT_SECONDS = 3,
    PROCESS_LIMIT = 64
};

static char limits_text[LIMITS_BYTES];

static bool read_limits(int pid, char *text, size_t capacity) {
    char path[64];
    (void)snprintf(path, sizeof path, "/proc/%d/limits", pid);
    int descriptor = open(path, O_RDONLY);
    if (descriptor < 0) {
        return false;
    }
    size_t done = 0;
    while (done + 1u < capacity) {
        ssize_t count = read(descriptor, text + done, capacity - 1u - done);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            (void)close(descriptor);
            return false;
        }
        if (count == 0) {
            break;
        }
        done += (size_t)count;
    }
    (void)close(descriptor);
    text[done] = '\0';
    return true;
}

static const char *parse_number(const char *text, uint64_t *value) {
    while (*text == ' ' || *text == '\t') {
        text++;
    }
    uint64_t result = 0;
    bool any = false;
    while (*text >= '0' && *text <= '9') {
        result = result * 10u + (uint64_t)(*text - '0');
        text++;
        any = true;
    }
    if (!any) {
        return NULL;
    }
    *value = result;
    return text;
}

static bool parse_pair(const char *text, uint64_t *soft, uint64_t *hard) {
    const char *after = parse_number(text, soft);
    if (after == NULL) {
        return false;
    }
    return parse_number(after, hard) != NULL;
}

static bool find_limit(const char *text, const char *label, uint64_t *soft, uint64_t *hard) {
    const char *line = text;
    size_t length = strlen(label);
    while (*line != '\0') {
        if (strncmp(line, label, length) == 0) {
            return parse_pair(line + length, soft, hard);
        }
        const char *next = strchr(line, '\n');
        if (next == NULL) {
            break;
        }
        line = next + 1;
    }
    return false;
}

static void check_limit(ctest_t *test, const char *text, const char *label, uint64_t expected) {
    uint64_t soft = 0;
    uint64_t hard = 0;
    CHECK(test, find_limit(text, label, &soft, &hard));
    CHECK_EQ_U64(test, soft, expected);
    CHECK_EQ_U64(test, hard, expected);
}

static int poll_proc(const pproc_t *proc) {
    struct pollfd descriptors[3];
    nfds_t count = 0;
    if (proc->out_fd >= 0) {
        descriptors[count++] = (struct pollfd){proc->out_fd, POLLIN, 0};
    }
    if (proc->err_fd >= 0) {
        descriptors[count++] = (struct pollfd){proc->err_fd, POLLIN, 0};
    }
    if (proc->pidfd >= 0) {
        descriptors[count++] = (struct pollfd){(int)proc->pidfd, POLLIN, 0};
    }
    if (count == 0u) {
        return 0;
    }
    return poll(descriptors, count, 1000);
}

static bool start_limits(pproc_t *proc, const pproc_start_t *spec) {
    if (!pproc_init_real(proc)) {
        return false;
    }
    pproc_rc_t result = pproc_start(proc, spec);
    if (result != PPROC_OK) {
        return false;
    }
    int timeouts = 0;
    while (timeouts < 120) {
        result = pproc_start_poll(proc);
        if (result == PPROC_OK) {
            return true;
        }
        if (result != PPROC_AGAIN) {
            return false;
        }
        struct pollfd descriptor = {proc->error_fd, POLLIN, 0};
        if (poll(&descriptor, 1, 1000) == 0) {
            timeouts++;
        }
    }
    return false;
}

static bool wait_exit(ctest_t *test, pproc_t *proc, pproc_exit_t *exit_info, int tries) {
    int timeouts = 0;
    for (int attempt = 0; attempt < tries; attempt++) {
        pproc_rc_t result = pproc_poll_exit(proc, exit_info);
        if (result == PPROC_OK) {
            return true;
        }
        if (result != PPROC_AGAIN) {
            CHECK_EQ_I64(test, result, PPROC_OK);
            return false;
        }
        if (proc->pidfd < 0) {
            (void)poll(NULL, 0, 1);
            continue;
        }
        if (poll_proc(proc) == 0) {
            timeouts++;
            if (timeouts >= 120) {
                return false;
            }
        }
    }
    return false;
}

static bool stop_sleep(ctest_t *test, pproc_t *proc) {
    pproc_exit_t exit_info;
    int timeouts = 0;
    for (int attempt = 0; attempt < STOP_TRIES; attempt++) {
        pproc_rc_t step = pproc_kill_step(proc, (uint64_t)attempt, 25u);
        if (step != PPROC_OK) {
            CHECK_EQ_I64(test, step, PPROC_OK);
            return false;
        }
        pproc_rc_t result = pproc_poll_exit(proc, &exit_info);
        if (result == PPROC_OK) {
            return true;
        }
        if (result != PPROC_AGAIN) {
            CHECK_EQ_I64(test, result, PPROC_OK);
            return false;
        }
        if (proc->pidfd < 0) {
            (void)poll(NULL, 0, 1);
            continue;
        }
        if (poll_proc(proc) == 0) {
            timeouts++;
            if (timeouts >= 120) return false;
        }
    }
    return false;
}

static void t_real_limits_appear_in_proc_limits(ctest_t *test) {
    static char *const words[] = {"sleep", "60", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    CHECK(test, cwd >= 0);
    pproc_t proc;
    pproc_start_t spec = {"/bin/sleep", words, environment, cwd,
                          {MEMORY_LIMIT, CPU_LIMIT_MS, PROCESS_LIMIT}};
    CHECK(test, start_limits(&proc, &spec));
    (void)close(cwd);
    int64_t pid = pproc_pid(&proc);
    CHECK(test, pid > 0);
    CHECK(test, read_limits((int)pid, limits_text, sizeof limits_text));
    check_limit(test, limits_text, "Max address space", MEMORY_LIMIT);
    check_limit(test, limits_text, "Max cpu time", CPU_LIMIT_SECONDS);
    check_limit(test, limits_text, "Max processes", PROCESS_LIMIT);
    check_limit(test, limits_text, "Max core file size", 0);
    CHECK(test, stop_sleep(test, &proc));
    CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
}

static void t_real_cpu_limit_ends_a_spinning_program(ctest_t *test) {
    static char *const words[] = {"spin", "spin", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    CHECK(test, cwd >= 0);
    pproc_t proc;
    pproc_start_t spec = {"/proc/self/exe", words, environment, cwd, {0u, 1000u, 0u}};
    CHECK(test, start_limits(&proc, &spec));
    (void)close(cwd);
    pproc_exit_t exit_info = {0};
    bool exited = wait_exit(test, &proc, &exit_info, SPIN_TRIES);
    CHECK(test, exited);
    if (exited) {
        CHECK_EQ_I64(test, exit_info.status, 0);
        CHECK(test, exit_info.signal_number == SIGXCPU || exit_info.signal_number == SIGKILL);
        CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    } else {
        (void)pproc_kill_step(&proc, 1000u, 0u);
        (void)pproc_kill_step(&proc, 1000u, 0u);
        bool stopped = wait_exit(test, &proc, &exit_info, 1000);
        CHECK(test, stopped);
        CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    }
}

static void t_real_child_has_parent_death_signal(ctest_t *test) {
    static char *const words[] = {"deathsig", "deathsig", NULL};
    static char *const environment[] = {"SIMPLE_PROC_TEST=1", NULL};
    int cwd = open("/", O_RDONLY);
    CHECK(test, cwd >= 0);
    pproc_t proc;
    pproc_start_t spec = {"/proc/self/exe", words, environment, cwd, {0u, 0u, 0u}};
    CHECK(test, start_limits(&proc, &spec));
    (void)close(cwd);
    pproc_exit_t exit_info = {0};
    bool exited = wait_exit(test, &proc, &exit_info, SPIN_TRIES);
    CHECK(test, exited);
    if (exited) {
        CHECK_EQ_I64(test, exit_info.status, 0);
        CHECK_EQ_I64(test, exit_info.signal_number, 0);
        CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    } else {
        (void)pproc_kill_step(&proc, 1000u, 0u);
        (void)pproc_kill_step(&proc, 1000u, 0u);
        bool stopped = wait_exit(test, &proc, &exit_info, 1000);
        CHECK(test, stopped);
        CHECK_EQ_I64(test, pproc_close(&proc), PPROC_OK);
    }
}

static void spin_forever(void) {
    volatile uint64_t counter = 0u;
    for (;;) {
        counter++;
    }
}

static const ctest_case_t LIMIT_CASES[] = {
    {"real_limits_appear_in_proc_limits", t_real_limits_appear_in_proc_limits},
    {"real_cpu_limit_ends_a_spinning_program", t_real_cpu_limit_ends_a_spinning_program},
    {"real_child_has_parent_death_signal", t_real_child_has_parent_death_signal}
};

static int report_deathsig(void) {
    int value = 0;
    if (prctl(PR_GET_PDEATHSIG, &value) != 0) {
        return 1;
    }
    return value == SIGKILL ? 0 : 2;
}

int main(int count, char **words) {
    if (count == 2 && strcmp(words[1], "deathsig") == 0) {
        return report_deathsig();
    }
    if (count == 2 && strcmp(words[1], "spin") == 0) {
        spin_forever();
        return 0;
    }
    return ctest_run(count, words, "posix_proc_limits_real", LIMIT_CASES,
                     sizeof LIMIT_CASES / sizeof LIMIT_CASES[0]);
}
