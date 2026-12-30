#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"

enum { STARTS_SHIFT = 32 };

static bool was_never_pushed(const sock_connection *slot) {
    uint8_t state = sock_state(slot);
    return state == SOCK_PHASE_READING || state == SOCK_PHASE_KEYS;
}

bool sock_rests(const void *self) {
    const sock *driver = self;
    if (driver == NULL || sock_holding(driver)) return false;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &driver->connections[index];
        if (sock_state(slot) != SOCK_PHASE_FREE && !was_never_pushed(slot)) return false;
    }
    return true;
}

static void take_one(sock *driver, uint32_t index, const sock_connection *left) {
    sock_connection *slot = &driver->connections[index];
    uint64_t until = sock_later(sock_now(driver), SOCK_REQUEST_MS);
    memcpy(slot, left, sizeof *slot);
    driver->counter++;
    slot->conn = driver->starts << STARTS_SHIFT | driver->counter;
    slot->deadline_ms = until;
    slot->socket_ms = until;
}

void sock_take_over(sock *socket_driver, sock *left) {
    uint64_t after = 0;
    if (socket_driver == NULL || left == NULL) return;
    socket_driver->answered_ms = 0;
    if (socket_driver->starts == 0) sock_restart(socket_driver, evhost_starts(socket_driver->config.host));
    for (uint32_t index = sock_next(left, after); index < SOCK_NONE; index = sock_next(left, after)) {
        const sock_connection *slot = &left->connections[index];
        after = slot->conn;
        if (was_never_pushed(slot)) take_one(socket_driver, index, slot);
    }
    memset(left, 0, sizeof *left);
}
