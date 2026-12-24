#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwsys.h"

static char test_text[4096];

static void hwsys_test_read(ctest_t *test) {
    int64_t length = hwsys_reading.read_text(NULL, "/proc/self/cgroup", test_text, sizeof test_text);
    CHECK(test, length > 0 && length < (int64_t)sizeof test_text);
    CHECK_EQ_I64(test, test_text[length - 1], '\n');
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc/self/cgroup", test_text, 3), 3);
}

static void hwsys_test_errors(ctest_t *test) {
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc/self/no-such-file", test_text, sizeof test_text), -ENOENT);
    CHECK_EQ_I64(test, hwsys_reading.read_text(NULL, "/proc", test_text, sizeof test_text), -EISDIR);
}

CTEST_SUITE("hwsys", {"read", hwsys_test_read}, {"errors", hwsys_test_errors})
