#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_setup_bench setup_fuzz_bench;
static bool setup_fuzz_ready;

static void posting_setup_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void posting_setup_fuzz_seen(evtest_rc stepped) {
    posting_setup_fuzz_require(stepped != EVTEST_ARG);
}

static void posting_setup_fuzz_seed_people(const uint8_t *data) {
    const char *owners[1] = {"owner@venue-example.test"};
    if ((data[0] & 1u) != 0u) {
        posting_setup_fuzz_seen(posting_setup_bench_add_person(&setup_fuzz_bench, 1u, "Owner", owners[0]));
        posting_setup_fuzz_seen(posting_setup_bench_seed_owners(&setup_fuzz_bench, owners, 1u, 100));
    }
    if ((data[0] & 2u) != 0u) {
        posting_setup_fuzz_seen(posting_setup_bench_add_person(&setup_fuzz_bench, 2u, "Other", "other@venue-example.test"));
    }
    if ((data[0] & 4u) != 0u) {
        posting_setup_fuzz_seen(posting_setup_bench_remove_person(&setup_fuzz_bench, 1u, 200));
    }
}

static void posting_setup_fuzz_check(void) {
    posting_setup_fuzz_require(posting_setup_bench_records_valid(&setup_fuzz_bench));
    posting_setup_fuzz_require(posting_setup_bench_count(&setup_fuzz_bench, EDITORIAL_SETUP_AUDITED) <= 1u);
    posting_setup_fuzz_require(posting_setup_bench_count(&setup_fuzz_bench, EDITORIAL_CALL_REPLY) <= 1u);
    posting_setup_fuzz_require(posting_setup_bench_count(&setup_fuzz_bench, EDITORIAL_SETUP_SHOW_WANTED) <= 1u);
    posting_setup_fuzz_require(posting_setup_owner_count(posting_setup_bench_owners()) <= 4u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    call_request req;
    const unsigned char *tail;
    uint32_t tail_len;
    if (!setup_fuzz_ready) {
        posting_setup_fuzz_require(posting_setup_bench_open(&setup_fuzz_bench));
        setup_fuzz_ready = true;
    }
    if (size < 8u) return 0;
    posting_setup_bench_reset(&setup_fuzz_bench);
    posting_setup_fuzz_seed_people(data);
    tail = data + 8u;
    tail_len = (uint32_t)(size - 8u <= CALL_ARGS_MAX ? size - 8u : CALL_ARGS_MAX);
    memset(&req, 0, sizeof req);
    req.ticket.conn = 1u + data[1];
    req.ticket.person = data[2] % 4u;
    req.ticket.tool = (uint16_t)(data[3] % 26u);
    req.ticket.caller = (uint8_t)(data[4] % 5u);
    req.ticket.reserved = data[5] & 1u;
    req.starts = 100u;
    req.address.system = (data[6] & 1u) != 0u ? 7u : 1u;
    req.address.slot = (uint16_t)((data[7] & 1u) != 0u ? EDITORIAL_SCOPE : 0u);
    req.args_bytes = tail_len;
    posting_setup_fuzz_require(posting_setup_bench_ask_raw(&setup_fuzz_bench, &req, tail, tail_len) != EVTEST_ARG);
    posting_setup_fuzz_check();
    return 0;
}
