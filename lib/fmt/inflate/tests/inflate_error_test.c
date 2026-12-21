#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/inflate/inflate.h"
#include "lib/fmt/inflate/tests/inflate_fixtures.h"

enum { ERROR_OUTPUT_BYTES = 4096 };

typedef struct error_collector {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
} error_collector;

static inflate_state error_state;
static uint8_t error_output[ERROR_OUTPUT_BYTES];

static bool error_sink(void *context, const uint8_t *bytes, size_t length) {
    error_collector *collector = context;
    if (collector->length > collector->capacity || length > collector->capacity - collector->length) {
        return false;
    }
    memcpy(collector->bytes + collector->length, bytes, length);
    collector->length += length;
    return true;
}

static void error_collector_reset(error_collector *collector, size_t capacity) {
    collector->bytes = error_output;
    collector->capacity = capacity;
    collector->length = 0;
}

static inflate_rc error_run(inflate_state *state, const uint8_t *input, size_t input_length,
                            error_collector *collector) {
    inflate_request request = {input, input_length, collector->capacity, error_sink, collector};
    return inflate_stream(state, &request);
}

static void error_expect(ctest_t *test, const uint8_t *input, size_t input_length, inflate_rc expected) {
    error_collector collector;
    error_collector_reset(&collector, sizeof error_output);
    inflate_rc status = error_run(&error_state, input, input_length, &collector);
    CHECK_EQ_I64(test, status, expected);
}

static void inflate_test_result_codes_are_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, INFLATE_OK, 0);
    CHECK_EQ_I64(test, INFLATE_TRUNCATED, 1);
    CHECK_EQ_I64(test, INFLATE_BAD_HEADER, 2);
    CHECK_EQ_I64(test, INFLATE_BAD_BLOCK, 3);
    CHECK_EQ_I64(test, INFLATE_BAD_CODE, 4);
    CHECK_EQ_I64(test, INFLATE_BAD_DISTANCE, 5);
    CHECK_EQ_I64(test, INFLATE_BAD_CHECK, 6);
    CHECK_EQ_I64(test, INFLATE_TOO_LONG, 7);
    CHECK_EQ_I64(test, INFLATE_SINK_REFUSED, 8);
    CHECK_EQ_I64(test, INFLATE_TRAILING, 9);
    CHECK_EQ_I64(test, INFLATE_ARG, 10);
}

static void inflate_test_truncated_prefixes_return_truncated(ctest_t *test) {
    for (size_t cut = 0; cut < sizeof INFLATE_FIXTURE_FIXED; cut++) {
        error_collector collector;
        error_collector_reset(&collector, sizeof error_output);
        inflate_rc status = error_run(&error_state, INFLATE_FIXTURE_FIXED, cut, &collector);
        CHECK_EQ_I64(test, status, INFLATE_TRUNCATED);
    }
    error_expect(test, NULL, 0, INFLATE_TRUNCATED);
}

static void inflate_test_bad_header_variants_return_bad_header(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_BAD_HEADER_CM, sizeof INFLATE_FIXTURE_BAD_HEADER_CM,
                 INFLATE_BAD_HEADER);
    error_expect(test, INFLATE_FIXTURE_BAD_HEADER_CINFO, sizeof INFLATE_FIXTURE_BAD_HEADER_CINFO,
                 INFLATE_BAD_HEADER);
    error_expect(test, INFLATE_FIXTURE_BAD_HEADER_FCHECK, sizeof INFLATE_FIXTURE_BAD_HEADER_FCHECK,
                 INFLATE_BAD_HEADER);
    error_expect(test, INFLATE_FIXTURE_BAD_HEADER_FDICT, sizeof INFLATE_FIXTURE_BAD_HEADER_FDICT,
                 INFLATE_BAD_HEADER);
}

static void inflate_test_bad_blocks_return_bad_block(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_BAD_BLOCK_TYPE, sizeof INFLATE_FIXTURE_BAD_BLOCK_TYPE,
                 INFLATE_BAD_BLOCK);
    error_expect(test, INFLATE_FIXTURE_BAD_BLOCK_STORED, sizeof INFLATE_FIXTURE_BAD_BLOCK_STORED,
                 INFLATE_BAD_BLOCK);
}

static void inflate_test_bad_codes_return_bad_code(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_OVER, sizeof INFLATE_FIXTURE_BAD_CODE_OVER, INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_INCOMPLETE, sizeof INFLATE_FIXTURE_BAD_CODE_INCOMPLETE,
                 INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_MISSING, sizeof INFLATE_FIXTURE_BAD_CODE_MISSING,
                 INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_LITERAL_286, sizeof INFLATE_FIXTURE_BAD_CODE_LITERAL_286,
                 INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_LITERAL_287, sizeof INFLATE_FIXTURE_BAD_CODE_LITERAL_287,
                 INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_DISTANCE_30, sizeof INFLATE_FIXTURE_BAD_CODE_DISTANCE_30,
                 INFLATE_BAD_CODE);
    error_expect(test, INFLATE_FIXTURE_BAD_CODE_DISTANCE_31, sizeof INFLATE_FIXTURE_BAD_CODE_DISTANCE_31,
                 INFLATE_BAD_CODE);
}

static void inflate_test_bad_distance_before_output_start(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_BAD_DISTANCE, sizeof INFLATE_FIXTURE_BAD_DISTANCE, INFLATE_BAD_DISTANCE);
    error_expect(test, INFLATE_FIXTURE_BAD_DISTANCE_SMALL, sizeof INFLATE_FIXTURE_BAD_DISTANCE_SMALL,
                 INFLATE_BAD_DISTANCE);
}

static void inflate_test_bad_check_returns_bad_check(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_BAD_CHECK, sizeof INFLATE_FIXTURE_BAD_CHECK, INFLATE_BAD_CHECK);
}

static void inflate_test_trailing_bytes_return_trailing(ctest_t *test) {
    error_expect(test, INFLATE_FIXTURE_TRAILING, sizeof INFLATE_FIXTURE_TRAILING, INFLATE_TRAILING);
}

static void inflate_test_too_long_returns_too_long(ctest_t *test) {
    error_collector collector;
    error_collector_reset(&collector, 72);
    inflate_rc status = error_run(&error_state, INFLATE_FIXTURE_FIXED, sizeof INFLATE_FIXTURE_FIXED,
                                  &collector);
    CHECK_EQ_I64(test, status, INFLATE_TOO_LONG);
}

static void inflate_test_null_arguments_return_arg(ctest_t *test) {
    error_collector collector;
    error_collector_reset(&collector, sizeof error_output);
    inflate_request request = {INFLATE_FIXTURE_FIXED, sizeof INFLATE_FIXTURE_FIXED, sizeof error_output,
                               error_sink, &collector};
    CHECK_EQ_I64(test, inflate_stream(NULL, &request), INFLATE_ARG);
    CHECK_EQ_I64(test, inflate_stream(&error_state, NULL), INFLATE_ARG);
    inflate_request broken = request;
    broken.sink = NULL;
    CHECK_EQ_I64(test, inflate_stream(&error_state, &broken), INFLATE_ARG);
    broken = request;
    broken.input = NULL;
    broken.input_length = 1;
    CHECK_EQ_I64(test, inflate_stream(&error_state, &broken), INFLATE_ARG);
    broken = request;
    broken.output_limit = 67108865u;
    CHECK_EQ_I64(test, inflate_stream(&error_state, &broken), INFLATE_ARG);
    CHECK_EQ_I64(test, inflate_stream(&error_state, &request), INFLATE_OK);
}

CTEST_SUITE("inflate_error",
    {"result_codes_are_pinned", inflate_test_result_codes_are_pinned},
    {"truncated_prefixes_return_truncated", inflate_test_truncated_prefixes_return_truncated},
    {"bad_header_variants_return_bad_header", inflate_test_bad_header_variants_return_bad_header},
    {"bad_blocks_return_bad_block", inflate_test_bad_blocks_return_bad_block},
    {"bad_codes_return_bad_code", inflate_test_bad_codes_return_bad_code},
    {"bad_distance_before_output_start", inflate_test_bad_distance_before_output_start},
    {"bad_check_returns_bad_check", inflate_test_bad_check_returns_bad_check},
    {"trailing_bytes_return_trailing", inflate_test_trailing_bytes_return_trailing},
    {"too_long_returns_too_long", inflate_test_too_long_returns_too_long},
    {"null_arguments_return_arg", inflate_test_null_arguments_return_arg})
