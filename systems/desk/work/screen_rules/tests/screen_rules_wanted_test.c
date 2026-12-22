#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/screen_rules/screen_rules.h"

static const uint8_t screen_rules_wanted_frame_hash[32] = {
    0xa0u, 0xa1u, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u,
    0xa8u, 0xa9u, 0xaau, 0xabu, 0xacu, 0xadu, 0xaeu, 0xafu,
    0xb0u, 0xb1u, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xb6u, 0xb7u,
    0xb8u, 0xb9u, 0xbau, 0xbbu, 0xbcu, 0xbdu, 0xbeu, 0xbfu
};

static const uint8_t screen_rules_wanted_ref_hash[32] = {
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
    0x18u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu,
    0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
    0x28u, 0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu
};

static const unsigned char screen_rules_wanted_expected[88] = {
    0x08u, 0x07u, 0x06u, 0x05u, 0x04u, 0x03u, 0x02u, 0x01u,
    0xa0u, 0xa1u, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa7u,
    0xa8u, 0xa9u, 0xaau, 0xabu, 0xacu, 0xadu, 0xaeu, 0xafu,
    0xb0u, 0xb1u, 0xb2u, 0xb3u, 0xb4u, 0xb5u, 0xb6u, 0xb7u,
    0xb8u, 0xb9u, 0xbau, 0xbbu, 0xbcu, 0xbdu, 0xbeu, 0xbfu,
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
    0x18u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu,
    0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
    0x28u, 0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu,
    0x01u, 0x01u, 0x01u, 0x02u, 0x01u, 0x03u, 0x01u, 0x01u,
    0x02u, 0x25u, 0xbeu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u
};

static work_screen_check screen_rules_wanted_crop_record(void) {
    work_screen_check record;
    memset(&record, 0, sizeof record);
    record.step_index = 4660u;
    record.kind = WORK_SCREEN_KIND_CROP;
    record.tol_pct = 37u;
    record.delta = 190u;
    record.left = 257u;
    record.top = 513u;
    record.width = 769u;
    record.height = 257u;
    memcpy(record.ref_hash, screen_rules_wanted_ref_hash, 32u);
    return record;
}

static void screen_rules_wanted_check_refusal(ctest_t *test, const work_screen_check *record) {
    framecheck_wanted wanted;
    unsigned char expected[88];
    memset(&wanted, 0xa5, sizeof wanted);
    memset(expected, 0xa5, sizeof expected);
    CHECK_EQ_U64(test, !screen_rules_wanted(record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    CHECK_EQ_MEM(test, &wanted, sizeof wanted, expected, sizeof expected);
}

static void t_screen_rules_wanted_pins_request_bytes(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    framecheck_wanted wanted;
    unsigned char bytes[88];
    memset(&wanted, 0xa5, sizeof wanted);
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 72623859790382856ull, &wanted), 0);
    memcpy(bytes, &wanted, sizeof bytes);
    CHECK_EQ_U64(test, sizeof wanted, 88);
    CHECK_EQ_MEM(test, bytes, 88, screen_rules_wanted_expected, 88);
    CHECK_EQ_U64(test, wanted.reserved[0], 0);
    CHECK_EQ_U64(test, wanted.reserved[4], 0);
}

static void t_screen_rules_wanted_refuses_bad_arguments(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    framecheck_wanted wanted;
    memset(&wanted, 0xa5, sizeof wanted);
    CHECK_EQ_U64(test, !screen_rules_wanted(NULL, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, NULL, 1u, &wanted), 1);
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, NULL), 1);
    CHECK_EQ_U64(test, wanted.reserved[0], 0xa5);
}

static void t_screen_rules_wanted_refuses_invalid_record(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    framecheck_wanted wanted;
    record.kind = 0u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    record = screen_rules_wanted_crop_record();
    record.kind = 3u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    record = screen_rules_wanted_crop_record();
    record.tol_pct = 101u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    record = screen_rules_wanted_crop_record();
    record.reserved[0] = 1u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    record = screen_rules_wanted_crop_record();
    record.width = 0u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
    record = screen_rules_wanted_crop_record();
    record.kind = WORK_SCREEN_KIND_HASH;
    record.tol_pct = 1u;
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 1u, &wanted), 1);
}

static void t_screen_rules_wanted_refuses_zero_height(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.height = 0u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_refuses_left_at_frame_edge(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.left = 1280u;
    record.top = 0u;
    record.width = 1u;
    record.height = 1u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_refuses_top_at_frame_edge(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.left = 0u;
    record.top = 800u;
    record.width = 1u;
    record.height = 1u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_refuses_right_past_frame(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.left = 1279u;
    record.top = 0u;
    record.width = 2u;
    record.height = 1u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_refuses_bottom_past_frame(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.left = 0u;
    record.top = 799u;
    record.width = 1u;
    record.height = 2u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_refuses_hash_delta(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    record.kind = WORK_SCREEN_KIND_HASH;
    record.tol_pct = 0u;
    record.delta = 1u;
    record.left = 0u;
    record.top = 0u;
    record.width = 1u;
    record.height = 1u;
    screen_rules_wanted_check_refusal(test, &record);
}

static void t_screen_rules_wanted_sets_hash_kind(ctest_t *test) {
    work_screen_check record = screen_rules_wanted_crop_record();
    framecheck_wanted wanted;
    record.kind = WORK_SCREEN_KIND_HASH;
    record.tol_pct = 0u;
    record.delta = 0u;
    memset(&wanted, 0xa5, sizeof wanted);
    CHECK_EQ_U64(test, !screen_rules_wanted(&record, screen_rules_wanted_frame_hash, 3u, &wanted), 0);
    CHECK_EQ_U64(test, wanted.kind, 1);
    CHECK_EQ_U64(test, wanted.tol_pct, 0);
    CHECK_EQ_U64(test, wanted.delta, 0);
    CHECK_EQ_U64(test, wanted.request_num, 3);
    CHECK_EQ_U64(test, wanted.reserved[0], 0);
}

CTEST_SUITE("screen_rules_wanted",
    {"screen_rules_wanted_pins_request_bytes", t_screen_rules_wanted_pins_request_bytes},
    {"screen_rules_wanted_refuses_bad_arguments", t_screen_rules_wanted_refuses_bad_arguments},
    {"screen_rules_wanted_refuses_invalid_record", t_screen_rules_wanted_refuses_invalid_record},
    {"screen_rules_wanted_refuses_zero_height", t_screen_rules_wanted_refuses_zero_height},
    {"screen_rules_wanted_refuses_left_at_frame_edge", t_screen_rules_wanted_refuses_left_at_frame_edge},
    {"screen_rules_wanted_refuses_top_at_frame_edge", t_screen_rules_wanted_refuses_top_at_frame_edge},
    {"screen_rules_wanted_refuses_right_past_frame", t_screen_rules_wanted_refuses_right_past_frame},
    {"screen_rules_wanted_refuses_bottom_past_frame", t_screen_rules_wanted_refuses_bottom_past_frame},
    {"screen_rules_wanted_refuses_hash_delta", t_screen_rules_wanted_refuses_hash_delta},
    {"screen_rules_wanted_sets_hash_kind", t_screen_rules_wanted_sets_hash_kind})
