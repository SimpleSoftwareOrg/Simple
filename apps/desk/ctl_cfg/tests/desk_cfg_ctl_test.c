#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct desk_cfg_ctl_test_record_want {
    uint16_t step_index;
    uint8_t has_crop;
    uint8_t tol_pct;
    uint8_t delta;
    uint8_t fallback_qid;
    uint8_t label_len;
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t hash_byte;
    const char *label;
} desk_cfg_ctl_test_record_want;

static playbook_t desk_cfg_ctl_test_scratch;
static desk_ctl_parsed desk_cfg_ctl_test_parsed;
static desk_ctl_parse_err desk_cfg_ctl_test_err;

static const char desk_cfg_ctl_test_four_text[] =
    "playbook ctl_pick 1 1280 800\n"
    "host ctl.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control crop_only 100,110,120,40 1111111111111111111111111111111111111111111111111111111111111111:7:11 none Crop cue\n"
    "control both_ctrl 200,220,140,44 2222222222222222222222222222222222222222222222222222222222222222:8:9 locate_control Both cue\n"
    "control locate_only 300,330,160,48 none locate_control Locate cue\n"
    "control plain_ctrl 400,440,180,50 none none Plain cue\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen work_screen\n"
    "check work_screen hash 0,0,1280,64 3333333333333333333333333333333333333333333333333333333333333333\n"
    "step 1 move crop_only home_screen 1000\n"
    "step 2 click crop_only work_screen 1000\n"
    "step 3 move both_ctrl home_screen 1000\n"
    "step 4 click both_ctrl work_screen 1000\n"
    "step 5 move locate_only home_screen 1000\n"
    "step 6 click locate_only work_screen 1000\n"
    "step 7 move plain_ctrl home_screen 1000\n"
    "step 8 click plain_ctrl work_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 8 plain_ctrl submit_ready\n"
    "readback work_screen readback_outcome 1000\n";

static const char desk_cfg_ctl_test_repeat_text[] =
    "playbook ctl_repeat 1 1280 800\n"
    "host repeat.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control repeat_btn 50,60,70,20 none locate_control Repeat cue\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen work_screen\n"
    "check work_screen model 0,0,1280,800 screen_matches\n"
    "step 1 move repeat_btn home_screen 1000\n"
    "step 2 move repeat_btn work_screen 1000\n"
    "step 3 click repeat_btn work_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 repeat_btn submit_ready\n"
    "readback work_screen readback_outcome 1000\n";

static const char desk_cfg_ctl_test_label_text[] =
    "playbook ctl_label 1 1280 800\n"
    "host label.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control label_btn 10,20,30,40 none locate_control abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz01\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen work_screen\n"
    "check work_screen model 0,0,1280,800 screen_matches\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move label_btn home_screen 1000\n"
    "step 3 click label_btn work_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 label_btn submit_ready\n"
    "readback work_screen readback_outcome 1000\n";

static const char desk_cfg_ctl_test_plain_text[] =
    "playbook ctl_plain 1 1280 800\n"
    "host plain.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control plain_btn 10,20,30,40 none none Plain\n"
    "control submit_btn 60,70,80,20 none none Publish\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen work_screen\n"
    "check work_screen model 0,0,1280,800 screen_matches\n"
    "step 1 move plain_btn home_screen 1000\n"
    "step 2 click plain_btn work_screen 1000\n"
    "step 3 move submit_btn work_screen 1000\n"
    "step 4 click submit_btn work_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 4 submit_btn submit_ready\n"
    "readback work_screen readback_outcome 1000\n";

static const char desk_cfg_ctl_test_unchecked_text[] =
    "playbook ctl_unchecked 1 1280 800\n"
    "host unchecked.test.example\n"
    "precond session_alive\n"
    "landmark abcdefghijklmnopqrstuvwxyz012345\n"
    "control plain_btn 10,20,30,40 none none Plain\n"
    "screen abcdefghijklmnopqrstuvwxyz012345\n"
    "check abcdefghijklmnopqrstuvwxyz012345 model 0,0,1280,800 session_alive\n"
    "screen work_screen\n"
    "check work_screen model 0,0,1280,800 screen_matches\n"
    "step 1 wait work_screen work_screen 1000\n"
    "step 2 move plain_btn abcdefghijklmnopqrstuvwxyz012345 1000\n"
    "step 3 click plain_btn work_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 plain_btn submit_ready\n"
    "readback work_screen readback_outcome 1000\n";

static bool desk_cfg_ctl_test_convert(core_str_t text) {
    uint8_t digest[WORK_HASH_BYTES];
    desk_pb_input input;
    if (!sha256_of(text.ptr, text.len, digest)) return false;
    desk_cfg_ctl_test_err = (desk_ctl_parse_err){0};
    input = (desk_pb_input){.text = text, .expected_hash = digest, .scratch = &desk_cfg_ctl_test_scratch};
    return desk_pb_convert_file(&input, &desk_cfg_ctl_test_parsed, &desk_cfg_ctl_test_err);
}

static void desk_cfg_ctl_test_check_header(ctest_t *test, core_str_t text, uint32_t count) {
    uint8_t digest[WORK_HASH_BYTES];
    uint8_t zero[6] = {0u, 0u, 0u, 0u, 0u, 0u};
    CHECK(test, sha256_of(text.ptr, text.len, digest));
    CHECK_EQ_U64(test, desk_cfg_ctl_test_parsed.control_checks_hdr.record_count, count);
    CHECK_EQ_MEM(test, desk_cfg_ctl_test_parsed.control_checks_hdr.playbook_hash, 32, digest, 32);
    CHECK_EQ_MEM(test, desk_cfg_ctl_test_parsed.control_checks_hdr.playbook_hash, 32,
                 desk_cfg_ctl_test_parsed.playbook_hdr.playbook_hash, 32);
    CHECK_EQ_MEM(test, desk_cfg_ctl_test_parsed.control_checks_hdr.reserved, 6, zero, 6);
}

static void desk_cfg_ctl_test_check_crop_fields(ctest_t *test, const work_control_check *record,
                                                const desk_cfg_ctl_test_record_want *want) {
    uint8_t expected_hash[32];
    memset(expected_hash, want->hash_byte, sizeof expected_hash);
    CHECK_EQ_U64(test, record->has_crop, want->has_crop);
    CHECK_EQ_U64(test, record->tol_pct, want->tol_pct);
    CHECK_EQ_U64(test, record->delta, want->delta);
    CHECK_EQ_U64(test, record->fallback_qid, want->fallback_qid);
    CHECK_EQ_U64(test, record->reserved, 0u);
    CHECK_EQ_U64(test, record->left, want->left);
    CHECK_EQ_U64(test, record->top, want->top);
    CHECK_EQ_U64(test, record->width, want->width);
    CHECK_EQ_U64(test, record->height, want->height);
    CHECK_EQ_MEM(test, record->crop_hash, 32, expected_hash, 32);
}

static void desk_cfg_ctl_test_check_label_fields(ctest_t *test, const work_control_check *record,
                                                 const desk_cfg_ctl_test_record_want *want) {
    uint8_t expected_label[64];
    memset(expected_label, 0, sizeof expected_label);
    if (want->label_len > 0u) memcpy(expected_label, want->label, want->label_len);
    CHECK_EQ_U64(test, record->label_len, want->label_len);
    CHECK_EQ_MEM(test, record->label, 64, expected_label, 64);
}

static void desk_cfg_ctl_test_check_record(ctest_t *test, const work_control_check *record,
                                           const desk_cfg_ctl_test_record_want *want) {
    CHECK_EQ_U64(test, record->step_index, want->step_index);
    desk_cfg_ctl_test_check_crop_fields(test, record, want);
    desk_cfg_ctl_test_check_label_fields(test, record, want);
}

static void desk_cfg_ctl_test_check_records(ctest_t *test, uint32_t count,
                                            const desk_cfg_ctl_test_record_want *wants) {
    CHECK_EQ_U64(test, desk_cfg_ctl_test_parsed.control_checks_hdr.record_count, count);
    for (uint32_t idx = 0u; idx < count; idx++) {
        desk_cfg_ctl_test_check_record(test, &desk_cfg_ctl_test_parsed.control_checks[idx], &wants[idx]);
    }
}

static void desk_cfg_ctl_test_four_controls_three_records(ctest_t *test) {
    static const desk_cfg_ctl_test_record_want wants[3] = {
        {0, 1, 7, 11, 0, 0, 100, 110, 120, 40, 0x11, NULL},
        {2, 1, 8, 9, 4, 8, 200, 220, 140, 44, 0x22, "Both cue"},
        {4, 0, 0, 0, 4, 10, 300, 330, 160, 48, 0x00, "Locate cue"},
    };
    core_str_t text = {desk_cfg_ctl_test_four_text, sizeof desk_cfg_ctl_test_four_text - 1u};
    CHECK(test, desk_cfg_ctl_test_convert(text));
    desk_cfg_ctl_test_check_header(test, text, 3u);
    desk_cfg_ctl_test_check_records(test, 3u, wants);
}

static void desk_cfg_ctl_test_two_moves_one_control_two_records(ctest_t *test) {
    static const desk_cfg_ctl_test_record_want wants[2] = {
        {0, 0, 0, 0, 4, 10, 50, 60, 70, 20, 0x00, "Repeat cue"},
        {1, 0, 0, 0, 4, 10, 50, 60, 70, 20, 0x00, "Repeat cue"},
    };
    core_str_t text = {desk_cfg_ctl_test_repeat_text, sizeof desk_cfg_ctl_test_repeat_text - 1u};
    CHECK(test, desk_cfg_ctl_test_convert(text));
    desk_cfg_ctl_test_check_header(test, text, 2u);
    desk_cfg_ctl_test_check_records(test, 2u, wants);
}

static void desk_cfg_ctl_test_label_64_bytes_carried_whole(ctest_t *test) {
    static const desk_cfg_ctl_test_record_want wants[1] = {
        {1, 0, 0, 0, 4, 64, 10, 20, 30, 40, 0x00,
         "abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnopqrstuvwxyz01"},
    };
    core_str_t text = {desk_cfg_ctl_test_label_text, sizeof desk_cfg_ctl_test_label_text - 1u};
    CHECK(test, desk_cfg_ctl_test_convert(text));
    desk_cfg_ctl_test_check_header(test, text, 1u);
    desk_cfg_ctl_test_check_records(test, 1u, wants);
}

static void desk_cfg_ctl_test_all_none_controls_zero_records(ctest_t *test) {
    core_str_t text = {desk_cfg_ctl_test_plain_text, sizeof desk_cfg_ctl_test_plain_text - 1u};
    CHECK(test, desk_cfg_ctl_test_convert(text));
    desk_cfg_ctl_test_check_header(test, text, 0u);
    CHECK_EQ_U64(test, desk_cfg_ctl_test_parsed.control_checks_hdr.record_count, 0u);
}

static void desk_cfg_ctl_test_expect_locate(ctest_t *test, uint32_t step_index, uint8_t want) {
    uint8_t got = (desk_cfg_ctl_test_parsed.playbook_steps[step_index].flags &
                   WORK_STEP_FLAG_LOCATE) != 0u ? 1u : 0u;
    CHECK_EQ_U64(test, got, want);
}

static void desk_cfg_ctl_test_locate_flag_on_move_steps_with_records(ctest_t *test) {
    core_str_t four = {desk_cfg_ctl_test_four_text, sizeof desk_cfg_ctl_test_four_text - 1u};
    core_str_t repeat = {desk_cfg_ctl_test_repeat_text, sizeof desk_cfg_ctl_test_repeat_text - 1u};
    core_str_t plain = {desk_cfg_ctl_test_plain_text, sizeof desk_cfg_ctl_test_plain_text - 1u};
    CHECK(test, desk_cfg_ctl_test_convert(four));
    desk_cfg_ctl_test_expect_locate(test, 0u, 1u);
    desk_cfg_ctl_test_expect_locate(test, 1u, 0u);
    desk_cfg_ctl_test_expect_locate(test, 2u, 1u);
    desk_cfg_ctl_test_expect_locate(test, 4u, 1u);
    desk_cfg_ctl_test_expect_locate(test, 6u, 0u);
    CHECK(test, desk_cfg_ctl_test_convert(repeat));
    desk_cfg_ctl_test_expect_locate(test, 0u, 1u);
    desk_cfg_ctl_test_expect_locate(test, 1u, 1u);
    desk_cfg_ctl_test_expect_locate(test, 2u, 0u);
    CHECK(test, desk_cfg_ctl_test_convert(plain));
    desk_cfg_ctl_test_expect_locate(test, 0u, 0u);
    desk_cfg_ctl_test_expect_locate(test, 2u, 0u);
}

static const char desk_cfg_ctl_test_elsewhere_text[] =
    "playbook ctl_elsewhere 1 1280 800\n"
    "host elsewhere.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control plain_btn 10,20,30,40 none none Plain\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen abcdefghijklmnopqrstuvwxyz012345\n"
    "check abcdefghijklmnopqrstuvwxyz012345 model 0,0,1280,800 screen_matches\n"
    "step 1 wait abcdefghijklmnopqrstuvwxyz012345 home_screen 1000\n"
    "step 2 move plain_btn home_screen 1000\n"
    "step 3 click plain_btn home_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 plain_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static void desk_cfg_ctl_test_landmark_asked_on_another_screen_refused(ctest_t *test) {
    core_str_t text = {desk_cfg_ctl_test_elsewhere_text, sizeof desk_cfg_ctl_test_elsewhere_text - 1u};
    CHECK(test, !desk_cfg_ctl_test_convert(text));
    CHECK_EQ_STR(test, desk_cfg_ctl_test_err.reason, "landmark check looks at: abcdefghijklmnopqrstuvwxyz012345");
}

static void desk_cfg_ctl_test_landmark_without_a_playbook_refused(ctest_t *test) {
    static const char named[] =
        "console_landmark 1 0000000000000000000000000000000000000000000000000000000000000001 1\n";
    static const char empty[] =
        "console_landmark 1 0000000000000000000000000000000000000000000000000000000000000000 1\n";
    core_str_t none = {NULL, 0u};
    memset(&desk_cfg_ctl_test_err, 0, sizeof desk_cfg_ctl_test_err);
    CHECK(test, desk_ctl_parse_settings(core_str_from_cstr(named), none, &desk_cfg_ctl_test_parsed, &desk_cfg_ctl_test_err));
    CHECK(test, !desk_ctl_parse_settings(core_str_from_cstr(empty), none, &desk_cfg_ctl_test_parsed, &desk_cfg_ctl_test_err));
    CHECK_EQ_STR(test, desk_cfg_ctl_test_err.reason, "bad_console_landmark");
    CHECK_EQ_U64(test, desk_cfg_ctl_test_err.line, 1);
}

static void desk_cfg_ctl_test_landmark_no_step_checks_refused(ctest_t *test) {
    core_str_t text = {desk_cfg_ctl_test_unchecked_text, sizeof desk_cfg_ctl_test_unchecked_text - 1u};
    CHECK(test, !desk_cfg_ctl_test_convert(text));
    CHECK_EQ_STR(test, desk_cfg_ctl_test_err.reason, "no step checks landmark: abcdefghijklmnopqrstuvwxyz012345");
}

CTEST_SUITE("desk_cfg_ctl",
            {"four_controls_three_records", desk_cfg_ctl_test_four_controls_three_records},
            {"two_moves_one_control_two_records", desk_cfg_ctl_test_two_moves_one_control_two_records},
            {"landmark_without_a_playbook_refused", desk_cfg_ctl_test_landmark_without_a_playbook_refused},
            {"landmark_no_step_checks_refused", desk_cfg_ctl_test_landmark_no_step_checks_refused},
            {"landmark_asked_on_another_screen_refused", desk_cfg_ctl_test_landmark_asked_on_another_screen_refused},
            {"label_64_bytes_carried_whole", desk_cfg_ctl_test_label_64_bytes_carried_whole},
            {"all_none_controls_zero_records", desk_cfg_ctl_test_all_none_controls_zero_records},
            {"locate_flag_on_move_steps_with_records",
             desk_cfg_ctl_test_locate_flag_on_move_steps_with_records})
