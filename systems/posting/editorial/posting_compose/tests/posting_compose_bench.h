#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_TESTS_POSTING_COMPOSE_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_TESTS_POSTING_COMPOSE_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_COMPOSE_BENCH_EDITOR = 5,
    POSTING_COMPOSE_BENCH_READER = 6,
    POSTING_COMPOSE_BENCH_REPLY_BYTES = 24576
};

typedef struct posting_compose_bench_call {
    core_str_t args;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
} posting_compose_bench_call;

typedef struct posting_compose_bench_draft {
    editorial_draft_wanted wanted;
    core_str_t text;
} posting_compose_bench_draft;

__attribute__((warn_unused_result)) bool posting_compose_bench_open(void);
__attribute__((warn_unused_result)) posts_state *posting_compose_bench_posts(void);
__attribute__((warn_unused_result)) rules_state *posting_compose_bench_rules(void);
__attribute__((warn_unused_result)) posting_content_state *posting_compose_bench_content(void);
void posting_compose_bench_channel(uint8_t channel, uint16_t text_max_chars, uint8_t enabled);
__attribute__((warn_unused_result)) publications_book *posting_compose_bench_publications(void);
void posting_compose_bench_base(const char *folder);
__attribute__((warn_unused_result)) bool posting_compose_bench_picture(editorial_post_images_set *change, posting_pictures_image *row);
__attribute__((warn_unused_result)) evtest_rc posting_compose_bench_submit(const posting_compose_bench_call *call);
__attribute__((warn_unused_result)) evtest_rc posting_compose_bench_ask(const char *args);
__attribute__((warn_unused_result)) uint32_t posting_compose_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t posting_compose_bench_total(void);
__attribute__((warn_unused_result)) bool posting_compose_bench_reply(char out[POSTING_COMPOSE_BENCH_REPLY_BYTES], uint8_t *is_error);
__attribute__((warn_unused_result)) uint32_t posting_compose_bench_reply_overflow(void);
__attribute__((warn_unused_result)) bool posting_compose_bench_audit(editorial_posting_audited *out);
__attribute__((warn_unused_result)) bool posting_compose_bench_wanted(posting_compose_bench_draft *out);
__attribute__((warn_unused_result)) bool posting_compose_bench_keep(void);

#endif
