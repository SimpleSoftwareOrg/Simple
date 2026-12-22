#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static posting_content_state desk_ask_audit_content_state;
static uint8_t desk_ask_audit_content_pub[EDITORIAL_ID_BYTES];
static char desk_ask_audit_content_out[64];

static void desk_ask_audit_content_reset(void) {
    memset(&desk_ask_audit_content_state, 0, sizeof desk_ask_audit_content_state);
    memset(desk_ask_audit_content_pub, 0x11, sizeof desk_ask_audit_content_pub);
    memset(desk_ask_audit_content_out, 'Z', sizeof desk_ask_audit_content_out);
}

static void t_desk_ask_audit_content_pub_id_null_bad_arg(ctest_t *test) {
    desk_ask_content_result result;
    desk_ask_audit_content_reset();
    result = desk_ask_build_content_json(&desk_ask_audit_content_state, NULL,
                                         desk_ask_audit_content_out, sizeof desk_ask_audit_content_out);
    CHECK_EQ_U64(test, result.status, 4u);
    CHECK_EQ_U64(test, result.bytes, 0u);
    CHECK_EQ_U64(test, result.field_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_content_out[0], 'Z');
}

static void t_desk_ask_audit_content_out_null_bad_arg(ctest_t *test) {
    desk_ask_content_result result;
    desk_ask_audit_content_reset();
    result = desk_ask_build_content_json(&desk_ask_audit_content_state, desk_ask_audit_content_pub,
                                         NULL, sizeof desk_ask_audit_content_out);
    CHECK_EQ_U64(test, result.status, 4u);
    CHECK_EQ_U64(test, result.bytes, 0u);
    CHECK_EQ_U64(test, result.field_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_content_out[0], 'Z');
}

static void t_desk_ask_audit_content_cap_zero_bad_arg(ctest_t *test) {
    desk_ask_content_result result;
    desk_ask_audit_content_reset();
    result = desk_ask_build_content_json(&desk_ask_audit_content_state, desk_ask_audit_content_pub,
                                         desk_ask_audit_content_out, 0u);
    CHECK_EQ_U64(test, result.status, 4u);
    CHECK_EQ_U64(test, result.bytes, 0u);
    CHECK_EQ_U64(test, result.field_count, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_content_out[0], 'Z');
}

CTEST_SUITE("desk_ask_audit_content",
            {"content_pub_id_null_bad_arg", t_desk_ask_audit_content_pub_id_null_bad_arg},
            {"content_out_null_bad_arg", t_desk_ask_audit_content_out_null_bad_arg},
            {"content_cap_zero_bad_arg", t_desk_ask_audit_content_cap_zero_bad_arg})
