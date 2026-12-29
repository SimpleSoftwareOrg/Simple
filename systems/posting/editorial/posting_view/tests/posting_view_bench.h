#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_VIEW_BENCH_AREA = 262144,
    POSTING_VIEW_BENCH_JOURNAL = 524288,
    POSTING_VIEW_BENCH_STEP = 131072,
    POSTING_VIEW_BENCH_TEXT_MAX = 32768
};

static const int64_t POSTING_VIEW_BENCH_BASE_US = 1800000000000000;

typedef struct posting_view_bench_post_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t state;
    uint8_t reserved[2];
    const char *text;
    int64_t stamp_us;
    int64_t event_start_utc;
} posting_view_bench_post_spec;

typedef struct posting_view_bench_pub_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t state;
    uint8_t reason;
    uint8_t reserved;
    int64_t stamp_us;
    const char *url;
} posting_view_bench_pub_spec;

typedef struct posting_view_bench {
    evtest_kit kit;
    char rendered[POSTING_VIEW_BENCH_TEXT_MAX];
    size_t rendered_len;
    uint8_t is_error;
    uint8_t reserved[7];
} posting_view_bench;

__attribute__((warn_unused_result)) bool posting_view_bench_open(posting_view_bench *bench);
void posting_view_bench_reset_facts(posting_view_bench *bench);
__attribute__((warn_unused_result)) posts_state *posting_view_bench_posts(void);
__attribute__((warn_unused_result)) publications_book *posting_view_bench_pubs(void);
__attribute__((warn_unused_result)) drafting_state *posting_view_bench_drafting(void);
__attribute__((warn_unused_result)) posting_alerts_state *posting_view_bench_alerts(void);
__attribute__((warn_unused_result)) pub_marks_state *posting_view_bench_marks(void);
__attribute__((warn_unused_result)) pub_follow_state *posting_view_bench_follow(void);
__attribute__((warn_unused_result)) posting_content_state *posting_view_bench_content(void);
__attribute__((warn_unused_result)) rules_state *posting_view_bench_rules(void);
__attribute__((warn_unused_result)) week_batch_state *posting_view_bench_week_batch(void);
__attribute__((warn_unused_result)) schedule_state *posting_view_bench_schedule(void);

void posting_view_bench_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t num);
void posting_view_bench_hex(const uint8_t *bytes, size_t len, char *out);
void posting_view_bench_seed_post(const posting_view_bench_post_spec *spec);
void posting_view_bench_seed_pub(const posting_view_bench_pub_spec *spec);
void posting_view_bench_seed_cut(const uint8_t event_id[EDITORIAL_ID_BYTES], uint16_t cut_mask);

__attribute__((warn_unused_result)) bool posting_view_bench_seed_owner(uint32_t person, const char *email);
__attribute__((warn_unused_result)) bool posting_view_bench_fold_summary(posting_view_bench *bench, const mail_waiting_for_posting *summary);
__attribute__((warn_unused_result)) const posting_facts_state *posting_view_bench_state(void);
__attribute__((warn_unused_result)) evtest_rc posting_view_bench_render(posting_view_bench *bench, const editorial_posting_answered *answer,
                                                                        const void *tail, uint32_t tail_len);
__attribute__((warn_unused_result)) uint32_t posting_view_bench_count(const posting_view_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool posting_view_bench_blob(const posting_view_bench *bench, const unsigned char **bytes, uint32_t *len);
__attribute__((warn_unused_result)) bool posting_view_bench_records_valid(const posting_view_bench *bench);

#endif
