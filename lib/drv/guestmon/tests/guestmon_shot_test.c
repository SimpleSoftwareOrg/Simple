#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/guestmon/tests/kit.h"

static const char shot_greeting[] = "{\"QMP\":{\"version\":{\"qemu\":{\"major\":8,\"minor\":2,\"micro\":0}}}}";
static const char shot_caps_ok[] = "{\"return\":{},\"id\":1}";

static void shot_bring_up(ctest_t *test) {
    const qmpsim_step steps[] = {
        {QMPSIM_STEP_LINE, core_str_from_cstr(shot_greeting)},
        {QMPSIM_STEP_LINE, core_str_from_cstr(shot_caps_ok)},
    };
    guestmon_kit_reset(steps, 2u, 0u);
    CHECK(test, guestmon_kit_start());
    guestmon_kit_turn();
    guestmon_kit_turn();
    CHECK_EQ_I64(test, guestmon_session_state(&guestmon_kit.monitor), GUESTMON_ST_READY);
    guestmon_kit_clear_recorded();
}

static void shot_round_trip(ctest_t *test, uint64_t req_num) {
    qmpsim_step reply = {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":2}")};
    CHECK(test, guestmon_kit_push_shot(req_num));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(&reply, 1u);
    guestmon_kit_turn();
}

static const kit_seen_event *shot_find_event(uint16_t kind) {
    const kit_panel_state *state = guestmon_kit_state();
    for (uint32_t idx = 0u; idx < state->count; idx++) {
        if (state->events[idx].kind == kind) {
            return &state->events[idx];
        }
    }
    return NULL;
}

static void t_guestmon_screenshot_stored_in_blobs_and_removed(ctest_t *test) {
    const char want[] =
        "{\"execute\":\"screendump\",\"arguments\":"
        "{\"filename\":\"/var/shots/shot-0000000000000001.png\",\"format\":\"png\"},\"id\":2}\n";
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_OK;
    guestmon_kit.shot_size = 128u;
    guestmon_kit.shot_fill = 0x5au;
    shot_round_trip(test, 44u);
    core_str_t rec = guestmon_kit_recorded();
    CHECK_EQ_MEM(test, rec.ptr, rec.len, want, strlen(want));
    const kit_seen_event *seen = shot_find_event(KIT_IN_SHOT_DONE);
    guestmon_shot_done done;
    uint32_t blob_len = 0u;
    CHECK(test, seen != NULL);
    if (seen != NULL) {
        memcpy(&done, seen->payload, sizeof done);
        CHECK_EQ_U64(test, done.request_num, 44u);
        CHECK_EQ_U64(test, done.cmd_id, 2u);
        CHECK_EQ_U64(test, done.byte_len, 128u);
        CHECK(test, guestmon_kit_blob_exists(done.hash, &blob_len));
        CHECK_EQ_U64(test, blob_len, 128u);
    }
    CHECK(test, !guestmon_kit_shot_exists("shot-0000000000000001.png"));
}

static void t_guestmon_screenshot_too_large_fails_and_removes(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_TOO_LARGE;
    guestmon_kit.shot_fill = 0x11u;
    shot_round_trip(test, 45u);
    const kit_seen_event *seen = shot_find_event(KIT_IN_FAILED);
    guestmon_failed fail;
    CHECK(test, seen != NULL);
    if (seen != NULL) {
        memcpy(&fail, seen->payload, sizeof fail);
        CHECK_EQ_U64(test, fail.request_num, 45u);
        CHECK_EQ_U64(test, fail.reason, 8u);
    }
    CHECK(test, !guestmon_kit_shot_exists("shot-0000000000000001.png"));
}

static void t_guestmon_screenshot_missing_file_fails(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_NONE;
    shot_round_trip(test, 46u);
    const kit_seen_event *seen = shot_find_event(KIT_IN_FAILED);
    guestmon_failed fail;
    CHECK(test, seen != NULL);
    if (seen != NULL) {
        memcpy(&fail, seen->payload, sizeof fail);
        CHECK_EQ_U64(test, fail.request_num, 46u);
        CHECK_EQ_U64(test, fail.reason, 9u);
    }
}

static void t_guestmon_screenshot_empty_file_fails_and_removes(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_EMPTY;
    shot_round_trip(test, 47u);
    const kit_seen_event *seen = shot_find_event(KIT_IN_FAILED);
    guestmon_failed fail;
    CHECK(test, seen != NULL);
    if (seen != NULL) {
        memcpy(&fail, seen->payload, sizeof fail);
        CHECK_EQ_U64(test, fail.reason, 10u);
    }
    CHECK(test, !guestmon_kit_shot_exists("shot-0000000000000001.png"));
}

static void t_guestmon_leftover_shot_removed_at_start_only(ctest_t *test) {
    const unsigned char data[4] = {1u, 2u, 3u, 4u};
    guestmon_kit_reset(NULL, 0u, 0u);
    guestmon_kit_write_shot("shot-00000000000000ff.png", data, sizeof data);
    guestmon_kit_write_shot("shot-000000000000abcd.png", data, sizeof data);
    guestmon_kit_write_shot("keep-me.txt", data, sizeof data);
    CHECK(test, guestmon_kit_shot_exists("shot-00000000000000ff.png"));
    CHECK(test, guestmon_kit_start());
    CHECK(test, !guestmon_kit_shot_exists("shot-00000000000000ff.png"));
    CHECK(test, !guestmon_kit_shot_exists("shot-000000000000abcd.png"));
    CHECK(test, guestmon_kit_shot_exists("keep-me.txt"));
}

static void shot_refused(ctest_t *test, uint64_t req_num, uint8_t want_reason) {
    shot_round_trip(test, req_num);
    const kit_seen_event *seen = shot_find_event(KIT_IN_FAILED);
    guestmon_failed fail;
    CHECK(test, seen != NULL);
    CHECK(test, shot_find_event(KIT_IN_SHOT_DONE) == NULL);
    if (seen != NULL) {
        memcpy(&fail, seen->payload, sizeof fail);
        CHECK_EQ_U64(test, fail.request_num, req_num);
        CHECK_EQ_U64(test, fail.reason, want_reason);
    }
    CHECK(test, !guestmon_kit_shot_exists("shot-0000000000000001.png"));
}

static void t_guestmon_text_with_the_name_of_a_picture_is_no_picture(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_TEXT;
    shot_refused(test, 48u, 11u);
}

static void t_guestmon_picture_of_another_size_is_no_picture(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_OK;
    guestmon_kit.shot_size = 128u;
    guestmon_kit.shot_width = 1281u;
    shot_refused(test, 49u, 11u);
}

static void t_guestmon_file_that_is_not_plain_is_removed_and_no_picture(ctest_t *test) {
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_OK;
    guestmon_kit.shot_size = 128u;
    guestmon_kit.shot_folder.planted = PORTS_FOREIGN_E_NOT_PLAIN;
    shot_refused(test, 50u, 11u);
}

static void t_guestmon_refused_picture_never_brings_back_the_one_before(ctest_t *test) {
    qmpsim_step reply = {QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{},\"id\":3}")};
    shot_bring_up(test);
    guestmon_kit.shot_mode = KIT_SHOT_WRITE_OK;
    guestmon_kit.shot_size = 128u;
    shot_round_trip(test, 51u);
    CHECK(test, shot_find_event(KIT_IN_SHOT_DONE) != NULL);
    guestmon_kit_clear_panel();
    guestmon_kit.shot_folder.planted = PORTS_FOREIGN_E_NOT_PLAIN;
    CHECK(test, guestmon_kit_push_shot(52u));
    CHECK(test, guestmon_kit_run());
    guestmon_kit_set_steps(&reply, 1u);
    guestmon_kit_turn();
    CHECK(test, shot_find_event(KIT_IN_SHOT_DONE) == NULL);
    CHECK(test, shot_find_event(KIT_IN_FAILED) != NULL);
}

CTEST_SUITE("guestmon_shot",
            {"guestmon_screenshot_stored_in_blobs_and_removed",
             t_guestmon_screenshot_stored_in_blobs_and_removed},
            {"guestmon_screenshot_too_large_fails_and_removes",
             t_guestmon_screenshot_too_large_fails_and_removes},
            {"guestmon_screenshot_missing_file_fails", t_guestmon_screenshot_missing_file_fails},
            {"guestmon_screenshot_empty_file_fails_and_removes",
             t_guestmon_screenshot_empty_file_fails_and_removes},
            {"guestmon_text_with_the_name_of_a_picture_is_no_picture", t_guestmon_text_with_the_name_of_a_picture_is_no_picture},
            {"guestmon_picture_of_another_size_is_no_picture", t_guestmon_picture_of_another_size_is_no_picture},
            {"guestmon_file_that_is_not_plain_is_removed_and_no_picture", t_guestmon_file_that_is_not_plain_is_removed_and_no_picture},
            {"guestmon_refused_picture_never_brings_back_the_one_before", t_guestmon_refused_picture_never_brings_back_the_one_before},
            {"guestmon_leftover_shot_removed_at_start_only", t_guestmon_leftover_shot_removed_at_start_only})
