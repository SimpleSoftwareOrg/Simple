#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/socket/tests/fixture.h"

enum { SMALL = 3000, LARGE = 200000, FILL = 'b' };

static _Alignas(8) unsigned char held[LARGE];
static unsigned char known[HTTP_HASH_BYTES];
static uint32_t held_bytes;
static uint32_t asked;

static const unsigned char *window(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    asked++;
    if (held_bytes == 0u || memcmp(hash, known, sizeof known) != 0) return NULL;
    *bytes = held_bytes;
    return held;
}

static net_conn *waiting_with(ctest_t *test, uint32_t bytes) {
    net_conn *conn;
    socket_kit_reset();
    CHECK(test, socket_kit_start());
    socket_kit_host.blobs = window;
    socket_kit_host.blob_context = NULL;
    memset(held, FILL, sizeof held);
    memset(known, 7, sizeof known);
    held_bytes = bytes;
    asked = 0;
    conn = kit_client_plan('S', 0);
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, kit_front.received, 1);
    return conn;
}

static bool send_blob(uint64_t conn, uint32_t bytes, uint32_t reserved, uint8_t first) {
    http_send_blob record = {.conn = conn, .bytes = bytes, .reserved = reserved};
    memcpy(record.hash, known, sizeof record.hash);
    record.hash[0] = first;
    return socket_kit_deliver(KIND_SEND_BLOB, false, &record, sizeof record);
}

static bool all_fill(const net_conn *conn, uint32_t bytes) {
    if (conn->out_len != bytes) return false;
    for (uint32_t index = 0; index < bytes; index++) {
        if (conn->out[index] != FILL) return false;
    }
    return true;
}

static void t_a_blob_answer_is_sent_whole_and_closed(ctest_t *test) {
    net_conn *conn = waiting_with(test, SMALL);
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, known[0]));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, all_fill(conn, SMALL));
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, kit_front.sent_of[1], SMALL);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
    CHECK_EQ_U64(test, kit_sock.blobs_refused, 0);
}

static void t_a_blob_past_the_send_room_is_sent_whole(ctest_t *test) {
    net_conn *conn = waiting_with(test, LARGE);
    CHECK(test, send_blob(kit_conn_of(1), LARGE, 0, known[0]));
    CHECK_EQ_U64(test, kit_turns(4), 4);
    CHECK(test, all_fill(conn, LARGE));
    CHECK_EQ_U64(test, kit_front.sent_of[1], LARGE);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SENT);
}

static void t_a_missing_blob_is_a_bare_500_and_counted(ctest_t *test) {
    net_conn *conn = waiting_with(test, SMALL);
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, (uint8_t)(known[0] + 1u)));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_status_is(conn, "HTTP/1.1 500 "));
    CHECK(test, conn->out_len < SMALL);
    CHECK_EQ_U64(test, kit_sock.blobs_refused, 1);
    CHECK_EQ_U64(test, asked, 1);
}

static void t_a_refused_blob_closes_as_send_failed(ctest_t *test) {
    net_conn *conn = waiting_with(test, SMALL);
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, (uint8_t)(known[0] + 1u)));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    net_end(conn);
    CHECK(test, kit_turns(4) > 0u);
    CHECK(test, conn->closed);
    CHECK_EQ_U64(test, kit_front.reason_of[1], HTTP_CLOSED_SEND_FAILED);
}

static void t_a_blob_of_another_length_is_a_bare_500(ctest_t *test) {
    net_conn *conn = waiting_with(test, SMALL - 1u);
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, known[0]));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_status_is(conn, "HTTP/1.1 500 "));
    CHECK_EQ_U64(test, kit_sock.blobs_refused, 1);
}

static void t_a_store_without_blobs_is_a_bare_500(ctest_t *test) {
    net_conn *conn = waiting_with(test, SMALL);
    socket_kit_host.blobs = NULL;
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, known[0]));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_status_is(conn, "HTTP/1.1 500 "));
    CHECK_EQ_U64(test, kit_sock.blobs_refused, 1);
}

static void t_a_blob_record_that_does_not_hold_is_ignored(ctest_t *test) {
    http_send_blob record = {.conn = 0, .bytes = SMALL};
    net_conn *conn = waiting_with(test, SMALL);
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 1, known[0]));
    CHECK(test, send_blob(kit_conn_of(1), 0, 0, known[0]));
    CHECK(test, send_blob(kit_conn_of(1), HTTP_SEND_BLOB_MAX + 1u, 0, known[0]));
    CHECK(test, send_blob(kit_conn_of(1) + ((uint64_t)1 << 32), SMALL, 0, known[0]));
    record.conn = kit_conn_of(1);
    CHECK(test, socket_kit_deliver(KIND_SEND_BLOB, false, &record, sizeof record - 1u));
    CHECK(test, socket_kit_deliver(KIND_SEND_BLOB, false, NULL, sizeof record));
    CHECK_EQ_U64(test, kit_turns(1), 1);
    CHECK_EQ_U64(test, conn->out_len, 0);
    CHECK_EQ_U64(test, asked, 0);
}

static void t_a_blob_after_a_part_or_again_is_ignored(ctest_t *test) {
    http_send_blob record = {.conn = 0, .bytes = SMALL};
    net_conn *conn = waiting_with(test, SMALL);
    record.conn = kit_conn_of(1);
    memcpy(record.hash, known, sizeof record.hash);
    CHECK(test, socket_kit_deliver(KIND_SEND_BLOB, true, &record, sizeof record));
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){0, 2 * SMALL, SMALL}, 0));
    CHECK(test, send_blob(kit_conn_of(1), SMALL, 0, known[0]));
    CHECK_EQ_U64(test, asked, 0);
    CHECK(test, kit_send_part(kit_conn_of(1), (kit_span){SMALL, 2 * SMALL, SMALL}, 1));
    CHECK_EQ_U64(test, kit_turns(2), 2);
    CHECK(test, kit_answer_is(conn, 1, 2 * SMALL));
}

CTEST_SUITE("socket_blob",
            {"a_blob_answer_is_sent_whole_and_closed", t_a_blob_answer_is_sent_whole_and_closed},
            {"a_blob_past_the_send_room_is_sent_whole", t_a_blob_past_the_send_room_is_sent_whole},
            {"a_missing_blob_is_a_bare_500_and_counted", t_a_missing_blob_is_a_bare_500_and_counted},
            {"a_refused_blob_closes_as_send_failed", t_a_refused_blob_closes_as_send_failed},
            {"a_blob_of_another_length_is_a_bare_500", t_a_blob_of_another_length_is_a_bare_500},
            {"a_store_without_blobs_is_a_bare_500", t_a_store_without_blobs_is_a_bare_500},
            {"a_blob_record_that_does_not_hold_is_ignored", t_a_blob_record_that_does_not_hold_is_ignored},
            {"a_blob_after_a_part_or_again_is_ignored", t_a_blob_after_a_part_or_again_is_ignored})
