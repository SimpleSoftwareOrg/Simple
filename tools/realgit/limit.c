#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_proc/posix_proc.h"

enum {
    EXIT_TIMEOUT = 124,
    EXIT_ERROR = 125,
    EXIT_NO_EXEC = 126,
    EXIT_NOT_FOUND = 127,
    EXIT_SIGNAL_BASE = 128,
    FILE_MOST = 268435456,
    MAX_PROCS = 16384,
    END_TRIES = 500,
    KILL_WAIT_MS = 10,
    POLL_FALLBACK_MS = 10,
    POLL_CAP_MS = 60000,
    STAT_CAP = 511,
    PATH_CAP = 64,
    MAX_SECONDS = 86400000,
    MAX_PID = 2147483647
};

typedef struct proc_row {
    int32_t process;
    int32_t parent;
    uint8_t seen;
} proc_row;

static proc_row proc_rows[MAX_PROCS];
static int32_t proc_queue[MAX_PROCS];
static char stat_buf[STAT_CAP + 1];
static char path_buf[PATH_CAP];

static bool parse_digits(const char *text, int64_t limit, int64_t *value_out) {
    int64_t value = 0;
    if (text[0] == '\0') return false;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] < '0' || text[index] > '9') return false;
        int64_t digit = (int64_t)(text[index] - '0');
        if (value > (limit - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *value_out = value;
    return true;
}

static bool monotonic_ms(uint64_t *out_ms) {
    int64_t sec = 0;
    int64_t nsec = 0;
    if (posix_clock_sys_libc.gettime(NULL, POSIX_CLOCK_MONOTONIC, &sec, &nsec) != 0) return false;
    if (sec < 0 || nsec < 0 || nsec >= 1000000000) return false;
    *out_ms = (uint64_t)sec * 1000UL + (uint64_t)nsec / 1000000UL;
    return true;
}

static void collect_children(void) {
    int status = 0;
    while (waitpid(-1, &status, WNOHANG) > 0) {
    }
}

static bool parse_parent(char *text, int32_t *parent_out) {
    char *mark = strrchr(text, ')');
    if (mark == NULL || mark[1] != ' ' || mark[2] == '\0' || mark[3] != ' ') return false;
    char *cursor = mark + 4;
    char *end = strchr(cursor, ' ');
    if (end != NULL) *end = '\0';
    int64_t value = 0;
    if (!parse_digits(cursor, MAX_PID, &value)) return false;
    *parent_out = (int32_t)value;
    return true;
}

static bool read_stat_line(const char *name, int32_t *pid_out, int32_t *parent_out) {
    int64_t pid_val = 0;
    if (!parse_digits(name, MAX_PID, &pid_val)) return false;
    int printed = snprintf(path_buf, sizeof(path_buf), "/proc/%s/stat", name);
    if (printed <= 0 || (size_t)printed >= sizeof(path_buf)) return false;
    int handle = open(path_buf, O_RDONLY);
    if (handle < 0) return false;
    ssize_t got = read(handle, stat_buf, STAT_CAP);
    close(handle);
    if (got <= 0) return false;
    stat_buf[got] = '\0';
    *pid_out = (int32_t)pid_val;
    return parse_parent(stat_buf, parent_out);
}

static bool read_procs(size_t *count_out) {
    DIR *folder = opendir("/proc");
    if (folder == NULL) return false;
    size_t count = 0;
    for (struct dirent *entry = readdir(folder); entry != NULL; entry = readdir(folder)) {
        int32_t pid_val = 0;
        int32_t parent_val = 0;
        if (!read_stat_line(entry->d_name, &pid_val, &parent_val)) continue;
        if (count >= MAX_PROCS) {
            closedir(folder);
            return false;
        }
        proc_rows[count++] = (proc_row){pid_val, parent_val, 0};
    }
    closedir(folder);
    *count_out = count;
    return true;
}

static size_t kill_descendants(size_t count) {
    size_t head = 0;
    size_t tail = 1;
    proc_queue[0] = (int32_t)getpid();
    while (head < tail) {
        int32_t owner = proc_queue[head++];
        for (size_t index = 0; index < count; index++) {
            if (proc_rows[index].seen != 0 || proc_rows[index].parent != owner) continue;
            proc_rows[index].seen = 1;
            if (tail < MAX_PROCS) proc_queue[tail++] = proc_rows[index].process;
            (void)pproc_sys_libc.kill(NULL, (int64_t)proc_rows[index].process, SIGKILL);
        }
    }
    return tail - 1;
}

static bool end_all(void) {
    int32_t clean = 0;
    for (int32_t attempt = 0; attempt < END_TRIES; attempt++) {
        size_t count = 0;
        collect_children();
        if (!read_procs(&count)) return false;
        if (kill_descendants(count) == 0) {
            clean++;
            if (clean >= 2) return true;
            continue;
        }
        clean = 0;
        (void)poll(NULL, 0, KILL_WAIT_MS);
    }
    return false;
}

static void run_child(char *const words[]) {
    struct rlimit limit = {(rlim_t)FILE_MOST, (rlim_t)FILE_MOST};
    if (setrlimit(RLIMIT_FSIZE, &limit) != 0) _exit(EXIT_ERROR);
    execvp(words[0], words);
    _exit(errno == ENOENT ? EXIT_NOT_FOUND : EXIT_NO_EXEC);
}

static int32_t wait_step(int64_t pidfd, uint64_t deadline) {
    uint64_t now_ms = 0;
    if (!monotonic_ms(&now_ms)) return EXIT_ERROR;
    if (now_ms >= deadline) return EXIT_TIMEOUT;
    uint64_t step = deadline - now_ms;
    if (step > (uint64_t)POLL_CAP_MS) step = (uint64_t)POLL_CAP_MS;
    if (pidfd >= 0) {
        struct pollfd item = {(int)pidfd, POLLIN, 0};
        (void)poll(&item, 1, (int)step);
        return 1;
    }
    if (step > (uint64_t)POLL_FALLBACK_MS) step = (uint64_t)POLL_FALLBACK_MS;
    (void)poll(NULL, 0, (int)step);
    return 1;
}

static int32_t wait_child(pid_t child, int64_t seconds, int *status_out) {
    uint64_t start_ms = 0;
    if (!monotonic_ms(&start_ms)) return EXIT_ERROR;
    uint64_t deadline = start_ms + (uint64_t)seconds * 1000UL;
    int64_t pidfd = pproc_sys_libc.pidfd_open(NULL, (int64_t)child, 0);
    int32_t result = 1;
    while (result == 1) {
        pid_t got = waitpid(child, status_out, WNOHANG);
        if (got == child) result = 0;
        else if (got < 0 && errno != EINTR) result = EXIT_ERROR;
        else result = wait_step(pidfd, deadline);
    }
    if (pidfd >= 0) close((int)pidfd);
    return result;
}

static int32_t finish_status(int32_t waited, int status) {
    if (!end_all()) {
        fprintf(stderr, "limit: a program did not end\n");
        return EXIT_ERROR;
    }
    if (waited != 0) return waited;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return EXIT_SIGNAL_BASE + WTERMSIG(status);
    return EXIT_ERROR;
}

static bool prepare_parent(void) {
    if (prctl(PR_SET_CHILD_SUBREAPER, 1UL, 0UL, 0UL, 0UL) != 0) {
        fprintf(stderr, "limit: this system has no subreaper\n");
        return false;
    }
    if (pproc_sys_libc.sigaction_default(NULL, SIGCHLD) != 0) {
        fprintf(stderr, "limit: cannot reset SIGCHLD\n");
        return false;
    }
    return true;
}

int main(int count, char *words[]) {
    int64_t seconds = 0;
    if (count < 3 || !parse_digits(words[1], MAX_SECONDS, &seconds)) {
        fprintf(stderr, "usage: limit SECONDS COMMAND...\n");
        return EXIT_ERROR;
    }
    if (!prepare_parent()) return EXIT_ERROR;
    pid_t child = fork();
    if (child < 0) {
        fprintf(stderr, "limit: cannot start command\n");
        return EXIT_ERROR;
    }
    if (child == 0) run_child(&words[2]);
    int status = 0;
    return finish_status(wait_child(child, seconds, &status), status);
}
