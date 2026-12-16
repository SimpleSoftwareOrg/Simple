#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/tests/forward_body.h"

static void t_a_body_without_a_flip_is_rewritten_and_read_by_both_builds(ctest_t *test) {
    static const uint8_t plain[] = {0x01};
    CHECK_EQ_U64(test, forward_body_run(plain, sizeof plain), FORWARD_READ_BY_NEWER);
}

static void t_a_body_with_another_start_number_reads_back(ctest_t *test) {
    static const uint8_t start_of_one[] = {0x01, 0x08, 0x00, 0x03};
    CHECK_EQ_U64(test, forward_body_run(start_of_one, sizeof start_of_one), FORWARD_READ_BACK);
}

static void t_the_input_that_failed_in_ci_reads_back(ctest_t *test) {
    static const uint8_t input[] = {0x01, 0xa8, 0xa8, 0x03, 0xff, 0x20, 0x01, 0x24};
    CHECK_EQ_U64(test, forward_body_run(input, sizeof input), FORWARD_READ_BACK);
}

static void t_a_body_with_a_broken_name_is_refused(ctest_t *test) {
    static const uint8_t input[] = {0x01, 0x10, 0x00, 0x01};
    CHECK_EQ_U64(test, forward_body_run(input, sizeof input), FORWARD_REFUSED);
}

static void t_a_body_with_start_number_zero_is_refused(ctest_t *test) {
    static const uint8_t input[] = {0x01, 0x08, 0x00, 0x02};
    CHECK_EQ_U64(test, forward_body_run(input, sizeof input), FORWARD_REFUSED);
}

static void t_a_body_in_the_file_reads_back(ctest_t *test) {
    static const uint8_t alone[] = {0x03};
    static const uint8_t with_known_records[] = {0x07};
    static const uint8_t start_of_one[] = {0x07, 0x08, 0x00, 0x03};
    CHECK_EQ_U64(test, forward_body_run(alone, sizeof alone), FORWARD_READ_BY_NEWER);
    CHECK_EQ_U64(test, forward_body_run(with_known_records, sizeof with_known_records), FORWARD_READ_BY_NEWER);
    CHECK_EQ_U64(test, forward_body_run(start_of_one, sizeof start_of_one), FORWARD_READ_BACK);
}

static void t_a_waiting_record_of_the_newer_build_stops_the_older_one(ctest_t *test) {
    static const uint8_t newer_system[] = {0x0b};
    static const uint8_t newer_kind[] = {0x13};
    CHECK_EQ_U64(test, forward_body_run(newer_system, sizeof newer_system), FORWARD_DROPPED);
    CHECK_EQ_U64(test, forward_body_run(newer_kind, sizeof newer_kind), FORWARD_DROPPED);
}

CTEST_SUITE("evlink_forward_body",
            {"a_body_without_a_flip_is_rewritten_and_read_by_both_builds",
             t_a_body_without_a_flip_is_rewritten_and_read_by_both_builds},
            {"a_body_with_another_start_number_reads_back", t_a_body_with_another_start_number_reads_back},
            {"the_input_that_failed_in_ci_reads_back", t_the_input_that_failed_in_ci_reads_back},
            {"a_body_with_a_broken_name_is_refused", t_a_body_with_a_broken_name_is_refused},
            {"a_body_with_start_number_zero_is_refused", t_a_body_with_start_number_zero_is_refused},
            {"a_body_in_the_file_reads_back", t_a_body_in_the_file_reads_back},
            {"a_waiting_record_of_the_newer_build_stops_the_older_one",
             t_a_waiting_record_of_the_newer_build_stops_the_older_one})
