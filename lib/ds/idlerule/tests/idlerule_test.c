#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/idlerule/idlerule.h"
#include "lib/fmt/hwline/hwline.h"

enum { CALLS = 1000, CLIMB = 12, STEADY = 18, FEW = 2 };

_Static_assert((int)IDLERULE_UNKNOWN == (int)HWLINE_UNKNOWN, "unknown is written as in hwline");

typedef struct idlerule_try {
    idlerule_settings settings;
    idlerule_now now;
    uint32_t running;
} idlerule_try;

typedef struct figure_row {
    int64_t figure;
    uint32_t start;
    uint32_t stop;
} figure_row;

typedef struct running_row {
    uint32_t running;
    uint32_t start;
    uint32_t stop;
} running_row;

static idlerule_try calm(uint32_t running) {
    return (idlerule_try){
        .settings = {.kept_processor_milli = 2000,
                     .kept_memory_kib = 8000,
                     .piece_memory_kib = 2000,
                     .highest_heat = 80,
                     .highest_wait_milli = 100,
                     .most_pieces = 20,
                     .on = true},
        .now = {.free_processor_milli = 16000, .free_memory_kib = 40000, .heat = 50},
        .running = running,
    };
}

static idlerule_try with_work(uint32_t running, int64_t needed) {
    idlerule_try one = calm(running);
    one.now.work_waits = true;
    one.now.work_memory_kib = needed;
    return one;
}

static void answers(ctest_t *test, const idlerule_try *one, uint32_t start, uint32_t stop) {
    idlerule_answer answer = idlerule_next(&one->settings, &one->now, one->running);
    CHECK_EQ_U64(test, answer.start, start);
    CHECK_EQ_U64(test, answer.stop, stop);
}

static void t_r4_real_work_stops_pieces_in_the_same_answer(ctest_t *test) {
    static const figure_row needs[] = {{0, 0, 1}, {1, 0, 1}, {2000, 0, 1}, {2001, 0, 2}, {5000, 0, 3}, {16000, 0, 8}, {16001, 0, 8}, {-1, 0, 8}};
    static const figure_row memory[] = {{6000, 0, 4}, {8000, 0, 3}, {-1, 0, 3}};
    for (size_t index = 0; index < sizeof needs / sizeof needs[0]; index++) {
        idlerule_try one = with_work(8, needs[index].figure);
        answers(test, &one, needs[index].start, needs[index].stop);
    }
    for (size_t index = 0; index < sizeof memory / sizeof memory[0]; index++) {
        idlerule_try one = with_work(8, 5000);
        one.now.free_memory_kib = memory[index].figure;
        answers(test, &one, memory[index].start, memory[index].stop);
    }
}

static void t_r4_no_piece_starts_while_real_work_waits(ctest_t *test) {
    static const running_row rows[] = {{0, 0, 0}, {1, 0, 1}, {8, 0, 1}};
    idlerule_try nobody_waits = with_work(8, 5000);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try nothing = with_work(rows[index].running, 0);
        idlerule_try little = with_work(rows[index].running, 1);
        answers(test, &nothing, rows[index].start, rows[index].stop);
        answers(test, &little, rows[index].start, rows[index].stop);
    }
    nobody_waits.now.work_waits = false;
    answers(test, &nobody_waits, 2, 0);
}

static void t_r5_unknown_memory_starts_nothing(ctest_t *test) {
    idlerule_try idle = calm(0);
    idlerule_try busy = calm(8);
    idle.now.free_memory_kib = IDLERULE_UNKNOWN;
    busy.now.free_memory_kib = IDLERULE_UNKNOWN;
    answers(test, &idle, 0, 0);
    answers(test, &busy, 0, 0);
    busy.now.free_memory_kib = INT64_MIN;
    answers(test, &busy, 0, 0);
    busy.settings.kept_memory_kib = 0;
    answers(test, &busy, 0, 0);
}

static void t_r5_unknown_heat_starts_nothing(ctest_t *test) {
    idlerule_try one = calm(8);
    one.now.heat = IDLERULE_UNKNOWN;
    answers(test, &one, 0, 0);
}

static void t_an_unknown_processor_starts_nothing(ctest_t *test) {
    idlerule_try one = calm(8);
    one.now.free_processor_milli = IDLERULE_UNKNOWN;
    answers(test, &one, 0, 0);
}

static void t_r5_an_unknown_pressure_is_high(ctest_t *test) {
    static const running_row rows[] = {{0, 0, 0}, {3, 0, 1}, {8, 0, 2}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try processor = calm(rows[index].running);
        idlerule_try memory = calm(rows[index].running);
        processor.now.processor_wait_milli = IDLERULE_UNKNOWN;
        memory.now.memory_wait_milli = IDLERULE_UNKNOWN;
        answers(test, &processor, rows[index].start, rows[index].stop);
        answers(test, &memory, rows[index].start, rows[index].stop);
    }
}

static void t_exactly_the_free_memory_that_must_stay(ctest_t *test) {
    static const figure_row rows[] = {{0, 0, 4},    {5999, 0, 2}, {6000, 0, 1},  {7999, 0, 1}, {8000, 0, 0},
                                      {9999, 0, 0}, {10000, 1, 0}, {11999, 1, 0}, {12000, 2, 0}};
    idlerule_try few = calm(3);
    few.now.free_memory_kib = 0;
    answers(test, &few, 0, 3);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try one = calm(8);
        one.now.free_memory_kib = rows[index].figure;
        answers(test, &one, rows[index].start, rows[index].stop);
    }
}

static void t_the_processor_that_must_stay(ctest_t *test) {
    static const figure_row rows[] = {{0, 0, 2}, {1000, 0, 1}, {1001, 0, 1}, {1999, 0, 1}, {2000, 0, 0}, {2999, 0, 0}, {3000, 1, 0}, {4000, 2, 0}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try one = calm(8);
        one.now.free_processor_milli = rows[index].figure;
        answers(test, &one, rows[index].start, rows[index].stop);
    }
}

static void t_exactly_the_highest_heat(ctest_t *test) {
    static const figure_row rows[] = {{79, 2, 0}, {80, 0, 0}, {81, 0, 2}};
    static const running_row hot[] = {{0, 0, 0}, {3, 0, 1}, {20, 0, 5}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try one = calm(8);
        one.now.heat = rows[index].figure;
        answers(test, &one, rows[index].start, rows[index].stop);
    }
    for (size_t index = 0; index < sizeof hot / sizeof hot[0]; index++) {
        idlerule_try one = calm(hot[index].running);
        one.now.heat = 81;
        answers(test, &one, hot[index].start, hot[index].stop);
    }
}

static void t_exactly_the_highest_pressure(ctest_t *test) {
    static const figure_row rows[] = {{99, 2, 0}, {100, 0, 0}, {101, 0, 2}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try processor = calm(8);
        idlerule_try memory = calm(8);
        processor.now.processor_wait_milli = rows[index].figure;
        memory.now.memory_wait_milli = rows[index].figure;
        answers(test, &processor, rows[index].start, rows[index].stop);
        answers(test, &memory, rows[index].start, rows[index].stop);
    }
}

static void t_pieces_start_slowly(ctest_t *test) {
    static const running_row rows[] = {{0, 1, 0},  {1, 1, 0},  {3, 1, 0},  {4, 1, 0},  {7, 1, 0}, {8, 2, 0},
                                       {11, 2, 0}, {12, 3, 0}, {16, 4, 0}, {17, 3, 0}, {19, 1, 0}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        idlerule_try one = calm(rows[index].running);
        answers(test, &one, rows[index].start, rows[index].stop);
    }
}

static void t_the_most_pieces(ctest_t *test) {
    static const running_row most[] = {{8, 0, 0}, {7, 0, 1}, {0, 0, 8}};
    idlerule_try full = calm(20);
    idlerule_try none = calm(0);
    answers(test, &full, 0, 0);
    none.settings.most_pieces = 0;
    answers(test, &none, 0, 0);
    for (size_t index = 0; index < sizeof most / sizeof most[0]; index++) {
        idlerule_try one = calm(8);
        one.settings.most_pieces = most[index].running;
        answers(test, &one, most[index].start, most[index].stop);
    }
}

static void t_off_stops_everything(ctest_t *test) {
    idlerule_try busy = calm(8);
    idlerule_try idle = calm(0);
    idlerule_try empty = calm(8);
    busy.settings.on = false;
    idle.settings.on = false;
    empty.settings = (idlerule_settings){0};
    answers(test, &busy, 0, 8);
    answers(test, &idle, 0, 0);
    answers(test, &empty, 0, 8);
}

static void t_settings_out_of_form_count_as_off(ctest_t *test) {
    const idlerule_try usual = calm(8);
    idlerule_try one = usual;
    one.settings.piece_memory_kib = 0;
    answers(test, &one, 0, 8);
    one.settings.piece_memory_kib = -1;
    answers(test, &one, 0, 8);
    one = usual;
    one.settings.kept_processor_milli = -1;
    answers(test, &one, 0, 8);
    one = usual;
    one.settings.kept_memory_kib = -1;
    answers(test, &one, 0, 8);
    one = usual;
    one.settings.highest_heat = -1;
    answers(test, &one, 0, 8);
    one = usual;
    one.settings.highest_wait_milli = -1;
    answers(test, &one, 0, 8);
}

static void t_the_largest_need_counts_and_not_the_sum(ctest_t *test) {
    idlerule_try memory = calm(8);
    idlerule_try heat = calm(20);
    memory.now.heat = 81;
    memory.now.free_memory_kib = 3000;
    answers(test, &memory, 0, 3);
    heat.now.heat = 81;
    heat.now.free_memory_kib = 7000;
    answers(test, &heat, 0, 5);
}

static void t_pieces_above_the_most_are_not_added_to_another_need(ctest_t *test) {
    idlerule_try processor = calm(8);
    idlerule_try memory = calm(8);
    idlerule_try work = with_work(8, 4000);
    processor.settings.most_pieces = 5;
    processor.now.free_processor_milli = 0;
    answers(test, &processor, 0, 3);
    memory.settings.most_pieces = 5;
    memory.now.free_memory_kib = 4000;
    answers(test, &memory, 0, 3);
    work.settings.most_pieces = 5;
    answers(test, &work, 0, 3);
}

static void t_the_largest_figures_do_not_overflow(ctest_t *test) {
    idlerule_try needy = with_work(UINT32_MAX, INT64_MAX);
    idlerule_try roomy = calm(8);
    needy.settings.kept_memory_kib = INT64_MAX;
    needy.settings.piece_memory_kib = 3;
    needy.now.free_memory_kib = 0;
    answers(test, &needy, 0, UINT32_MAX);
    roomy.settings.kept_memory_kib = 0;
    roomy.now.free_memory_kib = INT64_MAX;
    roomy.now.free_processor_milli = INT64_MAX;
    answers(test, &roomy, 2, 0);
}

static idlerule_answer on_a_machine(uint32_t running, int64_t others, int64_t needed) {
    idlerule_try one = needed > 0 ? with_work(running, needed) : calm(running);
    one.settings.most_pieces = 100;
    one.now.free_memory_kib = 44000 - 2000 * (int64_t)running - others;
    one.now.free_processor_milli = 32000 - 1000 * (int64_t)running;
    return idlerule_next(&one.settings, &one.now, running);
}

static uint32_t next_running(uint32_t running, int64_t others) {
    idlerule_answer answer = on_a_machine(running, others, 0);
    return running + answer.start - answer.stop;
}

static void t_the_number_does_not_swing(ctest_t *test) {
    static const uint32_t climb[CLIMB] = {1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 15, 18};
    uint32_t running = 0;
    for (uint32_t call = 0; call < CALLS; call++) {
        running = next_running(running, 0);
        CHECK_EQ_U64(test, running, call < CLIMB ? climb[call] : STEADY);
    }
}

static void t_the_number_stays_within_one_piece_when_others_move(ctest_t *test) {
    uint32_t seen[FEW] = {0, 0};
    uint32_t running = 0;
    for (uint32_t call = 0; call < CALLS; call++) {
        running = next_running(running, (int64_t)(call * 7 % 5) * 500);
        if (call < CLIMB) continue;
        CHECK(test, running == STEADY || running == STEADY - 1);
        seen[running == STEADY ? 1 : 0]++;
    }
    CHECK(test, seen[0] > 0);
    CHECK(test, seen[1] > 0);
}

static void t_after_real_work_the_pieces_come_back(ctest_t *test) {
    idlerule_answer work = on_a_machine(STEADY, 0, 5000);
    CHECK_EQ_U64(test, work.start, 0);
    CHECK_EQ_U64(test, work.stop, 3);
    CHECK_EQ_U64(test, next_running(STEADY - 3, 0), STEADY);
    CHECK_EQ_U64(test, next_running(STEADY, 0), STEADY);
}

CTEST_SUITE("idlerule",
            {"r4_real_work_stops_pieces_in_the_same_answer", t_r4_real_work_stops_pieces_in_the_same_answer},
            {"r4_no_piece_starts_while_real_work_waits", t_r4_no_piece_starts_while_real_work_waits},
            {"r5_unknown_memory_starts_nothing", t_r5_unknown_memory_starts_nothing},
            {"r5_unknown_heat_starts_nothing", t_r5_unknown_heat_starts_nothing},
            {"an_unknown_processor_starts_nothing", t_an_unknown_processor_starts_nothing},
            {"r5_an_unknown_pressure_is_high", t_r5_an_unknown_pressure_is_high},
            {"exactly_the_free_memory_that_must_stay", t_exactly_the_free_memory_that_must_stay},
            {"the_processor_that_must_stay", t_the_processor_that_must_stay},
            {"exactly_the_highest_heat", t_exactly_the_highest_heat},
            {"exactly_the_highest_pressure", t_exactly_the_highest_pressure},
            {"pieces_start_slowly", t_pieces_start_slowly},
            {"the_most_pieces", t_the_most_pieces},
            {"off_stops_everything", t_off_stops_everything},
            {"settings_out_of_form_count_as_off", t_settings_out_of_form_count_as_off},
            {"the_largest_need_counts_and_not_the_sum", t_the_largest_need_counts_and_not_the_sum},
            {"pieces_above_the_most_are_not_added_to_another_need", t_pieces_above_the_most_are_not_added_to_another_need},
            {"the_largest_figures_do_not_overflow", t_the_largest_figures_do_not_overflow},
            {"the_number_does_not_swing", t_the_number_does_not_swing},
            {"the_number_stays_within_one_piece_when_others_move", t_the_number_stays_within_one_piece_when_others_move},
            {"after_real_work_the_pieces_come_back", t_after_real_work_the_pieces_come_back})
