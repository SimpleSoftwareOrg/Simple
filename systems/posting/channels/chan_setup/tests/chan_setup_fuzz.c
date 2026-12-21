#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static chan_setup_bench chan_fuzz_bench;
static bool chan_fuzz_ready;

static void chan_setup_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void chan_setup_fuzz_seed(const uint8_t *data) {
    const char *owners[1] = {"owner@venue-example.test"};
    if ((data[0] & 1u) != 0u) {
        (void)chan_setup_bench_add_person(&chan_fuzz_bench, 1u, "Owner", owners[0]);
        (void)chan_setup_bench_seed_owners(&chan_fuzz_bench, owners, 1u, 100);
    }
    if ((data[0] & 2u) != 0u) {
        chan_setup_bench_seed_ready_channel(1u, 1u, (data[0] & 4u) != 0u, (data[0] & 8u) != 0u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    call_request req;
    const unsigned char *tail;
    uint32_t tail_len;
    if (!chan_fuzz_ready) {
        chan_setup_fuzz_require(chan_setup_bench_open(&chan_fuzz_bench));
        chan_fuzz_ready = true;
    }
    if (size < 8u) return 0;
    chan_setup_bench_reset(&chan_fuzz_bench);
    chan_setup_fuzz_seed(data);
    tail = data + 8u;
    tail_len = (uint32_t)(size - 8u <= CALL_ARGS_MAX ? size - 8u : CALL_ARGS_MAX);
    memset(&req, 0, sizeof req);
    req.ticket.conn = 1u + data[1];
    req.ticket.person = data[2] % 4u;
    req.ticket.tool = (uint16_t)(data[3] % 6u);
    req.ticket.caller = (uint8_t)(data[4] % 5u);
    req.ticket.reserved = data[5] & 1u;
    req.starts = 100u;
    req.address.system = (data[6] & 1u) != 0u ? 7u : 1u;
    req.address.slot = (uint16_t)((data[7] & 1u) != 0u ? CHANNELS_SCOPE : 0u);
    req.args_bytes = tail_len;
    (void)chan_setup_bench_ask_raw(&chan_fuzz_bench, &req, tail, tail_len);
    chan_setup_fuzz_require(chan_setup_bench_records_valid(&chan_fuzz_bench));
    chan_setup_fuzz_require(chan_setup_bench_count(&chan_fuzz_bench, CHANNELS_SETUP_AUDITED) <= 1u);
    chan_setup_fuzz_require(chan_setup_bench_count(&chan_fuzz_bench, CHANNELS_CALL_REPLY) <= 1u);
    return 0;
}
