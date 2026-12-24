#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evreplay/tests/replay_host.h"

enum { POKE_AT = APP_PAD_BYTES / 2, FIRST_KEY = 3, BLOB_KEY = 9, ASKS = 4, AMOUNT = 25, TOTAL_AT = 56, FLIP = 0x40 };

static bool poking;

static const unsigned char *poking_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    if (poking) app_pad()[POKE_AT]++;
    return kit_blob_window(context, hash, bytes);
}

static bool padded_file(void) {
    host_setup setup = kit_setup(&replay_app_padded);
    kit_ask blob = kit_blob_ask(BLOB_KEY);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    for (uint32_t index = 0; index < KIT_BLOB_BYTES; index++) kit_blob_bytes()[index] = (unsigned char)(index + 1u);
    if (!replay_kit_start() || !host_open(&setup)) return false;
    for (uint32_t index = 0; index < ASKS; index++) {
        kit_ask ask = kit_ask_of(FIRST_KEY + index, AMOUNT, ASK_FORWARD);
        if (!host_push(&ask)) return false;
    }
    if (!host_push(&blob) || !host_run_idle()) return false;
    host_close();
    return true;
}

static evreplay_rc replay_padded(bool steps, bool poke, evreplay_report *report) {
    evreplay_config config = evreplay_kit_config(&replay_app_padded);
    config.blobs = poking_window;
    config.blob_context = kit_blob_bytes();
    config.check_steps = steps;
    poking = poke;
    return replay_kit_replay(&config, report);
}

static void same_report(ctest_t *test, const evreplay_report *left, const evreplay_report *right) {
    CHECK_EQ_I64(test, left->result, right->result);
    CHECK_EQ_U64(test, left->system, right->system);
    CHECK_EQ_U64(test, left->step_seq, right->step_seq);
    CHECK_EQ_U64(test, left->offset, right->offset);
    CHECK_EQ_U64(test, left->byte, right->byte);
    CHECK_EQ_U64(test, left->steps, right->steps);
}

static void t_a_clean_file_replays_same_in_group_mode_without_a_rerun(ctest_t *test) {
    evreplay_report report;
    CHECK(test, padded_file());
    CHECK_EQ_I64(test, replay_padded(false, false, &report), EVREPLAY_SAME);
    CHECK(test, kit_replayed()->watched);
    CHECK(test, !kit_replayed()->reran);
    CHECK_EQ_U64(test, kit_replayed()->near.count, 3);
    CHECK(test, evstep_near_holds(&kit_replayed()->near));
}

static void t_step_mode_watches_nothing(ctest_t *test) {
    evreplay_report report;
    CHECK(test, padded_file());
    CHECK_EQ_I64(test, replay_padded(true, false, &report), EVREPLAY_SAME);
    CHECK(test, !kit_replayed()->watched);
}

static void t_a_far_write_left_in_place_reruns_and_reports_the_step_refusal(ctest_t *test) {
    static evreplay_report steps;
    static evreplay_report groups;
    CHECK(test, padded_file());
    CHECK_EQ_I64(test, replay_padded(true, true, &steps), EVREPLAY_DIFFERENT);
    CHECK_EQ_I64(test, replay_padded(false, true, &groups), EVREPLAY_DIFFERENT);
    CHECK(test, kit_replayed()->reran);
    same_report(test, &steps, &groups);
    CHECK(test, steps.offset > 0);
}

static void t_a_different_file_in_group_mode_reruns_for_the_step_report(ctest_t *test) {
    static evreplay_report steps;
    static evreplay_report groups;
    rawfile_record added;
    CHECK(test, padded_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, &added));
    CHECK(test, kit_seal_change(added.offset + TOTAL_AT + 2u, FLIP));
    CHECK_EQ_I64(test, replay_padded(true, false, &steps), EVREPLAY_DIFFERENT);
    CHECK_EQ_I64(test, replay_padded(false, false, &groups), EVREPLAY_DIFFERENT);
    CHECK(test, kit_replayed()->reran);
    same_report(test, &steps, &groups);
    CHECK_EQ_U64(test, groups.offset, added.offset);
}

static void t_a_different_file_can_be_reported_without_the_second_run(ctest_t *test) {
    static evreplay_report first;
    rawfile_record added;
    evreplay_config config;
    CHECK(test, padded_file());
    CHECK(test, kit_find_record((kit_wanted){RAWFILE_EVENT, TALLY + 1u, COUNT_ADDED, 1}, &added));
    CHECK(test, kit_seal_change(added.offset + TOTAL_AT + 2u, FLIP));
    config = evreplay_kit_config(&replay_app_padded);
    config.blobs = poking_window;
    config.blob_context = kit_blob_bytes();
    config.first_difference = true;
    poking = false;
    CHECK_EQ_I64(test, replay_kit_replay(&config, &first), EVREPLAY_DIFFERENT);
    CHECK(test, !kit_replayed()->reran);
    CHECK_EQ_U64(test, first.offset, added.offset);
}

CTEST_SUITE("evreplay_near", {"a_clean_file_replays_same_in_group_mode_without_a_rerun",
                              t_a_clean_file_replays_same_in_group_mode_without_a_rerun},
            {"step_mode_watches_nothing", t_step_mode_watches_nothing},
            {"a_far_write_left_in_place_reruns_and_reports_the_step_refusal",
             t_a_far_write_left_in_place_reruns_and_reports_the_step_refusal},
            {"a_different_file_in_group_mode_reruns_for_the_step_report",
             t_a_different_file_in_group_mode_reruns_for_the_step_report},
            {"a_different_file_can_be_reported_without_the_second_run", t_a_different_file_can_be_reported_without_the_second_run})
