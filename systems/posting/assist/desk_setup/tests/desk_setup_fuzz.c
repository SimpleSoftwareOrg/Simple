#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static desk_setup_bench desk_fuzz_bench;
static bool desk_fuzz_ready;

static void desk_setup_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void desk_setup_fuzz_build(const uint8_t *data, uint32_t tail_len, call_request *req) {
    memset(req, 0, sizeof *req);
    req->ticket.conn = 1u + data[1];
    req->ticket.person = data[2] % 4u;
    req->ticket.tool = (uint16_t)(data[3] % 12u);
    req->ticket.caller = (uint8_t)(data[4] % 5u);
    req->ticket.reserved = data[5] & 1u;
    req->starts = 100u;
    req->address.system = (data[6] & 1u) != 0u ? 7u : 1u;
    req->address.slot = (uint16_t)((data[7] & 1u) != 0u ? ASSIST_SCOPE : 0u);
    req->args_bytes = tail_len;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *owners[1] = {"owner@venue-example.test"};
    call_request req;
    uint32_t tail_len;
    if (!desk_fuzz_ready) {
        desk_setup_fuzz_require(desk_setup_bench_open(&desk_fuzz_bench));
        desk_fuzz_ready = true;
    }
    if (size < 8u) return 0;
    desk_setup_bench_reset(&desk_fuzz_bench);
    if ((data[0] & 1u) != 0u) {
        (void)desk_setup_bench_add_person(&desk_fuzz_bench, 1u, "Owner", owners[0]);
        (void)desk_setup_bench_seed_owners(&desk_fuzz_bench, owners, 1u, 100);
    }
    tail_len = (uint32_t)(size - 8u <= CALL_ARGS_MAX ? size - 8u : CALL_ARGS_MAX);
    desk_setup_fuzz_build(data, tail_len, &req);
    (void)desk_setup_bench_ask_raw(&desk_fuzz_bench, &req, data + 8u, tail_len);
    desk_setup_fuzz_require(desk_setup_bench_records_valid(&desk_fuzz_bench));
    desk_setup_fuzz_require(desk_setup_bench_count(&desk_fuzz_bench, ASSIST_SETUP_AUDITED) <= 1u);
    desk_setup_fuzz_require(desk_setup_bench_count(&desk_fuzz_bench, ASSIST_CALL_REPLY) <= 1u);
    return 0;
}
