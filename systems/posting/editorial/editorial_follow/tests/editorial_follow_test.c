#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_follow/editorial_follow.h"

static void t_editorial_follow_kinds_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_OP, 4159);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_ALERT, 4160);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_CLOSED, 4161);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_OP_BYTES, 64);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_ALERT_BYTES, 56);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_CLOSED_BYTES, 40);
    CHECK_EQ_U64(test, EDITORIAL_PUB_FOLLOW_REMOTE_MAX, 128);
    CHECK_EQ_U64(test, EDITORIAL_FOLLOW_ID_BYTES, 16);
}

static void t_editorial_follow_layouts_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(editorial_pub_follow_op), 64);
    CHECK_EQ_U64(test, offsetof(editorial_pub_follow_op, reserved), 56);
    CHECK_EQ_U64(test, sizeof(editorial_pub_follow_alert), 56);
    CHECK_EQ_U64(test, offsetof(editorial_pub_follow_alert, reserved), 54);
    CHECK_EQ_U64(test, sizeof(editorial_pub_follow_closed), 40);
    CHECK_EQ_U64(test, offsetof(editorial_pub_follow_closed, reserved), 34);
}

static void t_editorial_follow_a_whole_fact_is_taken(ctest_t *test) {
    editorial_pub_follow_op event = {.pub_id = {1}, .old_pub_id = {2}, .post_id = {3}, .revision = 1, .operation = 2, .channel = 16};
    CHECK(test, editorial_pub_follow_op_valid(&event, 64, NULL, 0));
    event.remote_id_bytes = 2;
    CHECK(test, editorial_pub_follow_op_valid(&event, 66, "42", 2));
    CHECK(test, !editorial_pub_follow_op_valid(&event, 66, NULL, 2));
    CHECK(test, !editorial_pub_follow_op_valid(&event, 67, "42", 2));
    CHECK(test, !editorial_pub_follow_op_valid(&event, 67, "421", 3));
    event.remote_id_bytes = 129;
    CHECK(test, !editorial_pub_follow_op_valid(&event, 193, "42", 129));
}

static void t_editorial_follow_a_broken_fact_is_refused(ctest_t *test) {
    editorial_pub_follow_op good = {.pub_id = {1}, .old_pub_id = {2}, .post_id = {3}, .revision = 1, .operation = 3, .channel = 1};
    static editorial_pub_follow_op broken[8];
    for (size_t index = 0; index < 8u; index++) broken[index] = good;
    CHECK(test, editorial_pub_follow_op_valid(&good, 64, NULL, 0));
    broken[0].pub_id[0] = 0;
    broken[1].old_pub_id[0] = 0;
    broken[2].post_id[0] = 0;
    broken[3].revision = 0;
    broken[4].operation = 1;
    broken[5].channel = 0;
    broken[6].channel = 17;
    broken[7].reserved[7] = 1;
    for (size_t index = 0; index < 8u; index++) CHECK(test, !editorial_pub_follow_op_valid(&broken[index], 64, NULL, 0));
}

CTEST_SUITE("editorial_follow",
            {"kinds_and_limits_pinned", t_editorial_follow_kinds_and_limits_pinned},
            {"layouts_pinned", t_editorial_follow_layouts_pinned},
            {"a_whole_fact_is_taken", t_editorial_follow_a_whole_fact_is_taken},
            {"a_broken_fact_is_refused", t_editorial_follow_a_broken_fact_is_refused})
