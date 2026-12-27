#ifndef APPS_CLUB_CLUBD_PRESS_ASK_SRC_PRESS_ASK_INTERNAL_H
#define APPS_CLUB_CLUBD_PRESS_ASK_SRC_PRESS_ASK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press_ask/press_ask.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"

typedef struct press_ask_card {
    core_str_t number;
    core_str_t title;
    core_str_t channel;
    core_str_t text;
} press_ask_card;

typedef struct press_ask_rooms {
    char title_raw[POSTING_SHEETS_TITLE_BYTES];
    char title_clean[POSTING_SHEETS_TITLE_BYTES];
    char channel_raw[POSTING_COLUMNS_CHANNEL_BYTES];
    char channel_clean[POSTING_COLUMNS_CHANNEL_BYTES];
    char text_clean[POSTING_COLUMNS_TEXT_MAX_BYTES];
    char number_hex[SCREENASKS_NUMBER_BYTES * 2];
} press_ask_rooms;

typedef struct press_ask_desk {
    screenasks_book book;
    posting_ask_scratch judge_room;
    screenasks_question pending;
    press_ask_rooms rooms;
    ports_clock_t mono;
    ports_random_t random;
    bool has_mono;
    bool has_random;
    uint8_t reserved[6];
} press_ask_desk;

bool press_ask_load_facts(evhost *host, posting_ask_facts *facts);
bool press_ask_visible(evhost *host, const posting_ask_facts *facts, uint32_t person);
bool press_ask_same_bytes(const uint8_t *left, const uint8_t *right, size_t count);
bool press_ask_make_args(const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t shown[EDITORIAL_HASH_BYTES],
                         screenasks_question *question);
void press_ask_fill_card(const posting_ask_facts *facts, const posts_entry *entry, press_ask_rooms *rooms,
                         press_ask_card *card);
bool press_ask_write_ask(press_ask_ready *ready, const press_ask_card *card);

#endif
