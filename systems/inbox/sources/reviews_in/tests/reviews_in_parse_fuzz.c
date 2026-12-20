#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/sources/reviews_in/tests/reviews_in_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static reviews_in_poll snapshot;

static void require_ok(bool holds) {
    if (!holds) abort();
}

static uint16_t pick_status(uint8_t selector) {
    uint8_t choice = (uint8_t)(selector % 6U);
    if (choice == 0) return 200;
    if (choice == 1) return 401;
    if (choice == 2) return 403;
    if (choice == 3) return 404;
    if (choice == 4) return 429;
    return 500;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint16_t status = size == 0 ? 200 : pick_status(data[0]);
    const unsigned char *body = size <= 1 ? (const unsigned char *)"" : data + 1;
    size_t body_len = size <= 1 ? 0 : size - 1;
    bench_answer_spec spec;
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) body_len = OUTCALL_ANSWERED_TAIL_MAX;
    memset(&spec, 0, sizeof spec);
    spec.body = body;
    spec.body_len = (uint32_t)body_len;
    spec.status = status;
    spec.driver_outcome = REVIEWS_IN_DRIVER_ANSWERED;
    require_ok(reviews_in_bench_open());
    if (size > 0 && (data[0] & 0x80U) != 0) require_ok(reviews_in_bench_set_mark(1769900000, 0));
    require_ok(reviews_in_bench_tick(BENCH_BASE_TIME_S));
    require_ok(reviews_in_bench_answer(&spec));
    (void)reviews_in_mark(reviews_in_bench_poll(), NULL, NULL);
    (void)reviews_in_last_counts(reviews_in_bench_poll());
    (void)reviews_in_stopped(reviews_in_bench_poll(), NULL);
    (void)reviews_in_summary(reviews_in_bench_poll());
    memcpy(&snapshot, reviews_in_bench_poll(), sizeof snapshot);
    require_ok(reviews_in_bench_refold());
    require_ok(memcmp(&snapshot, reviews_in_bench_poll(), sizeof snapshot) == 0);
    return 0;
}
