#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/io/posix_listen/posix_listen.h"

enum {
    ROOM_FUZZ_ROOM = 24,
    ROOM_FUZZ_BACKLOG = 64,
    ROOM_FUZZ_DEFAULT = 4,
    ROOM_FUZZ_SLOTS = 32,
    ROOM_FUZZ_MAX_WATCH = 25,
    ROOM_FUZZ_MAX_BYTES = 512,
    ROOM_FUZZ_LISTENER_FD = 9,
    ROOM_FUZZ_FIRST_HANDLE = 100,
    ROOM_FUZZ_PORT = 40123,
    ROOM_FUZZ_UNTOUCHED = 77
};

typedef struct room_fuzz_state {
    int handles[ROOM_FUZZ_SLOTS];
    uint32_t connections;
    uint32_t backlog;
    uint32_t accepted;
    int watched[ROOM_FUZZ_MAX_WATCH];
    size_t watched_count;
    int closed[ROOM_FUZZ_MAX_WATCH];
    size_t closed_count;
    int seen_backlog;
    uint32_t mask;
} room_fuzz_state;

static void room_fuzz_require(bool holds) {
    if (!holds) abort();
}

static room_fuzz_state *room_fuzz_cast_state(void *context) {
    room_fuzz_require(context != NULL);
    return (room_fuzz_state *)context;
}

static int64_t room_fuzz_socket(void *context) {
    (void)room_fuzz_cast_state(context);
    return ROOM_FUZZ_LISTENER_FD;
}

static int64_t room_fuzz_reuse_addr(void *context, int handle) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    return 0;
}

static int64_t room_fuzz_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    (void)address;
    (void)port;
    return 0;
}

static int64_t room_fuzz_listen(void *context, int handle, int backlog) {
    room_fuzz_state *state = room_fuzz_cast_state(context);
    (void)handle;
    state->seen_backlog = backlog;
    return 0;
}

static int64_t room_fuzz_getsockname(void *context, int handle, uint16_t *port) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    *port = ROOM_FUZZ_PORT;
    return 0;
}

static int64_t room_fuzz_accept(void *context, int handle) {
    room_fuzz_state *state = room_fuzz_cast_state(context);
    uint32_t number = state->accepted;
    (void)handle;
    state->accepted = number + 1u;
    return (int64_t)ROOM_FUZZ_FIRST_HANDLE + number;
}

static int64_t room_fuzz_recv(void *context, int handle, void *buffer, size_t capacity) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    (void)buffer;
    (void)capacity;
    return 0;
}

static int64_t room_fuzz_send(void *context, int handle, const void *buffer, size_t length) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    (void)buffer;
    (void)length;
    return 0;
}

static int64_t room_fuzz_close(void *context, int handle) {
    room_fuzz_state *state = room_fuzz_cast_state(context);
    room_fuzz_require(state->closed_count < ROOM_FUZZ_MAX_WATCH);
    state->closed[state->closed_count++] = handle;
    return 0;
}

static int64_t room_fuzz_wait_readable(void *context, const int *handles, size_t count, uint32_t timeout_ms) {
    room_fuzz_state *state = room_fuzz_cast_state(context);
    (void)timeout_ms;
    room_fuzz_require(count <= ROOM_FUZZ_MAX_WATCH);
    room_fuzz_require(count == 0u || handles != NULL);
    for (size_t index = 0; index < count; index++) {
        state->watched[index] = handles[index];
    }
    state->watched_count = count;
    return 1;
}

static int64_t room_fuzz_wait_fd(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    (void)room_fuzz_cast_state(context);
    (void)handle;
    (void)want_write;
    (void)timeout_ms;
    return 1;
}

static const plis_sys_t room_fuzz_table = {room_fuzz_socket,      room_fuzz_reuse_addr, room_fuzz_bind,
                                           room_fuzz_listen,      room_fuzz_getsockname, room_fuzz_accept,
                                           room_fuzz_recv,        room_fuzz_send,        room_fuzz_close,
                                           room_fuzz_wait_readable, room_fuzz_wait_fd};

static void room_fuzz_check_open(const room_fuzz_state *state, const plis_t *listener) {
    for (uint32_t place = 0; place < ROOM_FUZZ_SLOTS; place++) {
        bool expected = state->handles[place] != 0;
        room_fuzz_require(plis_conn_open(listener, place) == expected);
    }
}

static void room_fuzz_check_watched(const room_fuzz_state *state, uint32_t watch) {
    size_t count = 0;
    if ((watch & (1u << ROOM_FUZZ_ROOM)) != 0u) {
        room_fuzz_require(count < state->watched_count && state->watched[count] == ROOM_FUZZ_LISTENER_FD);
        count++;
    }
    for (uint32_t slot = 0; slot < ROOM_FUZZ_ROOM; slot++) {
        if (state->handles[slot] != 0 && (watch & (1u << slot)) != 0u) {
            room_fuzz_require(count < state->watched_count && state->watched[count] == state->handles[slot]);
            count++;
        }
    }
    room_fuzz_require(count == state->watched_count);
}

static void room_fuzz_listen_check(room_fuzz_state *state, plis_t *listener) {
    uint16_t port = 0;
    state->seen_backlog = -1;
    room_fuzz_require(plis_listen(listener, &port) == PLIS_OK);
    room_fuzz_require(port == ROOM_FUZZ_PORT);
    room_fuzz_require(state->seen_backlog >= 0 && (uint32_t)state->seen_backlog == state->backlog);
}

static void room_fuzz_do_accept(room_fuzz_state *state, plis_t *listener) {
    uint32_t free_place = 0;
    uint32_t slot = ROOM_FUZZ_UNTOUCHED;
    uint32_t before = state->accepted;
    while (free_place < state->connections && state->handles[free_place] != 0) {
        free_place++;
    }
    plis_rc_t result = plis_accept(listener, &slot);
    if (free_place < state->connections) {
        room_fuzz_require(result == PLIS_OK && slot == free_place);
        room_fuzz_require(state->accepted == before + 1u);
        state->handles[free_place] = (int)(ROOM_FUZZ_FIRST_HANDLE + before);
        return;
    }
    room_fuzz_require(result == PLIS_AGAIN && slot == ROOM_FUZZ_UNTOUCHED);
    room_fuzz_require(state->accepted == before);
}

static void room_fuzz_do_close_conn(room_fuzz_state *state, plis_t *listener, uint32_t place) {
    plis_rc_t result = plis_close_conn(listener, place);
    if (state->handles[place] != 0) {
        room_fuzz_require(result == PLIS_OK && state->closed_count == 1u);
        room_fuzz_require(state->closed[0] == state->handles[place]);
        state->handles[place] = 0;
        return;
    }
    room_fuzz_require(result == PLIS_ARG && state->closed_count == 0u);
}

static void room_fuzz_do_cycle(room_fuzz_state *state, plis_t *listener) {
    size_t count = 0;
    room_fuzz_require(plis_close(listener) == PLIS_OK);
    for (uint32_t slot = 0; slot < ROOM_FUZZ_ROOM; slot++) {
        if (state->handles[slot] != 0) {
            room_fuzz_require(count < state->closed_count && state->closed[count] == state->handles[slot]);
            state->handles[slot] = 0;
            count++;
        }
    }
    room_fuzz_require(count < state->closed_count && state->closed[count] == ROOM_FUZZ_LISTENER_FD);
    count++;
    room_fuzz_require(count == state->closed_count);
    room_fuzz_listen_check(state, listener);
}

static void room_fuzz_do_step(room_fuzz_state *state, plis_t *listener, uint8_t value) {
    uint32_t step = (uint32_t)value >> 5;
    uint32_t place = (uint32_t)value & 31u;
    state->watched_count = 0;
    state->closed_count = 0;
    if (step <= 2u) {
        room_fuzz_do_accept(state, listener);
    } else if (step == 3u) {
        room_fuzz_do_close_conn(state, listener, place);
    } else if (step == 4u) {
        state->mask = ((state->mask & 0x07FFFFFFu) << 5) | place;
        room_fuzz_require(plis_wait_some(listener, state->mask, 1u) == PLIS_OK);
        room_fuzz_check_watched(state, state->mask);
    } else if (step == 5u) {
        room_fuzz_require(plis_wait(listener, 1u) == PLIS_OK);
        room_fuzz_check_watched(state, 0x01FFFFFFu);
    } else if (step == 6u) {
        room_fuzz_do_cycle(state, listener);
    } else {
        room_fuzz_require(plis_set_limits(listener, 1u, 1u) == PLIS_ARG);
    }
}

static void room_fuzz_configure(room_fuzz_state *state, plis_t *listener, uint32_t connections, uint32_t backlog) {
    bool valid = connections >= 1u && connections <= ROOM_FUZZ_ROOM && backlog >= 1u && backlog <= ROOM_FUZZ_BACKLOG;
    plis_rc_t result = plis_set_limits(listener, connections, backlog);
    if (valid) {
        room_fuzz_require(result == PLIS_OK);
        state->connections = connections;
        state->backlog = backlog;
        return;
    }
    room_fuzz_require(result == PLIS_ARG);
    state->connections = ROOM_FUZZ_DEFAULT;
    state->backlog = ROOM_FUZZ_DEFAULT;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static room_fuzz_state state;
    static plis_t listener;
    size_t limit = size < ROOM_FUZZ_MAX_BYTES ? size : ROOM_FUZZ_MAX_BYTES;
    if (limit < 2u) return 0;
    memset(&state, 0, sizeof state);
    room_fuzz_require(plis_init(&listener, &room_fuzz_table, &state));
    room_fuzz_configure(&state, &listener, data[0], data[1]);
    room_fuzz_listen_check(&state, &listener);
    room_fuzz_check_open(&state, &listener);
    for (size_t index = 2u; index < limit; index++) {
        room_fuzz_do_step(&state, &listener, data[index]);
        room_fuzz_check_open(&state, &listener);
    }
    return 0;
}
