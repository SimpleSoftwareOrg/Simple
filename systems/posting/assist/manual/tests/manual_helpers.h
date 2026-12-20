#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_TESTS_MANUAL_HELPERS_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_TESTS_MANUAL_HELPERS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/assist/manual/manual.h"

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
bool manual_fx_open_and_fold(manual_state *state, const manual_fx_spec *spec, uint8_t pub_id[ASSIST_ID_BYTES]);
void manual_fx_make_desc(editorial_channel_desc *desc, uint8_t channel, uint16_t title_max, uint32_t text_max);
void manual_fx_set_image(post_image_row *row, uint16_t order, const char *variant, const char *url);
void manual_fx_make_event(post_event *event, post_ticket_row tickets[2], post_image_row images[3]);

#endif
