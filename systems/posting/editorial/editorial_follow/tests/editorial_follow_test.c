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

CTEST_SUITE("editorial_follow",
            {"kinds_and_limits_pinned", t_editorial_follow_kinds_and_limits_pinned},
            {"layouts_pinned", t_editorial_follow_layouts_pinned})
