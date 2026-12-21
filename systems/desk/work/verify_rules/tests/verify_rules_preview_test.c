#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_rules/verify_rules.h"

static void verify_rules_use_fill_hash(uint8_t *bytes, uint8_t seed) {
    for (uint32_t index = 0; index < WORK_HASH_BYTES; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        bytes[index] = (uint8_t)value;
    }
}

static void verify_rules_use_make_ref(work_field_ref *ref, uint8_t field_code, uint8_t seed) {
    memset(ref, 0, sizeof *ref);
    ref->field_code = field_code;
    verify_rules_use_fill_hash(ref->field_hash, seed);
}

static void t_step_in_mask_checks_range_and_bits(ctest_t *test) {
    uint64_t mask = UINT64_C(1) << 5;
    mask |= UINT64_C(1) << 63;
    CHECK_EQ_U64(test, WORK_STEP_INDEX_MAX, 63);
    CHECK(test, verify_rules_step_in_mask(mask, 5));
    CHECK(test, verify_rules_step_in_mask(mask, 63));
    CHECK(test, !verify_rules_step_in_mask(mask, 4));
    CHECK(test, !verify_rules_step_in_mask(mask, 64));
    CHECK(test, !verify_rules_step_in_mask(0, 0));
}

static void t_hash_equal_compares_all_bytes(ctest_t *test) {
    uint8_t first[WORK_HASH_BYTES];
    uint8_t second[WORK_HASH_BYTES];
    verify_rules_use_fill_hash(first, 7);
    verify_rules_use_fill_hash(second, 7);
    CHECK(test, verify_rules_hash_equal(first, second));
    second[WORK_HASH_BYTES - 1u] = 0;
    CHECK(test, !verify_rules_hash_equal(first, second));
}

static void t_add_ticks_sat_saturates(ctest_t *test) {
    CHECK_EQ_U64(test, verify_rules_add_ticks_sat(0, 0), 0);
    CHECK_EQ_U64(test, verify_rules_add_ticks_sat(10, 5), 15);
    CHECK_EQ_U64(test, verify_rules_add_ticks_sat(UINT32_MAX - 4u, 5u), UINT32_MAX);
    CHECK_EQ_U64(test, verify_rules_add_ticks_sat(UINT32_MAX, 1u), UINT32_MAX);
}

static void t_clock_delta_counts_fresh_and_missed(ctest_t *test) {
    CHECK_EQ_U64(test, verify_rules_clock_delta(1, 9), 1);
    CHECK_EQ_U64(test, verify_rules_clock_delta(0, 0), 1);
    CHECK_EQ_U64(test, verify_rules_clock_delta(0, 9), 10);
    CHECK_EQ_U64(test, verify_rules_clock_delta(0, UINT32_MAX), UINT32_MAX);
}

static void t_question_ignored_only_step_and_landmark(ctest_t *test) {
    CHECK(test, verify_rules_question_ignored(WORK_QKIND_STEP));
    CHECK(test, verify_rules_question_ignored(WORK_QKIND_LANDMARK));
    CHECK(test, !verify_rules_question_ignored(WORK_QKIND_PREVIEW));
    CHECK(test, !verify_rules_question_ignored(WORK_QKIND_READBACK));
    CHECK(test, !verify_rules_question_ignored(0));
    CHECK(test, !verify_rules_question_ignored(5));
}

static void t_preview_header_validates_count_step_and_tail(ctest_t *test) {
    work_preview_fields header = {0};
    header.step_index = 5;
    header.field_count = 2;
    CHECK(test, verify_rules_preview_header_ok(&header, 80));
    CHECK(test, !verify_rules_preview_header_ok(NULL, 80));
    header.field_count = 0;
    CHECK(test, !verify_rules_preview_header_ok(&header, 0));
    header.field_count = 13;
    CHECK(test, !verify_rules_preview_header_ok(&header, 520));
    header.field_count = 2;
    header.step_index = 64;
    CHECK(test, !verify_rules_preview_header_ok(&header, 80));
    header.step_index = 5;
    CHECK(test, !verify_rules_preview_header_ok(&header, 79));
}

static void t_preview_refs_refuse_bad_code_duplicate_and_reserved(ctest_t *test) {
    work_field_ref refs[2];
    verify_rules_use_make_ref(&refs[0], 1, 11);
    verify_rules_use_make_ref(&refs[1], 10, 33);
    CHECK(test, verify_rules_preview_refs_ok(refs, 2));
    CHECK(test, !verify_rules_preview_refs_ok(NULL, 2));
    CHECK(test, !verify_rules_preview_refs_ok(refs, 0));
    CHECK(test, !verify_rules_preview_refs_ok(refs, 13));
    refs[1].field_code = 1;
    CHECK(test, !verify_rules_preview_refs_ok(refs, 2));
    refs[1].field_code = 0;
    CHECK(test, !verify_rules_preview_refs_ok(refs, 2));
    refs[1].field_code = 11;
    CHECK(test, !verify_rules_preview_refs_ok(refs, 2));
    refs[1].field_code = 10;
    refs[1].reserved[3] = 1;
    CHECK(test, !verify_rules_preview_refs_ok(refs, 2));
}

static void t_preview_tail_matches_refs_and_refuses_tampering(ctest_t *test) {
    work_field_ref refs[2];
    unsigned char tail[2 * WORK_FIELD_REF_BYTES];
    verify_rules_use_make_ref(&refs[0], 1, 11);
    verify_rules_use_make_ref(&refs[1], 4, 33);
    memcpy(tail, refs, sizeof tail);
    CHECK(test, verify_rules_preview_tail_ok(tail, 80, 2));
    CHECK(test, !verify_rules_preview_tail_ok(NULL, 80, 2));
    CHECK(test, !verify_rules_preview_tail_ok(tail, 80, 0));
    CHECK(test, !verify_rules_preview_tail_ok(tail, 80, 13));
    CHECK(test, !verify_rules_preview_tail_ok(tail, 79, 2));
    refs[1].field_code = 1;
    memcpy(tail, refs, sizeof tail);
    CHECK(test, !verify_rules_preview_tail_ok(tail, 80, 2));
}

static void t_pack_preview_roundtrip_and_refusals(ctest_t *test) {
    work_preview_fields header = {0};
    work_field_ref refs[2];
    unsigned char buffer[128];
    verify_rules_use_make_ref(&refs[0], 1, 11);
    verify_rules_use_make_ref(&refs[1], 4, 33);
    header.step_index = 2;
    header.field_count = 2;
    CHECK_EQ_U64(test, verify_rules_pack_preview(&header, refs, buffer, sizeof buffer), 128);
    CHECK_EQ_MEM(test, buffer, 48, &header, 48);
    CHECK_EQ_MEM(test, buffer + 48, 80, refs, 80);
    CHECK_EQ_U64(test, verify_rules_pack_preview(&header, refs, buffer, 127), 0);
    CHECK_EQ_U64(test, verify_rules_pack_preview(NULL, refs, buffer, sizeof buffer), 0);
    CHECK_EQ_U64(test, verify_rules_pack_preview(&header, refs, NULL, sizeof buffer), 0);
    header.step_index = 64;
    CHECK_EQ_U64(test, verify_rules_pack_preview(&header, refs, buffer, sizeof buffer), 0);
    header.step_index = 2;
    refs[1].field_code = 1;
    CHECK_EQ_U64(test, verify_rules_pack_preview(&header, refs, buffer, sizeof buffer), 0);
}

static void t_typed_fields_validate_count_and_bytes(ctest_t *test) {
    work_typed_fields header = {0};
    work_typed_field recs[2];
    unsigned char tail[2 * WORK_TYPED_FIELD_BYTES];
    memset(recs, 0, sizeof recs);
    recs[0].field_code = 1;
    recs[1].field_code = 2;
    memcpy(tail, recs, sizeof tail);
    header.step_index = 1;
    header.field_count = 2;
    CHECK(test, verify_rules_typed_fields_ok(&header, tail, 80));
    CHECK(test, !verify_rules_typed_fields_ok(NULL, tail, 80));
    CHECK(test, !verify_rules_typed_fields_ok(&header, NULL, 80));
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 79));
    header.field_count = 0;
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 0));
    header.field_count = 13;
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 520));
    header.field_count = 2;
    header.step_index = 64;
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 80));
}

static void t_typed_fields_refuse_bad_record(ctest_t *test) {
    work_typed_fields header = {0};
    work_typed_field recs[2];
    unsigned char tail[2 * WORK_TYPED_FIELD_BYTES];
    memset(recs, 0, sizeof recs);
    recs[0].field_code = 1;
    recs[1].field_code = 2;
    header.step_index = 1;
    header.field_count = 2;
    recs[1].field_len = 2049;
    memcpy(tail, recs, sizeof tail);
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 80));
    recs[1].field_len = 8;
    recs[1].field_code = 11;
    memcpy(tail, recs, sizeof tail);
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 80));
    recs[1].field_code = 2;
    recs[1].reserved[2] = 1;
    memcpy(tail, recs, sizeof tail);
    CHECK(test, !verify_rules_typed_fields_ok(&header, tail, 80));
}

static void t_find_typed_diff_matches_and_reports_tail_extra(ctest_t *test) {
    work_preview_fields header = {0};
    work_field_ref refs[2];
    unsigned char tail[2 * WORK_FIELD_REF_BYTES];
    work_typed_field typed[2];
    verify_rules_typed_fields typed_info;
    uint16_t pair[2] = {0, 0};
    verify_rules_use_make_ref(&refs[0], 1, 11);
    verify_rules_use_make_ref(&refs[1], 3, 33);
    memcpy(tail, refs, sizeof tail);
    memset(typed, 0, sizeof typed);
    typed[0].field_code = 1;
    typed[1].field_code = 3;
    verify_rules_use_fill_hash(typed[0].field_hash, 11);
    verify_rules_use_fill_hash(typed[1].field_hash, 33);
    typed_info.fields = typed;
    typed_info.count = 2;
    header.field_count = 2;
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    header.field_count = 1;
    CHECK(test, verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    CHECK_EQ_U64(test, pair[0], 1);
    CHECK_EQ_U64(test, pair[1], 3);
}

static void t_find_typed_diff_reports_typed_extra_and_hash(ctest_t *test) {
    work_preview_fields header = {0};
    work_field_ref refs[2];
    unsigned char tail[2 * WORK_FIELD_REF_BYTES];
    work_typed_field typed[2];
    verify_rules_typed_fields typed_info;
    uint16_t pair[2] = {0, 0};
    verify_rules_use_make_ref(&refs[0], 1, 11);
    verify_rules_use_make_ref(&refs[1], 3, 33);
    memcpy(tail, refs, sizeof tail);
    memset(typed, 0, sizeof typed);
    typed[0].field_code = 1;
    typed[1].field_code = 5;
    verify_rules_use_fill_hash(typed[0].field_hash, 11);
    verify_rules_use_fill_hash(typed[1].field_hash, 55);
    typed_info.fields = typed;
    typed_info.count = 2;
    header.field_count = 1;
    CHECK(test, verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    CHECK_EQ_U64(test, pair[0], 1);
    CHECK_EQ_U64(test, pair[1], 5);
    header.field_count = 2;
    typed[1].field_code = 3;
    CHECK(test, verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    CHECK_EQ_U64(test, pair[0], 1);
    CHECK_EQ_U64(test, pair[1], 3);
}

static void t_find_typed_diff_refuses_null_and_clamps_counts(ctest_t *test) {
    work_preview_fields header = {0};
    static work_field_ref refs[WORK_PREVIEW_FIELDS_MAX];
    static unsigned char tail[WORK_PREVIEW_FIELDS_MAX * WORK_FIELD_REF_BYTES];
    static work_typed_field typed[WORK_TYPED_FIELDS_MAX];
    verify_rules_typed_fields typed_info;
    uint16_t pair[2] = {0, 0};
    memset(refs, 0, sizeof refs);
    memset(typed, 0, sizeof typed);
    for (uint16_t index = 0; index < WORK_PREVIEW_FIELDS_MAX; index++) {
        refs[index].field_code = 1;
        typed[index].field_code = 1;
    }
    memcpy(tail, refs, sizeof tail);
    typed_info.fields = typed;
    typed_info.count = 12;
    header.field_count = 12;
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    header.field_count = 13;
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    CHECK(test, !verify_rules_find_typed_diff(NULL, tail, &typed_info, pair));
    CHECK(test, !verify_rules_find_typed_diff(&header, NULL, &typed_info, pair));
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, NULL, pair));
    typed_info.fields = NULL;
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, &typed_info, pair));
    typed_info.fields = typed;
    CHECK(test, !verify_rules_find_typed_diff(&header, tail, &typed_info, NULL));
}

static void t_verify_rules_preview_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_FIELD_MAX, 10);
    CHECK_EQ_U64(test, WORK_FIELD_REF_BYTES, 40);
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS_BYTES, 48);
    CHECK_EQ_U64(test, WORK_TYPED_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_TYPED_FIELD_BYTES, 40);
    CHECK_EQ_U64(test, WORK_SEAMS_FIELD_LEN_MAX, 2048);
    CHECK_EQ_U64(test, WORK_QKIND_STEP, 1);
    CHECK_EQ_U64(test, WORK_QKIND_PREVIEW, 2);
    CHECK_EQ_U64(test, WORK_QKIND_READBACK, 3);
    CHECK_EQ_U64(test, WORK_QKIND_LANDMARK, 4);
}

CTEST_SUITE("verify_rules_preview",
            {"step_in_mask_checks_range_and_bits", t_step_in_mask_checks_range_and_bits},
            {"hash_equal_compares_all_bytes", t_hash_equal_compares_all_bytes},
            {"add_ticks_sat_saturates", t_add_ticks_sat_saturates},
            {"clock_delta_counts_fresh_and_missed", t_clock_delta_counts_fresh_and_missed},
            {"question_ignored_only_step_and_landmark", t_question_ignored_only_step_and_landmark},
            {"preview_header_validates_count_step_and_tail",
             t_preview_header_validates_count_step_and_tail},
            {"preview_refs_refuse_bad_code_duplicate_and_reserved",
             t_preview_refs_refuse_bad_code_duplicate_and_reserved},
            {"preview_tail_matches_refs_and_refuses_tampering",
             t_preview_tail_matches_refs_and_refuses_tampering},
            {"pack_preview_roundtrip_and_refusals", t_pack_preview_roundtrip_and_refusals},
            {"typed_fields_validate_count_and_bytes", t_typed_fields_validate_count_and_bytes},
            {"typed_fields_refuse_bad_record", t_typed_fields_refuse_bad_record},
            {"find_typed_diff_matches_and_reports_tail_extra",
             t_find_typed_diff_matches_and_reports_tail_extra},
            {"find_typed_diff_reports_typed_extra_and_hash",
             t_find_typed_diff_reports_typed_extra_and_hash},
            {"find_typed_diff_refuses_null_and_clamps_counts",
             t_find_typed_diff_refuses_null_and_clamps_counts},
            {"verify_rules_preview_limits_pinned", t_verify_rules_preview_limits_pinned})
