#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/posting/system/tests/posting_kit_type.h"

enum {
    SHEET_KIT_TEXT = 8192,
    SHEET_KIT_HEX = 64,
    SHEET_KIT_ROUTE = 9,
    SHEET_KIT_CAN = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE
};

__attribute__((warn_unused_result)) const char *sheet_kit_hash(void);
void sheet_kit_done(ctest_t *test, evstep_rc code);
void sheet_kit_chat(ctest_t *test, uint8_t channel);
void sheet_kit_bot(ctest_t *test, uint8_t channel);
void sheet_kit_story(ctest_t *test, uint8_t channel);
void sheet_kit_set_channel(ctest_t *test, uint8_t channel, e2e_chan_spec chan);
void sheet_kit_service(ctest_t *test, uint8_t channel);
void sheet_kit_mode(ctest_t *test, uint8_t channel);
void sheet_kit_image(ctest_t *test, const char *url);
void sheet_kit_picture(ctest_t *test, uint8_t channel);
void sheet_kit_folder(ctest_t *test, uint8_t channel);
void sheet_kit_prefix(ctest_t *test, uint8_t channel);
void sheet_kit_button(ctest_t *test, uint8_t channel);
void sheet_kit_slug(ctest_t *test, uint8_t channel);
void sheet_kit_starts_at(ctest_t *test, int64_t start_utc);
void sheet_kit_hidden(ctest_t *test, uint8_t channel);
void sheet_kit_over(ctest_t *test, uint8_t channel);
void sheet_kit_rhythm(ctest_t *test, uint8_t channel, uint8_t hour);
void sheet_kit_batch(ctest_t *test, uint8_t channel, uint8_t enabled);
void posting_sheet_kit_start(ctest_t *test, uint8_t channel);
void sheet_kit_end(ctest_t *test, uint8_t channel);
void sheet_kit_brand(ctest_t *test, uint8_t channel);
void sheet_kit_title(ctest_t *test, uint8_t channel);
void sheet_kit_zone(ctest_t *test, uint8_t channel);
void sheet_kit_name(ctest_t *test, uint8_t channel);
void sheet_kit_text(ctest_t *test, uint8_t channel);
void sheet_kit_event_gone(ctest_t *test, uint8_t channel);
__attribute__((warn_unused_result)) bool sheet_kit_look(ctest_t *test, char *text);
void sheet_kit_read(ctest_t *test, char *text);
__attribute__((warn_unused_result)) bool sheet_kit_give_back(ctest_t *test, const char *hash, bool in_period);

#endif
