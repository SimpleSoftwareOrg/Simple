#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { SLOW_NOTES = 8 };

typedef struct slow_note {
    uint8_t driver;
    uint32_t millis;
} slow_note;

typedef struct slow_notes {
    slow_note seen[SLOW_NOTES];
    uint32_t count;
} slow_notes;

static slow_notes notes;
static unsigned char noted_file[FIXTURE_FILE_BYTES];
static unsigned char silent_file[FIXTURE_FILE_BYTES];

static void keep_slow_note(void *context, uint8_t driver, uint32_t millis) {
    slow_notes *kept = context;
    if (kept->count < SLOW_NOTES) kept->seen[kept->count] = (slow_note){.driver = driver, .millis = millis};
    kept->count++;
}

static bool open_noted(void) {
    const drvloop_slow_port slow = {.context = &notes, .say = keep_slow_note};
    drvloop_config config;
    loop_fx_reset();
    memset(&notes, 0, sizeof notes);
    config = fx_loop_config();
    return drvloop_init(&fx_loop, &config) && drvloop_tell_slow(&fx_loop, &slow) && fx_reopen();
}

static void t_a_turn_of_fifty_is_silent_and_one_of_fifty_one_is_said(ctest_t *test) {
    CHECK(test, open_noted());
    fake_drivers[0].spend_ms = 50;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 0);
    fake_drivers[0].spend_ms = 51;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 1);
    CHECK_EQ_U64(test, notes.seen[0].driver, 0);
    CHECK_EQ_U64(test, notes.seen[0].millis, 51);
}

static uint32_t notes_after(uint64_t pause_ms) {
    if (!open_noted()) return UINT32_MAX;
    fake_drivers[0].spend_ms = 100;
    if (drvloop_turn(&fx_loop) != DRVLOOP_OK) return UINT32_MAX;
    fx_advance(pause_ms - 100u);
    if (drvloop_turn(&fx_loop) != DRVLOOP_OK) return UINT32_MAX;
    return notes.count;
}

static void t_a_driver_is_said_at_most_once_in_sixty_thousand_ms(ctest_t *test) {
    CHECK_EQ_U64(test, notes_after(100), 1);
    CHECK_EQ_U64(test, notes_after(59999), 1);
    CHECK_EQ_U64(test, notes_after(60000), 2);
}

static void t_each_driver_has_its_own_minute(ctest_t *test) {
    CHECK(test, open_noted());
    fake_drivers[0].spend_ms = 70;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    fake_drivers[1].spend_ms = 1080;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 2);
    CHECK_EQ_U64(test, notes.seen[1].driver, 1);
}

static void t_the_wait_given_to_the_last_driver_does_not_count(ctest_t *test) {
    CHECK(test, open_noted());
    fake_drivers[1].idle_ms = 400;
    fake_drivers[1].spend_ms = 450;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].wait_ms, 400);
    CHECK_EQ_U64(test, notes.count, 0);
    fake_drivers[1].spend_ms = 451;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 1);
    CHECK_EQ_U64(test, notes.seen[0].driver, 1);
    CHECK_EQ_U64(test, notes.seen[0].millis, 51);
}

static void rewind_far(void) {
    fx_rewind(3000);
}

static void t_a_clock_that_goes_back_is_no_slow_turn(ctest_t *test) {
    CHECK(test, open_noted());
    fake_turn_hook = rewind_far;
    fake_drivers[0].spend_ms = 100;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 0);
}

static void t_a_loop_without_the_port_says_nothing(ctest_t *test) {
    loop_fx_reset();
    memset(&notes, 0, sizeof notes);
    CHECK(test, fx_open());
    fake_drivers[0].spend_ms = 5000;
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, notes.count, 0);
    CHECK_EQ_U64(test, fx_loop.slow_said_ms[0], 0);
}

static void t_a_port_needs_a_function_and_a_started_loop(ctest_t *test) {
    const drvloop_slow_port mute = {.context = &notes, .say = NULL};
    const drvloop_slow_port plain = {.context = NULL, .say = keep_slow_note};
    drvloop_config config;
    loop_fx_reset();
    CHECK(test, !drvloop_tell_slow(NULL, &plain));
    CHECK(test, !drvloop_tell_slow(&fx_loop, &plain));
    config = fx_loop_config();
    CHECK(test, drvloop_init(&fx_loop, &config));
    CHECK(test, !drvloop_tell_slow(&fx_loop, NULL));
    CHECK(test, !drvloop_tell_slow(&fx_loop, &mute));
    CHECK(test, drvloop_tell_slow(&fx_loop, &plain));
}

static uint64_t run_slowly(unsigned char *file) {
    fake_script(&fake_drivers[0], TOCK, ACT_BOTH, 11);
    fake_script(&fake_drivers[1], CALM, ACT_LEFT, 22);
    fake_drivers[0].spend_ms = 700;
    fake_drivers[1].spend_ms = 90;
    if (loop_fx_turns(4, 100) != DRVLOOP_OK) return 0;
    return fx_file(file, FIXTURE_FILE_BYTES);
}

static void t_a_note_changes_no_byte_of_the_event_file(ctest_t *test) {
    uint64_t noted;
    uint64_t silent;
    CHECK(test, open_noted());
    noted = run_slowly(noted_file);
    CHECK(test, notes.count > 0);
    loop_fx_reset();
    CHECK(test, fx_open());
    silent = run_slowly(silent_file);
    CHECK(test, noted > 0);
    CHECK_EQ_MEM(test, noted_file, noted, silent_file, silent);
}

CTEST_SUITE("drvloop_slow",
            {"a_turn_of_fifty_is_silent_and_one_of_fifty_one_is_said", t_a_turn_of_fifty_is_silent_and_one_of_fifty_one_is_said},
            {"a_driver_is_said_at_most_once_in_sixty_thousand_ms", t_a_driver_is_said_at_most_once_in_sixty_thousand_ms},
            {"each_driver_has_its_own_minute", t_each_driver_has_its_own_minute},
            {"the_wait_given_to_the_last_driver_does_not_count", t_the_wait_given_to_the_last_driver_does_not_count},
            {"a_clock_that_goes_back_is_no_slow_turn", t_a_clock_that_goes_back_is_no_slow_turn},
            {"a_loop_without_the_port_says_nothing", t_a_loop_without_the_port_says_nothing},
            {"a_port_needs_a_function_and_a_started_loop", t_a_port_needs_a_function_and_a_started_loop},
            {"a_note_changes_no_byte_of_the_event_file", t_a_note_changes_no_byte_of_the_event_file})
