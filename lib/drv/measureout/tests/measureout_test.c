#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/measureout/tests/measureframe_kit.h"
#include "lib/drv/measureout/tests/measureout_kit.h"

enum { SECOND_MS = 1000, LEAST_BYTES = 512, STEPS_IN_LEAST = LEAST_BYTES / MEASUREOUT_KIT_STEP_FRAME, CALLS = 1000000, CALLS_A_TURN = 100 };
enum { MACHINE_PLACE = 1, STEPS_BEFORE = 7, SMALL_AND_LOST = MEASUREOUT_LOST_BYTES + MEASUREOUT_KIT_STEP_FRAME };

static measureout_kit kit;

static void t_the_source_goes_first(ctest_t *test) {
    CHECK(test, measureout_kit_open(&kit, MEASUREOUT_BUFFER_BYTES));
    kit.is_there = true;
    measureout_kit_turn(&kit, 0);
    CHECK(test, kit.has_source && kit.wrong == 0u);
    CHECK_EQ_STR(test, kit.place, "/run/measure/sources.sock");
    measureout_kit_say(&kit, 3);
    CHECK_EQ_U64(test, kit.arrived, 0);
    measureout_kit_turn(&kit, 1);
    CHECK_EQ_U64(test, kit.arrived, 3);
    CHECK_EQ_U64(test, kit.connections, 1);
    CHECK(test, measureout_kit_is_exact(&kit));
}

static void t_r4_a_collector_that_never_reads_costs_nothing(ctest_t *test) {
    CHECK(test, measureout_kit_open(&kit, MEASUREOUT_BUFFER_BYTES));
    kit.is_there = true;
    kit.room = 1000;
    for (uint32_t turn = 0; turn < CALLS / CALLS_A_TURN; turn++) {
        measureout_kit_say(&kit, CALLS_A_TURN);
        measureout_kit_turn(&kit, turn);
    }
    CHECK_EQ_U64(test, kit.said, CALLS);
    CHECK_EQ_U64(test, kit.waits, 0);
    CHECK_EQ_U64(test, kit.tries, 1);
    CHECK(test, kit.out.dropped_total > CALLS - MEASUREOUT_BUFFER_BYTES / MEASUREOUT_KIT_STEP_FRAME - 1000u / MEASUREOUT_KIT_STEP_FRAME);
    kit.room = UINT64_MAX;
    measureout_kit_turn(&kit, CALLS);
    CHECK(test, measureout_kit_is_exact(&kit));
}

static void t_a_collector_that_starts_later_is_found(ctest_t *test) {
    static const uint32_t want_s[] = {0, 1, 3, 7, 15, 31, 63, 123, 183};
    uint32_t place = 0;
    CHECK(test, measureout_kit_open(&kit, MEASUREOUT_BUFFER_BYTES));
    measureout_kit_say(&kit, 2);
    for (uint32_t now_ms = 0; now_ms < 243u * SECOND_MS; now_ms++) {
        uint32_t before = kit.tries;
        measureout_kit_turn(&kit, now_ms);
        if (kit.tries == before) continue;
        CHECK(test, place < sizeof want_s / sizeof want_s[0] && now_ms == want_s[place] * SECOND_MS);
        place++;
    }
    CHECK_EQ_U64(test, place, sizeof want_s / sizeof want_s[0]);
    kit.is_there = true;
    measureout_kit_turn(&kit, 243u * SECOND_MS);
    CHECK_EQ_U64(test, kit.arrived, 2);
    CHECK(test, kit.connections == 1u && measureout_kit_is_exact(&kit));
}

static void t_a_full_buffer_drops_the_new_record(ctest_t *test) {
    CHECK(test, measureout_kit_open(&kit, LEAST_BYTES));
    measureout_kit_say(&kit, STEPS_IN_LEAST);
    CHECK_EQ_U64(test, kit.out.dropped_total, 0);
    measureout_kit_say(&kit, 4);
    CHECK_EQ_U64(test, kit.out.dropped_total, 4);
    kit.is_there = true;
    measureout_kit_turn(&kit, 0);
    CHECK_EQ_U64(test, kit.arrived, STEPS_IN_LEAST);
    CHECK_EQ_U64(test, kit.lost_records, 1);
    CHECK_EQ_U64(test, kit.dropped, 4);
    CHECK(test, measureout_kit_is_exact(&kit));
}

static void say_the_largest(ctest_t *test) {
    measureframe_record record = measureframe_kit_record(MACHINE_PLACE, true);
    CHECK(test, record.entry == &measure_machine_entry && record.len == MEASUREFRAME_BODY_MOST);
    record.time_us = (int64_t)++kit.said;
    measureout_say(&kit.out, &record);
}

static void check_small_after_large(ctest_t *test, uint32_t left, uint64_t dropped) {
    CHECK(test, measureout_kit_open(&kit, STEPS_BEFORE * MEASUREOUT_KIT_STEP_FRAME + left));
    measureout_kit_say(&kit, STEPS_BEFORE);
    say_the_largest(test);
    CHECK_EQ_U64(test, kit.out.dropped_total, 1);
    measureout_kit_say(&kit, 1);
    CHECK_EQ_U64(test, kit.out.dropped_total, dropped);
    CHECK(test, kit.out.used <= kit.out.size);
    if (kit.out.used > kit.out.size) return;
    kit.is_there = true;
    measureout_kit_turn(&kit, 0);
    CHECK_EQ_U64(test, kit.arrived, STEPS_BEFORE + 2u - dropped);
    CHECK(test, kit.lost_records == 1u && measureout_kit_is_exact(&kit));
}

static void t_a_small_one_after_a_large_dropped_one(ctest_t *test) {
    for (uint32_t left = 0; left < SMALL_AND_LOST; left++) check_small_after_large(test, left, 2);
    check_small_after_large(test, SMALL_AND_LOST, 1);
}

static void t_the_hole_is_told_where_it_was(ctest_t *test) {
    CHECK(test, measureout_kit_open(&kit, LEAST_BYTES));
    kit.is_there = true;
    kit.room = MEASUREOUT_KIT_SOURCE_FRAME;
    measureout_kit_say(&kit, STEPS_IN_LEAST + 2);
    for (uint32_t turn = 0; turn < 300u; turn++) {
        kit.room = turn % 97u;
        measureout_kit_turn(&kit, turn);
        measureout_kit_say(&kit, 1);
    }
    kit.room = UINT64_MAX;
    measureout_kit_turn(&kit, 300);
    CHECK(test, kit.lost_records > 10u && kit.arrived > 100u);
    CHECK_EQ_U64(test, kit.waits, 0);
    CHECK(test, measureout_kit_is_exact(&kit));
}

static void t_a_record_that_is_not_sound_is_counted(ctest_t *test) {
    static const measure_step step = {.source = MEASUREOUT_KIT_SOURCE, .system = 1, .steps = 1};
    static const ev_entry stranger = {.name = "other.step", .fixed_bytes = sizeof(measure_step)};
    measureframe_record record = {&stranger, (const unsigned char *)&step, 1, sizeof step};
    CHECK(test, measureout_kit_open(&kit, MEASUREOUT_BUFFER_BYTES));
    measureout_say(&kit.out, &record);
    record.entry = &measure_step_entry;
    record.len = UINT32_MAX;
    measureout_say(&kit.out, &record);
    record.len = sizeof step - 1u;
    record.time_us = 3;
    measureout_say(&kit.out, &record);
    CHECK_EQ_U64(test, kit.out.dropped_total, 3);
    CHECK(test, kit.out.used == MEASUREOUT_LOST_BYTES && kit.out.dropped == 1u && kit.out.dropped_us == 3);
}

static void t_a_word_turns_it_off(ctest_t *test) {
    measureout_settings settings = measureout_kit_settings(&kit, MEASUREOUT_BUFFER_BYTES);
    settings.off = true;
    kit.is_there = true;
    CHECK(test, measureout_init(&kit.out, &settings));
    measureout_kit_say(&kit, 5);
    measureout_kit_turn(&kit, 0);
    measureout_close(&kit.out);
    CHECK_EQ_U64(test, kit.tries, 0);
    CHECK_EQ_U64(test, kit.out.dropped_total, 0);
}

static void check_init_refused(ctest_t *test, const measureout_settings *settings) {
    kit.is_there = true;
    CHECK(test, !measureout_init(&kit.out, settings));
    measureout_kit_say(&kit, 5);
    measureout_kit_turn(&kit, 0);
    CHECK_EQ_U64(test, kit.tries, 0);
}

static void t_settings_that_do_not_fit_leave_it_off(ctest_t *test) {
    static const char long_text[QMP_SOCKET_PATH_MAX + 1] = "/";
    measureout_settings settings = measureout_kit_settings(&kit, LEAST_BYTES - 1);
    check_init_refused(test, &settings);
    settings = measureout_kit_settings(&kit, LEAST_BYTES);
    settings.buffer = NULL;
    check_init_refused(test, &settings);
    settings = measureout_kit_settings(&kit, LEAST_BYTES);
    settings.program = (core_str_t){NULL, 0};
    check_init_refused(test, &settings);
    settings.program = (core_str_t){long_text, MEASURE_LABEL_MOST + 1};
    check_init_refused(test, &settings);
    settings = measureout_kit_settings(&kit, LEAST_BYTES);
    settings.source.source = 0;
    check_init_refused(test, &settings);
    settings = measureout_kit_settings(&kit, LEAST_BYTES);
    settings.place = (core_str_t){long_text, sizeof long_text};
    check_init_refused(test, &settings);
}

CTEST_SUITE("measureout",
            {"the_source_goes_first", t_the_source_goes_first},
            {"r4_a_collector_that_never_reads_costs_nothing", t_r4_a_collector_that_never_reads_costs_nothing},
            {"a_collector_that_starts_later_is_found", t_a_collector_that_starts_later_is_found},
            {"a_full_buffer_drops_the_new_record", t_a_full_buffer_drops_the_new_record},
            {"a_small_one_after_a_large_dropped_one", t_a_small_one_after_a_large_dropped_one},
            {"the_hole_is_told_where_it_was", t_the_hole_is_told_where_it_was},
            {"a_record_that_is_not_sound_is_counted", t_a_record_that_is_not_sound_is_counted},
            {"a_word_turns_it_off", t_a_word_turns_it_off},
            {"settings_that_do_not_fit_leave_it_off", t_settings_that_do_not_fit_leave_it_off})
