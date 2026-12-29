#ifndef APPS_CLUB_CLUBD_PRESS_ASK_SRC_PRESS_ASK_INTERNAL_H
#define APPS_CLUB_CLUBD_PRESS_ASK_SRC_PRESS_ASK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press_ask/press_ask.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_view/posting_view_question.h"

enum { PRESS_ASK_LINE_BYTES = POSTING_VIEW_SHOW_MAX + 128, PRESS_ASK_MARK_BYTES = 2 };

typedef struct press_ask_sheet {
    posting_view_scratch *room;
    posting_view_question_post question;
    posting_content_approval found;
    char line[PRESS_ASK_LINE_BYTES];
} press_ask_sheet;

typedef struct press_ask_out {
    json_writer_t *writer;
    char *room;
    size_t capacity;
    size_t used;
    bool lost;
    bool changed;
    uint8_t reserved[6];
} press_ask_out;

typedef struct press_ask_piece {
    core_str_t words;
    const char *instead;
} press_ask_piece;

typedef struct press_ask_card {
    core_str_t number;
    const posting_view_facts *facts;
    press_ask_sheet *sheet;
} press_ask_card;

typedef struct press_ask_desk {
    screenasks_book book;
    posting_view_scratch view_room;
    press_ask_sheet sheet;
    screenasks_question pending;
    char number_hex[SCREENASKS_NUMBER_BYTES * 2];
    ports_clock_t mono;
    ports_random_t random;
    bool has_mono;
    bool has_random;
    uint8_t reserved[6];
} press_ask_desk;

extern const char press_ask_too_long[];
extern const char press_ask_unseen[];

__attribute__((warn_unused_result)) bool press_ask_load_facts(evhost *host, int64_t now_utc, posting_view_facts *facts);
__attribute__((warn_unused_result)) bool press_ask_visible(evhost *host, uint32_t person);
__attribute__((warn_unused_result)) const char *press_ask_read_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet);
__attribute__((warn_unused_result)) const char *press_ask_judge_sheet(const posting_view_facts *facts, const pageserve_press *press, press_ask_sheet *sheet);
typedef enum press_ask_bot { PRESS_ASK_BY_HAND = 0, PRESS_ASK_TEST_BOT, PRESS_ASK_REAL_BOT, PRESS_ASK_BOTS } press_ask_bot;

__attribute__((warn_unused_result)) press_ask_bot press_ask_bot_of(const posting_view_facts *facts, const press_ask_sheet *sheet);
__attribute__((warn_unused_result)) bool press_ask_starts(core_str_t row, const char *start, core_str_t *value);
__attribute__((warn_unused_result)) bool press_ask_next_piece(core_str_t row, size_t *place, press_ask_piece *piece);
__attribute__((warn_unused_result)) const char *press_ask_step_words(core_str_t rows);
__attribute__((warn_unused_result)) const char *press_ask_online_words(core_str_t rows);
__attribute__((warn_unused_result)) bool press_ask_is_left_out(core_str_t row);
__attribute__((warn_unused_result)) bool press_ask_next_row(core_str_t rows, size_t *place, core_str_t *row);
__attribute__((warn_unused_result)) bool press_ask_find_row(core_str_t rows, const char *start, core_str_t *value);
void press_ask_rows_first(press_ask_out *out, core_str_t rows);
void press_ask_rows(press_ask_out *out, core_str_t rows);
void press_ask_place(press_ask_out *out, const posting_view_facts *facts, const press_ask_sheet *sheet);
__attribute__((warn_unused_result)) core_str_t press_ask_clean_text(core_str_t source, char *dest, size_t capacity, bool keep_lines);
void press_ask_add(press_ask_out *out, core_str_t piece);
void press_ask_add_words(press_ask_out *out, const char *words);
void press_ask_add_mark(press_ask_out *out, const uint8_t mark[PRESS_ASK_MARK_BYTES]);
void press_ask_end_line(press_ask_out *out);
void press_ask_line(press_ask_out *out, const char *says, core_str_t value);
__attribute__((warn_unused_result)) bool press_ask_make_args(const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t shown[EDITORIAL_HASH_BYTES],
                                                             screenasks_question *question);
__attribute__((warn_unused_result)) const char *press_ask_write_ask(press_ask_ready *ready, const press_ask_card *card);

#endif
