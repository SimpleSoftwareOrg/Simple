#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct desk_cfg_test_record_want {
    uint16_t step_index;
    uint8_t kind;
    uint8_t tol_pct;
    uint8_t delta;
    uint16_t left;
    uint16_t top;
    uint16_t width;
    uint16_t height;
    uint8_t hash_byte;
} desk_cfg_test_record_want;

typedef struct desk_cfg_test_blob_want {
    uint32_t length;
    uint8_t hash_byte;
} desk_cfg_test_blob_want;

static playbook_t desk_cfg_test_scratch;
static desk_ctl_parsed desk_cfg_test_parsed;
static desk_ctl_parse_err desk_cfg_test_err;

static const char desk_cfg_test_example_text[] =
    "playbook local_form_create 1 1280 800\n"
    "host form.test.example\n"
    "precond session_alive\n"
    "precond console_unlocked\n"
    "precond media_staged\n"
    "precond host_allowed\n"
    "landmark signed_in_home\n"
    "control title_input 240,180,640,40 1111111111111111111111111111111111111111111111111111111111111111:3 locate_control Title\n"
    "control date_input 240,260,320,40 2222222222222222222222222222222222222222222222222222222222222222:3 locate_control Date\n"
    "control body_input 240,340,640,160 3333333333333333333333333333333333333333333333333333333333333333:3 locate_control Description\n"
    "control upload_btn 240,540,180,40 4444444444444444444444444444444444444444444444444444444444444444:3 locate_control Add image\n"
    "control preview_btn 720,660,160,44 5555555555555555555555555555555555555555555555555555555555555555:3 locate_control Preview\n"
    "control submit_btn 920,660,160,44 6666666666666666666666666666666666666666666666666666666666666666:3 locate_control Publish\n"
    "screen signed_in_home\n"
    "check signed_in_home hash 0,0,1280,64 7777777777777777777777777777777777777777777777777777777777777777\n"
    "check signed_in_home model 0,0,1280,800 session_alive\n"
    "screen title_focused\n"
    "check title_focused model 220,160,680,80 screen_matches\n"
    "screen title_filled\n"
    "check title_filled model 220,160,680,80 screen_matches\n"
    "screen date_focused\n"
    "check date_focused model 220,240,360,80 screen_matches\n"
    "screen date_filled\n"
    "check date_filled model 220,240,360,80 screen_matches\n"
    "screen body_focused\n"
    "check body_focused model 220,320,680,200 screen_matches\n"
    "screen body_filled\n"
    "check body_filled model 220,320,680,200 screen_matches\n"
    "screen file_dialog_open\n"
    "check file_dialog_open model 160,100,960,600 screen_matches\n"
    "screen image_attached\n"
    "check image_attached crop 240,540,260,80 8888888888888888888888888888888888888888888888888888888888888888 5\n"
    "check image_attached model 220,520,320,120 screen_matches\n"
    "screen preview_shown\n"
    "check preview_shown crop 160,120,960,520 9999999999999999999999999999999999999999999999999999999999999999 4\n"
    "check preview_shown model 160,120,960,520 screen_matches\n"
    "screen post_published\n"
    "check post_published hash 0,0,1280,64 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
    "check post_published model 160,120,960,480 screen_matches\n"
    "step 1 move title_input signed_in_home 2000\n"
    "step 2 click title_input title_focused 2000\n"
    "step 3 type title title_filled 5000\n"
    "step 4 move date_input title_filled 2000\n"
    "step 5 click date_input date_focused 2000\n"
    "step 6 type event_date date_filled 4000\n"
    "step 7 move body_input date_filled 2000\n"
    "step 8 click body_input body_focused 2000\n"
    "step 9 type body_text body_filled 10000\n"
    "step 10 move upload_btn body_filled 2000\n"
    "step 11 click upload_btn file_dialog_open 3000\n"
    "step 12 upload image_1 file_dialog_open 5000\n"
    "step 13 key Enter image_attached 8000\n"
    "step 14 move preview_btn image_attached 2000\n"
    "step 15 click preview_btn preview_shown 8000\n"
    "step 16 move submit_btn preview_shown 2000\n"
    "step 17 click submit_btn post_published 10000\n"
    "preview 160,120,960,520 preview_matches title,event_date,body_text,image_1\n"
    "gate 17 submit_btn submit_ready\n"
    "readback post_published readback_outcome 15000\n";

static const char desk_cfg_test_dual_text[] =
    "playbook dual_screen 1 1280 800\n"
    "host dual.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control next_btn 10,20,100,40 none none Next\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen dual_screen\n"
    "check dual_screen hash 5,6,70,80 abababababababababababababababababababababababababababababababab\n"
    "check dual_screen crop 7,8,90,100 cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd 12 34\n"
    "check dual_screen model 0,0,1280,800 screen_matches\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move next_btn home_screen 1000\n"
    "step 3 click next_btn dual_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 next_btn submit_ready\n"
    "readback dual_screen readback_outcome 1000\n";

static const char desk_cfg_test_model_text[] =
    "playbook model_only 1 1280 800\n"
    "host model.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control next_btn 10,20,100,40 none none Next\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen after_screen\n"
    "check after_screen model 0,0,1280,800 screen_matches\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move next_btn home_screen 1000\n"
    "step 3 click next_btn after_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 next_btn submit_ready\n"
    "readback after_screen readback_outcome 1000\n";

static const char desk_cfg_test_delta_text[] =
    "playbook delta_screen 1 1280 800\n"
    "host delta.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control next_btn 10,20,100,40 none none Next\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen first_screen\n"
    "check first_screen crop 0,0,10,10 efefefefefefefefefefefefefefefefefefefefefefefefefefefefefefefef 7 0\n"
    "screen second_screen\n"
    "check second_screen crop 0,0,20,20 1212121212121212121212121212121212121212121212121212121212121212 9 255\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move next_btn first_screen 1000\n"
    "step 3 click next_btn second_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 next_btn submit_ready\n"
    "readback second_screen readback_outcome 1000\n";

static const char desk_cfg_test_shared_text[] =
    "playbook shared_crop 1 1280 800\n"
    "host shared.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control next_btn 100,100,40,20 abababababababababababababababababababababababababababababababab:3 locate_control Next\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen after_screen\n"
    "check after_screen crop 100,100,40,20 abababababababababababababababababababababababababababababababab 5\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move next_btn home_screen 1000\n"
    "step 3 click next_btn after_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 next_btn submit_ready\n"
    "readback after_screen readback_outcome 1000\n";

static const char desk_cfg_test_conflict_text[] =
    "playbook conflict_crop 1 1280 800\n"
    "host conflict.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control next_btn 100,100,40,20 abababababababababababababababababababababababababababababababab:3 locate_control Next\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen after_screen\n"
    "check after_screen crop 100,100,80,20 abababababababababababababababababababababababababababababababab 5\n"
    "step 1 wait home_screen home_screen 1000\n"
    "step 2 move next_btn home_screen 1000\n"
    "step 3 click next_btn after_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 next_btn submit_ready\n"
    "readback after_screen readback_outcome 1000\n";

static bool desk_cfg_test_convert(core_str_t text) {
    uint8_t digest[WORK_HASH_BYTES];
    desk_pb_input input;
    if (!sha256_of(text.ptr, text.len, digest)) return false;
    desk_cfg_test_err = (desk_ctl_parse_err){0};
    input = (desk_pb_input){.text = text, .expected_hash = digest, .scratch = &desk_cfg_test_scratch};
    return desk_pb_convert_file(&input, &desk_cfg_test_parsed, &desk_cfg_test_err);
}

static void desk_cfg_test_check_header(ctest_t *test, core_str_t text) {
    uint8_t digest[WORK_HASH_BYTES];
    uint8_t zero[6] = {0u, 0u, 0u, 0u, 0u, 0u};
    CHECK(test, sha256_of(text.ptr, text.len, digest));
    CHECK_EQ_MEM(test, desk_cfg_test_parsed.screen_checks_hdr.playbook_hash, 32, digest, 32);
    CHECK_EQ_MEM(test, desk_cfg_test_parsed.screen_checks_hdr.playbook_hash, 32,
                 desk_cfg_test_parsed.playbook_hdr.playbook_hash, 32);
    CHECK_EQ_MEM(test, desk_cfg_test_parsed.screen_checks_hdr.reserved, 6, zero, 6);
}

static void desk_cfg_test_check_record(ctest_t *test, const work_screen_check *record,
                                       const desk_cfg_test_record_want *want) {
    uint8_t expected_hash[32];
    uint8_t expected_reserved[3] = {0u, 0u, 0u};
    memset(expected_hash, want->hash_byte, sizeof expected_hash);
    CHECK_EQ_U64(test, record->step_index, want->step_index);
    CHECK_EQ_U64(test, record->kind, want->kind);
    CHECK_EQ_U64(test, record->tol_pct, want->tol_pct);
    CHECK_EQ_U64(test, record->delta, want->delta);
    CHECK_EQ_MEM(test, record->reserved, 3, expected_reserved, 3);
    CHECK_EQ_U64(test, record->left, want->left);
    CHECK_EQ_U64(test, record->top, want->top);
    CHECK_EQ_U64(test, record->width, want->width);
    CHECK_EQ_U64(test, record->height, want->height);
    CHECK_EQ_MEM(test, record->ref_hash, 32, expected_hash, 32);
}

static void desk_cfg_test_check_records(ctest_t *test, uint32_t count,
                                        const desk_cfg_test_record_want *wants) {
    CHECK_EQ_U64(test, desk_cfg_test_parsed.screen_checks_hdr.record_count, count);
    for (uint32_t idx = 0u; idx < count; idx++) {
        desk_cfg_test_check_record(test, &desk_cfg_test_parsed.screen_checks[idx], &wants[idx]);
    }
}

static void desk_cfg_test_check_blob(ctest_t *test, const desk_ctl_crop_blob *blob,
                                     const desk_cfg_test_blob_want *want) {
    uint8_t expected_hash[32];
    memset(expected_hash, want->hash_byte, sizeof expected_hash);
    CHECK_EQ_U64(test, blob->length, want->length);
    CHECK_EQ_MEM(test, blob->hash, 32, expected_hash, 32);
}

static void desk_cfg_test_check_blobs(ctest_t *test, uint32_t count,
                                      const desk_cfg_test_blob_want *wants) {
    CHECK_EQ_U64(test, desk_cfg_test_parsed.crop_blobs.count, count);
    for (uint32_t idx = 0u; idx < count; idx++) {
        desk_cfg_test_check_blob(test, &desk_cfg_test_parsed.crop_blobs.blobs[idx], &wants[idx]);
    }
}

static void desk_cfg_test_example_screen_checks(ctest_t *test) {
    static const desk_cfg_test_record_want wants[6] = {
        {0, 1, 0, 0, 0, 0, 1280, 64, 0x77},
        {12, 2, 5, 0, 240, 540, 260, 80, 0x88},
        {13, 2, 5, 0, 240, 540, 260, 80, 0x88},
        {14, 2, 4, 0, 160, 120, 960, 520, 0x99},
        {15, 2, 4, 0, 160, 120, 960, 520, 0x99},
        {16, 1, 0, 0, 0, 0, 1280, 64, 0xaa},
    };
    static const desk_cfg_test_blob_want blobs[8] = {
        {76800, 0x11},
        {38400, 0x22},
        {307200, 0x33},
        {21600, 0x44},
        {21120, 0x55},
        {21120, 0x66},
        {62400, 0x88},
        {1497600, 0x99},
    };
    core_str_t text = {desk_cfg_test_example_text, sizeof desk_cfg_test_example_text - 1u};
    CHECK(test, desk_cfg_test_convert(text));
    CHECK_EQ_U64(test, desk_cfg_test_parsed.has_playbook, 1u);
    desk_cfg_test_check_header(test, text);
    desk_cfg_test_check_records(test, 6, wants);
    desk_cfg_test_check_blobs(test, 8, blobs);
}

static void desk_cfg_test_step_hash_and_crop_records(ctest_t *test) {
    static const desk_cfg_test_record_want wants[2] = {
        {2, 1, 0, 0, 5, 6, 70, 80, 0xab},
        {2, 2, 12, 34, 7, 8, 90, 100, 0xcd},
    };
    static const desk_cfg_test_blob_want blobs[1] = {
        {27000, 0xcd},
    };
    core_str_t text = {desk_cfg_test_dual_text, sizeof desk_cfg_test_dual_text - 1u};
    CHECK(test, desk_cfg_test_convert(text));
    desk_cfg_test_check_header(test, text);
    desk_cfg_test_check_records(test, 2, wants);
    desk_cfg_test_check_blobs(test, 1, blobs);
}

static void desk_cfg_test_model_only_has_no_records(ctest_t *test) {
    core_str_t text = {desk_cfg_test_model_text, sizeof desk_cfg_test_model_text - 1u};
    CHECK(test, desk_cfg_test_convert(text));
    desk_cfg_test_check_header(test, text);
    CHECK_EQ_U64(test, desk_cfg_test_parsed.screen_checks_hdr.record_count, 0u);
    CHECK_EQ_U64(test, desk_cfg_test_parsed.crop_blobs.count, 0u);
}

static void desk_cfg_test_crop_delta_zero_and_255_carried(ctest_t *test) {
    static const desk_cfg_test_record_want wants[2] = {
        {1, 2, 7, 0, 0, 0, 10, 10, 0xef},
        {2, 2, 9, 255, 0, 0, 20, 20, 0x12},
    };
    core_str_t text = {desk_cfg_test_delta_text, sizeof desk_cfg_test_delta_text - 1u};
    CHECK(test, desk_cfg_test_convert(text));
    desk_cfg_test_check_header(test, text);
    desk_cfg_test_check_records(test, 2, wants);
}

static void desk_cfg_test_crop_blob_shared_same_size_once(ctest_t *test) {
    static const desk_cfg_test_record_want wants[1] = {
        {2, 2, 5, 0, 100, 100, 40, 20, 0xab},
    };
    static const desk_cfg_test_blob_want blobs[1] = {
        {2400, 0xab},
    };
    core_str_t text = {desk_cfg_test_shared_text, sizeof desk_cfg_test_shared_text - 1u};
    CHECK(test, desk_cfg_test_convert(text));
    desk_cfg_test_check_header(test, text);
    desk_cfg_test_check_records(test, 1, wants);
    desk_cfg_test_check_blobs(test, 1, blobs);
}

static void desk_cfg_test_crop_blob_size_conflict_refused(ctest_t *test) {
    core_str_t text = {desk_cfg_test_conflict_text, sizeof desk_cfg_test_conflict_text - 1u};
    CHECK(test, !desk_cfg_test_convert(text));
    CHECK_EQ_STR(test, desk_cfg_test_err.reason, "crop_blob_size_conflict");
    CHECK_EQ_U64(test, desk_cfg_test_err.line, 9u);
    CHECK_EQ_U64(test, desk_cfg_test_err.key[0], 0u);
}

CTEST_SUITE("desk_cfg_screen",
            {"example_screen_checks_pinned", desk_cfg_test_example_screen_checks},
            {"step_hash_and_crop_records", desk_cfg_test_step_hash_and_crop_records},
            {"model_only_has_no_records", desk_cfg_test_model_only_has_no_records},
            {"crop_delta_zero_and_255_carried", desk_cfg_test_crop_delta_zero_and_255_carried},
            {"crop_blob_shared_same_size_once", desk_cfg_test_crop_blob_shared_same_size_once},
            {"crop_blob_size_conflict_refused", desk_cfg_test_crop_blob_size_conflict_refused})
