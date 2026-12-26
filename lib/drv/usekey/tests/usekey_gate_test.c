#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/usekey/tests/usekey_kit.h"

static const char second_ticket[] = "01010201030000004b510000fc240108f7752bf7290000009d56a241210cfa84cc6f6f506161cd4d";

static usekey_kit gate_kit;
static char gate_text[USEMARK_TICKET_SIGNS + 1];

static void t_no_key_told_no_ticket(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.answers = false;
    for (uint32_t turn = 0; turn < 100; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ASK, gate_text), USEMARK_OFF);
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    }
    gate_kit.answers = true;
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 100);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ASK, gate_text), USEMARK_ASK);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_ON);
}

static void t_a_missing_gate_is_tried_later_and_later(ctest_t *test) {
    static const uint32_t wanted[] = {0, 1, 3, 7, 15, 31, 63, 123, 183, 243};
    uint32_t index = 0;
    usekey_kit_open(&gate_kit);
    gate_kit.is_there = false;
    for (uint32_t turn = 0; turn < 300; turn++) {
        uint32_t before = gate_kit.tries;
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        if (gate_kit.tries == before) continue;
        CHECK(test, index < sizeof wanted / sizeof wanted[0] && turn == wanted[index]);
        index++;
    }
    CHECK_EQ_U64(test, index, sizeof wanted / sizeof wanted[0]);
    CHECK_EQ_U64(test, gate_kit.lines_said, 0);
}

static void run_back_case(ctest_t *test, uint32_t back) {
    uint32_t told_at = 0;
    usekey_kit_open(&gate_kit);
    for (uint32_t turn = 0; turn <= back + 60; turn++) {
        if (turn == 100) {
            gate_kit.is_there = false;
            usekey_kit_gate_dies(&gate_kit);
        }
        if (turn == back) gate_kit.is_there = true;
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        if (turn >= 100 && turn < back) CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
        if (turn >= back && usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text) == USEMARK_ON) {
            told_at = turn;
            break;
        }
    }
    CHECK(test, told_at >= back && told_at - back <= 59);
}

static void check_back_within_minute(ctest_t *test) {
    for (uint32_t back = 101; back <= 300; back++) run_back_case(test, back);
}

static void check_back_why(ctest_t *test, uint32_t turn) {
    if (turn == 99 || turn == 223) CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_FINE);
    if (turn == 100 || turn == 101 || turn == 222) CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_NO_GATE);
}

static void step_back_164(uint32_t turn) {
    if (turn == 100) gate_kit.is_there = false;
    if (turn == 100 || turn == 300) usekey_kit_gate_dies(&gate_kit);
    if (turn == 164) gate_kit.is_there = true;
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
}

static void check_back_at_164(ctest_t *test) {
    static const uint32_t wanted[] = {101, 103, 107, 115, 131, 163, 223};
    uint32_t index = 0;
    uint32_t before_300 = 0;
    usekey_kit_open(&gate_kit);
    for (uint32_t turn = 0; turn <= 301; turn++) {
        uint32_t prev = gate_kit.tries;
        if (turn == 300) before_300 = gate_kit.tries;
        step_back_164(turn);
        if (turn >= 100 && turn <= 223 && gate_kit.tries != prev) {
            CHECK(test, index < sizeof wanted / sizeof wanted[0] && turn == wanted[index]);
            index++;
        }
        check_back_why(test, turn);
    }
    CHECK_EQ_U64(test, index, sizeof wanted / sizeof wanted[0]);
    CHECK_EQ_U64(test, gate_kit.tries, before_300 + 1u);
    CHECK_EQ_U64(test, gate_kit.lines_said, 0);
}

static void t_a_gate_that_comes_back_gets_the_key_within_a_minute(ctest_t *test) {
    check_back_within_minute(test);
    check_back_at_164(test);
}

static void check_late_sec(ctest_t *test, int64_t sec, uint8_t word) {
    bool is_off = sec == -10 || sec == 0 || (sec >= 536 && sec <= 600);
    if (is_off) CHECK_EQ_U64(test, word, USEMARK_OFF);
    if (!is_off) CHECK_EQ_U64(test, word, USEMARK_ON);
    if (sec != 600) return;
    CHECK_EQ_U64(test, gate_kit.tries, 8);
    CHECK_EQ_U64(test, gate_kit.closes, 7);
    CHECK_EQ_U64(test, gate_kit.key_count, 1);
    CHECK(test, usekey_kit_day_hex(&gate_kit, USEKEY_KIT_DAY + 1u) != NULL);
}

static void t_a_late_answer_is_no_fault(ctest_t *test) {
    int64_t mid = (int64_t)USEKEY_KIT_MIDNIGHT + USEKEY_DAY_S;
    usekey_kit_open(&gate_kit);
    gate_kit.answers_late = true;
    for (int64_t sec = -10; sec <= 601; sec++) {
        if (sec == 536) {
            gate_kit.is_there = false;
            usekey_kit_gate_dies(&gate_kit);
        }
        if (sec == 590) gate_kit.is_there = true;
        usekey_kit_turn(&gate_kit, mid + sec);
        check_late_sec(test, sec, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text));
    }
    CHECK_EQ_U64(test, gate_kit.lines_said, 0);
}

static void t_a_late_answer_is_not_for_a_new_key(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.answers_late = true;
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    usekey_kit_turn(&gate_kit, -1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 2);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 3);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_ON);
    CHECK_EQ_STR(test, gate_text, second_ticket);
    CHECK_EQ_U64(test, gate_kit.tries, 2);
    CHECK_EQ_U64(test, gate_kit.filled, 2);
    CHECK_EQ_U64(test, gate_kit.lines_said, 1);
}

static void t_one_that_never_reads_costs_nothing(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.takes = false;
    for (uint32_t turn = 0; turn < 1000; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    }
    CHECK_EQ_U64(test, gate_kit.tries, 1);
    CHECK_EQ_U64(test, gate_kit.sends, 1000);
    CHECK_EQ_U64(test, gate_kit.receives, 1000);
    CHECK_EQ_U64(test, gate_kit.closes, 0);
}

static void t_one_byte_at_a_time(ctest_t *test) {
    uint32_t turn = 0;
    usekey_kit_open(&gate_kit);
    gate_kit.piece = 1;
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, gate_kit.sends, 79);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_ON);
    CHECK(test, usekey_kit_is_zero(gate_kit.key.text, sizeof gate_kit.key.text));
    usekey_kit_open(&gate_kit);
    gate_kit.piece = 7;
    gate_kit.waits_after_send = true;
    for (turn = 0; turn < 14; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        if (usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text) == USEMARK_ON) break;
    }
    CHECK_EQ_U64(test, turn + 1u, 12);
    CHECK(test, usekey_kit_is_zero(gate_kit.key.text, sizeof gate_kit.key.text));
}

static void t_it_dies_after_every_byte(ctest_t *test) {
    for (uint64_t lives = 1; lives <= 79; lives++) {
        usekey_kit_open(&gate_kit);
        gate_kit.lives = lives;
        usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
        CHECK(test, usekey_kit_is_zero(gate_kit.key.text, sizeof gate_kit.key.text));
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
        CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_NO_GATE);
        gate_kit.is_there = true;
        gate_kit.lives = UINT64_MAX;
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 1);
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_ON);
        CHECK_EQ_U64(test, gate_kit.got, 2);
        CHECK_EQ_U64(test, gate_kit.told, lives == 79u ? 2u : 1u);
    }
}

static void t_another_answer_hangs_up(ctest_t *test) {
    static char long_line[102];
    static const char *const bad[] = {"took 3 20812\n", "took 4 20811\n", "took 3 020811\n", "ok\n", "\n", long_line};
    memset(long_line, 's', 100);
    long_line[100] = '\n';
    usekey_kit_open(&gate_kit);
    for (uint32_t idx = 0; idx < sizeof bad / sizeof bad[0]; idx++) {
        gate_kit.answer = bad[idx];
        for (uint32_t step = 0; step < 64; step++) {
            usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + idx * 64u + step);
            CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
        }
    }
    CHECK_EQ_U64(test, gate_kit.lines_said, 1);
    CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_BAD_ANSWER);
    usekey_kit_open(&gate_kit);
    gate_kit.answer = "took 3 20811\ntook 3 20811\n";
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    CHECK_EQ_U64(test, gate_kit.lines_said, 1);
    CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_BAD_ANSWER);
}

static void t_a_long_piece_spoils_the_usual_answer(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.answer = "012345678901234567890123456789012345678901234567890123456789";
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    gate_kit.answer = NULL;
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_OFF);
    CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_BAD_ANSWER);
    usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 2);
    CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), USEMARK_ON);
}

static void t_the_kit_gives_an_answer_in_pieces(ctest_t *test) {
    char heard[16] = {0};
    usekey_kit_open(&gate_kit);
    gate_kit.answers = false;
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    gate_kit.answers = true;
    for (size_t start = 0; start < 15; start += 5) (void)gate_kit.key.settings.sys->recv(&gate_kit, 0, heard + start, 5);
    CHECK_EQ_STR(test, heard, "took 3 20811\n");
    CHECK_EQ_U64(test, gate_kit.waiting_count, 0);
}

static void t_a_socket_others_may_open_is_not_used(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.place = USEKEY_PLACE_OPEN;
    for (uint32_t turn = 0; turn < 100; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_NOT_PRIVATE);
    }
    CHECK_EQ_U64(test, gate_kit.tries, 0);
    CHECK_EQ_U64(test, gate_kit.lines_said, 1);
    CHECK(test, usekey_kit_has_text(&gate_kit, "other users"));
    gate_kit.place = USEKEY_PLACE_MISSING;
    for (uint32_t turn = 100; turn < 164; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), turn < 123u ? USEKEY_NOT_PRIVATE : USEKEY_NO_GATE);
    }
    gate_kit.place = USEKEY_PLACE_GOOD;
    for (uint32_t turn = 164; turn < 184; turn++) {
        usekey_kit_turn(&gate_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_kit_ticket(&gate_kit, USEMARK_ON, gate_text), turn < 183u ? USEMARK_OFF : USEMARK_ON);
    }
    CHECK_EQ_U64(test, gate_kit.lines_said, 1);
}

static void t_another_user_listens(ctest_t *test) {
    usekey_kit_open(&gate_kit);
    gate_kit.is_ours = false;
    usekey_kit_turn(&gate_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, gate_kit.tries, 1);
    CHECK_EQ_U64(test, gate_kit.sends, 0);
    CHECK_EQ_U64(test, gate_kit.closes, 1);
    CHECK_EQ_U64(test, usekey_why_of(&gate_kit.key), USEKEY_NOT_PRIVATE);
}

static void t_the_settings_have_borders(ctest_t *test) {
    static char path_ok[QMP_SOCKET_PATH_MAX + 1];
    static char path_long[QMP_SOCKET_PATH_MAX + 2];
    usekey_person person = {7, USEMARK_STAFF, 2, USEMARK_USE, USEMARK_ON};
    usekey_settings settings = usekey_kit_settings(&gate_kit);
    memset(path_ok, 'p', QMP_SOCKET_PATH_MAX);
    memset(path_long, 'p', QMP_SOCKET_PATH_MAX + 1u);
    settings.application = 0;
    CHECK(test, !usekey_init(&gate_kit.key, &settings));
    settings = usekey_kit_settings(&gate_kit);
    settings.place = NULL;
    CHECK(test, !usekey_init(&gate_kit.key, &settings));
    settings.place = "";
    CHECK(test, !usekey_init(&gate_kit.key, &settings));
    settings.place = path_ok;
    CHECK(test, usekey_init(&gate_kit.key, &settings));
    settings.place = path_long;
    CHECK(test, !usekey_init(&gate_kit.key, &settings));
    settings = usekey_kit_settings(&gate_kit);
    settings.random = (ports_random_t){NULL, NULL};
    CHECK(test, !usekey_init(&gate_kit.key, &settings));
    usekey_turn(&gate_kit.key, (usekey_time){0, USEKEY_KIT_MIDNIGHT});
    CHECK_EQ_U64(test, usekey_ticket(&gate_kit.key, &person, gate_text), USEMARK_OFF);
}

CTEST_SUITE("usekey_gate",
            {"no_key_told_no_ticket", t_no_key_told_no_ticket},
            {"a_missing_gate_is_tried_later_and_later", t_a_missing_gate_is_tried_later_and_later},
            {"a_gate_that_comes_back_gets_the_key_within_a_minute", t_a_gate_that_comes_back_gets_the_key_within_a_minute},
            {"a_late_answer_is_no_fault", t_a_late_answer_is_no_fault},
            {"a_late_answer_is_not_for_a_new_key", t_a_late_answer_is_not_for_a_new_key},
            {"one_that_never_reads_costs_nothing", t_one_that_never_reads_costs_nothing},
            {"one_byte_at_a_time", t_one_byte_at_a_time},
            {"it_dies_after_every_byte", t_it_dies_after_every_byte},
            {"another_answer_hangs_up", t_another_answer_hangs_up},
            {"a_long_piece_spoils_the_usual_answer", t_a_long_piece_spoils_the_usual_answer},
            {"the_kit_gives_an_answer_in_pieces", t_the_kit_gives_an_answer_in_pieces},
            {"a_socket_others_may_open_is_not_used", t_a_socket_others_may_open_is_not_used},
            {"another_user_listens", t_another_user_listens},
            {"the_settings_have_borders", t_the_settings_have_borders})
