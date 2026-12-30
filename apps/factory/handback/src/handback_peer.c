#include <poll.h>
#include <string.h>

#include "apps/factory/handback/handback.h"
#include "apps/factory/handback/src/handback_wire.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { PEER_ANSWER_MS = 600000, PEER_WORDS = 4, PEER_KILLED_MS = 10000 };

static const evhost_rc peer_codes[] = {
    EVHOST_OK, EVHOST_IDLE, EVHOST_ARG, EVHOST_MEMORY, EVHOST_WIRING, EVHOST_LOCKED, EVHOST_POISONED, EVHOST_IO,
    EVHOST_NO_SPACE, EVHOST_CORRUPT, EVHOST_CATALOG, EVHOST_SYSTEMS, EVHOST_SEQUENCE, EVHOST_LINKS, EVHOST_GROUP,
    EVHOST_OUTLET, EVHOST_REFUSALS, EVHOST_NOT_OPEN, EVHOST_NOT_INPUT, EVHOST_INVALID, EVHOST_FULL, EVHOST_LOW_SPACE,
    EVHOST_DAMAGED, EVHOST_UNSAVED, EVHOST_UNREAD};

static evhost_rc code_of(int32_t result) {
    for (size_t row = 0; row < sizeof peer_codes / sizeof peer_codes[0]; row++) {
        if ((int32_t)peer_codes[row] == result) return peer_codes[row];
    }
    return EVHOST_IO;
}

static uint64_t now_of(handback_peer *peer) {
    ports_clock_t clock = posix_clock_port(&peer->clock);
    return clock.ops->now_ms(clock.ctx);
}

static bool goes_on(handback_peer *peer, pproc_rc_t result, uint64_t limit) {
    if (result == PPROC_OK) return true;
    if (result != PPROC_AGAIN || now_of(peer) >= limit) return false;
    (void)poll(NULL, 0, 1);
    return true;
}

static bool give(handback_peer *peer, const void *from, size_t bytes) {
    const unsigned char *place = from;
    uint64_t limit = now_of(peer) + peer->answer_ms;
    size_t used = 0;
    while (used < bytes) {
        size_t gone = 0;
        pproc_rc_t result = pproc_write(&peer->process, (pproc_piece_t){place + used, bytes - used}, &gone);
        if (!goes_on(peer, result, limit)) return false;
        used += gone;
    }
    return true;
}

static bool take(handback_peer *peer, void *into, size_t bytes) {
    unsigned char *place = into;
    uint64_t limit = now_of(peer) + peer->answer_ms;
    size_t used = 0;
    while (used < bytes) {
        size_t got = 0;
        pproc_rc_t result = pproc_read(&peer->process, PPROC_STDOUT, (pproc_buffer_t){place + used, bytes - used}, &got);
        if (result == PPROC_OK && got == 0) return false;
        if (!goes_on(peer, result, limit)) return false;
        used += got;
    }
    return true;
}

static bool ask(handback_peer *peer, handback_message *message, const void *payload, pproc_buffer_t answer) {
    uint32_t operation = message->operation;
    message->mark = HANDBACK_WIRE_MARK;
    peer->broken = peer->broken || !give(peer, message, sizeof *message) || !give(peer, payload, message->bytes) ||
                   !take(peer, message, sizeof *message) || message->mark != HANDBACK_WIRE_MARK ||
                   message->operation != operation || message->bytes > answer.capacity ||
                   !take(peer, answer.memory, message->bytes);
    return !peer->broken;
}

static bool started(handback_peer *peer) {
    uint64_t limit = now_of(peer) + peer->answer_ms;
    pproc_rc_t result = PPROC_AGAIN;
    while (result == PPROC_AGAIN) {
        result = pproc_start_poll(&peer->process);
        if (!goes_on(peer, result, limit)) return false;
    }
    return true;
}

static bool greet(handback_peer *peer) {
    handback_message message = {.operation = HANDBACK_HELLO};
    if (!ask(peer, &message, NULL, (pproc_buffer_t){NULL, 0})) return false;
    peer->max_reason = message.max_reason;
    return message.max_reason > 0;
}

static bool copy_word(char *into, const char *from) {
    size_t length = strlen(from);
    if (length >= HANDBACK_PATH_BYTES) return false;
    memcpy(into, from, length + 1u);
    return true;
}

static bool launch(handback_peer *peer, char *program, char *work) {
    static char serve[] = "serve";
    char *words[PEER_WORDS] = {program, serve, work, NULL};
    char *environment[] = {NULL};
    pproc_start_t start = {.program = program, .argv = words, .environment = environment, .cwd_fd = -1};
    bool going;
    if (!pproc_int32_of(posix_fs_sys_libc.open_dir(NULL, "/"), &start.cwd_fd) || start.cwd_fd < 0) return false;
    going = pproc_start_with_input(&peer->process, &start) == PPROC_OK && started(peer);
    (void)pproc_sys_libc.close(NULL, start.cwd_fd);
    return going;
}

bool handback_peer_start(handback_peer *peer, const handback_paths *paths) {
    static char program[HANDBACK_PATH_BYTES];
    static char work[HANDBACK_PATH_BYTES];
    memset(peer, 0, sizeof *peer);
    peer->answer_ms = paths->answer_ms > 0u ? paths->answer_ms : PEER_ANSWER_MS;
    if (!posix_clock_init_real(&peer->clock) || !pproc_init_real(&peer->process)) return false;
    if (!copy_word(program, paths->old_program) || !copy_word(work, paths->work)) return false;
    return launch(peer, program, work) && greet(peer);
}

static void unpack_kinds(handback_peer *peer, const handback_wire_kind *rows, uint32_t count) {
    for (uint32_t row = 0; row < count; row++) {
        evhost_skipped *kind = &peer->skipped[row];
        *kind = (evhost_skipped){.system = rows[row].system, .kind = rows[row].kind, .count = rows[row].count};
        memcpy(kind->system_name, rows[row].name, sizeof kind->system_name - 1u);
    }
}

static evhost_rc peer_open(void *context, const evhandback_open_args *args, evhandback_open_result *result) {
    static handback_wire_kind rows[EVHOST_MAX_SKIPPED_KINDS];
    handback_peer *peer = context;
    handback_message message = {.operation = HANDBACK_OPEN, .count = args->skip_kind_count,
                                .bytes = (uint32_t)args->skip_kind_count * HANDBACK_WIRE_SKIP_BYTES};
    if (!ask(peer, &message, args->skip_kinds, (pproc_buffer_t){rows, sizeof rows})) return EVHOST_IO;
    if (message.count > EVHOST_MAX_SKIPPED_KINDS || message.bytes != (uint32_t)message.count * HANDBACK_WIRE_KIND_BYTES) return EVHOST_IO;
    unpack_kinds(peer, rows, message.count);
    *result = (evhandback_open_result){.result = code_of(message.result), .skipped_kinds = peer->skipped,
                                       .skipped_kind_count = message.count, .more_skipped_kinds = message.more != 0,
                                       .skipped = message.skipped, .future_systems = message.future_systems,
                                       .ahead_catalogs = message.ahead_catalogs, .system = message.system,
                                       .seq = message.seq, .offset = message.offset};
    return result->result;
}

static evhost_rc peer_push(void *context, const evhost_input *input) {
    handback_message message = {.operation = HANDBACK_PUSH, .system = input->system, .kind = input->kind,
                                .bytes = input->len};
    if (!ask(context, &message, input->payload, (pproc_buffer_t){NULL, 0})) return EVHOST_IO;
    return code_of(message.result);
}

static evhost_rc peer_run(void *context, evhost_ran *ran) {
    handback_message message = {.operation = HANDBACK_RUN};
    if (!ask(context, &message, NULL, (pproc_buffer_t){NULL, 0})) return EVHOST_IO;
    ran->steps = message.steps;
    return code_of(message.result);
}

static bool peer_look(void *context, uint16_t question, evhandback_answer *answer) {
    handback_message message = {.operation = HANDBACK_LOOK, .question = question};
    if (!ask(context, &message, NULL, (pproc_buffer_t){answer->data, sizeof answer->data})) return false;
    answer->value = message.value;
    answer->bytes = message.bytes;
    return message.result == 1;
}

static bool ends_within(handback_peer *peer, uint32_t span_ms, pproc_exit_t *ended) {
    uint64_t limit = now_of(peer) + span_ms;
    pproc_rc_t result = pproc_poll_exit(&peer->process, ended);
    while (result == PPROC_AGAIN && goes_on(peer, result, limit)) result = pproc_poll_exit(&peer->process, ended);
    return result == PPROC_OK;
}

static void end_by_force(handback_peer *peer) {
    pproc_exit_t ended;
    (void)pproc_kill_step(&peer->process, now_of(peer), 0);
    (void)pproc_kill_step(&peer->process, now_of(peer), 0);
    (void)ends_within(peer, PEER_KILLED_MS, &ended);
}

void handback_peer_end(handback_peer *peer) {
    handback_message message = {.mark = HANDBACK_WIRE_MARK, .operation = HANDBACK_CLOSE};
    pproc_exit_t ended = {.status = HANDBACK_CANNOT};
    if (pproc_pid(&peer->process) <= 0) return;
    peer->broken = peer->broken || !give(peer, &message, sizeof message);
    (void)pproc_end_input(&peer->process);
    peer->ended_well = !peer->broken && ends_within(peer, peer->answer_ms, &ended) && ended.status == HANDBACK_CAN &&
                       ended.signal_number == 0;
    if (!peer->ended_well) end_by_force(peer);
    peer->ended_well = pproc_close(&peer->process) == PPROC_OK && peer->ended_well;
}

static void peer_close(void *context) {
    handback_peer_end(context);
}

evhandback_program handback_peer_program(handback_peer *peer) {
    return (evhandback_program){.context = peer,
                                .max_reason = peer->max_reason,
                                .open = peer_open,
                                .push = peer_push,
                                .run = peer_run,
                                .look = peer_look,
                                .close = peer_close};
}
