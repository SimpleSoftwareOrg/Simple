#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/inflate/inflate.h"
#include "lib/fmt/inflate/tests/inflate_fixtures.h"

enum { STREAM_OUTPUT_BYTES = 40000 };

typedef struct stream_collector {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
    size_t calls;
    size_t largest_chunk;
    size_t refuse_call;
} stream_collector;

static inflate_state stream_first_state;
static inflate_state stream_second_state;
static uint8_t stream_output[STREAM_OUTPUT_BYTES];
static uint8_t stream_other_output[STREAM_OUTPUT_BYTES];

static void stream_collector_reset(stream_collector *collector, uint8_t *bytes, size_t capacity,
                                   size_t refuse_call) {
    collector->bytes = bytes;
    collector->capacity = capacity;
    collector->length = 0;
    collector->calls = 0;
    collector->largest_chunk = 0;
    collector->refuse_call = refuse_call;
}

static bool stream_sink(void *context, const uint8_t *bytes, size_t length) {
    stream_collector *collector = context;
    collector->calls++;
    if (collector->refuse_call != 0 && collector->calls == collector->refuse_call) {
        return false;
    }
    if (collector->length > collector->capacity || length > collector->capacity - collector->length) {
        return false;
    }
    if (length > collector->largest_chunk) {
        collector->largest_chunk = length;
    }
    memcpy(collector->bytes + collector->length, bytes, length);
    collector->length += length;
    return true;
}

static inflate_rc stream_run(inflate_state *state, const uint8_t *input, size_t input_length,
                             stream_collector *collector) {
    inflate_request request = {input, input_length, collector->capacity, stream_sink, collector};
    return inflate_stream(state, &request);
}

static void inflate_test_stored_block_decodes(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_STORED,
                                   sizeof INFLATE_FIXTURE_STORED, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 39);
    CHECK_EQ_MEM(test, collector.bytes, collector.length,
                 "stored block fixture payload 0123456789", 39);
}

static void inflate_test_fixed_huffman_block_decodes(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_FIXED,
                                   sizeof INFLATE_FIXTURE_FIXED, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 73);
    CHECK_EQ_MEM(test, collector.bytes, collector.length,
                 "fixed huffman block fixture payload repeated repeated repeated 0123456789", 73);
}

static void inflate_test_dynamic_huffman_block_decodes(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_DYNAMIC,
                                   sizeof INFLATE_FIXTURE_DYNAMIC, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 450);
    for (size_t index = 0; index < 150; index++) {
        size_t offset = 3u * index;
        uint8_t first = (65u + index % 26u) & 0xFFu;
        uint8_t second = (48u + index % 10u) & 0xFFu;
        uint8_t third = (97u + (index * 7u) % 26u) & 0xFFu;
        CHECK_EQ_U64(test, collector.bytes[offset], first);
        CHECK_EQ_U64(test, collector.bytes[offset + 1u], second);
        CHECK_EQ_U64(test, collector.bytes[offset + 2u], third);
    }
}

static void inflate_test_dynamic_huffman_15_bit_code(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_DYNAMIC_15_BIT,
                                   sizeof INFLATE_FIXTURE_DYNAMIC_15_BIT, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 15);
    CHECK_EQ_MEM(test, collector.bytes, collector.length, "abcdefghijklmno", 15);
}

static void inflate_test_mixed_blocks_decode(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_MIXED,
                                   sizeof INFLATE_FIXTURE_MIXED, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 29);
    CHECK_EQ_MEM(test, collector.bytes, collector.length, "stored data;fixed data;ABCend", 29);
}

static void inflate_test_back_reference_distance_32768(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_DISTANCE_32768,
                                   sizeof INFLATE_FIXTURE_DISTANCE_32768, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 32772);
    CHECK_EQ_MEM(test, collector.bytes, 4, "WXYZ", 4);
    CHECK_EQ_MEM(test, collector.bytes + 32768, 4, "WXYZ", 4);
    CHECK_EQ_U64(test, collector.bytes[4], 'Z');
    CHECK_EQ_U64(test, collector.bytes[32767], 'Z');
}

static void inflate_test_length_258_copies(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_LENGTH_258,
                                   sizeof INFLATE_FIXTURE_LENGTH_258, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 259);
    for (size_t index = 0; index < collector.length; index++) {
        CHECK_EQ_U64(test, collector.bytes[index], 'Q');
    }
}

static void inflate_test_empty_output_is_ok(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_EMPTY,
                                   sizeof INFLATE_FIXTURE_EMPTY, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 0);
    CHECK_EQ_U64(test, collector.calls, 0);
}

static void inflate_test_output_cap_exact_and_one_past(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, 73, 0);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_FIXED,
                                   sizeof INFLATE_FIXTURE_FIXED, &collector);
    CHECK_EQ_I64(test, status, INFLATE_OK);
    CHECK_EQ_U64(test, collector.length, 73);
    stream_collector_reset(&collector, stream_output, 72, 0);
    status = stream_run(&stream_first_state, INFLATE_FIXTURE_FIXED,
                        sizeof INFLATE_FIXTURE_FIXED, &collector);
    CHECK_EQ_I64(test, status, INFLATE_TOO_LONG);
}

static void inflate_test_sink_refusing_second_chunk(ctest_t *test) {
    stream_collector collector;
    stream_collector_reset(&collector, stream_output, sizeof stream_output, 2);
    inflate_rc status = stream_run(&stream_first_state, INFLATE_FIXTURE_DISTANCE_32768,
                                   sizeof INFLATE_FIXTURE_DISTANCE_32768, &collector);
    CHECK_EQ_I64(test, status, INFLATE_SINK_REFUSED);
    CHECK_EQ_U64(test, collector.calls, 2);
    CHECK_EQ_U64(test, collector.length, 32768);
    CHECK_EQ_U64(test, collector.largest_chunk, 32768);
}

static void inflate_test_two_states_give_the_same_bytes(ctest_t *test) {
    stream_collector first_collector;
    stream_collector second_collector;
    stream_collector_reset(&first_collector, stream_output, sizeof stream_output, 0);
    inflate_rc first_status = stream_run(&stream_first_state, INFLATE_FIXTURE_DISTANCE_32768,
                                         sizeof INFLATE_FIXTURE_DISTANCE_32768, &first_collector);
    stream_collector_reset(&second_collector, stream_other_output, sizeof stream_other_output, 0);
    inflate_rc second_status = stream_run(&stream_second_state, INFLATE_FIXTURE_DISTANCE_32768,
                                          sizeof INFLATE_FIXTURE_DISTANCE_32768, &second_collector);
    CHECK_EQ_I64(test, first_status, INFLATE_OK);
    CHECK_EQ_I64(test, second_status, INFLATE_OK);
    CHECK_EQ_U64(test, first_collector.length, second_collector.length);
    CHECK_EQ_MEM(test, first_collector.bytes, first_collector.length,
                 second_collector.bytes, second_collector.length);
}

static void inflate_test_state_size_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(inflate_state), 34016);
    CHECK_EQ_U64(test, sizeof(inflate_huffman), 608);
    CHECK_EQ_U64(test, sizeof(inflate_request), 40);
}

CTEST_SUITE("inflate_stream",
    {"stored_block_decodes", inflate_test_stored_block_decodes},
    {"fixed_huffman_block_decodes", inflate_test_fixed_huffman_block_decodes},
    {"dynamic_huffman_block_decodes", inflate_test_dynamic_huffman_block_decodes},
    {"dynamic_huffman_15_bit_code", inflate_test_dynamic_huffman_15_bit_code},
    {"mixed_blocks_decode", inflate_test_mixed_blocks_decode},
    {"back_reference_distance_32768", inflate_test_back_reference_distance_32768},
    {"length_258_copies", inflate_test_length_258_copies},
    {"empty_output_is_ok", inflate_test_empty_output_is_ok},
    {"output_cap_exact_and_one_past", inflate_test_output_cap_exact_and_one_past},
    {"sink_refusing_second_chunk", inflate_test_sink_refusing_second_chunk},
    {"two_states_give_the_same_bytes", inflate_test_two_states_give_the_same_bytes},
    {"state_size_is_pinned", inflate_test_state_size_is_pinned})
