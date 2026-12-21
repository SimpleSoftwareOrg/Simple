#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static const uint8_t reply_rules_id_reply_expected[16] = {
    99, 13, 205, 41, 102, 196, 51, 102, 145, 18, 84, 72, 187, 178, 91, 79
};

static const uint8_t reply_rules_id_msg_expected[16] = {
    158, 210, 40, 51, 137, 160, 250, 107, 20, 196, 201, 232, 118, 74, 47, 222
};

static const uint8_t reply_rules_id_thread_expected[16] = {
    238, 234, 187, 186, 98, 112, 1, 233, 87, 187, 88, 225, 68, 186, 165, 65
};

static void reply_rules_id_fill_range(uint8_t *bytes, uint32_t count, uint8_t start) {
    for (uint32_t index = 0; index < count; index++) {
        bytes[index] = (uint8_t)(start + index);
    }
}

static void t_reply_rules_id_derive_reply_pinned_and_refuses_null(ctest_t *test) {
    uint8_t preimage[32];
    uint8_t out_id[16];
    reply_rules_id_fill_range(preimage, 32, 0);
    CHECK(test, mail_replies_derive_id(preimage, preimage + 16, out_id));
    CHECK_EQ_MEM(test, out_id, 16, reply_rules_id_reply_expected, 16);
    CHECK(test, !mail_replies_derive_id(NULL, preimage + 16, out_id));
    CHECK(test, !mail_replies_derive_id(preimage, NULL, out_id));
    CHECK(test, !mail_replies_derive_id(preimage, preimage + 16, NULL));
}

static void t_reply_rules_id_derive_msg_pinned_and_refuses_null(ctest_t *test) {
    uint8_t ext_hash[32];
    uint8_t thread_hash[32];
    uint8_t out_id[16];
    reply_rules_id_fill_range(ext_hash, 32, 0);
    reply_rules_id_fill_range(thread_hash, 32, 32);
    CHECK(test, mail_reply_derive_msg_id(5, ext_hash, thread_hash, out_id));
    CHECK_EQ_MEM(test, out_id, 16, reply_rules_id_msg_expected, 16);
    CHECK(test, !mail_reply_derive_msg_id(5, NULL, thread_hash, out_id));
    CHECK(test, !mail_reply_derive_msg_id(5, ext_hash, NULL, out_id));
    CHECK(test, !mail_reply_derive_msg_id(5, ext_hash, thread_hash, NULL));
}

static void t_reply_rules_id_derive_thread_pinned_and_refuses_null(ctest_t *test) {
    uint8_t thread_hash[32];
    uint8_t out_id[16];
    reply_rules_id_fill_range(thread_hash, 32, 64);
    CHECK(test, mail_reply_derive_thread_id(7, thread_hash, out_id));
    CHECK_EQ_MEM(test, out_id, 16, reply_rules_id_thread_expected, 16);
    CHECK(test, !mail_reply_derive_thread_id(7, NULL, out_id));
    CHECK(test, !mail_reply_derive_thread_id(7, thread_hash, NULL));
}

static void t_reply_rules_id_time_seconds_floor_edges(ctest_t *test) {
    CHECK_EQ_I64(test, mail_reply_time_seconds(0), 0);
    CHECK_EQ_I64(test, mail_reply_time_seconds(999999), 0);
    CHECK_EQ_I64(test, mail_reply_time_seconds(1000000), 1);
    CHECK_EQ_I64(test, mail_reply_time_seconds(1999999), 1);
    CHECK_EQ_I64(test, mail_reply_time_seconds(-1), -1);
    CHECK_EQ_I64(test, mail_reply_time_seconds(-999999), -1);
    CHECK_EQ_I64(test, mail_reply_time_seconds(-1000000), -1);
    CHECK_EQ_I64(test, mail_reply_time_seconds(-1000001), -2);
    CHECK_EQ_I64(test, mail_reply_time_seconds(INT64_MAX), 9223372036854);
}

static void t_reply_rules_id_add_days_saturates_at_max(ctest_t *test) {
    CHECK_EQ_I64(test, mail_reply_add_days_sat(100, 0), 100);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(100, 1), 86500);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(100, 365), 31536100);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(-86400, 1), 0);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(INT64_MAX, 0), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(INT64_MAX, 1), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(INT64_MAX - 86400, 1), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(INT64_MAX - 86401, 1), INT64_MAX - 1);
    CHECK_EQ_I64(test, mail_reply_add_days_sat(INT64_MIN, 365), INT64_MIN + 31536000);
}

static void t_reply_rules_id_add_window_saturates_at_max(ctest_t *test) {
    CHECK_EQ_I64(test, mail_reply_add_window_sat(1000, 3600), 4600);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(-5, 3), -2);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(0, 4294967295U), 4294967295);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MAX, 0), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MAX, 1), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MAX - 100, 99), INT64_MAX - 1);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MAX - 100, 100), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MAX - 100, 101), INT64_MAX);
    CHECK_EQ_I64(test, mail_reply_add_window_sat(INT64_MIN, 0), INT64_MIN);
}

CTEST_SUITE("reply_rules_id",
            {"derive_reply_pinned_and_refuses_null", t_reply_rules_id_derive_reply_pinned_and_refuses_null},
            {"derive_msg_pinned_and_refuses_null", t_reply_rules_id_derive_msg_pinned_and_refuses_null},
            {"derive_thread_pinned_and_refuses_null", t_reply_rules_id_derive_thread_pinned_and_refuses_null},
            {"time_seconds_floor_edges", t_reply_rules_id_time_seconds_floor_edges},
            {"add_days_saturates_at_max", t_reply_rules_id_add_days_saturates_at_max},
            {"add_window_saturates_at_max", t_reply_rules_id_add_window_saturates_at_max})
