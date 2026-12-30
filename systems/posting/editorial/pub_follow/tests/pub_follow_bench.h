#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_TESTS_PUB_FOLLOW_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FOLLOW_TESTS_PUB_FOLLOW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    PUB_FOLLOW_BENCH_AREA = 131072,
    PUB_FOLLOW_BENCH_STEP = 65536,
    PUB_FOLLOW_BENCH_JOURNAL = 1048576,
    PUB_FOLLOW_BENCH_SCRATCH = 16384,
    PUB_FOLLOW_BENCH_SYSTEM = 7
};

__attribute__((warn_unused_result)) bool pub_follow_bench_open(void);
__attribute__((warn_unused_result)) evtest_rc pub_follow_bench_step(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc pub_follow_bench_fold(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) uint32_t pub_follow_bench_outputs(void);
__attribute__((warn_unused_result)) bool pub_follow_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) publications_book *pub_follow_bench_pubs(void);
__attribute__((warn_unused_result)) posts_state *pub_follow_bench_posts(void);
__attribute__((warn_unused_result)) drafting_state *pub_follow_bench_drafting(void);
__attribute__((warn_unused_result)) posting_content_state *pub_follow_bench_content(void);
__attribute__((warn_unused_result)) pub_follow_state *pub_follow_bench_follow(void);
void pub_follow_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num);
void pub_follow_bench_seed_pub(const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES],
                               const char *remote);
void pub_follow_bench_seed_pub_channel(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                       const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel,
                                       const char *remote);
void pub_follow_bench_seed_pub_rev(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision, const char *remote);
void pub_follow_bench_seed_pub_failed(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                      const uint8_t post_id[EDITORIAL_ID_BYTES], const char *remote);
void pub_follow_bench_seed_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t event_id[EDITORIAL_ID_BYTES],
                                uint32_t revision, uint8_t state);
void pub_follow_bench_move_place(const uint8_t post_id[EDITORIAL_ID_BYTES]);
void pub_follow_bench_seed_draft(const uint8_t event_id[EDITORIAL_ID_BYTES], const char *description);
void pub_follow_bench_set_channel(uint8_t channel, uint16_t flags);

#endif
