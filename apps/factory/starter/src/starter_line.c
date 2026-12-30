#include <errno.h>
#include <poll.h>
#include <string.h>

#include "apps/factory/starter/src/starter_parts.h"

enum { SOCKET_MODE = 0600, CALLER_MS = 2000, ENDING_MS = 10, ASK_MS = 10000 };

enum { WATCHED_LISTENER = 0, WATCHED_PIPE, WATCHED_PROGRAM, WATCHED_CALLERS, WAITED = WATCHED_CALLERS + STARTER_CALLERS };

static const char socket_name[] = "socket";

bool starter_listen(starter *self) {
    const punix_slots_t slots = {self->caller_fds, self->wait_fds, STARTER_CALLERS};
    char path[STARTER_PATH];
    if (!starter_path(self, path, socket_name, "") || !punix_init_real(&self->listener, slots)) return false;
    return punix_listen(&self->listener, path, SOCKET_MODE) == PUNIX_OK;
}

static void answer_caller(starter *self, uint32_t slot, core_str_t order) {
    core_buf_t answer;
    size_t sent = 0;
    CORE_BUF_START(&answer, self->answer);
    starter_order_do(self, order, &answer);
    if (punix_send(&self->listener, slot, (punix_cbuf_t){self->answer, core_buf_len(&answer)}, &sent) != PUNIX_OK || sent < core_buf_len(&answer)) {
        starter_says(self, "an answer did not reach the one who asked", NULL);
    }
    punix_drop_conn(&self->listener, slot);
}

static void serve_caller(starter *self, uint32_t slot) {
    starter_caller *caller = &self->callers[slot];
    const punix_buf_t room = {caller->order + caller->bytes, sizeof caller->order - caller->bytes};
    size_t got = 0;
    const punix_rc_t said = punix_recv(&self->listener, slot, room, &got);
    const char *end;
    caller->bytes += got & UINT8_MAX;
    end = memchr(caller->order, '\n', caller->bytes);
    if (end != NULL) {
        answer_caller(self, slot, (core_str_t){caller->order, (size_t)(end - caller->order)});
        return;
    }
    if (said == PUNIX_AGAIN && starter_now(self) < caller->since_ms + CALLER_MS) return;
    if (said != PUNIX_OK || got == 0 || caller->bytes == sizeof caller->order) punix_drop_conn(&self->listener, slot);
}

void starter_serve(starter *self) {
    uint32_t slot = 0;
    while (punix_accept(&self->listener, &slot) == PUNIX_OK) {
        self->callers[slot] = (starter_caller){.since_ms = starter_now(self)};
    }
    for (slot = 0; slot < STARTER_CALLERS; slot++) {
        if (punix_conn_open(&self->listener, slot)) serve_caller(self, slot);
    }
}

static uint64_t until(uint64_t now, uint64_t then, uint64_t most) {
    if (then <= now) return 0;
    return then - now < most ? then - now : most;
}

static uint64_t sleep_ms(starter *self, uint64_t most) {
    const starter_times *times = &self->setup.times;
    const uint64_t now = starter_now(self);
    const starter_stage stage = self->note.stage;
    if (self->state == STARTER_WAITS) return until(now, self->next_ms, most);
    if (self->state == STARTER_ENDING) return most < ENDING_MS ? most : ENDING_MS;
    if (self->state != STARTER_LIVE || self->note.why != STARTER_WHY_NOT) return most;
    if (stage == STARTER_RUNS) return until(now, self->note.begun_ms + times->ready_ms, most);
    if (stage == STARTER_READY && !self->settled) return until(now, self->note.begun_ms + times->trial_ms, most);
    return most;
}

static struct pollfd watch_for(int64_t descriptor) {
    struct pollfd watched = {.fd = -1, .events = POLLIN};
    if (descriptor >= 0 && !pproc_int32_of(descriptor, &watched.fd)) watched.fd = -1;
    return watched;
}

void starter_sleep(starter *self, uint32_t most_ms) {
    struct pollfd watched[WAITED];
    const bool lives = self->program.process >= 0;
    int32_t wait_ms = 0;
    if (!pproc_int32_of((int64_t)sleep_ms(self, most_ms), &wait_ms)) wait_ms = INT32_MAX;
    watched[WATCHED_LISTENER] = watch_for(self->listener.lfd);
    watched[WATCHED_PIPE] = watch_for(self->program.pipe);
    watched[WATCHED_PROGRAM] = watch_for(self->program.watch >= 0 || !lives ? self->program.watch : self->program.child.pidfd);
    for (uint32_t slot = 0; slot < STARTER_CALLERS; slot++) {
        watched[slot + WATCHED_CALLERS] = watch_for(punix_conn_open(&self->listener, slot) ? self->caller_fds[slot] : -1);
    }
    (void)poll(watched, WAITED, wait_ms);
}

static bool send_order(int32_t line, core_str_t order) {
    const char end = '\n';
    if (punix_sys_libc.send(NULL, line, order.ptr, order.len) != (int64_t)order.len) return false;
    return punix_sys_libc.send(NULL, line, &end, 1) == 1;
}

static bool read_answer(int32_t line, core_buf_t *answer) {
    char piece[STARTER_ORDER_BYTES];
    int64_t got = 1;
    while (got > 0) {
        if (punix_sys_libc.wait_fd(NULL, line, false, ASK_MS) <= 0) return false;
        got = punix_sys_libc.recv(NULL, line, piece, sizeof piece);
        if (got > 0) core_buf_put(answer, piece, (size_t)got);
    }
    return got == 0 && core_buf_len(answer) > 0;
}

static bool ask_starter(starter *self, core_str_t order, core_buf_t *answer, bool *nobody) {
    char path[STARTER_PATH];
    int32_t line = -1;
    int64_t said;
    bool good;
    if (!starter_path(self, path, socket_name, "") || !pproc_int32_of(punix_sys_libc.socket(NULL), &line) || line < 0) return false;
    said = punix_sys_libc.connect(NULL, line, path);
    *nobody = said == -(int64_t)ENOENT || said == -(int64_t)ECONNREFUSED;
    good = said == 0 && send_order(line, order) && read_answer(line, answer);
    (void)punix_sys_libc.close(NULL, line);
    return good;
}

bool starter_ask(starter *self, const char *folder, core_str_t order, core_buf_t *answer) {
    const core_str_t name = core_str_from_cstr(folder);
    bool nobody = false;
    memset(self, 0, sizeof *self);
    if (name.len == 0 || name.len >= sizeof self->folder) return false;
    memcpy(self->folder, name.ptr, name.len);
    if (ask_starter(self, order, answer, &nobody)) return true;
    if (!nobody) return false;
    if (starter_load(self, folder)) {
        starter_order_do(self, order, answer);
        starter_unload(self);
        return true;
    }
    starter_unload(self);
    return false;
}
