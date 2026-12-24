#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/boxout/tests/boxkit.h"

enum { ROOMY = BOXKIT_DISK_BYTES, SAMPLE_LINES = 20000, SAMPLE_BYTES = 108894, EVEN_BYTES = 65536, DIGITS = 5 };

static char sample[SAMPLE_BYTES + DIGITS + 1];

static size_t write_sample(void) {
    size_t used = 0;
    for (uint32_t line = 1; line <= SAMPLE_LINES; line++) {
        uint32_t unit = 1;
        while (line / unit >= 10u) {
            unit *= 10u;
        }
        for (; unit > 0; unit /= 10u) {
            sample[used++] = (char)('0' + (char)(line / unit % 10u));
        }
        sample[used++] = '\n';
    }
    return used;
}

static void check_digest(ctest_t *test, const char *hex) {
    static const char signs[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES] = {0};
    char text[2 * SHA256_BYTES + 1] = {0};
    CHECK(test, boxout_digest(&boxkit_disk_now()->out, digest));
    for (size_t place = 0; place < SHA256_BYTES; place++) {
        text[2u * place] = signs[digest[place] >> 4];
        text[2u * place + 1u] = signs[digest[place] & 15u];
    }
    CHECK_EQ_STR(test, text, hex);
}

static void put(ctest_t *test, core_str_t output, core_str_t errors) {
    boxkit *kit = boxkit_disk();
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    CHECK_EQ_U64(test, boxout_add(&kit->out, BOXOUT_OUTPUT, output, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxout_add(&kit->out, BOXOUT_ERRORS, errors, 1).code, BOXOUT_OK);
    CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
}

static void t_the_digest_of_the_sample_is_that_of_another_tool(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    CHECK_EQ_U64(test, write_sample(), SAMPLE_BYTES);
    put(test, (core_str_t){sample, SAMPLE_BYTES}, core_str_from_cstr("two warnings\n"));
    check_digest(test, "98fd0152ca512d9e0fa9a31a713460c54b4004e9c158bedb4f5104a858f43c03");
    put(test, (core_str_t){sample, EVEN_BYTES}, none);
    check_digest(test, "29943de12069088e78c168974d0379e76b0ee77bf0a3626ab147ea6afa6d08dc");
    put(test, none, (core_str_t){sample, EVEN_BYTES});
    check_digest(test, "f8284dfef9557cc3f2b38374ba5a4263c33efd31d5730ec9a7500a788ce407a1");
    put(test, none, none);
    check_digest(test, "2298d25e9d6688b06bba312594749a96c10038aecf71a5f5403c6484513b85b9");
}

static void t_no_digest_while_bytes_wait(ctest_t *test) {
    uint8_t digest[SHA256_BYTES] = {0};
    const uint8_t untouched[SHA256_BYTES] = {0};
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        boxkit *kit = boxkit_disk();
        CHECK(test, !boxout_digest(&kit->out, digest));
        CHECK(test, boxkit_begin(ROOMY, ROOMY));
        (void)boxkit_add(stream, 1, 1);
        CHECK(test, !boxout_digest(&kit->out, digest));
        CHECK(test, boxkit_fault(SIMFS_FAULT_TORN_APPEND, 0));
        CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_FAILED);
        CHECK(test, !boxout_digest(&kit->out, digest));
        CHECK_EQ_MEM(test, digest, sizeof digest, untouched, sizeof untouched);
        CHECK_EQ_U64(test, boxout_flush(&kit->out, 1, true), BOXOUT_OK);
        CHECK(test, boxout_digest(&kit->out, digest));
        memset(digest, 0, sizeof digest);
    }
}

static void t_a_byte_moved_from_one_stream_to_the_other_changes_the_digest(ctest_t *test) {
    static const char letters[] = "abcdef";
    uint8_t digests[3][SHA256_BYTES];
    for (size_t moved = 0; moved < 3; moved++) {
        put(test, (core_str_t){letters, 2u + moved}, (core_str_t){&letters[2u + moved], 4u - moved});
        CHECK(test, boxout_digest(&boxkit_disk_now()->out, digests[moved]));
    }
    CHECK(test, memcmp(digests[0], digests[1], SHA256_BYTES) != 0);
    CHECK(test, memcmp(digests[1], digests[2], SHA256_BYTES) != 0);
    CHECK(test, memcmp(digests[0], digests[2], SHA256_BYTES) != 0);
}

static void t_the_digest_comes_from_the_files(ctest_t *test) {
    boxkit *kit = NULL;
    uint8_t digest[SHA256_BYTES];
    put(test, core_str_from_cstr("abc"), core_str_from_cstr("def"));
    kit = boxkit_disk_now();
    CHECK_EQ_U64(test, simfs_remove(&kit->disk, boxkit_name(BOXOUT_OUTPUT)), PORTS_KFS_OK);
    CHECK_EQ_U64(test, simfs_truncate(&kit->disk, boxkit_name(BOXOUT_ERRORS), 0), PORTS_KFS_OK);
    check_digest(test, "2298d25e9d6688b06bba312594749a96c10038aecf71a5f5403c6484513b85b9");
    CHECK(test, boxkit_begin(ROOMY, ROOMY));
    check_digest(test, "2298d25e9d6688b06bba312594749a96c10038aecf71a5f5403c6484513b85b9");
    CHECK(test, boxkit_fault(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_U64(test, simfs_remove(&kit->disk, boxkit_name(BOXOUT_ERRORS)), PORTS_KFS_E_IO);
    CHECK(test, !boxout_digest(&kit->out, digest));
}

CTEST_SUITE("boxout_digest_test", {"the_digest_of_the_sample_is_that_of_another_tool", t_the_digest_of_the_sample_is_that_of_another_tool},
            {"no_digest_while_bytes_wait", t_no_digest_while_bytes_wait},
            {"a_byte_moved_from_one_stream_to_the_other_changes_the_digest",
             t_a_byte_moved_from_one_stream_to_the_other_changes_the_digest},
            {"the_digest_comes_from_the_files", t_the_digest_comes_from_the_files})
