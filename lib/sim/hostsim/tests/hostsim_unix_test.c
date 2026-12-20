#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

static void check_line_reply(ctest_t *test, punix_t *listener, uint32_t conn) {
    unsigned char buf[32];
    size_t io_len = 0;
    CHECK_EQ_I64(test, punix_recv(listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 6);
    CHECK_EQ_MEM(test, buf, 6, "hello\n", 6);
    CHECK_EQ_I64(test, punix_recv(listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 0);
    CHECK_EQ_I64(test, punix_send(listener, conn, (punix_cbuf_t){"ok\n", 3}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 3);
    CHECK_EQ_I64(test, punix_close_conn(listener, conn), PUNIX_OK);
}

static void t_client_line_answer_end(ctest_t *test) {
    static hostsim_unix unix_sim;
    hostsim_unix_init(&unix_sim, 1000);
    punix_t listener;
    int32_t fds[4];
    int wfds[5];
    CHECK(test, punix_init(&listener, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds, wfds, 4}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/sim/s.sock", 0600), PUNIX_OK);
    CHECK(test, unix_sim.bound && unix_sim.mode == 0600);
    CHECK_EQ_STR(test, unix_sim.path, "/run/sim/s.sock");
    uint32_t client_id = hostsim_unix_client_at(&unix_sim, 1050, "hello\n", 6);
    CHECK(test, client_id == 1 && hostsim_unix_client_end(&unix_sim, client_id, 1050));
    CHECK_EQ_I64(test, punix_wait(&listener, 200), PUNIX_OK);
    CHECK_EQ_U64(test, hostsim_unix_now(&unix_sim), 1050);
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, conn, 0);
    check_line_reply(test, &listener, conn);
    const hostsim_unix_client *cli = hostsim_unix_client_of(&unix_sim, client_id);
    CHECK(test, cli != NULL && hostsim_unix_settled(&unix_sim, client_id));
    CHECK_EQ_U64(test, cli->answer_len, 3);
    CHECK_EQ_MEM(test, cli->answer, 3, "ok\n", 3);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void t_client_reset(ctest_t *test) {
    static hostsim_unix unix_sim;
    hostsim_unix_init(&unix_sim, 100);
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&listener, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/sim/r.sock", 0600), PUNIX_OK);
    uint32_t client_id = hostsim_unix_client_at(&unix_sim, 100, "part", 4);
    CHECK(test, hostsim_unix_client_reset(&unix_sim, client_id, 120));
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    unsigned char buf[16];
    size_t io_len = 0;
    CHECK_EQ_I64(test, punix_recv(&listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_OK);
    CHECK_EQ_U64(test, io_len, 4);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_AGAIN);
    hostsim_unix_advance(&unix_sim, 20);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, (punix_buf_t){buf, sizeof buf}, &io_len), PUNIX_NET);
    CHECK_EQ_I64(test, punix_send(&listener, conn, (punix_cbuf_t){"x", 1}, &io_len), PUNIX_NET);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void t_table_full(ctest_t *test) {
    static hostsim_unix unix_sim;
    hostsim_unix_init(&unix_sim, 0);
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&listener, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/sim/f.sock", 0600), PUNIX_OK);
    uint32_t first_id = hostsim_unix_client_at(&unix_sim, 0, "1", 1);
    uint32_t second_id = hostsim_unix_client_at(&unix_sim, 1, "2", 1);
    uint32_t third_id = hostsim_unix_client_at(&unix_sim, 2, "3", 1);
    CHECK(test, first_id == 1 && second_id == 2 && third_id == 3);
    hostsim_unix_advance(&unix_sim, 10);
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_AGAIN);
    CHECK_EQ_U64(test, conn, 99);
    CHECK(test, !hostsim_unix_client_of(&unix_sim, third_id)->accepted);
    CHECK_EQ_I64(test, punix_close_conn(&listener, 0), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, conn, 0);
    CHECK(test, hostsim_unix_client_of(&unix_sim, third_id)->accepted);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void check_dup_refused(ctest_t *test, hostsim_unix *unix_sim, const char *path) {
    punix_t dup;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&dup, hostsim_unix_table(), unix_sim, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&dup, path, 0600), PUNIX_INUSE);
    CHECK(test, unix_sim->listening);
    CHECK(test, !punix_is_listening(&dup));
}

static void t_second_listener_refused_keeps_first_alive(ctest_t *test) {
    static hostsim_unix unix_sim;
    hostsim_unix_init(&unix_sim, 500);
    punix_t first;
    int32_t fds_first[2];
    int wfds_first[3];
    CHECK(test, punix_init(&first, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds_first, wfds_first, 2}));
    CHECK_EQ_I64(test, punix_listen(&first, "/run/sim/dup.sock", 0600), PUNIX_OK);
    uint32_t client_id = hostsim_unix_client_at(&unix_sim, 500, "hello\n", 6);
    CHECK(test, client_id == 1 && hostsim_unix_client_end(&unix_sim, client_id, 500));
    check_dup_refused(test, &unix_sim, "/run/sim/dup.sock");
    CHECK(test, !hostsim_unix_client_of(&unix_sim, client_id)->refused);
    check_dup_refused(test, &unix_sim, "/run/sim/dup.sock");
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(&first, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, conn, 0);
    check_line_reply(test, &first, conn);
    CHECK_EQ_I64(test, punix_close(&first), PUNIX_OK);
}

static void check_prior_refused(ctest_t *test, hostsim_unix *unix_sim) {
    uint32_t prior = hostsim_unix_client_at(unix_sim, 200, "old\n", 4);
    CHECK(test, prior == 1 && hostsim_unix_client_end(unix_sim, prior, 200));
    CHECK(test, hostsim_unix_client_of(unix_sim, prior)->refused && hostsim_unix_settled(unix_sim, prior));
    uint32_t future = hostsim_unix_client_at(unix_sim, 210, "fut\n", 4);
    CHECK(test, future == 2 && !hostsim_unix_client_of(unix_sim, future)->refused);
}

static void t_stale_socket_replaced_refuses_prior_clients(ctest_t *test) {
    static hostsim_unix unix_sim;
    hostsim_unix_init(&unix_sim, 200);
    unix_sim.stale_socket = true;
    check_prior_refused(test, &unix_sim);
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&listener, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/sim/stale.sock", 0640), PUNIX_OK);
    CHECK(test, unix_sim.listening && unix_sim.bound && !unix_sim.stale_socket && unix_sim.mode == 0640);
    uint32_t conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_AGAIN);
    uint32_t live = hostsim_unix_client_at(&unix_sim, 200, "hello\n", 6);
    CHECK(test, live == 3 && hostsim_unix_client_end(&unix_sim, live, 200));
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    check_line_reply(test, &listener, conn);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

static void t_shared_clock_with_hostsim(ctest_t *test) {
    static hostsim sim;
    static hostsim_unix unix_sim;
    simclock_init(&sim.clock, 5000);
    sim.world.mono = simclock_port(&sim.clock);
    hostsim_unix_init_clock(&unix_sim, &sim.clock);
    CHECK_EQ_U64(test, hostsim_now(&sim), 5000);
    CHECK_EQ_U64(test, hostsim_unix_now(&unix_sim), 5000);
    hostsim_advance(&sim, 120);
    CHECK_EQ_U64(test, hostsim_unix_now(&unix_sim), 5120);
    hostsim_unix_advance(&unix_sim, 80);
    CHECK_EQ_U64(test, hostsim_now(&sim), 5200);
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    CHECK(test, punix_init(&listener, hostsim_unix_table(), &unix_sim, (punix_slots_t){fds, wfds, 2}));
    CHECK_EQ_I64(test, punix_listen(&listener, "/run/sim/clk.sock", 0600), PUNIX_OK);
    uint32_t client_id = hostsim_unix_client_at(&unix_sim, 5250, "hi\n", 3);
    CHECK(test, client_id == 1);
    CHECK_EQ_I64(test, punix_wait(&listener, 200), PUNIX_OK);
    CHECK_EQ_U64(test, hostsim_now(&sim), 5250);
    CHECK_EQ_U64(test, hostsim_unix_now(&unix_sim), 5250);
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
}

CTEST_SUITE("hostsim_unix",
    {"client_line_answer_end", t_client_line_answer_end},
    {"client_reset", t_client_reset},
    {"table_full", t_table_full},
    {"second_listener_refused_keeps_first_alive", t_second_listener_refused_keeps_first_alive},
    {"stale_socket_replaced_refuses_prior_clients", t_stale_socket_replaced_refuses_prior_clients},
    {"shared_clock_with_hostsim", t_shared_clock_with_hostsim})
