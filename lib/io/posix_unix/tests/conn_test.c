#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/io/posix_unix/tests/kit.h"

static void start_listening(ctest_t *test, punix_t *listener, punix_slots_t slots) {
    posix_unix_kit_reset();
    CHECK(test, punix_init(listener, &posix_unix_k_sys, &uk_token, slots));
    CHECK_EQ_I64(test, punix_listen(listener, "/tmp/test.sock", 0600), PUNIX_OK);
    UK.num_events = 0;
}

static void t_accept_dynamic_capacity_and_reuse(ctest_t *test) {
    punix_t listener;
    int32_t fds[6];
    int wfds[7];
    start_listening(test, &listener, (punix_slots_t){fds, wfds, 6});
    uint32_t conn = 99;
    for (uint32_t index = 0; index < 6; index++) {
        CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
        CHECK_EQ_U64(test, conn, index);
    }
    UK.num_events = 0;
    conn = 99;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_AGAIN);
    CHECK_EQ_U64(test, conn, 99);
    UKIT_NOSEQ(test);
    CHECK_EQ_I64(test, punix_close_conn(&listener, 2), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, conn, 2);
}

static void t_recv_again_eintr_net_eos(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start_listening(test, &listener, (punix_slots_t){fds, wfds, 2});
    uint32_t conn = 0;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    unsigned char buf[8];
    size_t got_len = 99;
    punix_buf_t recv_buf = {buf, sizeof buf};
    UKIT_SET(recv, -(int64_t)EAGAIN);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, recv_buf, &got_len), PUNIX_AGAIN);
    CHECK_EQ_U64(test, got_len, 99);
    UKIT_SET(recv, -(int64_t)EINTR);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, recv_buf, &got_len), PUNIX_AGAIN);
    UKIT_SET(recv, -(int64_t)ECONNRESET);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, recv_buf, &got_len), PUNIX_NET);
    UKIT_SET(recv, 0);
    CHECK_EQ_I64(test, punix_recv(&listener, conn, recv_buf, &got_len), PUNIX_OK);
    CHECK_EQ_U64(test, got_len, 0);
}

static void t_send_again_eintr_net_short(ctest_t *test) {
    punix_t listener;
    int32_t fds[2];
    int wfds[3];
    start_listening(test, &listener, (punix_slots_t){fds, wfds, 2});
    uint32_t conn = 0;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    size_t sent_len = 99;
    punix_cbuf_t msg = {"hi", 2};
    UKIT_SET(send, -(int64_t)EAGAIN);
    CHECK_EQ_I64(test, punix_send(&listener, conn, msg, &sent_len), PUNIX_AGAIN);
    UKIT_SET(send, -(int64_t)EINTR);
    CHECK_EQ_I64(test, punix_send(&listener, conn, msg, &sent_len), PUNIX_AGAIN);
    UKIT_SET(send, 0);
    CHECK_EQ_I64(test, punix_send(&listener, conn, msg, &sent_len), PUNIX_AGAIN);
    UKIT_SET(send, -(int64_t)EPIPE);
    CHECK_EQ_I64(test, punix_send(&listener, conn, msg, &sent_len), PUNIX_NET);
    UKIT_SET(send, 1);
    CHECK_EQ_I64(test, punix_send(&listener, conn, msg, &sent_len), PUNIX_OK);
    CHECK_EQ_U64(test, sent_len, 1);
    CHECK_EQ_MEM(test, UK.sent, UK.sent_len, "h", 1);
}

static void t_wait_variants(ctest_t *test) {
    punix_t listener;
    int32_t fds[3];
    int wfds[4];
    start_listening(test, &listener, (punix_slots_t){fds, wfds, 3});
    uint32_t conn = 0;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    UK.num_events = 0;
    CHECK_EQ_I64(test, punix_wait(&listener, 25), PUNIX_OK);
    CHECK_EQ_U64(test, UK.wait_count, 3);
    CHECK_EQ_I64(test, UK.wait_fds[0], KU_LFD);
    CHECK_EQ_I64(test, UK.wait_fds[1], 20);
    CHECK_EQ_I64(test, UK.wait_fds[2], 21);

    UKIT_SET(wait, 0);
    CHECK_EQ_I64(test, punix_wait_some(&listener, (uint64_t)1u << 1, 10), PUNIX_AGAIN);
    CHECK_EQ_U64(test, UK.wait_count, 1);
    CHECK_EQ_I64(test, UK.wait_fds[0], 21);

    UKIT_SET(wait, -(int64_t)EINTR);
    CHECK_EQ_I64(test, punix_wait_some(&listener, 0, 5), PUNIX_AGAIN);
    CHECK_EQ_U64(test, UK.wait_count, 0);
}

static void t_wait_conn_and_close_order(ctest_t *test) {
    punix_t listener;
    int32_t fds[3];
    int wfds[4];
    start_listening(test, &listener, (punix_slots_t){fds, wfds, 3});
    uint32_t conn = 0;
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&listener, &conn), PUNIX_OK);
    UKIT_SET(waitfd, 1);
    CHECK_EQ_I64(test, punix_wait_conn(&listener, 0, PUNIX_WRITABLE, 12), PUNIX_OK);
    CHECK_EQ_I64(test, UK.waitfd_write, 1);
    CHECK_EQ_I64(test, punix_wait_conn(&listener, 0, (punix_want_t)99, 12), PUNIX_ARG);

    UK.num_events = 0;
    CHECK_EQ_I64(test, punix_close(&listener), PUNIX_OK);
    int64_t closed[4];
    CHECK_EQ_U64(test, ukit_closed(closed, 4), 3);
    CHECK_EQ_I64(test, closed[0], 20);
    CHECK_EQ_I64(test, closed[1], 21);
    CHECK_EQ_I64(test, closed[2], KU_LFD);
    CHECK(test, !punix_is_listening(&listener));
}

CTEST_SUITE("posix_unix_conn",
    {"accept_dynamic_capacity_and_reuse", t_accept_dynamic_capacity_and_reuse},
    {"recv_again_eintr_net_eos", t_recv_again_eintr_net_eos},
    {"send_again_eintr_net_short", t_send_again_eintr_net_short},
    {"wait_variants", t_wait_variants},
    {"wait_conn_and_close_order", t_wait_conn_and_close_order})
