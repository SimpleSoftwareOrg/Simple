#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/uiline/tests/uiline_kit.h"

enum {
    LINES = 10000,
    BATCH = 40,
    ECHO_ROOM = 4096,
    TURNS_MOST = 1000,
    CONNECTIONS = 100,
    PIECES = 64,
    LETTERS = 26,
    TAIL_MOST = 90
};

typedef struct echo {
    unsigned char held[ECHO_ROOM];
    size_t start;
    size_t len;
} echo;

typedef struct pieces {
    size_t heard[PIECES];
    size_t told[PIECES];
} pieces;

static echo program;
static unsigned char block[UILINE_RING_BYTES];
static unsigned char back[UILINE_RING_BYTES];

static void line_text(char room[UILINEKIT_LINE], uint64_t number, bool ended) {
    core_buf_t text;
    (void)core_buf_init(&text, room, UILINEKIT_LINE);
    core_buf_put_u64(&text, number);
    for (uint64_t index = 0; index < number % TAIL_MOST; index++) {
        core_buf_put_char(&text, "abcdefghijklmnopqrstuvwxyz"[(number + index) % LETTERS]);
    }
    if (ended) core_buf_put_char(&text, '\n');
}

static void echo_turn(uint32_t conn) {
    size_t moved;
    if (program.len == 0) {
        moved = uilinekit_hear(conn, program.held, sizeof program.held);
        if (moved == SIZE_MAX) return;
        program.start = 0;
        program.len = moved;
    }
    moved = uilinekit_tell(conn, program.held + program.start, program.len);
    program.start += moved;
    program.len -= moved;
}

static bool batch_goes(uint64_t person, uint64_t first) {
    char room[UILINEKIT_LINE];
    for (uint64_t number = first; number < first + BATCH; number++) {
        line_text(room, number, true);
        if (uilinekit_say(person, room) != UILINE_OK) return false;
    }
    return true;
}

static uint64_t batch_returns(uint64_t person, uint32_t conn, uint64_t first) {
    char room[UILINEKIT_LINE];
    uint64_t number = first;
    for (uint32_t turn = 0; turn < TURNS_MOST && number < first + BATCH; turn++) {
        echo_turn(conn);
        line_text(room, number, false);
        while (number < first + BATCH && uilinekit_reads(person, room)) {
            number++;
            line_text(room, number, false);
        }
    }
    return number;
}

static uint64_t lines_through(uint64_t seed) {
    uint32_t conn = 0;
    uint64_t number = 0;
    uint64_t person;
    memset(&program, 0, sizeof program);
    if (!uilinekit_open(seed)) return 0;
    person = uilinekit_come(&conn);
    while (number < LINES && batch_goes(person, number)) {
        uint64_t reached = batch_returns(person, conn, number);
        if (reached != number + BATCH) return reached;
        number = reached;
    }
    return number;
}

static void t_ten_thousand_lines(ctest_t *test) {
    CHECK_EQ_U64(test, lines_through(0), LINES);
    CHECK_EQ_U64(test, lines_through(7), LINES);
}

static bool talks(uint64_t person, uint32_t conn) {
    char room[UILINEKIT_LINE];
    if (uilinekit_say(person, "hello\n") != UILINE_OK || uilinekit_hear(conn, room, sizeof room) != 6) return false;
    return uilinekit_tell(conn, "there\n", 6) == 6 && uilinekit_reads(person, "there");
}

static void next_person(ctest_t *test, uint64_t *person, uint32_t *conn) {
    uint64_t fifth = 0;
    char byte = 0;
    CHECK_EQ_I64(test, uiline_connect(&uilinekit_line, uilinekit_path, &fifth), UILINE_FULL);
    CHECK_EQ_U64(test, fifth, 0);
    CHECK_EQ_I64(test, uiline_close(&uilinekit_line, *person), UILINE_OK);
    CHECK_EQ_U64(test, uiline_open(&uilinekit_line), UILINE_CONNS);
    CHECK_EQ_U64(test, uilinekit_hear(*conn, &byte, 1), 0);
    CHECK_EQ_I64(test, punix_close_conn(&uilinekit_program.listener, *conn), PUNIX_OK);
    CHECK_EQ_U64(test, uiline_open(&uilinekit_line), UILINE_CONNS - 1);
    *person = uilinekit_come(conn);
}

static void t_hundred_connections(ctest_t *test) {
    uint64_t persons[UILINE_CONNS];
    uint32_t conns[UILINE_CONNS];
    CHECK(test, uilinekit_open(0));
    for (uint32_t index = 0; index < UILINE_CONNS; index++) persons[index] = uilinekit_come(&conns[index]);
    for (uint64_t number = 1; number <= CONNECTIONS; number++) {
        uint32_t place = (number - 1) % UILINE_CONNS;
        CHECK_EQ_U64(test, persons[place], number);
        CHECK(test, talks(persons[place], conns[place]));
        next_person(test, &persons[place], &conns[place]);
    }
}

static void t_send_takes_what_fits(ctest_t *test) {
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    memset(block, 'x', sizeof block);
    block[9] = '\n';
    CHECK_EQ_U64(test, uilinekit_tell(conn, block, UILINE_RING_BYTES - 4), UILINE_RING_BYTES - 4);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "abcdefgh", 8), 4);
    CHECK_EQ_U64(test, uilinekit_tell(conn, "efgh", 4), 0);
    CHECK(test, uilinekit_reads(person, "xxxxxxxxx"));
    CHECK_EQ_U64(test, uilinekit_tell(conn, "efgh\n", 5), 5);
    CHECK_EQ_U64(test, uilinekit_line.conns[0].told.len, UILINE_RING_BYTES - 5);
}

static void check_block(ctest_t *test, uint32_t conn) {
    size_t len = 0;
    while (len < sizeof back) {
        size_t more = uilinekit_hear(conn, back + len, sizeof back - len);
        CHECK(test, more != SIZE_MAX && more > 0);
        if (more == SIZE_MAX || more == 0) return;
        len += more;
    }
    CHECK(test, memcmp(back, block, sizeof back) == 0);
}

static void t_full_ring_is_told(ctest_t *test) {
    uint32_t conn = 0;
    uint64_t person;
    CHECK(test, uilinekit_open(0));
    person = uilinekit_come(&conn);
    for (size_t index = 0; index < sizeof block; index++) block[index] = (index * 7 + index / 251) & UINT8_MAX;
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, block, 100), UILINE_OK);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, block, UILINE_RING_BYTES - 99), UILINE_FULL);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, block + 100, UILINE_RING_BYTES - 100), UILINE_OK);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, block, 1), UILINE_FULL);
    check_block(test, conn);
    CHECK_EQ_I64(test, uiline_write(&uilinekit_line, person, block, UILINE_RING_BYTES), UILINE_OK);
    check_block(test, conn);
}

static bool pieces_of(uint64_t seed, pieces *cut) {
    uint32_t conn = 0;
    uint64_t person;
    memset(cut, 0, sizeof *cut);
    if (!uilinekit_open(seed)) return false;
    person = uilinekit_come(&conn);
    if (uiline_write(&uilinekit_line, person, block, sizeof block) != UILINE_OK) return false;
    for (uint32_t index = 0; index < PIECES; index++) {
        cut->heard[index] = uilinekit_hear(conn, back, 1000);
        cut->told[index] = uilinekit_tell(conn, back, 1000);
    }
    return true;
}

static uint32_t whole(const size_t counts[PIECES]) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PIECES; index++) {
        if (counts[index] == 1000) count++;
    }
    return count;
}

static void t_r2_pieces(ctest_t *test) {
    static pieces first;
    static pieces again;
    static pieces other;
    static pieces uncut;
    CHECK(test, pieces_of(11, &first) && pieces_of(11, &again) && pieces_of(12, &other) && pieces_of(0, &uncut));
    CHECK(test, memcmp(&first, &again, sizeof first) == 0);
    CHECK(test, memcmp(&first, &other, sizeof first) != 0);
    CHECK_EQ_U64(test, whole(uncut.heard), PIECES);
    CHECK_EQ_U64(test, whole(uncut.told), PIECES);
    CHECK(test, whole(first.heard) < PIECES / 8);
    CHECK(test, whole(first.told) < PIECES / 8);
}

CTEST_SUITE("uiline_flow",
            {"ten_thousand_lines_over_one_connection", t_ten_thousand_lines},
            {"a_hundred_connections_follow_each_other", t_hundred_connections},
            {"the_program_sends_what_fits", t_send_takes_what_fits},
            {"a_full_ring_is_told_and_loses_nothing", t_full_ring_is_told},
            {"r2_one_seed_gives_the_same_pieces", t_r2_pieces})
