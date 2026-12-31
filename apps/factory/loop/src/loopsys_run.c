#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/src/loopsys_parts.h"

enum { LOOPSYS_GRACE_MS = 2000, LOOPSYS_TURN_MS = 50, LOOPSYS_THOUSAND = 1000, LOOPSYS_ENDS = 4 };

typedef enum loopsys_end { LOOPSYS_RUNS = 0, LOOPSYS_ENDED, LOOPSYS_LATE, LOOPSYS_BROKEN } loopsys_end;

int64_t loopsys_steady_ms(loopsys *system) {
    const ports_clock_t clock = posix_clock_port(&system->clock);
    return (int64_t)clock.ops->now_ms(clock.ctx);
}

static bool loopsys_try(loopsys *system, core_str_t folder, const char *name) {
    core_buf_t path;
    CORE_BUF_START(&path, system->path);
    core_buf_put_str(&path, folder);
    core_buf_put_char(&path, '/');
    looptext_put(&path, name);
    return folder.len > 0 && !core_buf_overflow(&path) && access(system->path, X_OK) == 0;
}

static bool loopsys_find(loopsys *system, const char *name) {
    core_str_t rest = system->world.search_path;
    core_str_t folder;
    bool more = true;
    if (strchr(name, '/') != NULL) return looptext_copy(system->path, sizeof system->path, core_str_from_cstr(name));
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(":"), &folder, &rest);
        if (loopsys_try(system, folder, name)) return true;
    }
    return false;
}

static void loopsys_empty_pipe(loopsys_pipe *into, char *text, size_t capacity) {
    *into = (loopsys_pipe){.text = text, .capacity = capacity};
}

static bool loopsys_spill(loopsys *system, pproc_stream_t stream, loopsys_pipe *into) {
    char spill[LOOPCOMMAND_WORDS];
    size_t length = 0;
    const pproc_rc_t result = pproc_read(&system->process, stream, (pproc_buffer_t){spill, sizeof spill}, &length);
    into->ended = result != PPROC_AGAIN && length == 0;
    into->spilled = into->spilled || length > 0;
    return length > 0;
}

static bool loopsys_take(loopsys *system, pproc_stream_t stream, loopsys_pipe *into) {
    size_t length = 0;
    const pproc_buffer_t buffer = {into->text + into->length, into->capacity - into->length};
    const pproc_rc_t result = pproc_read(&system->process, stream, buffer, &length);
    into->ended = result != PPROC_AGAIN && length == 0;
    into->length += length;
    return length > 0;
}

static void loopsys_drain(loopsys *system, pproc_stream_t stream, loopsys_pipe *into) {
    bool more = !into->ended;
    while (more) more = into->length < into->capacity ? loopsys_take(system, stream, into) : loopsys_spill(system, stream, into);
}

static void loopsys_feed(loopsys *system, core_str_t *input) {
    size_t length = 0;
    pproc_rc_t result = PPROC_OK;
    if (system->process.in_fd < 0) return;
    while (input->len > 0 && result == PPROC_OK) {
        result = pproc_write(&system->process, (pproc_piece_t){input->ptr, input->len}, &length);
        if (result == PPROC_OK) *input = looptext_rest(*input, length);
    }
    if (result != PPROC_AGAIN) pproc_drop_input(&system->process);
}

static void loopsys_wait(loopsys *system, bool feeds) {
    struct pollfd ends[LOOPSYS_ENDS] = {
        {.fd = system->out.ended ? -1 : system->process.out_fd, .events = POLLIN},
        {.fd = system->err.ended ? -1 : system->process.err_fd, .events = POLLIN},
        {.fd = feeds ? system->process.in_fd : -1, .events = POLLOUT},
        {.fd = loopsys_narrow(system->process.pidfd), .events = POLLIN},
    };
    if (system->process.exit_recorded) ends[LOOPSYS_ENDS - 1].fd = -1;
    (void)poll(ends, LOOPSYS_ENDS, LOOPSYS_TURN_MS);
}

bool loopsys_started(pproc_t *process) {
    pproc_rc_t result = pproc_start_poll(process);
    while (result == PPROC_AGAIN) {
        (void)poll(NULL, 0, 1);
        result = pproc_start_poll(process);
    }
    return result == PPROC_OK;
}

static bool loopsys_begin(loopsys *system, const loopcommand *command) {
    const pproc_start_t start = {.program = system->path,
                                 .argv = command->word,
                                 .environment = command->settings > 0 ? command->setting : system->environment,
                                 .cwd_fd = system->here};
    loopsys_empty_pipe(&system->out, system->out_text, sizeof system->out_text);
    loopsys_empty_pipe(&system->err, system->err_text, sizeof system->err_text);
    if (!loopsys_find(system, command->word[0]) || !pproc_init_real(&system->process)) return false;
    if (command->input.len == 0) return pproc_start(&system->process, &start) == PPROC_OK && loopsys_started(&system->process);
    return pproc_start_with_input(&system->process, &start) == PPROC_OK && loopsys_started(&system->process);
}

static loopsys_end loopsys_turn(loopsys *system, core_str_t *input, pproc_exit_t *ended) {
    const pproc_rc_t result = pproc_poll_exit(&system->process, ended);
    loopsys_feed(system, input);
    loopsys_drain(system, PPROC_STDOUT, &system->out);
    loopsys_drain(system, PPROC_STDERR, &system->err);
    if (result == PPROC_OK) return system->out.ended && system->err.ended ? LOOPSYS_ENDED : LOOPSYS_RUNS;
    return result == PPROC_AGAIN ? LOOPSYS_RUNS : LOOPSYS_BROKEN;
}

static const int64_t LOOPSYS_KILL_GRACE_FACTOR = 2;

static loopsys_end loopsys_follow(loopsys *system, const loopcommand *command, pproc_exit_t *ended) {
    const int64_t until = loopsys_steady_ms(system) + (int64_t)command->seconds * LOOPSYS_THOUSAND;
    core_str_t input = command->input;
    loopsys_end end = LOOPSYS_RUNS;
    bool late = false;
    while (end == LOOPSYS_RUNS) {
        const int64_t now = loopsys_steady_ms(system);
        end = loopsys_turn(system, &input, ended);
        if (end != LOOPSYS_RUNS) break;
        late = late || now > until;
        if (late) pproc_kill_ask(&system->process, (uint64_t)now, LOOPSYS_GRACE_MS);
        if (late && now > until + LOOPSYS_KILL_GRACE_FACTOR * LOOPSYS_GRACE_MS && system->process.exit_recorded) break;
        loopsys_wait(system, input.len > 0);
    }
    return late ? LOOPSYS_LATE : end;
}

static bool loopsys_say_trouble(loopworld_answer *answer, const char *words) {
    answer->err = core_str_from_cstr(words);
    return false;
}

bool loopsys_run(void *context, const loopcommand *command, loopworld_answer *answer) {
    loopsys *system = context;
    pproc_exit_t ended = {0};
    loopsys_end end;
    if (!loopsys_begin(system, command)) return loopsys_say_trouble(answer, "it cannot be started");
    end = loopsys_follow(system, command, &ended);
    pproc_drop(&system->process);
    if (end == LOOPSYS_LATE) return loopsys_say_trouble(answer, "no answer in time");
    if (end != LOOPSYS_ENDED) return loopsys_say_trouble(answer, "its end is not known");
    answer->cut = system->out.spilled;
    if (answer->cut) return loopsys_say_trouble(answer, "its answer is too long");
    answer->code = ended.signal_number != 0 ? -ended.signal_number : ended.status;
    answer->out = (core_str_t){system->out_text, system->out.length};
    answer->err = (core_str_t){system->err_text, system->err.length};
    return true;
}
