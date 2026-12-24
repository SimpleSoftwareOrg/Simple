#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwnet.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { TEST_CARDS = 5, TEST_MIB = 1048576, TEST_MANY = HWNET_MAX + 1 };
enum { TEST_LOOPBACK = 0, TEST_REAL, TEST_UNPLUGGED, TEST_BRIDGE, TEST_VIRTUAL };

typedef struct test_card {
    const char *name;
    uint32_t in_bytes;
    uint32_t out_bytes;
} test_card;

static const test_card test_first_cards[TEST_CARDS] = {
    {"lo", 100, 100}, {"eth0", 5000, 6000}, {"eth1", 0, 0}, {"br0", 700, 800}, {"veth1", 70, 80},
};

static test_card test_cards[TEST_CARDS];
static char test_texts[2][4096];
static uint32_t test_turn;
static hwread test_reader = {.ops = &hwtree_ops};
static hwnet_shot test_before;
static hwnet_shot test_after;
static hwline test_line;

static void hwnet_test_table(void) {
    char *text = test_texts[test_turn];
    size_t length = (size_t)snprintf(text, sizeof test_texts[0], "Inter-|   Receive |  Transmit\n face |bytes packets|bytes packets\n");
    test_turn = 1u - test_turn;
    for (size_t index = 0; index < TEST_CARDS; index++) {
        if (test_cards[index].name != NULL) {
            length += (size_t)snprintf(text + length, sizeof test_texts[0] - length, "%6s: %u 1 0 0 0 0 0 0 %u 1 0 0 0 0 0 0\n", test_cards[index].name,
                                       test_cards[index].in_bytes, test_cards[index].out_bytes);
        }
    }
    hwtree_put("/proc/net/dev", text);
}

static void hwnet_test_open(void) {
    hwtree_host();
    memcpy(test_cards, test_first_cards, sizeof test_cards);
    hwtree_put("/sys/class/net/eth0/device/uevent", "DRIVER=x\n");
    hwtree_put("/sys/class/net/eth1/device/uevent", "DRIVER=x\n");
    hwtree_put("/sys/class/net/eth0/speed", "1000\n");
    hwtree_put("/sys/class/net/eth1/speed", "-1\n");
    hwtree_put("/sys/class/net/br0/speed", "10000\n");
    hwtree_put("/sys/class/net/veth1/speed", "10000\n");
    hwnet_test_table();
    hwnet_read(&test_reader, &test_after);
}

static void hwnet_test_next(ctest_t *test, int64_t size_kib, int64_t in_kib, int64_t out_kib) {
    memcpy(&test_before, &test_after, sizeof test_before);
    hwnet_test_table();
    hwnet_read(&test_reader, &test_after);
    memset(test_line.value, UINT8_MAX, sizeof test_line.value);
    test_line.span_ms = 2000;
    hwnet_fill(&test_before, &test_after, &test_line);
    CHECK_EQ_I64(test, test_line.value[HWLINE_NET_SIZE_KIB], size_kib);
    CHECK_EQ_I64(test, test_line.value[HWLINE_NET_IN_KIB], in_kib);
    CHECK_EQ_I64(test, test_line.value[HWLINE_NET_OUT_KIB], out_kib);
}

static void hwnet_test_grow(void) {
    for (size_t index = 0; index < TEST_CARDS; index++) {
        test_cards[index].in_bytes += 2 * TEST_MIB;
        test_cards[index].out_bytes += 4 * TEST_MIB;
    }
}

static void hwnet_test_real_only(ctest_t *test) {
    hwnet_test_open();
    hwnet_test_grow();
    hwnet_test_next(test, 122070, 2 * 1024, 4 * 1024);
    test_cards[TEST_VIRTUAL].name = NULL;
    hwnet_test_next(test, 122070, 0, 0);
}

static void hwnet_test_virtual_only(ctest_t *test) {
    hwnet_test_open();
    hwtree_drop("/sys/class/net/eth");
    test_cards[TEST_REAL].name = NULL;
    test_cards[TEST_UNPLUGGED].name = NULL;
    hwnet_test_next(test, 2441406, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwnet_test_grow();
    hwnet_test_next(test, 2441406, 2 * 1024, 4 * 1024);
    test_cards[TEST_BRIDGE].name = NULL;
    test_cards[TEST_VIRTUAL].name = NULL;
    hwnet_test_next(test, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwnet_test_next(test, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
}

static void hwnet_test_speeds(ctest_t *test) {
    hwnet_test_open();
    hwtree_fail("/sys/class/net/eth1/speed", EINVAL);
    hwnet_test_next(test, 122070, 0, 0);
    hwtree_put("/sys/class/net/eth1/speed", "2500\n");
    hwnet_test_next(test, 427246, 0, 0);
    hwtree_put("/sys/class/net/eth0/speed", "-1\n");
    hwtree_put("/sys/class/net/eth1/speed", "-1\n");
    hwnet_test_next(test, HWLINE_UNKNOWN, 0, 0);
}

static void hwnet_test_changes(ctest_t *test) {
    hwnet_test_open();
    test_cards[TEST_UNPLUGGED].name = NULL;
    hwnet_test_next(test, 122070, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwnet_test_next(test, 122070, 0, 0);
    test_cards[TEST_UNPLUGGED].name = "eth1";
    test_cards[TEST_UNPLUGGED].in_bytes = UINT32_MAX;
    hwnet_test_next(test, 122070, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwnet_test_next(test, 122070, 0, 0);
    test_cards[TEST_REAL].out_bytes = 10;
    hwnet_test_next(test, 122070, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwnet_test_next(test, 122070, 0, 0);
    test_cards[TEST_REAL].name = "eth10";
    hwtree_put("/sys/class/net/eth10/device/uevent", "DRIVER=x\n");
    hwnet_test_next(test, HWLINE_UNKNOWN, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
}

static void hwnet_test_unreadable(ctest_t *test) {
    static char many[TEST_MANY * 48];
    size_t length = 0;
    hwnet_test_open();
    for (uint32_t index = 0; index < TEST_MANY; index++) {
        length += (size_t)snprintf(many + length, sizeof many - length, "v%u: 1 1 0 0 0 0 0 0 1 1 0 0 0 0 0 0\n", index);
        if (index + 2u >= TEST_MANY) {
            hwtree_put("/proc/net/dev", many);
            hwnet_read(&test_reader, &test_after);
            CHECK(test, test_after.known == (index < HWNET_MAX));
        }
    }
    hwtree_put("/proc/net/dev", "eth0: 1 1 0 0 0 0 0 0 1 1 0 0 0 0 0\n");
    hwnet_read(&test_reader, &test_after);
    CHECK(test, !test_after.known && test_after.size_kib == HWLINE_UNKNOWN);
    hwtree_drop("/proc/net/dev");
    hwnet_read(&test_reader, &test_after);
    CHECK(test, !test_after.known);
}

CTEST_SUITE(
    "hwnet",
    {"real_only", hwnet_test_real_only},
    {"virtual_only", hwnet_test_virtual_only},
    {"speeds", hwnet_test_speeds},
    {"changes", hwnet_test_changes},
    {"unreadable", hwnet_test_unreadable})
