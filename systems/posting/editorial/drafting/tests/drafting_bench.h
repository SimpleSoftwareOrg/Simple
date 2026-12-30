#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_BENCH_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    DRAFTING_BENCH_SYSTEM = 7,
    DRAFTING_BENCH_START_UTC = 1800000000,
    DRAFTING_BENCH_SECOND = 1000000,
    DRAFTING_BENCH_TAKEN_MAX = 128
};

typedef struct drafting_bench_route {
    uint16_t route_id;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind_mask;
    uint8_t enabled;
    uint8_t flags;
    char lang[2];
} drafting_bench_route;

typedef struct drafting_bench_content {
    const char *djs;
    const char *description_en;
    const char *description_bg;
    const char *short_en;
    const char *short_bg;
    const char *dress_en;
    const char *dress_bg;
    uint16_t cut_fields;
} drafting_bench_content;

__attribute__((warn_unused_result)) bool drafting_bench_open(void);
void drafting_bench_set_time(int64_t utc_s);
void drafting_bench_set_time_us(int64_t time_us);
void drafting_bench_set_source(uint64_t source_seq);
void drafting_bench_advance(int64_t seconds);
void drafting_bench_forget(void);
__attribute__((warn_unused_result)) const drafting_state *drafting_bench_state(void);
void drafting_bench_event_id(uint8_t out[16], uint32_t num);
__attribute__((warn_unused_result)) bool drafting_bench_restart(void);
__attribute__((warn_unused_result)) bool drafting_bench_refold(void);

__attribute__((warn_unused_result)) evtest_rc drafting_bench_fold(uint16_t kind, const void *payload, uint32_t len, bool stored);
void drafting_bench_set_fold_only(bool fold_only);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_step(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_deliver(uint16_t kind, const void *payload, uint32_t len);

__attribute__((warn_unused_result)) evtest_rc drafting_bench_enable_channel(uint8_t channel, uint8_t enabled, const char *name);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_set_route(const drafting_bench_route *route);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_set_route_story(uint16_t route_id, uint8_t channel, uint8_t story);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_set_window(uint16_t days_before);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_set_form(const editorial_route_form_set *form);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_set_zone(void);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_describe_channel(const editorial_channel_desc *desc);
__attribute__((warn_unused_result)) draft_form_aim drafting_bench_aim(uint8_t channel, const char lang[2]);
__attribute__((warn_unused_result)) const posting_content_state *drafting_bench_places(void);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_event(const calendar_event_set *event);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_name(const uint8_t event_id[16], const char *name);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_slug(const uint8_t event_id[16], const char *slug);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_remove_event(const uint8_t event_id[16]);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_content(const uint8_t event_id[16], const drafting_bench_content *content);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_tickets(const uint8_t event_id[16], const calendar_ticket_row *rows,
                                                                         uint8_t count, uint8_t cut);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_put_images(const uint8_t event_id[16], const calendar_image_row *rows,
                                                                        uint8_t count, uint8_t cut);
__attribute__((warn_unused_result)) evtest_rc drafting_bench_tick(uint32_t at_s);

typedef struct drafting_bench_draft_view {
    editorial_draft_wanted req;
    const char *text;
    uint32_t text_len;
    uint32_t reserved;
} drafting_bench_draft_view;

__attribute__((warn_unused_result)) uint32_t drafting_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t drafting_bench_total(void);
__attribute__((warn_unused_result)) const unsigned char *drafting_bench_record(uint16_t kind, uint32_t nth, uint32_t *len);
__attribute__((warn_unused_result)) bool drafting_bench_read_draft(uint16_t kind, uint32_t nth, drafting_bench_draft_view *view);
__attribute__((warn_unused_result)) bool drafting_bench_fold_emitted_drafts(void);

#endif
