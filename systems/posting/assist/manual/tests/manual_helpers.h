#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_TESTS_MANUAL_HELPERS_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_TESTS_MANUAL_HELPERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/assist/manual/manual.h"

typedef struct manual_fx_state_box {
    uint64_t lead;
    manual_state value;
    uint64_t tail;
    manual_state snapshot;
} manual_fx_state_box;

typedef struct manual_fx_outcome_box {
    uint64_t lead;
    manual_outcome value;
    uint64_t tail;
} manual_fx_outcome_box;

__attribute__((warn_unused_result)) uint8_t manual_fx_byte(size_t value);
__attribute__((warn_unused_result)) uint16_t manual_fx_short(size_t value);
__attribute__((warn_unused_result)) uint32_t manual_fx_word(size_t value);
void manual_fx_state_begin(manual_fx_state_box *box);
void manual_fx_state_mark(manual_fx_state_box *box);
__attribute__((warn_unused_result)) bool manual_fx_state_guard_same(manual_fx_state_box *box);
__attribute__((warn_unused_result)) bool manual_fx_state_guard_unapplied(manual_fx_state_box *box, uint32_t expected);
void manual_fx_outcome_begin(manual_fx_outcome_box *box);
__attribute__((warn_unused_result)) bool manual_fx_outcome_guard(const manual_fx_outcome_box *box);
__attribute__((warn_unused_result)) bool manual_fx_rejected(const manual_outcome *outcome, uint8_t reason, const uint8_t subject[ASSIST_ID_BYTES]);

typedef struct manual_fx_pack_box {
    manual_fx_state_box state;
    post_ticket_row tickets[2];
    post_image_row images[3];
    post_event event;
    editorial_channel_desc desc;
    manual_pack_req req;
    manual_pack_buf buf;
    char text[16400];
    char url[2064];
    manual_pack_image pack_images[10];
    post_image_choice picked[18];
    uint8_t checklist[10];
    uint64_t view_lead;
    manual_pack_view view;
    uint64_t view_tail;
    uint8_t pub_id[ASSIST_ID_BYTES];
} manual_fx_pack_box;

__attribute__((warn_unused_result)) manual_fx_pack_box *manual_fx_pack_slot(void);
void manual_fx_pack_begin(manual_fx_pack_box *box, uint8_t seed, uint16_t title_max, uint32_t text_max);
__attribute__((warn_unused_result)) bool manual_fx_pack_guard_same(manual_fx_pack_box *box);
__attribute__((warn_unused_result)) bool manual_fx_pack_failed(const manual_fx_pack_box *box, uint8_t reason, uint8_t status);

typedef struct manual_fx_spec {
    uint8_t seed;
    uint8_t channel;
    uint8_t reserved[6];
    int64_t due_utc;
} manual_fx_spec;

void manual_fx_fill_id(uint8_t out[ASSIST_ID_BYTES], uint8_t seed);
void manual_fx_fill_hash(uint8_t out[ASSIST_HASH_BYTES], uint8_t seed);
void manual_fx_make_open_req(manual_open_req *req, uint8_t seed, uint8_t channel, int64_t due_utc);
void manual_fx_fold_outcome(manual_state *state, const manual_outcome *outcome, uint64_t *seq);
__attribute__((warn_unused_result)) bool manual_fx_open_and_fold(manual_state *state, const manual_fx_spec *spec, uint8_t pub_id[ASSIST_ID_BYTES]);
void manual_fx_make_desc(editorial_channel_desc *desc, uint8_t channel, uint16_t title_max, uint32_t text_max);
void manual_fx_set_image(post_image_row *row, uint16_t order, const char *variant, const char *url);
void manual_fx_make_event(post_event *event, post_ticket_row tickets[2], post_image_row images[3]);

#endif
