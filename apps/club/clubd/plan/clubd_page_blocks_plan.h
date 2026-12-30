#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_BLOCKS_PLAN_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_BLOCKS_PLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_try.h"
#include "apps/club/screens/clubd_program.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/pageblocks/pageblocks.h"
#include "lib/view/screenfile/screenfile.h"

enum { CLUBD_BLOCKS_NOTES = 3, CLUBD_BLOCKS_KEY_BYTES = 12, CLUBD_BLOCKS_NOTE_BYTES = 256 };

enum { CLUBD_PLAN_TEXTS = 3 };

typedef enum { CLUBD_PAGE_STANDS = 0, CLUBD_PAGE_UNFIT, CLUBD_PAGE_BARE, CLUBD_PAGE_TRIED } clubd_page_stand;

typedef struct clubd_plan_marks {
    uint8_t entries[BLOCKPAGE_BLOCKS];
    uint8_t block;
    uint8_t menu;
    bool ends;
    uint8_t reserved;
} clubd_plan_marks;

typedef struct clubd_choice {
    const screenbook_book *book;
    const clubd_try *tried;
    screenshelf *shelf;
    bool page_kept;
    uint8_t reserved[7];
} clubd_choice;

typedef struct clubd_blocks_ask {
    const screenfile_program *program;
    const clubd_plan_facts *facts;
    const may_asking *asking;
    const screenfile_page *page;
    clubd_choice choice;
    const clubd_plan_marks *marks;
    bool outside;
    uint8_t page_state;
    uint8_t reserved[6];
} clubd_blocks_ask;

typedef struct clubd_blocks_room {
    screenfile_entry entries[BLOCKPAGE_BLOCKS];
    uint8_t marks[BLOCKPAGE_BLOCKS];
    char keys[BLOCKPAGE_BLOCKS][CLUBD_BLOCKS_KEY_BYTES];
    char note_names[CLUBD_BLOCKS_NOTES][CLUBD_BLOCKS_KEY_BYTES];
    char note_words[CLUBD_BLOCKS_NOTES][CLUBD_BLOCKS_NOTE_BYTES];
    char unsaid[CLUBD_BLOCKS_NOTE_BYTES];
    blockpage_note notes[CLUBD_BLOCKS_NOTES];
    uint32_t entry_count;
    uint32_t note_count;
} clubd_blocks_room;

__attribute__((warn_unused_result)) bool clubd_plan_sees(const may_asking *asking, const screenblock_need *need);
__attribute__((warn_unused_result)) uint32_t clubd_plan_texts(const clubd_choice *choice, uint8_t kind, core_str_t name, core_str_t texts[CLUBD_PLAN_TEXTS]);
__attribute__((warn_unused_result)) screenfile_ask clubd_plan_ask(core_str_t name, core_str_t text);
__attribute__((warn_unused_result)) const screenfile_page *clubd_plan_document(const screenfile_desk *desk, const clubd_choice *choice, core_str_t page,
                                                                                 uint8_t *state);
__attribute__((warn_unused_result)) bool clubd_plan_blocks(const clubd_blocks_ask *asked, pageblocks_plan *plan, clubd_blocks_room *room);

#endif
