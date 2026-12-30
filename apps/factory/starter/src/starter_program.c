#include "apps/factory/starter/src/starter_program.h"

#include <asm/fcntl.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

#include "lib/base/core/parse.h"

extern int32_t mkfifo(const char *path, uint32_t mode);
extern ssize_t tee(int32_t from, int32_t into, size_t most, uint32_t flags);
extern ssize_t readlink(const char *path, char *target, size_t most);

enum {
    PIPE_MODE = 0600,
    SETTLE_TURNS = 20,
    SETTLE_MS = 25,
    PROCESS_PATH = 64,
    HELD_PATH = 256,
    NAME_ROOM = 16,
    DIGIT_BITS = 4,
    ENDS_IN_MS = 2000,
    COPY_NOW = 2,
    NOT_ASKED = 0,
    ASKED = 1,
    KILLED = 2
};

static const uint64_t NAME_SPREAD = 0x9E3779B97F4A7C15u;
static const char tag[] = "STARTER_RUN=";
static const char digits[] = "0123456789abcdef";

static void shut(int64_t *descriptor) {
    if (*descriptor >= 0) (void)pproc_sys_libc.close(NULL, *descriptor);
    *descriptor = -1;
}

static int64_t wait_at_gate(void *ctx, int32_t option, int64_t argument) {
    starter_program *program = ctx;
    int32_t gate = 0;
    char byte = 0;
    int64_t got;
    (void)option;
    (void)argument;
    shut(&program->gate_write);
    if (!pproc_int32_of(program->gate_read, &gate)) return -(int64_t)EINVAL;
    do {
        got = pproc_sys_libc.read(NULL, gate, &byte, 1);
    } while (got == -(int64_t)EINTR);
    return got == 1 ? 0 : -(int64_t)ECANCELED;
}

static int64_t keep_streams(void *ctx, int64_t old_number, int64_t new_number) {
    int32_t input = 0;
    (void)ctx;
    if (new_number != STDIN_FILENO) return new_number;
    if (!pproc_int32_of(old_number, &input)) return -(int64_t)EINVAL;
    return dup2(input, STDIN_FILENO) < 0 ? -(int64_t)errno : 0;
}

static int64_t run_with_pipe(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    const starter_program *program = ctx;
    const int64_t opened = pproc_sys_libc.open(NULL, program->pipe_path, O_RDWR | O_NONBLOCK, 0);
    if (opened < 0) return opened;
    if (opened != STARTER_PIPE) {
        const int64_t moved = pproc_sys_libc.dup2(NULL, opened, STARTER_PIPE);
        (void)pproc_sys_libc.close(NULL, opened);
        if (moved < 0) return moved;
    }
    return execve(path, argv, envp) < 0 ? -(int64_t)errno : 0;
}

void starter_program_init(starter_program *program, const char *pipe_path) {
    memset(program, 0, sizeof *program);
    program->sys = pproc_sys_libc;
    program->sys.prctl = wait_at_gate;
    program->sys.dup2 = keep_streams;
    program->sys.execve = run_with_pipe;
    program->pipe_path = pipe_path;
    program->process = -1;
    program->watch = -1;
    program->pipe = -1;
    program->copy_read = -1;
    program->copy_write = -1;
    program->gate_read = -1;
    program->gate_write = -1;
}

static bool open_ends(int64_t *read_end, int64_t *write_end, int32_t flags) {
    int32_t ends[2];
    if (pproc_sys_libc.pipe2(NULL, ends, flags) < 0) return false;
    *read_end = ends[0];
    *write_end = ends[1];
    return true;
}

static bool open_pipe(starter_program *program, const char *path) {
    program->line_bytes = 0;
    program->pipe = pproc_sys_libc.open(NULL, path, O_RDWR | O_NONBLOCK | O_CLOEXEC, 0);
    return program->pipe >= 0 && open_ends(&program->copy_read, &program->copy_write, O_NONBLOCK | O_CLOEXEC);
}

static void put_name(char name[NAME_ROOM], const starter_mark *mark) {
    uint64_t left = mark->key ^ (mark->run * NAME_SPREAD);
    for (uint32_t index = 0; index + 1u < NAME_ROOM; index++) {
        name[index] = digits[left % (sizeof digits - 1u)];
        left >>= DIGIT_BITS;
    }
    name[NAME_ROOM - 1] = '\0';
}

static pproc_rc_t start_named(starter_program *program, const pproc_start_t *start, const starter_mark *mark) {
    pproc_rc_t said = PPROC_ERR;
    char own[NAME_ROOM] = {0};
    char name[NAME_ROOM];
    put_name(name, mark);
    (void)prctl(PR_GET_NAME, own);
    (void)prctl(PR_SET_NAME, name);
    if (pproc_init(&program->child, &program->sys, program)) said = pproc_start(&program->child, start);
    (void)prctl(PR_SET_NAME, own);
    return said;
}

bool starter_program_begin(starter_program *program, const pproc_start_t *start, const starter_mark *mark) {
    pproc_rc_t said;
    starter_program_forget(program);
    if (unlink(program->pipe_path) != 0 && errno != ENOENT) return false;
    if (mkfifo(program->pipe_path, PIPE_MODE) != 0 || !open_pipe(program, program->pipe_path)) return false;
    if (!open_ends(&program->gate_read, &program->gate_write, O_CLOEXEC)) return false;
    said = start_named(program, start, mark);
    shut(&program->gate_read);
    if (said != PPROC_OK) shut(&program->gate_write);
    program->process = said == PPROC_OK ? pproc_pid(&program->child) : -1;
    return said == PPROC_OK;
}

static void wait_begun(starter_program *program) {
    pproc_rc_t said = pproc_start_poll(&program->child);
    while (said == PPROC_AGAIN) {
        (void)poll(NULL, 0, 1);
        said = pproc_start_poll(&program->child);
    }
    if (said != PPROC_OK) program->process = -1;
}

bool starter_program_release(starter_program *program) {
    int32_t gate = 0;
    const bool open = pproc_int32_of(program->gate_write, &gate) && pproc_sys_libc.write(NULL, gate, "g", 1) == 1;
    shut(&program->gate_write);
    wait_begun(program);
    return open && program->process >= 0;
}

void starter_program_drop(starter_program *program) {
    shut(&program->gate_write);
    wait_begun(program);
}

static bool read_mark(const pproc_found_t *found, starter_mark *mark) {
    core_str_t key;
    core_str_t run;
    if (!core_str_split_once((core_str_t){found->value, found->value_len}, core_str_from_cstr("."), &key, &run)) return false;
    mark->process = found->group;
    return core_parse_u64(key, &mark->key) && core_parse_u64(run, &mark->run);
}

static starter_finding scan(starter_program *program, const starter_mark *wanted) {
    const int64_t count = pproc_scan_libc(NULL, tag, program->found, STARTER_FOUND);
    for (int64_t index = 0; index < count && index < STARTER_FOUND; index++) {
        starter_mark mark = {0};
        if (!read_mark(&program->found[index], &mark) || mark.key != wanted->key) continue;
        if (wanted->process == 0 || (mark.process == wanted->process && mark.run == wanted->run)) return STARTER_FOUND_IT;
    }
    return count < 0 || count > STARTER_FOUND ? STARTER_UNSURE : STARTER_GONE;
}

starter_finding starter_program_any(starter_program *program, uint64_t key) {
    const starter_mark wanted = {.key = key};
    return scan(program, &wanted);
}

static bool watch_ended(const starter_program *program) {
    struct pollfd watched = {.fd = -1, .events = POLLIN};
    return pproc_int32_of(program->watch, &watched.fd) && poll(&watched, 1, 0) == 1;
}

static bool has_not_begun(const starter_mark *mark) {
    char path[PROCESS_PATH];
    char name[NAME_ROOM];
    char its[NAME_ROOM] = {0};
    FILE *file;
    put_name(name, mark);
    (void)snprintf(path, sizeof path, "/proc/%lld/comm", (long long)mark->process);
    file = fopen(path, "rbe");
    if (file == NULL) return false;
    (void)fgets(its, sizeof its, file);
    (void)fclose(file);
    return strcmp(its, name) == 0;
}

static bool end_unbegun(const starter_program *program, const starter_mark *mark) {
    struct pollfd watched = {.fd = -1, .events = POLLIN};
    (void)pproc_sys_libc.kill(NULL, mark->process, SIGKILL);
    return pproc_int32_of(program->watch, &watched.fd) && poll(&watched, 1, ENDS_IN_MS) == 1;
}

static starter_finding settle(starter_program *program, const starter_mark *mark) {
    starter_finding found;
    if (mark->fresh && program->watch >= 0 && has_not_begun(mark) && !end_unbegun(program, mark)) return STARTER_UNSURE;
    found = scan(program, mark);
    for (uint32_t turn = 0; mark->fresh && found == STARTER_GONE && turn < SETTLE_TURNS; turn++) {
        if (program->watch < 0 || watch_ended(program)) break;
        (void)poll(NULL, 0, SETTLE_MS);
        found = scan(program, mark);
    }
    return found;
}

static void signal_group(int64_t group, int32_t signal_number) {
    if (group > 1) (void)pproc_sys_libc.kill(NULL, -group, signal_number);
}

static void end_rest(starter_program *program) {
    if (program->process <= 1 || program->process != program->mark.process) return;
    if (scan(program, &program->mark) == STARTER_FOUND_IT) signal_group(program->process, SIGKILL);
}

static bool no_process(int64_t said) {
    return said == -(int64_t)ESRCH || said == -(int64_t)ENOENT || said == -(int64_t)EINVAL;
}

static bool is_removed_pipe(const starter_program *program, const char *path) {
    char held[HELD_PATH];
    const ssize_t bytes = readlink(path, held, sizeof held);
    const core_str_t file = core_str_from_cstr(program->pipe_path);
    core_str_t name = {held, bytes > 0 ? (size_t)bytes : 0u};
    if (name.len == sizeof held || !core_str_starts_with(name, file)) return false;
    name = (core_str_t){name.ptr + file.len, name.len - file.len};
    return core_str_eq(name, core_str_from_cstr(" (deleted)"));
}

static bool open_pipe_of(starter_program *program, int64_t process) {
    char path[PROCESS_PATH];
    if (open_pipe(program, program->pipe_path)) return true;
    if (program->pipe != -(int64_t)ENOENT) return false;
    (void)snprintf(path, sizeof path, "/proc/%lld/fd/%d", (long long)process, STARTER_PIPE);
    return !is_removed_pipe(program, path) || open_pipe(program, path);
}

starter_finding starter_program_find(starter_program *program, const starter_mark *mark) {
    starter_finding found;
    starter_program_forget(program);
    program->watch = pproc_sys_libc.pidfd_open(NULL, mark->process, 0);
    if (program->watch < 0 && !no_process(program->watch)) return STARTER_UNSURE;
    found = settle(program, mark);
    if (found == STARTER_FOUND_IT && program->watch >= 0) {
        program->process = mark->process;
        program->mark = *mark;
        if (open_pipe_of(program, mark->process)) return found;
        starter_program_forget(program);
        return STARTER_UNSURE;
    }
    if (found == STARTER_FOUND_IT) {
        signal_group(mark->process, SIGKILL);
        found = STARTER_GONE;
    }
    shut(&program->watch);
    return found;
}

static starter_life life_of(const pproc_exit_t *ended) {
    if (ended->signal_number == SIGTERM || ended->signal_number == SIGINT) return STARTER_ENDED_BY_PERSON;
    return ended->signal_number == 0 && ended->status == 0 ? STARTER_ENDED_WELL : STARTER_ENDED_BADLY;
}

starter_life starter_program_look(starter_program *program) {
    pproc_exit_t ended;
    if (program->watch >= 0) {
        if (!watch_ended(program)) return STARTER_LIVES;
        end_rest(program);
        program->process = -1;
        return STARTER_ENDED_ALONE;
    }
    if (pproc_poll_exit(&program->child, &ended) != PPROC_OK) return STARTER_LIVES;
    pproc_drop(&program->child);
    program->process = -1;
    return life_of(&ended);
}

static void ask_found(const starter_program *program, int32_t signal_number) {
    if (!watch_ended(program)) signal_group(program->process, signal_number);
}

void starter_program_ask(starter_program *program, uint64_t now_ms, uint64_t grace_ms) {
    if (program->process < 0) return;
    if (program->watch < 0) {
        pproc_kill_ask(&program->child, now_ms, grace_ms);
        return;
    }
    if (program->asked == NOT_ASKED) {
        ask_found(program, SIGTERM);
        program->asked = ASKED;
    } else if (program->asked == ASKED && now_ms >= program->asked_ms + grace_ms) {
        ask_found(program, SIGKILL);
        program->asked = KILLED;
    }
}

bool starter_program_peek(starter_program *program) {
    int32_t from = 0;
    int32_t into = 0;
    int32_t copy = 0;
    int64_t got = -1;
    program->heard_used = 0;
    program->heard_bytes = 0;
    if (program->pipe < 0 || program->copy_read < 0 || !pproc_int32_of(program->pipe, &from)) return false;
    if (!pproc_int32_of(program->copy_write, &into) || !pproc_int32_of(program->copy_read, &copy)) return false;
    if (tee(from, into, STARTER_HEARD, COPY_NOW) > 0) got = pproc_sys_libc.read(NULL, copy, program->heard, STARTER_HEARD);
    if (got > 0 && got <= STARTER_HEARD) program->heard_bytes = got;
    return program->heard_bytes > 0;
}

bool starter_program_line(starter_program *program, core_str_t *line) {
    while (program->heard_used < program->heard_bytes) {
        const char byte = program->heard[program->heard_used];
        const uint32_t bytes = program->line_bytes;
        program->heard_used++;
        if (byte == '\n') {
            program->line_bytes = 0;
            *line = (core_str_t){program->line, bytes < STARTER_LINE ? bytes : 0};
            return true;
        }
        if (bytes < STARTER_LINE) {
            program->line[bytes] = byte;
            program->line_bytes++;
        }
    }
    return false;
}

void starter_program_heard(starter_program *program) {
    int32_t pipe = 0;
    int64_t got = 1;
    if (!pproc_int32_of(program->pipe, &pipe)) return;
    while (program->heard_bytes > 0 && got > 0) {
        got = pproc_sys_libc.read(NULL, pipe, program->heard, (size_t)program->heard_bytes);
        if (got > 0) program->heard_bytes -= got;
    }
}

void starter_program_forget(starter_program *program) {
    shut(&program->watch);
    shut(&program->pipe);
    shut(&program->copy_read);
    shut(&program->copy_write);
    program->process = -1;
    program->asked = NOT_ASKED;
}
