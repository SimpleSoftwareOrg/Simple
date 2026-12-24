#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/kernkeys/kernkeys.h"

static const char test_meminfo[] =
    "MemTotal:       16000000 kB\n"
    "MemFree:         1234567 kB\n"
    "MemAvailable:    9000000 kB\n"
    "Active(file):    2222222 kB\n"
    "HugePages_Total:       7\n";

static const char test_memory_stat[] =
    "anon 1048576\n"
    "inactive_file 4096\n"
    "file 8192\n"
    "slab_reclaimable 0\n";

static const char test_pressure[] =
    "some avg10=1.50 avg60=0.75 avg300=0.10 total=123456789\n"
    "full avg10=0.00 avg60=0.00 avg300=0.00 total=42\n";

static uint64_t kernkeys_test_value(ctest_t *test, const char *text, const char *key) {
    uint64_t value = 0;
    CHECK(test, kernkeys_find(core_str_from_cstr(text), core_str_from_cstr(key), &value));
    return value;
}

static void kernkeys_test_no_value(ctest_t *test, const char *text, const char *key) {
    uint64_t value = 77;
    CHECK(test, !kernkeys_find(core_str_from_cstr(text), core_str_from_cstr(key), &value));
    CHECK_EQ_U64(test, value, 77);
}

static void kernkeys_test_whole_names(ctest_t *test) {
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_memory_stat, "file"), 8192);
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_memory_stat, "inactive_file"), 4096);
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_memory_stat, "slab_reclaimable"), 0);
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_meminfo, "Active(file)"), 2222222);
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_meminfo, "MemTotal"), 16000000);
    CHECK_EQ_U64(test, kernkeys_test_value(test, test_meminfo, "HugePages_Total"), 7);
    kernkeys_test_no_value(test, "inactive_file 4096\n", "file");
    kernkeys_test_no_value(test, "file_dirty 4096\n", "file");
    kernkeys_test_no_value(test, "MemFree:         1234567 kB\n", "Mem");
    kernkeys_test_no_value(test, test_meminfo, "Active");
    kernkeys_test_no_value(test, test_meminfo, "MemFree:");
    kernkeys_test_no_value(test, test_meminfo, "");
}

static void kernkeys_test_other_forms(ctest_t *test) {
    static const char *const refused[] = {
        "", "\n", "file\n", "file \n", "file  8\n", "file 8 9\n", "file 8 kB\n", "file 8", "file\t8\n", "file -8\n",
        "file:\n", "file:8\n", "file: \n", "file: kB\n", "file: 8kB\n", "file: 8 MB\n", "file: 8 kB \n", "file: 8 kB",
        "file 18446744073709551616\n", "file: 8 kB kB\n", " file 8\n",
    };
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        kernkeys_test_no_value(test, refused[index], "file");
        kernkeys_test_no_value(test, refused[index], "");
    }
    CHECK_EQ_U64(test, kernkeys_test_value(test, "file 18446744073709551615\n", "file"), UINT64_MAX);
    CHECK(test, !kernkeys_find((core_str_t){NULL, 0}, core_str_from_cstr("file"), NULL));
}

static void kernkeys_test_pressure(ctest_t *test) {
    uint64_t total = 0;
    CHECK(test, kernkeys_pressure(core_str_from_cstr(test_pressure), core_str_from_cstr("some"), &total));
    CHECK_EQ_U64(test, total, 123456789);
    CHECK(test, kernkeys_pressure(core_str_from_cstr(test_pressure), core_str_from_cstr("full"), &total));
    CHECK_EQ_U64(test, total, 42);
}

static void kernkeys_test_pressure_refused(ctest_t *test) {
    static const char *const refused[] = {
        "", "some\n", "some 5\n", "some total=5\n", "some avg10=0.00 total=\n", "some avg10=0.00 total=5 more=1\n",
        "some avg10=0.00 total=5", "full avg10=0.00 total=5\n", "some avg10=0.00 total=18446744073709551616\n",
    };
    uint64_t total = 77;
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !kernkeys_pressure(core_str_from_cstr(refused[index]), core_str_from_cstr("some"), &total));
    }
    CHECK_EQ_U64(test, total, 77);
}

static void kernkeys_test_one_limit(ctest_t *test, const char *text, kernlimit wanted) {
    kernlimit limit = {77, 77, !wanted.none};
    CHECK(test, kernkeys_limit(core_str_from_cstr(text), &limit));
    CHECK_EQ_U64(test, limit.none, wanted.none);
    CHECK_EQ_U64(test, limit.amount, wanted.amount);
    CHECK_EQ_U64(test, limit.period_us, wanted.period_us);
}

static void kernkeys_test_limit(ctest_t *test) {
    kernkeys_test_one_limit(test, "max 100000\n", (kernlimit){0, 100000, true});
    kernkeys_test_one_limit(test, "400000 100000\n", (kernlimit){400000, 100000, false});
    kernkeys_test_one_limit(test, "max\n", (kernlimit){0, 0, true});
    kernkeys_test_one_limit(test, "3221225472\n", (kernlimit){3221225472, 0, false});
    kernkeys_test_one_limit(test, "0\n", (kernlimit){0, 0, false});
}

static void kernkeys_test_limit_refused(ctest_t *test) {
    static const char *const refused[] = {
        "", "\n", "max", "400000 100000", "maximum\n", "max \n", "max max\n", "400000 0\n", "400000 100000 1\n", " max\n",
        "400000  100000\n", "-1\n", "18446744073709551616\n", "5 18446744073709551616\n", "max\nmax\n", "5\n\n",
    };
    kernlimit limit = {77, 78, false};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !kernkeys_limit(core_str_from_cstr(refused[index]), &limit));
    }
    CHECK_EQ_U64(test, limit.amount, 77);
    CHECK_EQ_U64(test, limit.period_us, 78);
    CHECK(test, !limit.none);
    CHECK(test, !kernkeys_limit(core_str_from_cstr("max\n"), NULL));
}

static void kernkeys_test_cpus(ctest_t *test) {
    kerncpus set = {0};
    CHECK(test, kernkeys_cpus(core_str_from_cstr("0-3,8\n"), &set));
    CHECK_EQ_U64(test, set.count, 5);
    CHECK_EQ_U64(test, set.word[0], 0x10f);
    CHECK_EQ_U64(test, set.word[1], 0);
    CHECK(test, kernkeys_cpus(core_str_from_cstr("0\n"), &set));
    CHECK_EQ_U64(test, set.count, 1);
    CHECK_EQ_U64(test, set.word[0], 1);
    CHECK(test, kernkeys_cpus(core_str_from_cstr("63-64,1023\n"), &set));
    CHECK_EQ_U64(test, set.count, 3);
    CHECK_EQ_U64(test, set.word[0], UINT64_C(1) << 63u);
    CHECK_EQ_U64(test, set.word[1], 1);
    CHECK_EQ_U64(test, set.word[15], UINT64_C(1) << 63u);
    CHECK(test, kernkeys_cpus(core_str_from_cstr("0-1023\n"), &set));
    CHECK_EQ_U64(test, set.count, KERNKEYS_CPUS_MAX);
    for (size_t index = 0; index < KERNKEYS_CPU_WORDS; index++) {
        CHECK_EQ_U64(test, set.word[index], UINT64_MAX);
    }
}

static void kernkeys_test_cpus_refused(ctest_t *test) {
    static const char *const refused[] = {
        "3-0\n", "0-1024\n", "1024\n", "1,,2\n", "", "\n", "0-3,8", ",1\n", "1,\n", "1-\n", "-1\n", "1-2-3\n", "0-3,3\n",
        "5,1\n", "0 1\n", "0-3\n8\n", "all\n", "0-18446744073709551616\n", "18446744073709551615\n",
    };
    kerncpus set;
    kerncpus before;
    memset(&set, 0x5A, sizeof set);
    before = set;
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !kernkeys_cpus(core_str_from_cstr(refused[index]), &set));
        CHECK_EQ_MEM(test, set.word, sizeof set.word, before.word, sizeof before.word);
        CHECK_EQ_U64(test, set.count, before.count);
    }
    CHECK(test, !kernkeys_cpus(core_str_from_cstr("0\n"), NULL));
}

static void kernkeys_test_own_group(ctest_t *test) {
    static const char *const refused[] = {"", "0::\n", "0::/box", "1:cpu:/box\n", "10::/box\n", "0:cpu:/box\n", "0::box\n"};
    core_str_t path = {NULL, 0};
    CHECK(test, kernkeys_own_group(core_str_from_cstr("0::/\n"), &path));
    CHECK(test, core_str_eq(path, core_str_from_cstr("/")));
    CHECK(test, kernkeys_own_group(core_str_from_cstr("1:name=old:/other\n0::/work.slice/a:b c\n"), &path));
    CHECK(test, core_str_eq(path, core_str_from_cstr("/work.slice/a:b c")));
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !kernkeys_own_group(core_str_from_cstr(refused[index]), &path));
        CHECK(test, core_str_eq(path, core_str_from_cstr("/work.slice/a:b c")));
    }
    CHECK(test, !kernkeys_own_group(core_str_from_cstr("0::/\n"), NULL));
}

CTEST_SUITE(
    "kernkeys",
    {"whole_names", kernkeys_test_whole_names},
    {"other_forms", kernkeys_test_other_forms},
    {"pressure", kernkeys_test_pressure},
    {"pressure_refused", kernkeys_test_pressure_refused},
    {"limit", kernkeys_test_limit},
    {"limit_refused", kernkeys_test_limit_refused},
    {"cpus", kernkeys_test_cpus},
    {"cpus_refused", kernkeys_test_cpus_refused},
    {"own_group", kernkeys_test_own_group})
