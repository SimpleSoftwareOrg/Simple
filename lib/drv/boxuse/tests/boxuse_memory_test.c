#include <errno.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/drv/boxuse/tests/boxusekit.h"

enum { ROOM = 128, KIB_PER_MIB = 1024, LIMIT_MIB = 1000 };

static const char stops_none[] = "oom 0\noom_kill 0\n";
static const char stops_one[] = "oom 1\noom_kill 1\n";
static const char stops_two[] = "oom 2\noom_kill 2\n";

static void sample_mib(boxuse *use, uint64_t own, uint64_t shared) {
    static char text[ROOM];
    (void)snprintf(text, sizeof text, "anon %llu\nfile 77\nshmem %llu\n", (unsigned long long)(own * boxusekit_mib),
                   (unsigned long long)(shared * boxusekit_mib));
    boxusekit_put_group("memory.stat", text);
    boxuse_sample(use);
}

static boxuse *begin_at(uint64_t peak_mib, const char *stops) {
    boxusekit_fresh();
    boxusekit_put_number("memory.peak", peak_mib * boxusekit_mib);
    boxusekit_put_number("memory.max", LIMIT_MIB * boxusekit_mib);
    boxusekit_put_group("memory.events", stops);
    return boxusekit_begin();
}

static uint64_t memory_at(uint64_t peak_mib) {
    boxusekit_put_number("memory.peak", peak_mib * boxusekit_mib);
    return boxusekit_report()->memory_kib;
}

static void t_the_smaller_second_user_has_an_unknown_peak(ctest_t *test) {
    boxusekit_fresh();
    boxusekit_put_group("memory.max", "max\n");
    boxusekit_put_number("memory.peak", 4096 * boxusekit_mib);
    CHECK(test, boxusekit_begin() != NULL);
    CHECK_EQ_U64(test, memory_at(4096), BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, boxusekit_report()->known & BOXUSE_MEMORY, 0);
}

static void t_a_fresh_group_that_took_nothing_used_none(ctest_t *test) {
    CHECK(test, begin_at(0, stops_none) != NULL);
    CHECK_EQ_U64(test, memory_at(0), 0);
}

static void t_the_larger_second_user_has_its_own_peak(ctest_t *test) {
    CHECK(test, begin_at(400, stops_none) != NULL);
    CHECK_EQ_U64(test, memory_at(700), 700 * KIB_PER_MIB);
    CHECK_EQ_U64(test, memory_at(399), BOXUSE_UNKNOWN);
}

static void t_a_job_that_only_reads_much_does_not_grow_its_forecast(ctest_t *test) {
    boxuse *use = begin_at(0, stops_none);
    sample_mib(use, 100, 5);
    sample_mib(use, 290, 10);
    sample_mib(use, 120, 0);
    CHECK_EQ_U64(test, memory_at(1000), 300 * KIB_PER_MIB);
    CHECK_EQ_U64(test, memory_at(950), 300 * KIB_PER_MIB);
    CHECK_EQ_U64(test, memory_at(949), 949 * KIB_PER_MIB);
}

static void t_a_job_that_was_stopped_for_memory_keeps_its_peak(ctest_t *test) {
    sample_mib(begin_at(0, stops_one), 300, 0);
    CHECK_EQ_U64(test, memory_at(1000), 300 * KIB_PER_MIB);
    boxusekit_put_group("memory.events", stops_two);
    CHECK_EQ_U64(test, memory_at(1000), 1000 * KIB_PER_MIB);
}

static void t_only_a_stopped_program_counts_as_a_stop(ctest_t *test) {
    sample_mib(begin_at(0, "oom 1\noom_kill 4\n"), 300, 0);
    boxusekit_put_group("memory.events", "oom 2\noom_kill 4\n");
    CHECK_EQ_U64(test, memory_at(1000), 300 * KIB_PER_MIB);
    boxusekit_put_group("memory.events", "oom 1\noom_kill 5\n");
    CHECK_EQ_U64(test, memory_at(1000), 1000 * KIB_PER_MIB);
}

static void t_a_peak_at_the_limit_needs_the_stops_and_a_sample(ctest_t *test) {
    boxuse *use = begin_at(0, stops_none);
    CHECK_EQ_U64(test, memory_at(1000), BOXUSE_UNKNOWN);
    sample_mib(use, 300, 0);
    CHECK_EQ_U64(test, memory_at(1000), 300 * KIB_PER_MIB);
    boxusekit_refuse("/groups/box/memory.events", -ENODEV);
    CHECK_EQ_U64(test, memory_at(1000), BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, memory_at(900), 900 * KIB_PER_MIB);
    sample_mib(begin_at(0, stops_two), 300, 0);
    boxusekit_put_group("memory.events", stops_one);
    CHECK_EQ_U64(test, memory_at(1000), BOXUSE_UNKNOWN);
}

static void t_a_group_without_a_limit_gives_its_peak(ctest_t *test) {
    sample_mib(begin_at(0, stops_none), 300, 0);
    boxusekit_put_group("memory.max", "max\n");
    CHECK_EQ_U64(test, memory_at(1000), 1000 * KIB_PER_MIB);
    boxusekit_put_group("memory.max", "max 100000\n");
    CHECK_EQ_U64(test, memory_at(1000), BOXUSE_UNKNOWN);
    boxusekit_put_group("memory.max", "max\n");
    boxusekit_put_group("memory.peak", "max\n");
    CHECK_EQ_U64(test, boxusekit_report()->memory_kib, BOXUSE_UNKNOWN);
    boxusekit_put_group("memory.peak", "1048576 100000\n");
    CHECK_EQ_U64(test, boxusekit_report()->memory_kib, BOXUSE_UNKNOWN);
}

static void t_the_middle_sample_is_the_memory_at_rest(ctest_t *test) {
    boxuse *use = begin_at(0, stops_none);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, BOXUSE_UNKNOWN);
    sample_mib(use, 50, 0);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 50 * KIB_PER_MIB);
    sample_mib(use, 9, 1);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 10 * KIB_PER_MIB);
    sample_mib(use, 900, 0);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 50 * KIB_PER_MIB);
    sample_mib(use, 50, 0);
    sample_mib(use, 900, 0);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 50 * KIB_PER_MIB);
}

static void t_a_sample_that_cannot_be_read_does_not_count(ctest_t *test) {
    boxuse *use = begin_at(0, stops_none);
    boxusekit_put_group("memory.stat", "anon 7\n");
    boxuse_sample(use);
    boxusekit_put_group("memory.stat", "shmem 7\n");
    boxuse_sample(use);
    boxusekit_refuse("/groups/box/memory.stat", -ENODEV);
    boxuse_sample(use);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, BOXUSE_UNKNOWN);
    boxusekit_put_group("memory.stat", "anon 18446744073709551615\nshmem 1\n");
    boxuse_sample(use);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, BOXUSE_UNKNOWN);
    CHECK_EQ_U64(test, memory_at(1000), BOXUSE_UNKNOWN);
}

static void t_many_samples_keep_the_middle_and_the_highest(ctest_t *test) {
    boxuse *use = begin_at(0, stops_none);
    for (uint32_t minute = 0; minute < BOXUSE_SAMPLES; minute++) {
        sample_mib(use, minute, 0);
    }
    CHECK_EQ_U64(test, use->kept, BOXUSE_SAMPLES);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 31 * KIB_PER_MIB);
    for (uint32_t minute = BOXUSE_SAMPLES; minute < 1000; minute++) {
        sample_mib(use, minute == 501 ? 940 : minute < 900 ? minute : 1, 0);
        CHECK(test, use->kept <= BOXUSE_SAMPLES);
    }
    CHECK_EQ_U64(test, use->kept, 63);
    CHECK_EQ_U64(test, boxusekit_report()->rest_kib, 400 * KIB_PER_MIB);
    CHECK_EQ_U64(test, memory_at(1000), 940 * KIB_PER_MIB);
}

CTEST_SUITE("boxuse_memory",
            {"the_smaller_second_user_has_an_unknown_peak", t_the_smaller_second_user_has_an_unknown_peak},
            {"a_fresh_group_that_took_nothing_used_none", t_a_fresh_group_that_took_nothing_used_none},
            {"the_larger_second_user_has_its_own_peak", t_the_larger_second_user_has_its_own_peak},
            {"a_job_that_only_reads_much_does_not_grow_its_forecast", t_a_job_that_only_reads_much_does_not_grow_its_forecast},
            {"a_job_that_was_stopped_for_memory_keeps_its_peak", t_a_job_that_was_stopped_for_memory_keeps_its_peak},
            {"only_a_stopped_program_counts_as_a_stop", t_only_a_stopped_program_counts_as_a_stop},
            {"a_peak_at_the_limit_needs_the_stops_and_a_sample", t_a_peak_at_the_limit_needs_the_stops_and_a_sample},
            {"a_group_without_a_limit_gives_its_peak", t_a_group_without_a_limit_gives_its_peak},
            {"the_middle_sample_is_the_memory_at_rest", t_the_middle_sample_is_the_memory_at_rest},
            {"a_sample_that_cannot_be_read_does_not_count", t_a_sample_that_cannot_be_read_does_not_count},
            {"many_samples_keep_the_middle_and_the_highest", t_many_samples_keep_the_middle_and_the_highest})
