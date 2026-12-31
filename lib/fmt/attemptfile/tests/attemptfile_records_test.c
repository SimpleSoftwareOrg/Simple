#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/attemptfile/tests/attemptkit.h"

enum { HEX_BYTES = 65, RECORD_PLACE = 4, SEQ_PLACE = 8, CLUSTER_PLACE = 16, EPOCH_PLACE = 20, CAUSE_PLACE = 24 };

static attemptkit_records sample;
static attemptkit_records seen;
static attemptkit_file file;
static attemptkit_file again;

static const attemptfile_key smallest = {1, 1, 1};
static const attemptfile_key largest = {UINT64_MAX, UINT32_MAX, UINT32_MAX};

static void expect_name(ctest_t *test, const attemptfile_key *key, attemptfile_kind kind, const char *want) {
    char name[ATTEMPTFILE_NAME_BYTES];
    attemptfile_key back = {0};
    attemptfile_kind back_kind = ATTEMPTFILE_NONE;
    CHECK(test, attemptfile_name_write(name, key, kind));
    CHECK_EQ_STR(test, name, want);
    CHECK(test, attemptfile_name_read(core_str_from_cstr(want), &back, &back_kind));
    CHECK(test, memcmp(&back, key, sizeof back) == 0);
    CHECK_EQ_I64(test, back_kind, kind);
}

static void t_every_record_and_name_reads_back_equal(ctest_t *test) {
    const attemptfile_key key = {48213, 3, 2};
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        attemptkit_sample(&sample);
        CHECK(test, attemptkit_write(&file, &sample, record));
        CHECK(test, attemptkit_read(&file, &seen, record));
        CHECK(test, attemptkit_write(&again, &seen, record));
        CHECK(test, memcmp(&file, &again, sizeof file) == 0);
    }
    CHECK(test, attemptkit_read(&file, &seen, ATTEMPTKIT_CLOSED));
    CHECK(test, memcmp(&seen.closed, &sample.closed, sizeof seen.closed) == 0);
    expect_name(test, &key, ATTEMPTFILE_SPEC, "c3-e2-a48213.spec");
    expect_name(test, &smallest, ATTEMPTFILE_END, "c1-e1-a1.end");
    expect_name(test, &largest, ATTEMPTFILE_STARTED, "c4294967295-e4294967295-a18446744073709551615.started");
    CHECK_EQ_U64(test, strlen("c4294967295-e4294967295-a18446744073709551615.started") + 1u, ATTEMPTFILE_NAME_BYTES);
}

static bool goes_there_and_back(uint32_t record) {
    return attemptkit_write(&file, &sample, record) && attemptkit_read(&file, &seen, record);
}

static void t_each_field_reads_back_equal(ctest_t *test) {
    attemptkit_sample(&sample);
    CHECK(test, goes_there_and_back(ATTEMPTKIT_SPEC));
    CHECK(test, memcmp(&seen.spec, &sample.spec, sizeof seen.spec) == 0);
    CHECK(test, goes_there_and_back(ATTEMPTKIT_STARTED));
    CHECK(test, memcmp(&seen.started, &sample.started, sizeof seen.started) == 0);
    for (uint32_t cause = ATTEMPTFILE_CAUSE_EXIT; cause <= ATTEMPTFILE_CAUSE_LOST; cause++) {
        sample.end.cause = cause;
        CHECK(test, goes_there_and_back(ATTEMPTKIT_END));
        CHECK(test, memcmp(&seen.end, &sample.end, sizeof seen.end) == 0);
    }
}

static void t_the_bytes_of_each_record_are_fixed(ctest_t *test) {
    static const char digits[] = "0123456789abcdef";
    static const char *const sums[ATTEMPTKIT_RECORDS] = {
        "dfde87dfb67a496b87e19a6db7ba96f743b8353cf1f17b4703c92e6193952bf3",
        "0b1088e2e2624b63fe20c43f4fe3f7896011bd7c27eba9a8fee0fb1e302b2f1b",
        "1b612247503e4e99eaafb69f2b3afc69ea0fd743d01bf9ee5b3b158be7954a66",
        "c09b833fe420455bdd729ef75d49f1543755fabb61c10a2abe8a39c8bb0de7b8",
    };
    attemptkit_sample(&sample);
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        char hex[HEX_BYTES] = {0};
        CHECK(test, attemptkit_write(&file, &sample, record));
        for (size_t place = 0; place < ATTEMPTFILE_DIGEST_BYTES; place++) {
            uint8_t byte = file.bytes[file.len - ATTEMPTFILE_DIGEST_BYTES + place];
            hex[2u * place] = digits[byte >> 4];
            hex[2u * place + 1u] = digits[byte & 15u];
        }
        CHECK_EQ_STR(test, hex, sums[record]);
    }
}

static void t_one_changed_byte_is_refused(ctest_t *test) {
    attemptkit_sample(&sample);
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        uint32_t taken = 0;
        CHECK(test, attemptkit_write(&file, &sample, record));
        for (size_t place = 0; place < file.len; place++) {
            uint8_t before = file.bytes[place];
            file.bytes[place] = before ^ (uint8_t)(1u << place % 8u);
            taken += attemptkit_read(&file, &seen, record) || !attemptkit_zeros(&seen, record) ? 1u : 0u;
            file.bytes[place] = before;
        }
        CHECK_EQ_U64(test, taken, 0);
        CHECK(test, attemptkit_read(&file, &seen, record));
    }
}

static void t_another_length_is_refused(ctest_t *test) {
    attemptkit_sample(&sample);
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        const size_t lengths[] = {0, ATTEMPTFILE_DIGEST_BYTES, attemptkit_length(record) - 1u, attemptkit_length(record) + 1u};
        CHECK(test, attemptkit_write(&file, &sample, record));
        for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
            file.len = lengths[index];
            memset(&seen, 0xA5, sizeof seen);
            CHECK(test, !attemptkit_read(&file, &seen, record));
            CHECK(test, attemptkit_zeros(&seen, record));
        }
    }
}

static bool changed_is_refused(uint32_t record, size_t place, uint8_t value) {
    if (!attemptkit_write(&file, &sample, record)) {
        return false;
    }
    file.bytes[place] = value;
    return attemptkit_seal(&file) && !attemptkit_read(&file, &seen, record) && attemptkit_zeros(&seen, record);
}

static void t_a_bad_value_with_a_right_checksum_is_refused(ctest_t *test) {
    attemptkit_sample(&sample);
    sample.spec.key = sample.started.key = sample.end.key = smallest;
    for (uint32_t record = 0; record < ATTEMPTKIT_CLOSED; record++) {
        CHECK(test, changed_is_refused(record, SEQ_PLACE, 0));
        CHECK(test, changed_is_refused(record, CLUSTER_PLACE, 0));
        CHECK(test, changed_is_refused(record, EPOCH_PLACE, 0));
    }
    CHECK(test, changed_is_refused(ATTEMPTKIT_END, CAUSE_PLACE, 0));
    CHECK(test, changed_is_refused(ATTEMPTKIT_END, CAUSE_PLACE, ATTEMPTFILE_CAUSE_LOST + 1));
}

static void t_another_version_or_record_with_a_right_checksum_is_refused(ctest_t *test) {
    attemptkit_sample(&sample);
    for (uint32_t record = 0; record < ATTEMPTKIT_RECORDS; record++) {
        CHECK(test, changed_is_refused(record, 0, 0));
        CHECK(test, changed_is_refused(record, 0, 2));
        CHECK(test, changed_is_refused(record, RECORD_PLACE, 5));
    }
}

static void t_a_bad_value_is_not_written(ctest_t *test) {
    static const attemptfile_key bad[] = {{0, 1, 1}, {1, 0, 1}, {1, 1, 0}};
    char name[ATTEMPTFILE_NAME_BYTES];
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        attemptkit_sample(&sample);
        sample.spec.key = sample.started.key = sample.end.key = bad[index];
        CHECK(test, !attemptkit_write(&file, &sample, ATTEMPTKIT_SPEC));
        CHECK(test, !attemptkit_write(&file, &sample, ATTEMPTKIT_STARTED));
        CHECK(test, !attemptkit_write(&file, &sample, ATTEMPTKIT_END));
        CHECK(test, !attemptfile_name_write(name, &bad[index], ATTEMPTFILE_SPEC));
    }
    CHECK(test, !attemptfile_name_write(name, &smallest, ATTEMPTFILE_NONE));
    attemptkit_sample(&sample);
    sample.end.cause = ATTEMPTFILE_CAUSE_NONE;
    CHECK(test, !attemptkit_write(&file, &sample, ATTEMPTKIT_END));
    sample.end.cause = ATTEMPTFILE_CAUSE_LOST + 1;
    CHECK(test, !attemptkit_write(&file, &sample, ATTEMPTKIT_END));
}

static void t_another_name_is_refused(ctest_t *test) {
    static const char *const names[] = {
        "", "closed", "starts", "c1-e1-a1", "c1-e1-a1.", "c1-e1-a1.specs", "c1-e1-a1.END", "xc1-e1-a1.end", "c0-e1-a1.end", "c1-e0-a1.end",
        "c1-e1-a0.end", "c01-e1-a1.end", "c1-e1-a01.end", "c-e1-a1.end", "c1-e1-a.end", "c1-e1-a-1.end", "c1-a1-e1.end", "c1 -e1-a1.end",
        "c4294967296-e1-a1.end", "c1-e4294967296-a1.end", "c1-e1-a18446744073709551616.end", "c1-e1-a1.end.end", "c1-e1-a1-a1.end",
    };
    const attemptfile_key keep = {48213, 3, 2};
    attemptfile_key key = keep;
    attemptfile_kind kind = ATTEMPTFILE_STARTED;
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK_EQ_STR(test, attemptfile_name_read(core_str_from_cstr(names[index]), &key, &kind) ? names[index] : "refused", "refused");
        CHECK(test, memcmp(&key, &keep, sizeof key) == 0);
        CHECK_EQ_I64(test, kind, ATTEMPTFILE_STARTED);
    }
}

CTEST_SUITE("attemptfile_records",
            {"every_record_and_name_reads_back_equal", t_every_record_and_name_reads_back_equal},
            {"each_field_reads_back_equal", t_each_field_reads_back_equal},
            {"the_bytes_of_each_record_are_fixed", t_the_bytes_of_each_record_are_fixed},
            {"one_changed_byte_is_refused", t_one_changed_byte_is_refused},
            {"another_length_is_refused", t_another_length_is_refused},
            {"a_bad_value_with_a_right_checksum_is_refused", t_a_bad_value_with_a_right_checksum_is_refused},
            {"another_version_or_record_with_a_right_checksum_is_refused", t_another_version_or_record_with_a_right_checksum_is_refused},
            {"a_bad_value_is_not_written", t_a_bad_value_is_not_written},
            {"another_name_is_refused", t_another_name_is_refused})
