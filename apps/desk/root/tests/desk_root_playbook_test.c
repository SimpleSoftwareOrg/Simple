#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static playbook_t pb_test_scratch;
static desk_ctl_parsed pb_test_parsed;
static desk_ctl_parse_err pb_test_err;

static const char pb_test_text[] =
    "playbook alpha_post 1 1280 800\nhost site-alpha.test.example\nprecond session_alive\nprecond console_unlocked\n"
    "landmark ready_home\ncontrol title_box 200,150,400,40 none none Title\ncontrol submit_btn 800,600,160,40 none none Publish\n"
    "screen ready_home\ncheck ready_home model 0,0,1280,800 session_alive\nscreen filled_home\n"
    "check filled_home model 0,0,1280,800 screen_matches\nscreen sent_home\ncheck sent_home model 0,0,1280,800 screen_matches\n"
    "step 1 move title_box ready_home 2000\nstep 2 click title_box filled_home 2000\nstep 3 type title filled_home 3000\n"
    "step 4 move submit_btn filled_home 2000\nstep 5 click submit_btn sent_home 4000\n"
    "preview 0,0,1280,800 preview_matches title\ngate 5 submit_btn submit_ready\nreadback sent_home readback_outcome 5000\n";

static bool pb_test_convert(void) {
    uint8_t digest[WORK_HASH_BYTES];
    desk_pb_input input;
    if (!sha256_of(pb_test_text, strlen(pb_test_text), digest)) return false;
    input = (desk_pb_input){
        .text = core_str_from_cstr(pb_test_text),
        .expected_hash = digest,
        .scratch = &pb_test_scratch,
    };
    return desk_pb_convert_file(&input, &pb_test_parsed, &pb_test_err);
}

static void t_desk_pb_marks_preview_step_before_gate(ctest_t *test) {
    CHECK(test, pb_test_convert());
    CHECK_EQ_U64(test, pb_test_parsed.has_playbook, 1u);
    CHECK_EQ_U64(test, pb_test_parsed.playbook_hdr.gate_step, 4u);
    CHECK_EQ_U64(test, pb_test_parsed.playbook_steps[3].kind, WORK_STEP_MOVE);
    CHECK(test, (pb_test_parsed.playbook_steps[3].flags & WORK_STEP_FLAG_PREVIEW) != 0u);
    CHECK_EQ_U64(test, pb_test_parsed.playbook_steps[3].question_code, WORK_QID_PREVIEW_MATCHES);
    CHECK_EQ_U64(test, pb_test_parsed.playbook_steps[4].kind, WORK_STEP_CLICK);
    CHECK(test, (pb_test_parsed.playbook_steps[4].flags & WORK_STEP_FLAG_PREVIEW) == 0u);
    CHECK(test, (pb_test_parsed.playbook_steps[4].flags & WORK_STEP_FLAG_SUBMIT) != 0u);
}

CTEST_SUITE("desk_root_playbook",
            {"desk_pb_marks_preview_step_before_gate", t_desk_pb_marks_preview_step_before_gate})
