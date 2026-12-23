#include <errno.h>

#include "apps/factory/relay/tests/factory_relay_kit.h"
#include "ctest/ctest.h"

static unsigned char sample_up[FACTORY_RELAY_BUF_BYTES + 1];
static unsigned char sample_down[FACTORY_RELAY_BUF_BYTES + 1];

static void fill_samples(size_t length) {
    for (size_t index = 0u; index < length; index++) {
        sample_up[index] = (unsigned char)((index * 37u + 11u) & 255u);
        sample_down[index] = (unsigned char)((index * 53u + 7u) & 255u);
    }
}

static factory_relay_kit_state *pump_begin(size_t up_len, size_t down_len) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    state->pump_mode = true;
    fill_samples(up_len > down_len ? up_len : down_len);
    factory_relay_kit_fill(&state->client_end, sample_up, up_len);
    factory_relay_kit_fill(&state->unix_end, sample_down, down_len);
    return state;
}

static void pump_one_byte_writes(ctest_t *test) {
    factory_relay_kit_state *state = pump_begin(120u, 95u);
    state->unix_end.write_chunk = 1u;
    state->client_end.write_chunk = 1u;
    CHECK(test, factory_relay_pump(&state->world, 10, state->unix_fd));
    CHECK_EQ_MEM(test, state->unix_end.output, state->unix_end.output_len, sample_up, 120u);
    CHECK_EQ_MEM(test, state->client_end.output, state->client_end.output_len, sample_down, 95u);
    CHECK(test, !state->client_end.recv_while_pending);
    CHECK(test, !state->unix_end.recv_while_pending);
    CHECK_EQ_U64(test, state->unix_end.finish_count, 1u);
    CHECK_EQ_U64(test, state->client_end.finish_count, 1u);
    CHECK_EQ_I64(test, state->last_wait_timeout, -1);
}

static void pump_eintr_and_eagain(ctest_t *test) {
    factory_relay_kit_state *state = pump_begin(400u, 300u);
    state->wait_eintr = 2u;
    state->wait_zero = 1u;
    state->client_end.read_eintr = 2u;
    state->client_end.read_eagain = 2u;
    state->unix_end.read_eintr = 2u;
    state->unix_end.read_eagain = 2u;
    state->unix_end.write_eintr = 2u;
    state->unix_end.write_eagain = 2u;
    state->unix_end.write_zero = 1u;
    state->client_end.write_eintr = 2u;
    state->client_end.write_eagain = 2u;
    state->client_end.write_zero = 1u;
    state->unix_end.write_chunk = 17u;
    state->client_end.write_chunk = 13u;
    CHECK(test, factory_relay_pump(&state->world, 10, state->unix_fd));
    CHECK_EQ_MEM(test, state->unix_end.output, state->unix_end.output_len, sample_up, 400u);
    CHECK_EQ_MEM(test, state->client_end.output, state->client_end.output_len, sample_down, 300u);
    CHECK(test, !state->client_end.recv_while_pending);
    CHECK(test, !state->unix_end.recv_while_pending);
}

static void pump_half_close_client_first(ctest_t *test) {
    factory_relay_kit_state *state = pump_begin(12u, 500u);
    state->unix_end.read_chunk = 50u;
    CHECK(test, factory_relay_pump(&state->world, 10, state->unix_fd));
    CHECK_EQ_MEM(test, state->unix_end.output, state->unix_end.output_len, sample_up, 12u);
    CHECK_EQ_MEM(test, state->client_end.output, state->client_end.output_len, sample_down, 500u);
    CHECK_EQ_U64(test, state->unix_end.finish_count, 1u);
    CHECK_EQ_U64(test, state->client_end.finish_count, 1u);
}

static void pump_half_close_unix_first(ctest_t *test) {
    factory_relay_kit_state *state = pump_begin(500u, 12u);
    state->client_end.read_chunk = 50u;
    CHECK(test, factory_relay_pump(&state->world, 10, state->unix_fd));
    CHECK_EQ_MEM(test, state->unix_end.output, state->unix_end.output_len, sample_up, 500u);
    CHECK_EQ_MEM(test, state->client_end.output, state->client_end.output_len, sample_down, 12u);
    CHECK_EQ_U64(test, state->unix_end.finish_count, 1u);
    CHECK_EQ_U64(test, state->client_end.finish_count, 1u);
}

static void pump_error_ends_both(ctest_t *test) {
    for (int mode = 0; mode < 5; mode++) {
        factory_relay_kit_state *state = pump_begin(100u, 100u);
        if (mode == 0) {
            state->client_end.read_error = -(int64_t)ECONNRESET;
        } else if (mode == 1) {
            state->unix_end.read_error = -(int64_t)ECONNRESET;
        } else if (mode == 2) {
            state->client_end.write_error = -(int64_t)EPIPE;
        } else if (mode == 3) {
            state->unix_end.write_error = -(int64_t)EPIPE;
        } else {
            state->wait_error = -(int64_t)EINVAL;
        }
        CHECK(test, !factory_relay_pump(&state->world, 10, state->unix_fd));
        CHECK_EQ_U64(test, state->client_end.finish_count, 0u);
        CHECK_EQ_U64(test, state->unix_end.finish_count, 0u);
    }
}

static void pump_exact_buffer_sizes(ctest_t *test) {
    factory_relay_kit_state *exact = pump_begin(16384u, 16384u);
    CHECK(test, factory_relay_pump(&exact->world, 10, exact->unix_fd));
    CHECK_EQ_MEM(test, exact->unix_end.output, exact->unix_end.output_len, sample_up, 16384u);
    CHECK_EQ_MEM(test, exact->client_end.output, exact->client_end.output_len, sample_down, 16384u);
    factory_relay_kit_state *over = pump_begin(16385u, 16385u);
    CHECK(test, factory_relay_pump(&over->world, 10, over->unix_fd));
    CHECK_EQ_MEM(test, over->unix_end.output, over->unix_end.output_len, sample_up, 16385u);
    CHECK_EQ_MEM(test, over->client_end.output, over->client_end.output_len, sample_down, 16385u);
}

CTEST_SUITE("factory_relay_pump",
            {"one_byte_writes", pump_one_byte_writes},
            {"eintr_and_eagain", pump_eintr_and_eagain},
            {"half_close_client_first", pump_half_close_client_first},
            {"half_close_unix_first", pump_half_close_unix_first},
            {"error_ends_both", pump_error_ends_both},
            {"exact_buffer_sizes", pump_exact_buffer_sizes})
