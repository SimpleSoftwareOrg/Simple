#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/uiline/tests/uiline_kit.h"

enum { SECOND_SOCK = UILINE_FIRST_SOCK + 1 };

static char wide[UILINE_RING_BYTES];
static uilinekit_server second;

static uiline_rc take(uint64_t person, uint32_t cap, uint32_t *len) {
    char room[UILINEKIT_LINE];
    uiline_text text = {.bytes = room, .cap = cap};
    uiline_rc said = uiline_take(&uilinekit_line, person, &text);
    *len = text.len;
    return said;
}

static void check_program(ctest_t *test, uint32_t conn, punix_rc_t hears, punix_rc_t tells) {
    char room[UILINEKIT_LINE];
    size_t len = 77;
    punix_t *listener = &uilinekit_program.listener;
    CHECK_EQ_I64(test, punix_recv(listener, conn, (punix_buf_t){room, sizeof room}, &len), hears);
    CHECK_EQ_U64(test, len, hears == PUNIX_OK ? 0 : 77);
    CHECK_EQ_I64(test, punix_send(listener, conn, (punix_cbuf_t){"late\n", 5}, &len), tells);
}

static void t_close_ends_after_the_bytes(ctest_t *test) {
    char room[UILINEKIT_LINE];
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    check_program(test, conn, PUNIX_AGAIN, PUNIX_OK);
    CHECK_EQ_I64(test, uilinekit_say(person, "last\n"), UILINE_OK);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, person), UILINE_OK);
    CHECK_EQ_I64(test, uilinekit_say(person, "more\n"), UILINE_ARG);
    CHECK_EQ_U64(test, uilinekit_hear(conn, room, sizeof room), 5);
    check_program(test, conn, PUNIX_OK, PUNIX_NET);
}

static void t_reset_breaks_after_the_bytes(ctest_t *test) {
    char room[UILINEKIT_LINE];
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    CHECK_EQ_I64(test, uilinekit_say(person, "part"), UILINE_OK);
    CHECK_EQ_I64(test, uiline_reset(&uilinekit_line, person), UILINE_OK);
    CHECK_EQ_U64(test, uilinekit_hear(conn, room, sizeof room), 4);
    check_program(test, conn, PUNIX_NET, PUNIX_NET);
    CHECK_EQ_I64(test, uiline_reset(&uilinekit_line, person), UILINE_ARG);
}

static void t_program_closes(ctest_t *test) {
    uint32_t conn = 0;
    uint32_t len = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "whole\nhalf", 10), 10);
    CHECK_EQ_I64(test, punix_close_conn(&uilinekit_program.listener, conn), PUNIX_OK);
    CHECK_EQ_I64(test, uilinekit_say(person, "hello\n"), UILINE_ENDED);
    CHECK(test, uilinekit_reads(person, "whole"));
    CHECK_EQ_I64(test, take(person, UILINEKIT_LINE, &len), UILINE_ENDED);
    CHECK_EQ_U64(test, len, 4);
    CHECK_EQ_U64(test, uiline_open(&uilinekit_line), 1);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, person), UILINE_OK);
    CHECK_EQ_U64(test, uiline_open(&uilinekit_line), 0);
}

static void t_stop_and_read_again(ctest_t *test) {
    uint32_t conn = 0;
    uint32_t len = 0;
    uint64_t person;
    uiline_facts facts;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "news\n", 5), 5);
    CHECK_EQ_I64(test, uiline_stop(&uilinekit_line, person, true), UILINE_OK);
    CHECK_EQ_I64(test, take(person, UILINEKIT_LINE, &len), UILINE_STOPPED);
    CHECK_EQ_I64(test, uilinekit_say(person, "still\n"), UILINE_OK);
    CHECK(test, uiline_facts_of(&uilinekit_line, person, &facts));
    CHECK(test, facts.stopped && facts.accepted && !facts.ended);
    CHECK_EQ_U64(test, facts.unread_by_person, 5);
    CHECK_EQ_U64(test, facts.unread_by_program, 6);
    CHECK_EQ_I64(test, uiline_stop(&uilinekit_line, person, false), UILINE_OK);
    CHECK(test, uilinekit_reads(person, "news"));
}

static void t_only_whole_lines(ctest_t *test) {
    uint32_t conn = 0;
    uint32_t len = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "eight by", 8), 8);
    CHECK_EQ_I64(test, take(person, UILINEKIT_LINE, &len), UILINE_NONE);
    CHECK_EQ_U64(test, len, 8);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "tes\n\n", 5), 5);
    CHECK_EQ_I64(test, take(person, 10, &len), UILINE_SMALL);
    CHECK_EQ_U64(test, len, 11);
    CHECK(test, uilinekit_reads(person, "eight bytes"));
    CHECK(test, uilinekit_reads(person, ""));
    memset(wide, 'x', sizeof wide);
    CHECK_EQ_U64(test, uilinekit_tell(conn, wide, sizeof wide), sizeof wide);
    CHECK_EQ_I64(test, take(person, UILINEKIT_LINE, &len), UILINE_ENDLESS);
    CHECK_EQ_U64(test, len, UILINE_RING_BYTES);
}

static void t_persons_wait_in_order(ctest_t *test) {
    uint64_t persons[UILINE_CONNS];
    uint32_t conn = 0;
    char room[UILINEKIT_LINE];
    punix_t *listener = &uilinekit_program.listener;
    CHECK(test, uilinekit_open(0));
    persons[0] = uilinekit_come(&conn);
    (void)uiline_connect(&uilinekit_line, uilinekit_path, &persons[1]);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, persons[0]), UILINE_OK);
    CHECK_EQ_I64(test, punix_close_conn(listener, conn), PUNIX_OK);
    (void)uiline_connect(&uilinekit_line, uilinekit_path, &persons[2]);
    CHECK_EQ_I64(test, uilinekit_say(persons[1], "one\n"), UILINE_OK);
    CHECK_EQ_I64(test, uilinekit_say(persons[2], "three\n"), UILINE_OK);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, persons[1]), UILINE_OK);
    CHECK_EQ_I64(test, punix_accept(listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, uilinekit_hear(conn, room, sizeof room), 4);
    CHECK_EQ_I64(test, punix_accept(listener, &conn), PUNIX_OK);
    CHECK_EQ_U64(test, uilinekit_hear(conn, room, sizeof room), 6);
    CHECK_EQ_I64(test, punix_accept(listener, &conn), PUNIX_AGAIN);
}

static void t_socket_file(ctest_t *test) {
    const uiline_file *file;
    uint64_t person = 0;
    CHECK(test, uilinekit_open(0));
    file = uiline_file_of(&uilinekit_line, uilinekit_path);
    CHECK(test, file != NULL && file->kind == UILINE_SOCKET && file->mode == 0600);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, "/run/sim/other.sock", &person), UILINE_REFUSED);
    CHECK_EQ_I64(test, uilinekit_listen(&second), PUNIX_INUSE);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &person), UILINE_OK);
    CHECK_EQ_I64(test, punix_close(&uilinekit_program.listener), PUNIX_OK);
    CHECK_EQ_I64(test, uilinekit_say(person, "hello\n"), UILINE_ENDED);
    CHECK(test, uiline_file_of(&uilinekit_line, uilinekit_path) != NULL);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &person), UILINE_REFUSED);
    CHECK_EQ_I64(test, uilinekit_listen(&second), PUNIX_OK);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &person), UILINE_OK);
}

static void t_socket_that_does_not_listen(ctest_t *test) {
    static const char path[] = "/run/sim/quiet.sock";
    const punix_sys_t *table = uiline_table();
    uint64_t person = 0;
    CHECK(test, uilinekit_open(0));
    CHECK_EQ_I64(test, table->socket(&uilinekit_line), SECOND_SOCK);
    CHECK_EQ_I64(test, table->bind(&uilinekit_line, SECOND_SOCK, path), 0);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, path, &person), UILINE_REFUSED);
    CHECK_EQ_I64(test, table->connect(&uilinekit_line, SECOND_SOCK, path), -ECONNREFUSED);
    CHECK_EQ_I64(test, table->accept(&uilinekit_line, SECOND_SOCK), -EINVAL);
    CHECK_EQ_I64(test, table->listen(&uilinekit_line, SECOND_SOCK, 1), 0);
    CHECK_EQ_I64(test, table->accept(&uilinekit_line, SECOND_SOCK), -EAGAIN);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, path, &person), UILINE_OK);
}

static void t_path_that_exists(ctest_t *test) {
    static const char folder[] = "/run/sim/folder";
    const punix_sys_t *table = uiline_table();
    CHECK(test, uilinekit_open(0));
    CHECK_EQ_I64(test, table->socket(&uilinekit_line), SECOND_SOCK);
    CHECK_EQ_I64(test, table->bind(&uilinekit_line, SECOND_SOCK, uilinekit_path), -EADDRINUSE);
    CHECK_EQ_I64(test, table->mkdir_priv(&uilinekit_line, uilinekit_path), -EEXIST);
    CHECK_EQ_I64(test, table->mkdir_priv(&uilinekit_line, folder), 0);
    CHECK_EQ_I64(test, table->mkdir_priv(&uilinekit_line, folder), -EEXIST);
    CHECK_EQ_I64(test, table->rename(&uilinekit_line, folder, uilinekit_path), -EEXIST);
    CHECK_EQ_I64(test, table->lstat_kind(&uilinekit_line, folder), PUNIX_KIND_OTHER);
    CHECK_EQ_I64(test, table->lstat_kind(&uilinekit_line, uilinekit_path), PUNIX_KIND_SOCK);
}

static void t_crash_a_hundred_times(ctest_t *test) {
    uint32_t files = 0;
    CHECK(test, uilinekit_open(0));
    for (uint32_t round = 0; round < 100; round++) {
        uint32_t conn = 0;
        uint64_t waiting = 0;
        uint64_t person = uilinekit_come(&conn);
        CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &waiting), UILINE_OK);
        CHECK_EQ_U64(test, uilinekit_tell(conn, "bye\n", 4), 4);
        uiline_crash(&uilinekit_line);
        CHECK_EQ_I64(test, uilinekit_say(waiting, "hello\n"), UILINE_ENDED);
        CHECK(test, uilinekit_reads(person, "bye"));
        CHECK_EQ_I64(test, uiline_close(&uilinekit_line, person), UILINE_OK);
        CHECK_EQ_I64(test, uiline_close(&uilinekit_line, waiting), UILINE_OK);
        CHECK_EQ_I64(test, uilinekit_listen(&uilinekit_program), PUNIX_OK);
    }
    for (uint32_t index = 0; index < UILINE_FILES; index++) {
        if (uilinekit_line.files[index].kind != UILINE_NO_FILE) files++;
    }
    CHECK_EQ_U64(test, files, 1);
}

static void t_wrong_arguments(ctest_t *test) {
    uiline_facts facts;
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, !uiline_init(NULL, &uilinekit_clock, 0) && !uiline_init(&uilinekit_line, NULL, 0));
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, NULL), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, wide, 0), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, NULL, 1), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, wide, UILINE_RING_BYTES + 1), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person + 1, wide, 1), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_take(&uilinekit_line, person, NULL), UILINE_ARG);
    CHECK_EQ_I64(test, uiline_stop(&uilinekit_line, 0, true), UILINE_ARG);
    CHECK(test, !uiline_facts_of(&uilinekit_line, 0, &facts) && !uiline_facts_of(NULL, person, &facts));
    CHECK_EQ_U64(test, uiline_open(NULL), 0);
}

CTEST_SUITE("uiline_person",
            {"a_close_ends_after_the_last_bytes", t_close_ends_after_the_bytes},
            {"a_reset_breaks_after_the_last_bytes", t_reset_breaks_after_the_bytes},
            {"a_program_that_closes_leaves_its_lines", t_program_closes},
            {"a_person_stops_and_reads_again", t_stop_and_read_again},
            {"only_whole_lines_are_taken", t_only_whole_lines},
            {"persons_are_accepted_in_order", t_persons_wait_in_order},
            {"the_socket_file_stays_and_is_replaced", t_socket_file},
            {"a_socket_that_does_not_listen_takes_nobody", t_socket_that_does_not_listen},
            {"a_path_that_exists_is_not_made_again", t_path_that_exists},
            {"a_hundred_crashes_leave_one_file", t_crash_a_hundred_times},
            {"wrong_arguments_are_refused", t_wrong_arguments})
