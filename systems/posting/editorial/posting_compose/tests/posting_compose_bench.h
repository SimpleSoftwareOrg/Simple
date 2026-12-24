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

bool posting_compose_bench_open(void);
posts_state *posting_compose_bench_posts(void);
rules_state *posting_compose_bench_rules(void);
posting_content_state *posting_compose_bench_content(void);
void posting_compose_bench_channel(uint8_t channel, uint16_t text_max_chars, uint8_t enabled);
publications_book *posting_compose_bench_publications(void);
void posting_compose_bench_base(const char *folder);
bool posting_compose_bench_picture(editorial_post_images_set *change, posting_pictures_image *row);
evtest_rc posting_compose_bench_submit(const posting_compose_bench_call *call);
evtest_rc posting_compose_bench_ask(const char *args);
uint32_t posting_compose_bench_count(uint16_t kind);
uint32_t posting_compose_bench_total(void);
bool posting_compose_bench_reply(char out[POSTING_COMPOSE_BENCH_REPLY_BYTES], uint8_t *is_error);
uint32_t posting_compose_bench_reply_overflow(void);
bool posting_compose_bench_audit(editorial_posting_audited *out);
bool posting_compose_bench_wanted(posting_compose_bench_draft *out);
bool posting_compose_bench_keep(void);

#endif
