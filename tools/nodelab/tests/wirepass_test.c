#include <string.h>

#include "ctest/ctest.h"
#include "tools/nodelab/wirepass.h"

enum { MOST = 250 };

static wirepass pass;

static void put(const char *bytes, uint32_t len, uint64_t now_ms) {
    while (len > 0) {
        wireroom room = wirepass_room(&pass);
        uint32_t part = len < room.len ? len : room.len;
        memcpy(room.ptr, bytes, part);
        wirepass_add(&pass, part, now_ms);
        bytes += part;
        len -= part;
    }
}

static void check_due(ctest_t *test, uint64_t now_ms, const char *text) {
    core_str_t due = wirepass_due(&pass, now_ms);
    CHECK_EQ_MEM(test, due.ptr, due.len, text, strlen(text));
}

static void t_late_bytes_are_late_and_in_order(ctest_t *test) {
    wirepass_start(&pass, (wirerule){WIRE_LATE, 300});
    CHECK_EQ_U64(test, wirepass_wait(&pass, 1000, MOST), MOST);
    put("one", 3, 1000);
    put("two", 3, 1001);
    check_due(test, 1299, "");
    CHECK_EQ_U64(test, wirepass_wait(&pass, 1040, MOST), MOST);
    CHECK_EQ_U64(test, wirepass_wait(&pass, 1299, MOST), 1);
    check_due(test, 1300, "one");
    CHECK_EQ_U64(test, wirepass_wait(&pass, 1300, MOST), MOST);
    CHECK(test, !wirepass_sent(&pass, 3));
    check_due(test, 1300, "");
    check_due(test, 1301, "two");
    wirepass_start(&pass, (wirerule){WIRE_LATE, 300});
    put("old", 3, UINT32_MAX);
    check_due(test, (uint64_t)UINT32_MAX + 299, "");
    check_due(test, (uint64_t)UINT32_MAX + 300, "old");
}

static void t_a_break_counts_from_the_rule_on(ctest_t *test) {
    wirepass_start(&pass, (wirerule){WIRE_NONE, 0});
    put("0123456789", 10, 1);
    CHECK(test, !wirepass_sent(&pass, 4));
    wirepass_rule(&pass, (wirerule){WIRE_BREAK, 3});
    check_due(test, 1, "456");
    CHECK(test, !wirepass_sent(&pass, 2));
    check_due(test, 1, "6");
    CHECK(test, wirepass_sent(&pass, 1));
    CHECK_EQ_U64(test, pass.held, 3);
}

static void t_the_room_ends_at_64_kib_and_goes_round(ctest_t *test) {
    static char many[WIREPASS_BYTES];
    memset(many, 'm', sizeof many);
    wirepass_start(&pass, (wirerule){WIRE_NONE, 0});
    put(many, WIREPASS_BYTES - 2, 1);
    CHECK_EQ_U64(test, wirepass_room(&pass).len, 2);
    CHECK(test, !wirepass_sent(&pass, WIREPASS_BYTES - 4));
    put("abcd", 4, 1);
    check_due(test, 1, "mmab");
    CHECK(test, !wirepass_sent(&pass, 4));
    check_due(test, 1, "cd");
    CHECK(test, !wirepass_sent(&pass, 2));
    put(many, WIREPASS_BYTES, 1);
    CHECK_EQ_U64(test, wirepass_room(&pass).len, 0);
}

static void t_a_hold_keeps_and_a_deaf_end_forgets(ctest_t *test) {
    wirepass_start(&pass, (wirerule){WIRE_HOLD, 0});
    put("kept", 4, 1);
    check_due(test, 100000, "");
    wirepass_rule(&pass, (wirerule){WIRE_NONE, 0});
    check_due(test, 1, "kept");
    wirepass_deafen(&pass);
    put("lost", 4, 1);
    CHECK_EQ_U64(test, pass.held, 0);
    CHECK(test, wirepass_room(&pass).len > 0);
    wirepass_start(&pass, (wirerule){WIRE_NONE, 0});
    put("new", 3, 1);
    check_due(test, 1, "new");
}

CTEST_SUITE("wirepass",
            {"late_bytes_are_late_and_in_order", t_late_bytes_are_late_and_in_order},
            {"a_break_counts_from_the_rule_on", t_a_break_counts_from_the_rule_on},
            {"the_room_ends_at_64_kib_and_goes_round", t_the_room_ends_at_64_kib_and_goes_round},
            {"a_hold_keeps_and_a_deaf_end_forgets", t_a_hold_keeps_and_a_deaf_end_forgets})
