#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_E2E_HELPERS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_E2E_HELPERS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/system/tests/posting_bench.h"

enum { E2E_PLAIN_RULES = 40 };

typedef struct e2e_post_spec {
    uint32_t num;
    uint8_t channel;
    uint8_t mode;
    uint8_t has_image;
    uint8_t image_count;
    const char *text;
    const char *variant;
    const char *const *variants;
    int64_t due_utc;
    uint32_t event_num;
    uint32_t event_after_s;
} e2e_post_spec;

typedef struct e2e_chan_spec {
    uint8_t channel;
    uint8_t mode;
    uint8_t outcome_class;
    uint8_t service;
    uint16_t flags;
    uint8_t image_max;
    uint8_t image_min;
    const char *name;
    uint8_t is_off;
    uint8_t reserved[7];
} e2e_chan_spec;

typedef struct e2e_image_spec {
    const char *variant;
    const char *url;
} e2e_image_spec;

typedef struct e2e_answer_spec {
    uint16_t status;
    uint8_t outcome;
    uint8_t exchanged;
    uint32_t reserved;
    const char *body;
} e2e_answer_spec;

__attribute__((warn_unused_result)) bool e2e_open(posting_bench *bench);
__attribute__((warn_unused_result)) evstep_rc e2e_set_channel(posting_bench *bench, const e2e_chan_spec *spec);
__attribute__((warn_unused_result)) evstep_rc e2e_plain_rule(posting_bench *bench, uint8_t channel, uint8_t enabled);
__attribute__((warn_unused_result)) evstep_rc e2e_set_route_id(posting_bench *bench, uint8_t channel, uint8_t kind, const char *value);
__attribute__((warn_unused_result)) evstep_rc e2e_set_image_base(posting_bench *bench, const char *base_url);
__attribute__((warn_unused_result)) evstep_rc e2e_set_image_prefix(posting_bench *bench, uint8_t channel, const char *prefix);
__attribute__((warn_unused_result)) evstep_rc e2e_set_route(posting_bench *bench, uint16_t route_id, uint8_t channel, const char *lang);
__attribute__((warn_unused_result)) evstep_rc e2e_set_route_story(posting_bench *bench, uint16_t route_id, uint8_t channel, uint8_t story);
__attribute__((warn_unused_result)) evstep_rc e2e_set_switch(posting_bench *bench, uint8_t channel, uint8_t enabled);
__attribute__((warn_unused_result)) evstep_rc e2e_seed_event_image(posting_bench *bench, uint32_t num, const char *variant, const char *url);
__attribute__((warn_unused_result)) evstep_rc e2e_seed_event_images(posting_bench *bench, uint32_t num, const e2e_image_spec *rows, uint8_t count);
__attribute__((warn_unused_result)) evstep_rc e2e_send_draft(posting_bench *bench, const e2e_post_spec *spec);
__attribute__((warn_unused_result)) evstep_rc e2e_schedule_to_due(posting_bench *bench, const e2e_post_spec *spec);
__attribute__((warn_unused_result)) evstep_rc e2e_tick_kind(posting_bench *bench, uint16_t kind, uint32_t advance_s);
__attribute__((warn_unused_result)) evstep_rc e2e_tick_channels(posting_bench *bench, uint32_t advance_s);
__attribute__((warn_unused_result)) evstep_rc e2e_tick_channels_only(posting_bench *bench, uint32_t advance_s);
__attribute__((warn_unused_result)) evstep_rc e2e_give_token(posting_bench *bench);
__attribute__((warn_unused_result)) uint32_t e2e_count_token_calls(const posting_bench *bench);
void e2e_drain_editorial(posting_bench *bench, uint32_t ticks);
__attribute__((warn_unused_result)) evstep_rc e2e_answer_latest_go(posting_bench *bench, const e2e_answer_spec *spec);
__attribute__((warn_unused_result)) uint32_t e2e_area_count_request_text(const posting_bench *bench, const char *needle);
__attribute__((warn_unused_result)) uint32_t e2e_area_count_kind(const posting_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) uint32_t e2e_area_count_either(const posting_bench *bench, uint16_t kind, uint16_t other);
__attribute__((warn_unused_result)) bool e2e_area_has_request_text(const posting_bench *bench, const char *needle);
__attribute__((warn_unused_result)) bool e2e_area_has_alert(const posting_bench *bench, uint8_t channel, uint8_t reason);
__attribute__((warn_unused_result)) uint64_t e2e_latest_go_seq(const posting_bench *bench, uint16_t service);
void e2e_pub_id_of(uint32_t num, uint32_t rev, uint8_t channel, uint8_t out_id[EDITORIAL_ID_BYTES]);

#endif
