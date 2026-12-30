#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/tests/kit.h"

enum { SAID_MOST = 16, WATCH_NOW = 500000 };

typedef struct watch_seen {
    pnet_step_t step[SAID_MOST];
    pnet_addr_t addr[SAID_MOST];
    size_t count;
    const pnet_addr_t *known;
    uint64_t now;
} watch_seen;

static watch_seen seen;
static pnet_t connection;

static uint64_t seen_now(void *ctx) {
    const watch_seen *self = ctx;
    return self->now;
}

static const ports_clock_ops_t clock_ops = {.now_ms = seen_now};

static const pnet_addr_t *seen_known(void *ctx, const char *host) {
    const watch_seen *self = ctx;
    return strcmp(host, "h") == 0 ? self->known : NULL;
}

static void seen_said(void *ctx, pnet_step_t step, const pnet_addr_t *addr) {
    watch_seen *self = ctx;
    if (self->count >= SAID_MOST) return;
    self->step[self->count] = step;
    if (addr != NULL) self->addr[self->count] = *addr;
    self->count++;
}

static pnet_watch_t watch_of(void) {
    return (pnet_watch_t){.ctx = &seen, .clock = {.ops = &clock_ops, .ctx = &seen}, .known = seen_known, .said = seen_said};
}

static pnet_rc_t connect_watched(ctest_t *t, uint64_t deadline) {
    static pnet_watch_t watch;
    watch = watch_of();
    CHECK(t, pnet_init_watched(&connection, &k_sys, &k_token, &watch));
    return pnet_connect(&connection, kit_str("h"), K_TOKEN_PORT, deadline);
}

static void start(void) {
    posix_net_kit_reset();
    seen = (watch_seen){.now = WATCH_NOW};
}

static void expect_steps(ctest_t *t, const pnet_step_t *steps, size_t count) {
    CHECK_EQ_U64(t, seen.count, count);
    for (size_t i = 0; i < count && i < seen.count; i++) CHECK_EQ_I64(t, seen.step[i], steps[i]);
}

static void t_a_watch_without_a_part_is_refused(ctest_t *t) {
    pnet_watch_t whole = watch_of();
    static pnet_watch_t broken[4];
    static const ports_clock_ops_t no_clock;
    start();
    for (size_t i = 0; i < 4; i++) broken[i] = whole;
    broken[0].clock.ops = NULL;
    broken[1].clock.ops = &no_clock;
    broken[2].known = NULL;
    broken[3].said = NULL;
    for (size_t i = 0; i < 4; i++) CHECK(t, !pnet_init_watched(&connection, &k_sys, &k_token, &broken[i]));
    CHECK(t, !pnet_init_watched(&connection, &k_sys, &k_token, NULL));
    CHECK(t, !pnet_init_watched(NULL, &k_sys, &k_token, &whole));
    KIT_NOSEQ(t);
}

static void t_a_looked_up_name_says_each_step(ctest_t *t) {
    static const pnet_step_t steps[] = {PNET_LOOKING, PNET_FOUND, PNET_TRYING, PNET_TRYING, PNET_REACHED};
    start();
    K.addrs[0] = kit_v4(10, 0, 0, 1);
    K.addrs[1] = kit_v4(10, 0, 0, 2);
    K.naddrs = 2;
    KIT_SET(conn, -ECONNREFUSED, -EINPROGRESS);
    CHECK_EQ_I64(t, connect_watched(t, PORTS_NO_DEADLINE), PNET_OK);
    expect_steps(t, steps, sizeof steps / sizeof steps[0]);
    CHECK(t, memcmp(&seen.addr[4], &K.addrs[1], sizeof seen.addr[4]) == 0);
}

static void t_a_known_address_is_the_only_one_tried(ctest_t *t) {
    static const pnet_step_t steps[] = {PNET_FOUND, PNET_TRYING};
    pnet_addr_t known = kit_v4(10, 0, 0, 9);
    start();
    seen.known = &known;
    KIT_SET(conn, -ECONNREFUSED);
    CHECK_EQ_I64(t, connect_watched(t, PORTS_NO_DEADLINE), PNET_E_NET);
    expect_steps(t, steps, sizeof steps / sizeof steps[0]);
    CHECK_EQ_U64(t, K.resolve_calls, 0);
    CHECK_EQ_U64(t, K.nconn, 1);
    CHECK(t, memcmp(&K.conn_addr[0], &known, sizeof known) == 0);
}

static void t_a_failed_lookup_still_says_that_it_ended(ctest_t *t) {
    static const pnet_step_t steps[] = {PNET_LOOKING, PNET_FOUND};
    start();
    K.resolve_rc = -1;
    CHECK_EQ_I64(t, connect_watched(t, PORTS_NO_DEADLINE), PNET_E_NET);
    expect_steps(t, steps, sizeof steps / sizeof steps[0]);
}

static void t_the_clock_of_the_watch_decides_the_deadline(ctest_t *t) {
    start();
    CHECK_EQ_I64(t, connect_watched(t, WATCH_NOW), PNET_E_TIMEOUT);
    KIT_NOSEQ(t);
    CHECK_EQ_I64(t, connect_watched(t, WATCH_NOW + 1), PNET_OK);
}

CTEST_SUITE("posix_net_watch", {"a_watch_without_a_part_is_refused", t_a_watch_without_a_part_is_refused},
            {"a_looked_up_name_says_each_step", t_a_looked_up_name_says_each_step},
            {"a_known_address_is_the_only_one_tried", t_a_known_address_is_the_only_one_tried},
            {"a_failed_lookup_still_says_that_it_ended", t_a_failed_lookup_still_says_that_it_ended},
            {"the_clock_of_the_watch_decides_the_deadline", t_the_clock_of_the_watch_decides_the_deadline})
