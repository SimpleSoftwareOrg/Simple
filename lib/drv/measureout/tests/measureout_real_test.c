#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/measureout/tests/measureout_kit.h"

enum { SECOND_MS = 1000, CALLS = 1000000, CALLS_A_TURN = 100, PIECE_BYTES = 4096 };

static const char hub[] = "hub.sock";
static measureout_kit kit;
static qmp_sys watched;
static uint32_t may_block;
static char folder[32];

static int64_t watch_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    if ((fcntl(descriptor, F_GETFL) & O_NONBLOCK) != 0) return qmp_sys_libc.send(context, descriptor, buf, len);
    may_block++;
    return -1;
}

static bool enter(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "measureout.%d", (int)getpid());
    if (chdir(base != NULL ? base : "/tmp") != 0) return false;
    return mkdir(folder, 0700) == 0 && chdir(folder) == 0;
}

static bool open_real(void) {
    measureout_settings settings = measureout_kit_settings(&kit, MEASUREOUT_BUFFER_BYTES);
    if (!enter()) return false;
    watched = qmp_sys_libc;
    watched.send = watch_send;
    may_block = 0;
    settings.sys = &watched;
    settings.place = core_str_from_cstr(hub);
    return measureout_init(&kit.out, &settings);
}

static void leave(ctest_t *test) {
    measureout_close(&kit.out);
    CHECK_EQ_I64(test, unlink(hub), 0);
    CHECK_EQ_I64(test, chdir(".."), 0);
    CHECK_EQ_I64(test, rmdir(folder), 0);
}

static int32_t collector_starts(void) {
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    int32_t listener = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    memcpy(address.sun_path, hub, sizeof hub);
    (void)unlink(hub);
    if (bind(listener, (const struct sockaddr *)(const void *)&address, sizeof address) != 0) return -1;
    return listen(listener, 2) == 0 ? listener : -1;
}

static int32_t collector_accepts(int32_t listener) {
    measureout_kit_begin(&kit);
    return accept(listener, NULL, NULL);
}

static uint64_t collector_reads(int32_t connection) {
    static unsigned char piece[PIECE_BYTES];
    uint64_t all = 0;
    ssize_t got = recv(connection, piece, sizeof piece, MSG_DONTWAIT);
    while (got > 0) {
        measureout_kit_take(&kit, piece, (size_t)got);
        all += (uint64_t)got;
        got = recv(connection, piece, sizeof piece, MSG_DONTWAIT);
    }
    return all;
}

static void say_a_million(void) {
    for (uint32_t turn = 0; turn < CALLS / CALLS_A_TURN; turn++) {
        measureout_kit_say(&kit, CALLS_A_TURN);
        measureout_kit_turn(&kit, turn);
    }
}

static void t_r4_a_real_socket_that_nobody_reads(ctest_t *test) {
    int32_t listener = -1;
    int32_t connection = -1;
    CHECK(test, open_real());
    listener = collector_starts();
    CHECK(test, listener >= 0);
    say_a_million();
    CHECK_EQ_U64(test, may_block, 0);
    CHECK(test, kit.out.dropped_total > CALLS / 2);
    connection = collector_accepts(listener);
    while (collector_reads(connection) > 0u) measureout_kit_turn(&kit, CALLS);
    CHECK(test, kit.arrived > 0u);
    CHECK(test, kit.has_source && measureout_kit_is_exact(&kit));
    CHECK(test, close(connection) == 0 && close(listener) == 0);
    leave(test);
}

static void t_a_real_collector_comes_and_goes(ctest_t *test) {
    int32_t listener = -1;
    CHECK(test, open_real());
    measureout_kit_say(&kit, 2);
    measureout_kit_turn(&kit, 0);
    for (uint32_t life = 1; life <= 3u; life++) {
        int32_t connection = -1;
        listener = collector_starts();
        measureout_kit_turn(&kit, life * 2u * SECOND_MS - SECOND_MS);
        connection = collector_accepts(listener);
        CHECK(test, connection >= 0 && collector_reads(connection) > 0u);
        CHECK(test, kit.has_source && kit.arrived == life * 2u && measureout_kit_is_exact(&kit));
        CHECK(test, close(connection) == 0 && close(listener) == 0);
        measureout_kit_say(&kit, 2);
        measureout_kit_turn(&kit, life * 2u * SECOND_MS);
    }
    CHECK_EQ_U64(test, may_block, 0);
    leave(test);
}

CTEST_SUITE("measureout_real",
            {"r4_a_real_socket_that_nobody_reads", t_r4_a_real_socket_that_nobody_reads},
            {"a_real_collector_comes_and_goes", t_a_real_collector_comes_and_goes})
