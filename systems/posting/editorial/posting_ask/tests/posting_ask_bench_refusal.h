#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_BENCH_REFUSAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_TESTS_POSTING_ASK_BENCH_REFUSAL_H

#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/posts/posts.h"

void posting_ask_bench_guard_refusals(const evtest *bench, const posts_state *posts, uint16_t tool);

#endif
