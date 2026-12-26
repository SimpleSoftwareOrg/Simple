#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxuse/tests/boxusekit.h"

enum { ALL_KNOWN = 255, DISK_BOTH = BOXUSE_OPERATIONS | BOXUSE_DISK, LONG_TEXT = BOXUSE_TEXT_BYTES + 1 };

typedef struct missing_case {
    const char *path;
    uint32_t lost;
} missing_case;

static const missing_case cases[] = {
    {"/groups/box/cpu.stat", BOXUSE_PROCESSOR},
    {"/groups/box/memory.peak", BOXUSE_MEMORY},
    {"/groups/box/io.stat", DISK_BOTH},
    {"/proc/71/net/dev", BOXUSE_NETWORK},
    {"/groups/box/memory.max", BOXUSE_MEMORY},
    {"/groups/box/memory.stat", BOXUSE_REST},
    {"/sys/dev/block/259:0/device/uevent", DISK_BOTH},
};

static char long_text[LONG_TEXT + 1];

static void normal_life(bool gone_at_start, const char *gone, int64_t refusal) {
    boxuse *use;
    boxusekit_fresh();
    if (gone_at_start) {
        boxusekit_refuse(gone, refusal);
    }
    use = boxusekit_begin();
    boxusekit_normal();
    if (gone != NULL) {
        boxusekit_refuse(gone, refusal);
    }
    boxuse_sample(use);
}

static void expect_normal(ctest_t *test, const boxuse_figures *got, uint32_t lost) {
    const boxuse_figures normal = {61000, 30692, 192940, 51200, 165526, 2076132, 9542, 20240, ALL_KNOWN};
    CHECK_EQ_U64(test, got->known, ALL_KNOWN & ~lost);
    CHECK_EQ_U64(test, got->run_ms, normal.run_ms);
    CHECK_EQ_U64(test, got->processor_ms, (lost & BOXUSE_PROCESSOR) != 0 ? BOXUSE_UNKNOWN : normal.processor_ms);
    CHECK_EQ_U64(test, got->memory_kib, (lost & BOXUSE_MEMORY) != 0 ? BOXUSE_UNKNOWN : normal.memory_kib);
    CHECK_EQ_U64(test, got->space_kib, normal.space_kib);
    CHECK_EQ_U64(test, got->disk_operations, (lost & BOXUSE_OPERATIONS) != 0 ? BOXUSE_UNKNOWN : normal.disk_operations);
    CHECK_EQ_U64(test, got->disk_kib, (lost & BOXUSE_DISK) != 0 ? BOXUSE_UNKNOWN : normal.disk_kib);
    CHECK_EQ_U64(test, got->network_kib, (lost & BOXUSE_NETWORK) != 0 ? BOXUSE_UNKNOWN : normal.network_kib);
    CHECK_EQ_U64(test, got->rest_kib, (lost & BOXUSE_REST) != 0 ? BOXUSE_UNKNOWN : normal.rest_kib);
}

static void t_every_figure_of_a_normal_box(ctest_t *test) {
    normal_life(false, NULL, 0);
    expect_normal(test, boxusekit_report(), 0);
    expect_normal(test, boxusekit_report(), 0);
}

static void t_a_missing_file_is_unknown(ctest_t *test) {
    for (size_t place = 0; place < sizeof cases / sizeof cases[0]; place++) {
        normal_life(false, cases[place].path, -ENOENT);
        expect_normal(test, boxusekit_report(), cases[place].lost);
        normal_life(true, cases[place].path, -EACCES);
        expect_normal(test, boxusekit_report(), cases[place].lost);
    }
}

static void t_a_file_missing_only_at_the_start_is_unknown(ctest_t *test) {
    static const uint32_t counters = 4;
    for (uint32_t place = 0; place < counters; place++) {
        boxuse *use;
        boxusekit_fresh();
        boxusekit_refuse(cases[place].path, -ENODEV);
        use = boxusekit_begin();
        boxusekit_normal();
        boxuse_sample(use);
        expect_normal(test, boxusekit_report(), cases[place].lost);
    }
}

static void t_a_file_that_may_be_cut_is_unknown(ctest_t *test) {
    static const char row[] = "usage_usec 30691947\n";
    memset(long_text, '\n', sizeof long_text - 1u);
    memcpy(long_text, row, sizeof row - 1u);
    normal_life(false, NULL, 0);
    boxusekit_put_group("cpu.stat", long_text);
    expect_normal(test, boxusekit_report(), BOXUSE_PROCESSOR);
    long_text[BOXUSE_TEXT_BYTES] = '\0';
    expect_normal(test, boxusekit_report(), BOXUSE_PROCESSOR);
    long_text[BOXUSE_TEXT_BYTES - 1] = '\0';
    expect_normal(test, boxusekit_report(), 0);
    boxusekit_put_group("cpu.stat", "usage_usec 3069");
    expect_normal(test, boxusekit_report(), BOXUSE_PROCESSOR);
}

static void t_a_group_used_twice_counts_only_its_own_part(ctest_t *test) {
    const boxuse_figures *got;
    boxusekit_fresh();
    boxusekit_normal();
    CHECK(test, boxusekit_begin() != NULL);
    boxusekit_put_group("cpu.stat", "usage_usec 30693947\n");
    boxusekit_put_group("io.stat", "259:7 rbytes=435195904 wbytes=137244672 rios=106249 wios=33507\n259:0 rbytes=1553522688 wbytes=8192 rios=25771 wios=2\n");
    boxusekit_put(boxusekit_net, "eth0: 6641727 52010 0 0 0 0 0 0 3131403 49977 0 0 0 0 0 0\n");
    got = boxusekit_report();
    CHECK_EQ_U64(test, got->processor_ms, 2);
    CHECK_EQ_U64(test, got->disk_operations, 3);
    CHECK_EQ_U64(test, got->disk_kib, 12);
    CHECK_EQ_U64(test, got->network_kib, 3);
}

static void t_a_counter_that_went_back_is_unknown(ctest_t *test) {
    const boxuse_figures *got;
    boxusekit_fresh();
    boxusekit_normal();
    CHECK(test, boxusekit_begin() != NULL);
    boxusekit_put_group("cpu.stat", "usage_usec 30691946\n");
    boxusekit_put_group("io.stat", "259:7 rbytes=435191807 wbytes=137244672 rios=106248 wios=33507\n259:0 rbytes=1553599999 wbytes=0 rios=25771 wios=0\n");
    boxusekit_put(boxusekit_net, "eth0: 6640702 52009 0 0 0 0 0 0 3129355 49975 0 0 0 0 0 0\n");
    got = boxusekit_report();
    CHECK_EQ_U64(test, got->processor_ms, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got->disk_operations, 0);
    CHECK_EQ_U64(test, got->disk_kib, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got->network_kib, BOXUSE_UNKNOWN);
}

static void t_the_largest_figure_is_known_and_one_more_is_not(ctest_t *test) {
    const uint64_t largest = UINT32_MAX - 1u;
    boxuse_figures got;
    boxuse *use;
    boxusekit_fresh();
    use = boxusekit_begin();
    boxusekit_put_group("cpu.stat", "usage_usec 4294967294000\n");
    boxuse_report(use, largest, largest * 1024u, &got);
    CHECK_EQ_U64(test, got.run_ms, largest);
    CHECK_EQ_U64(test, got.space_kib, largest);
    CHECK_EQ_U64(test, got.processor_ms, largest);
    CHECK_EQ_U64(test, got.known & (BOXUSE_RUN | BOXUSE_SPACE | BOXUSE_PROCESSOR), BOXUSE_RUN | BOXUSE_SPACE | BOXUSE_PROCESSOR);
    boxusekit_put_group("cpu.stat", "usage_usec 4294967294001\n");
    boxuse_report(use, largest + 1u, largest * 1024u + 1u, &got);
    CHECK_EQ_U64(test, got.run_ms, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got.space_kib, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got.processor_ms, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got.known & (BOXUSE_RUN | BOXUSE_SPACE | BOXUSE_PROCESSOR), 0);
    boxuse_report(use, UINT64_MAX, UINT64_MAX, &got);
    CHECK_EQ_U64(test, got.known & (BOXUSE_RUN | BOXUSE_SPACE), 0);
}

static void t_a_box_without_group_or_network_is_unknown(ctest_t *test) {
    const uint32_t told = BOXUSE_RUN | BOXUSE_SPACE;
    static boxuse use;
    boxuse_config config = boxusekit_config();
    boxuse_figures got;
    boxusekit_fresh();
    boxusekit_put("/cpu.stat", "usage_usec 7\n");
    config.folder = (core_str_t){NULL, 0};
    config.network = config.folder;
    config.card = config.folder;
    CHECK(test, boxuse_begin(&use, &config));
    boxuse_sample(&use);
    boxuse_report(&use, 7, 1, &got);
    CHECK_EQ_U64(test, got.known, told);
    CHECK_EQ_U64(test, got.network_kib, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, got.space_kib, 1);
}

static void t_another_card_and_a_missing_card(ctest_t *test) {
    normal_life(false, NULL, 0);
    boxusekit_put(boxusekit_net, "eth1: 6640703 52009 0 0 0 0 0 0 3129355 49975 0 0 0 0 0 0\n");
    expect_normal(test, boxusekit_report(), BOXUSE_NETWORK);
    boxusekit_put(boxusekit_net, "eth0: 6640703 52009 0 0 0 0 0 0 3129355 49975 0 0 0 0 0 0\neth1: 1 2\n");
    expect_normal(test, boxusekit_report(), BOXUSE_NETWORK);
    boxusekit_put(boxusekit_net, "eth0: 18446744073709551615 1 0 0 0 0 0 0 1 1 0 0 0 0 0 0\n");
    expect_normal(test, boxusekit_report(), BOXUSE_NETWORK);
}

static bool begins(const boxuse_config *config) {
    static boxuse use;
    return boxuse_begin(&use, config);
}

static void t_a_wrong_call_is_refused(ctest_t *test) {
    const boxuse_sys nothing = {NULL};
    boxuse_config config = boxusekit_config();
    CHECK(test, !boxuse_begin(NULL, &config));
    CHECK(test, !begins(NULL));
    CHECK(test, begins(&config));
    config.sys = &nothing;
    CHECK(test, !begins(&config));
    config.sys = NULL;
    CHECK(test, !begins(&config));
    config = boxusekit_config();
    config.card.len = 0;
    CHECK(test, !begins(&config));
    config = boxusekit_config();
    config.network.len = 0;
    CHECK(test, !begins(&config));
}

static void t_a_path_that_is_relative_or_too_long_is_refused(ctest_t *test) {
    static char path[BOXUSE_PATH_BYTES];
    boxuse_config config = boxusekit_config();
    memset(path, 'g', sizeof path);
    path[0] = '/';
    config.folder = core_str_from_cstr("groups/box");
    CHECK(test, !begins(&config));
    config.folder = (core_str_t){path, sizeof path - 32u};
    CHECK(test, !begins(&config));
    config.folder.len--;
    CHECK(test, begins(&config));
    config.network = (core_str_t){path, sizeof path};
    CHECK(test, !begins(&config));
    config.network.len--;
    CHECK(test, begins(&config));
}

CTEST_SUITE("boxuse_figures",
            {"every_figure_of_a_normal_box", t_every_figure_of_a_normal_box},
            {"a_missing_file_is_unknown", t_a_missing_file_is_unknown},
            {"a_file_missing_only_at_the_start_is_unknown", t_a_file_missing_only_at_the_start_is_unknown},
            {"a_file_that_may_be_cut_is_unknown", t_a_file_that_may_be_cut_is_unknown},
            {"a_group_used_twice_counts_only_its_own_part", t_a_group_used_twice_counts_only_its_own_part},
            {"a_counter_that_went_back_is_unknown", t_a_counter_that_went_back_is_unknown},
            {"the_largest_figure_is_known_and_one_more_is_not", t_the_largest_figure_is_known_and_one_more_is_not},
            {"a_box_without_group_or_network_is_unknown", t_a_box_without_group_or_network_is_unknown},
            {"another_card_and_a_missing_card", t_another_card_and_a_missing_card},
            {"a_wrong_call_is_refused", t_a_wrong_call_is_refused},
            {"a_path_that_is_relative_or_too_long_is_refused", t_a_path_that_is_relative_or_too_long_is_refused})
