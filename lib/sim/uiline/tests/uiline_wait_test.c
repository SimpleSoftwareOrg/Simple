#include "ctest/ctest.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "lib/sim/uiline/tests/uiline_kit.h"

enum { TIMEOUT_MS = 40, OTHER_CONNS = 2, SECOND_SOCK = UILINE_FIRST_SOCK + 1 };

static hostsim_unix other;
static simclock_t other_clock;
static punix_t other_listener;
static int32_t other_handles[OTHER_CONNS];
static int32_t other_waits[OTHER_CONNS + 1];
static char full[UILINE_RING_BYTES];

static bool open_both(void) {
    punix_slots_t slots = {other_handles, other_waits, OTHER_CONNS};
    simclock_init(&other_clock, UILINEKIT_START_MS);
    hostsim_unix_init_clock(&other, &other_clock);
    if (!punix_init(&other_listener, hostsim_unix_table(), &other, slots)) return false;
    return punix_listen(&other_listener, uilinekit_path, 0600) == PUNIX_OK && uilinekit_open(0);
}

static void same_wait(ctest_t *test, punix_rc_t want) {
    CHECK_EQ_I64(test, punix_wait(&uilinekit_program.listener, TIMEOUT_MS), want);
    CHECK_EQ_I64(test, punix_wait(&other_listener, TIMEOUT_MS), want);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, other_clock.mono_ms);
}

static void same_wait_conn(ctest_t *test, punix_want_t side, punix_rc_t want) {
    CHECK_EQ_I64(test, punix_wait_conn(&uilinekit_program.listener, 0, side, TIMEOUT_MS), want);
    CHECK_EQ_I64(test, punix_wait_conn(&other_listener, 0, side, TIMEOUT_MS), want);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, other_clock.mono_ms);
}

static void accept_both(ctest_t *test) {
    uint32_t conn = 9;
    CHECK_EQ_I64(test, punix_accept(&uilinekit_program.listener, &conn), PUNIX_OK);
    CHECK_EQ_I64(test, punix_accept(&other_listener, &conn), PUNIX_OK);
}

static void read_both(ctest_t *test) {
    char room[UILINEKIT_LINE];
    size_t len = 0;
    punix_buf_t into = {room, sizeof room};
    CHECK_EQ_I64(test, punix_recv(&uilinekit_program.listener, 0, into, &len), PUNIX_OK);
    CHECK_EQ_I64(test, punix_recv(&other_listener, 0, into, &len), PUNIX_OK);
}

static void t_waits_like_hostsim(ctest_t *test) {
    uint64_t person = 0;
    uint32_t client;
    CHECK(test, open_both());
    same_wait(test, PUNIX_AGAIN);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, UILINEKIT_START_MS + TIMEOUT_MS);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &person), UILINE_OK);
    client = hostsim_unix_client_at(&other, other_clock.mono_ms, "hi\n", 3);
    CHECK_EQ_I64(test, uilinekit_say(person, "hi\n"), UILINE_OK);
    same_wait(test, PUNIX_OK);
    accept_both(test);
    same_wait(test, PUNIX_OK);
    same_wait_conn(test, PUNIX_READABLE, PUNIX_OK);
    same_wait_conn(test, PUNIX_WRITABLE, PUNIX_OK);
    read_both(test);
    same_wait_conn(test, PUNIX_READABLE, PUNIX_AGAIN);
    same_wait(test, PUNIX_AGAIN);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, person), UILINE_OK);
    CHECK(test, hostsim_unix_client_end(&other, client, other_clock.mono_ms));
    same_wait_conn(test, PUNIX_READABLE, PUNIX_OK);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, UILINEKIT_START_MS + 3 * TIMEOUT_MS);
}

static void t_wait_for_room(ctest_t *test) {
    size_t len = 0;
    uint64_t person = 0;
    CHECK(test, open_both());
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &person), UILINE_OK);
    CHECK_EQ_U64(test, hostsim_unix_client_at(&other, other_clock.mono_ms, NULL, 0), 1);
    accept_both(test);
    CHECK_EQ_I64(test, punix_send(&other_listener, 0, (punix_cbuf_t){full, HOSTSIM_UNIX_ANS_BYTES}, &len), PUNIX_OK);
    full[0] = '\n';
    CHECK_EQ_U64(test, uilinekit_tell(0, full, sizeof full), sizeof full);
    same_wait_conn(test, PUNIX_WRITABLE, PUNIX_AGAIN);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, UILINEKIT_START_MS + TIMEOUT_MS);
    CHECK(test, uilinekit_reads(person, ""));
    CHECK_EQ_U64(test, hostsim_unix_client_drain(&other, 1, 1), 1);
    same_wait_conn(test, PUNIX_WRITABLE, PUNIX_OK);
}

static void check_no_wait(ctest_t *test, int32_t handle) {
    const punix_sys_t *table = uiline_table();
    CHECK_EQ_I64(test, table->wait_readable(&uilinekit_line, &handle, 1, TIMEOUT_MS), 1);
    CHECK_EQ_I64(test, table->wait_fd(&uilinekit_line, handle, false, TIMEOUT_MS), 1);
    CHECK_EQ_I64(test, table->wait_fd(&uilinekit_line, handle, true, TIMEOUT_MS), 1);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, UILINEKIT_START_MS);
}

static void t_closed_handle(ctest_t *test) {
    const punix_sys_t *table = uiline_table();
    uint32_t conn = 0;
    CHECK(test, uilinekit_open(0));
    CHECK(test, uilinekit_come(&conn) != 0);
    CHECK_EQ_I64(test, table->close(&uilinekit_line, UILINE_FIRST_CONN), 0);
    check_no_wait(test, UILINE_FIRST_CONN);
    CHECK_EQ_I64(test, table->socket(&uilinekit_line), SECOND_SOCK);
    check_no_wait(test, SECOND_SOCK);
    CHECK_EQ_I64(test, table->close(&uilinekit_line, UILINE_FIRST_SOCK), 0);
    check_no_wait(test, UILINE_FIRST_SOCK);
}

static void t_persons_move_no_clock(ctest_t *test) {
    char room[UILINEKIT_LINE];
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(3));
    person = uilinekit_come(&conn);
    CHECK_EQ_I64(test, uilinekit_say(person, "hi\n"), UILINE_OK);
    CHECK(test, uilinekit_hear(conn, room, sizeof room) > 0 && uilinekit_tell(conn, "\n", 1) == 1);
    CHECK(test, uilinekit_reads(person, ""));
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, person), UILINE_OK);
    uiline_crash(&uilinekit_line);
    CHECK_EQ_U64(test, uilinekit_clock.mono_ms, UILINEKIT_START_MS);
}

CTEST_SUITE("uiline_wait",
            {"waits_pass_time_as_in_hostsim_unix", t_waits_like_hostsim},
            {"a_wait_for_room_ends_when_the_person_reads", t_wait_for_room},
            {"a_wait_on_a_closed_handle_ends_at_once", t_closed_handle},
            {"persons_move_no_clock", t_persons_move_no_clock})
