/* Tests for hostsim_unix simulated Unix-domain socket listener twin. */
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

static void check_line_reply(ctest_t *t, punix_t *p, uint32_t conn) {
    unsigned char buf[32];
    size_t n = 0;
    CHECK_EQ_I64(t, punix_recv(p, conn, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK_EQ_MEM(t, buf, 6, "hello\n", 6);
    CHECK_EQ_I64(t, punix_recv(p, conn, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, punix_send(p, conn, (punix_cbuf_t){"ok\n", 3}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_I64(t, punix_close_conn(p, conn), PUNIX_OK);
}

static void t_client_line_answer_end(ctest_t *t) {
    static hostsim_unix u;
    hostsim_unix_init(&u, 1000);
    punix_t p;
    int32_t fds[4];
    int wfds[5];
    CHECK(t, punix_init(&p, hostsim_unix_table(), &u, (punix_slots_t){fds, wfds, 4}));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/sim/s.sock", 0600), PUNIX_OK);
    CHECK(t, u.bound && u.mode == 0600);
    CHECK_EQ_STR(t, u.path, "/run/sim/s.sock");
    uint32_t id = hostsim_unix_client_at(&u, 1050, "hello\n", 6);
    CHECK(t, id == 1 && hostsim_unix_client_end(&u, id, 1050));
    CHECK_EQ_I64(t, punix_wait(&p, 200), PUNIX_OK);
    CHECK_EQ_U64(t, hostsim_unix_now(&u), 1050);
    uint32_t conn = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    CHECK_EQ_U64(t, conn, 0);
    check_line_reply(t, &p, conn);
    const hostsim_unix_client *c = hostsim_unix_client_of(&u, id);
    CHECK(t, c != NULL && hostsim_unix_settled(&u, id));
    CHECK_EQ_U64(t, c->answer_len, 3);
    CHECK_EQ_MEM(t, c->answer, 3, "ok\n", 3);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

static void t_client_reset(ctest_t *t) {
    static hostsim_unix u;
    hostsim_unix_init(&u, 100);
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&p, hostsim_unix_table(), &u, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/sim/r.sock", 0600), PUNIX_OK);
    uint32_t id = hostsim_unix_client_at(&u, 100, "part", 4);
    CHECK(t, hostsim_unix_client_reset(&u, id, 120));
    uint32_t conn = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    unsigned char buf[16];
    size_t n = 0;
    CHECK_EQ_I64(t, punix_recv(&p, conn, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, punix_recv(&p, conn, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_AGAIN);
    hostsim_unix_advance(&u, 20);
    CHECK_EQ_I64(t, punix_recv(&p, conn, (punix_buf_t){buf, sizeof buf}, &n), PUNIX_NET);
    CHECK_EQ_I64(t, punix_send(&p, conn, (punix_cbuf_t){"x", 1}, &n), PUNIX_NET);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

static void t_table_full(ctest_t *t) {
    static hostsim_unix u;
    hostsim_unix_init(&u, 0);
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&p, hostsim_unix_table(), &u, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/sim/f.sock", 0600), PUNIX_OK);
    uint32_t c1 = hostsim_unix_client_at(&u, 0, "1", 1);
    uint32_t c2 = hostsim_unix_client_at(&u, 1, "2", 1);
    uint32_t c3 = hostsim_unix_client_at(&u, 2, "3", 1);
    CHECK(t, c1 == 1 && c2 == 2 && c3 == 3);
    hostsim_unix_advance(&u, 10);
    uint32_t conn = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    conn = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_AGAIN);
    CHECK_EQ_U64(t, conn, 99);
    CHECK(t, !hostsim_unix_client_of(&u, c3)->accepted);
    CHECK_EQ_I64(t, punix_close_conn(&p, 0), PUNIX_OK);
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    CHECK_EQ_U64(t, conn, 0);
    CHECK(t, hostsim_unix_client_of(&u, c3)->accepted);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

static void check_dup_refused(ctest_t *t, hostsim_unix *u, const char *path) {
    punix_t dup;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&dup, hostsim_unix_table(), u, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&dup, path, 0600), PUNIX_INUSE);
    CHECK(t, u->listening);
    CHECK(t, !punix_is_listening(&dup));
}

static void t_second_listener_refused_keeps_first_alive(ctest_t *t) {
    static hostsim_unix u;
    hostsim_unix_init(&u, 500);
    punix_t a;
    int32_t fdsa[2];
    int wfdsa[3];
    CHECK(t, punix_init(&a, hostsim_unix_table(), &u, (punix_slots_t){fdsa, wfdsa, 2}));
    CHECK_EQ_I64(t, punix_listen(&a, "/run/sim/dup.sock", 0600), PUNIX_OK);
    uint32_t id = hostsim_unix_client_at(&u, 500, "hello\n", 6);
    CHECK(t, id == 1 && hostsim_unix_client_end(&u, id, 500));
    check_dup_refused(t, &u, "/run/sim/dup.sock");
    CHECK(t, !hostsim_unix_client_of(&u, id)->refused);
    check_dup_refused(t, &u, "/run/sim/dup.sock");
    uint32_t conn = 99;
    CHECK_EQ_I64(t, punix_accept(&a, &conn), PUNIX_OK);
    CHECK_EQ_U64(t, conn, 0);
    check_line_reply(t, &a, conn);
    CHECK_EQ_I64(t, punix_close(&a), PUNIX_OK);
}

static void check_prior_refused(ctest_t *t, hostsim_unix *u) {
    uint32_t prior = hostsim_unix_client_at(u, 200, "old\n", 4);
    CHECK(t, prior == 1 && hostsim_unix_client_end(u, prior, 200));
    CHECK(t, hostsim_unix_client_of(u, prior)->refused && hostsim_unix_settled(u, prior));
    uint32_t future = hostsim_unix_client_at(u, 210, "fut\n", 4);
    CHECK(t, future == 2 && !hostsim_unix_client_of(u, future)->refused);
}

static void t_stale_socket_replaced_refuses_prior_clients(ctest_t *t) {
    static hostsim_unix u;
    hostsim_unix_init(&u, 200);
    u.stale_socket = true;
    check_prior_refused(t, &u);
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&p, hostsim_unix_table(), &u, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/sim/stale.sock", 0640), PUNIX_OK);
    CHECK(t, u.listening && u.bound && !u.stale_socket && u.mode == 0640);
    uint32_t conn = 99;
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_AGAIN);
    uint32_t live = hostsim_unix_client_at(&u, 200, "hello\n", 6);
    CHECK(t, live == 3 && hostsim_unix_client_end(&u, live, 200));
    CHECK_EQ_I64(t, punix_accept(&p, &conn), PUNIX_OK);
    check_line_reply(t, &p, conn);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

static void t_shared_clock_with_hostsim(ctest_t *t) {
    static hostsim sim;
    static hostsim_unix u;
    simclock_init(&sim.clock, 5000);
    sim.world.mono = simclock_port(&sim.clock);
    hostsim_unix_init_clock(&u, &sim.clock);
    CHECK_EQ_U64(t, hostsim_now(&sim), 5000);
    CHECK_EQ_U64(t, hostsim_unix_now(&u), 5000);
    hostsim_advance(&sim, 120);
    CHECK_EQ_U64(t, hostsim_unix_now(&u), 5120);
    hostsim_unix_advance(&u, 80);
    CHECK_EQ_U64(t, hostsim_now(&sim), 5200);
    punix_t p;
    int32_t fds[2];
    int wfds[3];
    CHECK(t, punix_init(&p, hostsim_unix_table(), &u, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(t, punix_listen(&p, "/run/sim/clk.sock", 0600), PUNIX_OK);
    uint32_t id = hostsim_unix_client_at(&u, 5250, "hi\n", 3);
    CHECK(t, id == 1);
    CHECK_EQ_I64(t, punix_wait(&p, 200), PUNIX_OK);
    CHECK_EQ_U64(t, hostsim_now(&sim), 5250);
    CHECK_EQ_U64(t, hostsim_unix_now(&u), 5250);
    CHECK_EQ_I64(t, punix_close(&p), PUNIX_OK);
}

CTEST_SUITE("hostsim_unix",
    {"client_line_answer_end", t_client_line_answer_end},
    {"client_reset", t_client_reset},
    {"table_full", t_table_full},
    {"second_listener_refused_keeps_first_alive", t_second_listener_refused_keeps_first_alive},
    {"stale_socket_replaced_refuses_prior_clients", t_stale_socket_replaced_refuses_prior_clients},
    {"shared_clock_with_hostsim", t_shared_clock_with_hostsim})
