#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_listen/posix_listen.h"

enum { PATIENCE_MS = 3000, ATTEMPTS = 3000, MOST_CLIENTS = 16, UNTOUCHED = 77 };

static int client_started(uint16_t port) {
    struct sockaddr_in address;
    int handle = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (handle < 0) return -1;
    memset(&address, 0, sizeof address);
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(handle, (const struct sockaddr *)&address, sizeof address) == 0 || errno == EINPROGRESS) return handle;
    (void)close(handle);
    return -1;
}

static bool client_connected(int handle) {
    struct pollfd entry = {.fd = handle, .events = POLLOUT, .revents = 0};
    int problem = 0;
    socklen_t length = (socklen_t)sizeof problem;
    if (handle < 0 || poll(&entry, 1, PATIENCE_MS) != 1) return false;
    return getsockopt(handle, SOL_SOCKET, SO_ERROR, &problem, &length) == 0 && problem == 0;
}

static uint32_t connect_clients(int *clients, uint32_t count, uint16_t port) {
    uint32_t connected = 0;
    for (uint32_t index = 0; index < count; index++) {
        clients[index] = connected == index ? client_started(port) : -1;
        connected += client_connected(clients[index]) ? 1u : 0u;
    }
    return connected;
}

static void close_clients(const int *clients, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (clients[index] >= 0) (void)close(clients[index]);
    }
}

static plis_rc_t accept_soon(plis_t *listener, uint32_t *slot) {
    plis_rc_t result = PLIS_AGAIN;
    for (uint32_t attempt = 0; attempt < ATTEMPTS && result == PLIS_AGAIN; attempt++) {
        result = plis_accept(listener, slot);
        if (result == PLIS_AGAIN) (void)poll(NULL, 0, 1);
    }
    return result;
}

static uint16_t listening_with(ctest_t *test, plis_t *listener, uint32_t connections, uint32_t backlog) {
    uint16_t port = 0;
    CHECK(test, plis_init_real(listener));
    CHECK_EQ_I64(test, plis_set_limits(listener, connections, backlog), PLIS_OK);
    CHECK_EQ_I64(test, plis_listen(listener, &port), PLIS_OK);
    return port;
}

static void t_eight_clients_are_taken_and_the_ninth_waits_for_a_free_place(ctest_t *test) {
    int clients[9];
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    uint16_t port = listening_with(test, &listener, 8, 16);
    CHECK_EQ_U64(test, connect_clients(clients, 9, port), 9);
    for (uint32_t index = 0; index < 8; index++) {
        CHECK_EQ_I64(test, accept_soon(&listener, &slot), PLIS_OK);
        CHECK_EQ_U64(test, slot, index);
    }
    slot = UNTOUCHED;
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_AGAIN);
    CHECK_EQ_U64(test, slot, UNTOUCHED);
    CHECK_EQ_I64(test, plis_wait(&listener, PATIENCE_MS), PLIS_OK);
    CHECK_EQ_I64(test, plis_close_conn(&listener, 5), PLIS_OK);
    CHECK_EQ_I64(test, accept_soon(&listener, &slot), PLIS_OK);
    CHECK_EQ_U64(test, slot, 5);
    close_clients(clients, 9);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
}

static void t_sixteen_clients_connect_before_the_first_is_taken(ctest_t *test) {
    int clients[MOST_CLIENTS];
    plis_t listener;
    uint16_t port = listening_with(test, &listener, 1, 16);
    CHECK_EQ_U64(test, connect_clients(clients, 16, port), 16);
    close_clients(clients, 16);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
}

static void t_four_clients_connect_to_a_backlog_of_four(ctest_t *test) {
    int clients[MOST_CLIENTS];
    plis_t listener;
    uint16_t port = listening_with(test, &listener, 1, 4);
    CHECK_EQ_U64(test, connect_clients(clients, 4, port), 4);
    close_clients(clients, 4);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
}

static void accept_clients(ctest_t *test, plis_t *listener, uint32_t count) {
    uint32_t slot = UNTOUCHED;
    for (uint32_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, accept_soon(listener, &slot), PLIS_OK);
        CHECK_EQ_U64(test, slot, index);
    }
}

static void t_twenty_four_clients_are_taken_and_the_next_waits(ctest_t *test) {
    int clients[25];
    plis_t listener;
    uint32_t slot = UNTOUCHED;
    uint16_t port = listening_with(test, &listener, 24, 64);
    CHECK_EQ_U64(test, connect_clients(clients, 25, port), 25);
    accept_clients(test, &listener, 24);
    slot = UNTOUCHED;
    CHECK_EQ_I64(test, plis_accept(&listener, &slot), PLIS_AGAIN);
    CHECK_EQ_U64(test, slot, UNTOUCHED);
    CHECK_EQ_I64(test, plis_wait(&listener, PATIENCE_MS), PLIS_OK);
    CHECK_EQ_I64(test, plis_close_conn(&listener, 17), PLIS_OK);
    CHECK_EQ_I64(test, accept_soon(&listener, &slot), PLIS_OK);
    CHECK_EQ_U64(test, slot, 17);
    close_clients(clients, 25);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
}

static void t_a_client_nobody_reads_does_not_wake_the_wait(ctest_t *test) {
    int clients[24];
    plis_t listener;
    uint8_t byte = 'x';
    uint32_t others = PLIS_WATCH_LISTENER | (0x00FFFFFFu & ~(1u << 9));
    uint16_t port = listening_with(test, &listener, 24, 64);
    CHECK_EQ_U64(test, connect_clients(clients, 24, port), 24);
    accept_clients(test, &listener, 24);
    CHECK_EQ_I64(test, write(clients[9], &byte, 1), 1);
    CHECK_EQ_I64(test, plis_wait_some(&listener, 1u << 9, PATIENCE_MS), PLIS_OK);
    CHECK_EQ_I64(test, plis_wait_some(&listener, others, 50), PLIS_AGAIN);
    CHECK_EQ_I64(test, write(clients[10], &byte, 1), 1);
    CHECK_EQ_I64(test, plis_wait_some(&listener, others, PATIENCE_MS), PLIS_OK);
    close_clients(clients, 24);
    CHECK_EQ_I64(test, plis_close(&listener), PLIS_OK);
}

CTEST_SUITE("posix_listen_limits_real",
            {"eight_clients_are_taken_and_the_ninth_waits_for_a_free_place",
             t_eight_clients_are_taken_and_the_ninth_waits_for_a_free_place},
            {"sixteen_clients_connect_before_the_first_is_taken", t_sixteen_clients_connect_before_the_first_is_taken},
            {"four_clients_connect_to_a_backlog_of_four", t_four_clients_connect_to_a_backlog_of_four},
            {"twenty_four_clients_are_taken_and_the_next_waits", t_twenty_four_clients_are_taken_and_the_next_waits},
            {"a_client_nobody_reads_does_not_wake_the_wait", t_a_client_nobody_reads_does_not_wake_the_wait})
