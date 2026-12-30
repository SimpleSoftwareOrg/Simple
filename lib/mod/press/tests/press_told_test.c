#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/press/tests/press_bench.h"

enum { TOLD_PERSON = 10, TOLD_OTHER = 11, TOLD_LONG = 9000 };

static press_settings told_settings;
static unsigned char told_args[PRESS_ROW_ARGS_BYTES + 1];
static char told_words[TOLD_LONG + 1];

static press_asked told_open(ctest_t *test, uint32_t number, uint32_t args_bytes) {
    press_asked event = press_bench_asked(number, 1, number, TOLD_PERSON);
    event.args_bytes = args_bytes;
    CHECK_EQ_I64(test, press_bench_send_asked(&event, told_args, args_bytes, false), EVTEST_OK);
    return event;
}

static void told_start(ctest_t *test) {
    press_bench_default_settings(&told_settings);
    CHECK(test, press_bench_open(&told_settings));
    memset(told_args, 'a', sizeof told_args);
}

static const press_row *told_row(ctest_t *test, const press_asked *event, press_status expected) {
    const press_row *row = NULL;
    CHECK_EQ_I64(test, press_was(press_bench_book(), event->number, TOLD_PERSON, &row), expected);
    CHECK(test, row != NULL);
    return row;
}

static void t_told_a_refusal_is_kept(ctest_t *test) {
    static const char words[] = "Not approved: the event is over.\n";
    press_asked event;
    const press_row *row;
    told_start(test);
    event = told_open(test, 1, 0);
    CHECK_EQ_I64(test, press_bench_send_refusal(event.conn, words), EVTEST_OK);
    CHECK_EQ_U64(test, press_bench_count_kind(PRESS_BENCH_ANSWERED), 1);
    row = told_row(test, &event, PRESS_STATUS_REFUSED);
    CHECK_EQ_U64(test, row->told_bytes, sizeof words - 2u);
    CHECK_EQ_MEM(test, row->told, row->told_bytes, words, sizeof words - 2u);
    CHECK_EQ_U64(test, row->told_cut, 0);
    CHECK_EQ_U64(test, press_bench_book()->told_room[0], 0);
}

static void t_told_only_an_error_of_an_open_row(ctest_t *test) {
    static press_book before;
    press_asked event;
    told_start(test);
    event = told_open(test, 1, 0);
    CHECK_EQ_I64(test, press_bench_send_refusal(press_bench_conn(1, 999), "Refused: not yours."), EVTEST_OK);
    CHECK_EQ_U64(test, told_row(test, &event, PRESS_STATUS_OPEN)->told_bytes, 0);
    CHECK_EQ_I64(test, press_bench_send_words(event.conn, 0, "Approved."), EVTEST_OK);
    CHECK_EQ_U64(test, told_row(test, &event, PRESS_STATUS_DONE)->told_bytes, 0);
    CHECK_EQ_U64(test, told_row(test, &event, PRESS_STATUS_DONE)->told_cut, 0);
    memcpy(&before, press_bench_book(), sizeof before);
    CHECK_EQ_I64(test, press_bench_send_refusal(event.conn, "Refused: too late."), EVTEST_OK);
    CHECK_EQ_MEM(test, &before, sizeof before, press_bench_book(), sizeof before);
}

static void told_fill(uint32_t letters, const char *end) {
    memset(told_words, 'a', letters);
    memcpy(told_words + letters, end, strlen(end) + 1u);
}

static void told_check_cut(ctest_t *test, uint32_t letters, const char *end, uint32_t kept) {
    press_asked event;
    const press_row *row;
    told_start(test);
    told_fill(letters, end);
    event = told_open(test, 1, 0);
    CHECK_EQ_I64(test, press_bench_send_refusal(event.conn, told_words), EVTEST_OK);
    row = told_row(test, &event, PRESS_STATUS_REFUSED);
    CHECK_EQ_U64(test, row->told_bytes, kept);
    CHECK_EQ_U64(test, row->told_cut, kept < strlen(told_words) ? 1 : 0);
}

static void t_told_cut_only_between_characters(ctest_t *test) {
    told_check_cut(test, PRESS_TOLD_BYTES - 1u, "\xc3\xa9", PRESS_TOLD_BYTES - 1u);
    told_check_cut(test, PRESS_TOLD_BYTES - 2u, "\xc3\xa9", PRESS_TOLD_BYTES);
    told_check_cut(test, PRESS_TOLD_BYTES - 2u, "\xe2\x82\xac", PRESS_TOLD_BYTES - 2u);
    told_check_cut(test, PRESS_TOLD_BYTES, "", PRESS_TOLD_BYTES);
    told_check_cut(test, PRESS_TOLD_BYTES + 1u, "", PRESS_TOLD_BYTES);
}

static void t_told_a_text_past_the_room_is_flagged(ctest_t *test) {
    press_asked event;
    const press_row *row;
    told_start(test);
    told_fill(TOLD_LONG, "");
    event = told_open(test, 1, 0);
    CHECK_EQ_I64(test, press_bench_send_refusal(event.conn, told_words), EVTEST_OK);
    row = told_row(test, &event, PRESS_STATUS_REFUSED);
    CHECK_EQ_U64(test, row->told_bytes, 0);
    CHECK_EQ_U64(test, row->told_cut, 1);
}

static void t_told_arguments_kept_or_flagged(ctest_t *test) {
    press_asked fits;
    press_asked over;
    const press_row *row;
    told_start(test);
    fits = told_open(test, 1, PRESS_ROW_ARGS_BYTES);
    over = told_open(test, 2, PRESS_ROW_ARGS_BYTES + 1u);
    row = told_row(test, &fits, PRESS_STATUS_OPEN);
    CHECK_EQ_U64(test, row->args_left_out, 0);
    CHECK_EQ_MEM(test, row->args, row->args_bytes, told_args, PRESS_ROW_ARGS_BYTES);
    row = told_row(test, &over, PRESS_STATUS_OPEN);
    CHECK_EQ_U64(test, row->args_left_out, 1);
    CHECK_EQ_U64(test, row->args_bytes, 0);
    CHECK_EQ_U64(test, row->args[0], 0);
}

static void told_check_unknown(ctest_t *test, const uint8_t *number, uint32_t person) {
    const press_row *row = &press_bench_book()->rows[0];
    CHECK_EQ_I64(test, press_was(press_bench_book(), number, person, &row), PRESS_STATUS_UNKNOWN);
    CHECK(test, row == NULL);
}

static void t_told_unknown_is_the_same_for_all(ctest_t *test) {
    uint8_t never[PRESS_NUMBER_BYTES];
    press_asked first;
    told_start(test);
    first = told_open(test, 1, 0);
    press_bench_number(never, 700);
    told_check_unknown(test, first.number, TOLD_OTHER);
    told_check_unknown(test, first.number, 0);
    told_check_unknown(test, never, TOLD_PERSON);
    CHECK_EQ_I64(test, press_bench_send_reply(first.conn, 0, false), EVTEST_OK);
    for (uint32_t number = 2; number <= PRESS_BOOK_MAX + 1u; number++) {
        press_asked event = told_open(test, number, 0);
        CHECK_EQ_I64(test, press_bench_send_reply(event.conn, 0, false), EVTEST_OK);
    }
    told_check_unknown(test, first.number, TOLD_PERSON);
}

static void t_told_person_zero_finds_no_row(ctest_t *test) {
    static press_book crafted;
    const press_row *row = &crafted.rows[0];
    press_asked first;
    told_start(test);
    first = told_open(test, 1, 0);
    memcpy(&crafted, press_bench_book(), sizeof crafted);
    crafted.rows[0].person = 0;
    CHECK_EQ_I64(test, press_was(&crafted, first.number, 0, &row), PRESS_STATUS_UNKNOWN);
    CHECK(test, row == NULL);
}

static void t_told_the_same_after_a_replay(ctest_t *test) {
    static press_book before;
    told_start(test);
    for (uint32_t number = 1; number <= 3; number++) {
        press_asked event = told_open(test, number, 20);
        CHECK_EQ_I64(test, press_bench_send_refusal(event.conn, "Refused: not now."), EVTEST_OK);
    }
    memcpy(&before, press_bench_book(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(press_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &before, sizeof before, press_bench_book(), sizeof before);
    CHECK_EQ_U64(test, before.rows[2].told_bytes, strlen("Refused: not now."));
}

CTEST_SUITE("press_told",
            {"a_refusal_is_kept_in_the_tools_words", t_told_a_refusal_is_kept},
            {"only_an_error_for_an_open_row_counts", t_told_only_an_error_of_an_open_row},
            {"a_long_text_is_cut_only_between_characters", t_told_cut_only_between_characters},
            {"a_text_past_the_room_is_flagged", t_told_a_text_past_the_room_is_flagged},
            {"arguments_are_kept_or_flagged", t_told_arguments_kept_or_flagged},
            {"unknown_is_the_same_for_another_never_seen_and_gone", t_told_unknown_is_the_same_for_all},
            {"person_zero_finds_no_row", t_told_person_zero_finds_no_row},
            {"the_reason_is_the_same_after_a_replay", t_told_the_same_after_a_replay})
