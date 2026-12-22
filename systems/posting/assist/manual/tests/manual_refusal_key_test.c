#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_fx_state_box manual_refusal_key_state;
static uint8_t manual_refusal_key_post_id[ASSIST_ID_BYTES];
static uint8_t manual_refusal_key_out_key[ASSIST_ID_BYTES];
static uint8_t manual_refusal_key_out_before[ASSIST_ID_BYTES];

static void manual_refusal_key_out_begin(void) {
    manual_fx_fill_id(manual_refusal_key_post_id, 1);
    manual_fx_fill_id(manual_refusal_key_out_key, 200);
    memcpy(manual_refusal_key_out_before, manual_refusal_key_out_key, sizeof manual_refusal_key_out_key);
}

static void manual_refusal_key_out_guard(ctest_t *test) {
    CHECK_EQ_MEM(test, manual_refusal_key_out_key, sizeof manual_refusal_key_out_key,
                 manual_refusal_key_out_before, sizeof manual_refusal_key_out_before);
}

static void t_url_valid_refuses_null(ctest_t *test) {
    CHECK(test, !manual_url_valid(NULL, 9));
}

static void t_url_valid_refuses_host_starting_with_dot(ctest_t *test) {
    const char *url = "https://.";
    CHECK(test, !manual_url_valid(url, 9));
}

static void t_set_image_base_refuses_null_state(ctest_t *test) {
    const char *base = "https://media.sample.example";
    manual_fx_state_begin(&manual_refusal_key_state);
    manual_fx_state_mark(&manual_refusal_key_state);
    CHECK(test, !manual_set_image_base(NULL, base, manual_fx_short(strlen(base))));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_key_state));
}

static void t_set_image_base_refuses_base_over_256(ctest_t *test) {
    char long_base[258];
    memset(long_base, 'a', sizeof long_base);
    memcpy(long_base, "https://", 8);
    manual_fx_state_begin(&manual_refusal_key_state);
    manual_fx_state_mark(&manual_refusal_key_state);
    CHECK(test, !manual_set_image_base(&manual_refusal_key_state.value, long_base, 257));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_key_state));
}

static void t_set_image_base_refuses_invalid_url(ctest_t *test) {
    const char *base = "https://media.sample.example";
    const char *empty = "";
    manual_fx_state_begin(&manual_refusal_key_state);
    CHECK(test, manual_set_image_base(&manual_refusal_key_state.value, base, manual_fx_short(strlen(base))));
    manual_fx_state_mark(&manual_refusal_key_state);
    CHECK(test, !manual_set_image_base(&manual_refusal_key_state.value, empty, 0));
    CHECK(test, !manual_set_image_base(&manual_refusal_key_state.value, NULL, 0));
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_key_state));
}

static void t_set_image_base_accepts_256_bytes(ctest_t *test) {
    char long_base[257];
    memset(long_base, 'a', sizeof long_base);
    memcpy(long_base, "https://", 8);
    manual_fx_state_begin(&manual_refusal_key_state);
    CHECK(test, manual_set_image_base(&manual_refusal_key_state.value, long_base, 256));
    CHECK_EQ_U64(test, manual_refusal_key_state.value.image_base_bytes, 256);
    CHECK_EQ_I64(test, memcmp(manual_refusal_key_state.value.image_base, long_base, 256), 0);
}

static void t_pub_key_refuses_null_post_id(ctest_t *test) {
    manual_refusal_key_out_begin();
    CHECK(test, !manual_pub_key(NULL, 1, 6, manual_refusal_key_out_key));
    manual_refusal_key_out_guard(test);
}

static void t_pub_key_refuses_null_out_key(ctest_t *test) {
    manual_refusal_key_out_begin();
    CHECK(test, !manual_pub_key(manual_refusal_key_post_id, 1, 6, NULL));
}

static void t_pub_key_refuses_channel_zero(ctest_t *test) {
    manual_refusal_key_out_begin();
    CHECK(test, !manual_pub_key(manual_refusal_key_post_id, 1, 0, manual_refusal_key_out_key));
    manual_refusal_key_out_guard(test);
}

static void t_pub_key_refuses_channel_above_16(ctest_t *test) {
    manual_refusal_key_out_begin();
    CHECK(test, !manual_pub_key(manual_refusal_key_post_id, 1, 17, manual_refusal_key_out_key));
    manual_refusal_key_out_guard(test);
}

static void t_pub_key_accepts_channel_bounds_and_all_revisions(ctest_t *test) {
    manual_refusal_key_out_begin();
    CHECK(test, manual_pub_key(manual_refusal_key_post_id, 0, 1, manual_refusal_key_out_key));
    CHECK(test, manual_pub_key(manual_refusal_key_post_id, UINT32_MAX, 16, manual_refusal_key_out_key));
}

static void t_close_reason_text_zero_returns_empty_text(ctest_t *test) {
    CHECK_EQ_STR(test, manual_close_reason_text(0), "");
    CHECK_EQ_STR(test, manual_close_reason_text(5), "manual_other");
}

static void t_close_reason_text_refuses_above_five(ctest_t *test) {
    CHECK_EQ_STR(test, manual_close_reason_text(6), "manual_unknown");
    CHECK_EQ_STR(test, manual_close_reason_text(255), "manual_unknown");
}

static void t_refusal_text_zero_returns_empty_text(ctest_t *test) {
    CHECK_EQ_STR(test, manual_refusal_text(0), "");
    CHECK_EQ_STR(test, manual_refusal_text(12), "pack state does not allow this operation");
}

static void t_refusal_text_refuses_above_twelve(ctest_t *test) {
    CHECK_EQ_STR(test, manual_refusal_text(13), "unknown manual refusal");
    CHECK_EQ_STR(test, manual_refusal_text(255), "unknown manual refusal");
}

CTEST_SUITE("manual_refusal_key",
            {"url_valid_refuses_null", t_url_valid_refuses_null},
            {"url_valid_refuses_host_starting_with_dot", t_url_valid_refuses_host_starting_with_dot},
            {"set_image_base_refuses_null_state", t_set_image_base_refuses_null_state},
            {"set_image_base_refuses_base_over_256", t_set_image_base_refuses_base_over_256},
            {"set_image_base_refuses_invalid_url", t_set_image_base_refuses_invalid_url},
            {"set_image_base_accepts_256_bytes", t_set_image_base_accepts_256_bytes},
            {"pub_key_refuses_null_post_id", t_pub_key_refuses_null_post_id},
            {"pub_key_refuses_null_out_key", t_pub_key_refuses_null_out_key},
            {"pub_key_refuses_channel_zero", t_pub_key_refuses_channel_zero},
            {"pub_key_refuses_channel_above_16", t_pub_key_refuses_channel_above_16},
            {"pub_key_accepts_channel_bounds_and_all_revisions",
             t_pub_key_accepts_channel_bounds_and_all_revisions},
            {"close_reason_text_zero_returns_empty_text", t_close_reason_text_zero_returns_empty_text},
            {"close_reason_text_refuses_above_five", t_close_reason_text_refuses_above_five},
            {"refusal_text_zero_returns_empty_text", t_refusal_text_zero_returns_empty_text},
            {"refusal_text_refuses_above_twelve", t_refusal_text_refuses_above_twelve})
