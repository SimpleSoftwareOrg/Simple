#ifndef LIB_VIEW_BLOCKPAGE_BLOCKPAGE_H
#define LIB_VIEW_BLOCKPAGE_BLOCKPAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/blockpage/strip/blockpage_strip.h"
#include "lib/view/blockpage/words/blockpage_sound.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe.h"

enum {
    BLOCKPAGE_BLOCKS = 12,
    BLOCKPAGE_ENTRIES = 15,
    BLOCKPAGE_NOTES = 6,
    BLOCKPAGE_NOTE_BUTTONS = 2,
    BLOCKPAGE_SURFACES = 2,
    BLOCKPAGE_BAR = 4,
    BLOCKPAGE_BAR_SMALL = 3,
    BLOCKPAGE_SMALL_BELOW = 360,
    BLOCKPAGE_NARROW_BELOW = 600,
    BLOCKPAGE_SIDE = 256,
    BLOCKPAGE_ROOM_LEAST = 200,
    BLOCKPAGE_ROOM_STEP = 40,
    BLOCKPAGE_ROOM_MOST = 720,
    BLOCKPAGE_ROOM_BROAD = 840,
    BLOCKPAGE_PAIR_FROM = 1200,
    BLOCKPAGE_ROOM_THIRDS = 920,
    BLOCKPAGE_ROOM_PAIR = 1040,
    BLOCKPAGE_TITLE_BYTES = 160,
    BLOCKPAGE_LEADS_BYTES = 60,
    BLOCKPAGE_WORDS_BYTES = 512,
    BLOCKPAGE_ACTION_BYTES = 64,
    BLOCKPAGE_NAME_BYTES = 32,
    BLOCKPAGE_OWNERS_BYTES = 520,
    BLOCKPAGE_ROWS_LEAST = SCREENDOC_ROWS_LEAST,
    BLOCKPAGE_SHORTER_MOST = 4,
    BLOCKPAGE_TEXT_BYTES = 98304,
    BLOCKPAGE_BUFFER_BYTES = BLOCKPAGE_TEXT_BYTES + 1024,
    BLOCKPAGE_SCRATCH_BYTES = 1048576,
    BLOCKPAGE_BODY_MEMBERS = 8,
    BLOCKPAGE_STAMP = 16,
    BLOCKPAGE_COSTS = 10,
    BLOCKPAGE_LIST_BYTES = 24,
    BLOCKPAGE_SOURCE_BYTES = 15,
    BLOCKPAGE_PLAIN_BITS = 64,
    BLOCKPAGE_PLAIN_WORDS = (SCREENDOC_PARTS_MAX + BLOCKPAGE_PLAIN_BITS - 1) / BLOCKPAGE_PLAIN_BITS
};

_Static_assert(BLOCKPAGE_BUFFER_BYTES > BLOCKPAGE_TEXT_BYTES, "page buffers hold a full page text and its closing byte");
_Static_assert(BLOCKPAGE_TEXT_BYTES <= SCREENFRAME_LINES_MAX, "a page text fits the line reader");

enum { BLOCKPAGE_QUIET_NAMED = 1, BLOCKPAGE_QUIET_UNNAMED = 2 };

typedef struct blockpage_block {
    screendoc *doc;
    const screenframe_source *sources;
    core_str_t key;
    core_str_t title;
    core_str_t foot;
    core_str_t line;
    core_str_t open;
    core_str_t missing;
    core_str_t leads[2];
    uint64_t plain[BLOCKPAGE_PLAIN_WORDS];
    uint32_t source_count;
    uint32_t ends_here;
    bool folded;
    bool self_titled;
    uint8_t quiet;
    bool counts;
    bool card;
    bool beside;
    bool aside;
    uint8_t mark;
} blockpage_block;

typedef struct blockpage_entry {
    core_str_t address;
    core_str_t title;
    core_str_t icon;
    core_str_t says;
    uint32_t badge;
    bool counts;
    uint8_t mark;
    uint8_t reserved[2];
} blockpage_entry;

typedef struct blockpage_button {
    core_str_t words;
    core_str_t action;
} blockpage_button;

typedef struct blockpage_note {
    core_str_t name;
    core_str_t words;
    blockpage_button buttons[BLOCKPAGE_NOTE_BUTTONS];
    bool warns;
    uint8_t reserved[7];
} blockpage_note;

typedef struct blockpage_way {
    core_str_t address;
    core_str_t says;
    core_str_t spoken;
} blockpage_way;

typedef struct blockpage_link {
    core_str_t name;
    core_str_t address;
} blockpage_link;

typedef struct blockpage_page {
    const blockpage_link *links;
    const blockpage_entry *entries;
    const blockpage_note *notes;
    const screenframe_letters *letters;
    const blockpage_strip *strip;
    core_str_t title;
    core_str_t as_of;
    core_str_t today;
    core_str_t now;
    core_str_t route;
    core_str_t person;
    core_str_t owners;
    core_str_t closed;
    core_str_t empty;
    core_str_t stamp;
    core_str_t under;
    blockpage_way back;
    blockpage_way earlier;
    blockpage_way later;
    core_str_t surfaces[BLOCKPAGE_SURFACES];
    screenframe_held held[BLOCKPAGE_SURFACES];
    uint32_t surface_count;
    uint32_t parent;
    uint32_t same;
    uint32_t entry_count;
    uint32_t note_count;
    uint32_t entries_left;
    uint32_t notes_left;
    uint32_t block_count;
    uint32_t wide;
    uint32_t link_count;
    uint32_t classes_left_out;
    bool next_answered;
    bool lists_pages;
    bool pair;
    bool thirds;
    bool broad;
    bool small_title;
    bool charts_told;
    uint8_t reserved[5];
} blockpage_page;

typedef struct blockpage_body {
    core_str_t parts;
    core_str_t data;
    bool foot;
    uint8_t reserved[7];
} blockpage_body;

typedef enum { BLOCKPAGE_FITS = 0, BLOCKPAGE_SHORTER, BLOCKPAGE_FOLD, BLOCKPAGE_SPOILT } blockpage_verdict;

typedef struct blockpage_end {
    blockpage_verdict verdict;
    uint32_t block;
    uint32_t rows;
} blockpage_end;

typedef struct blockpage_cost {
    uint64_t cost[BLOCKPAGE_COSTS];
} blockpage_cost;

typedef struct blockpage_piece {
    blockpage_cost all;
    blockpage_cost rows[SCREENDOC_SOURCES_MAX];
    core_str_t value;
    size_t key_bytes;
    size_t title_bytes;
    size_t parts_from;
    size_t data_from;
    uint32_t pictures;
    uint8_t shown[SCREENDOC_SOURCES_MAX];
    bool quiet;
    uint8_t nothing;
    bool filled;
    bool line;
    bool absent;
    bool card;
    bool beside;
    bool aside;
    uint8_t reserved[4];
    char key[BLOCKPAGE_KEY];
    char title[BLOCKPAGE_TITLE_BYTES];
} blockpage_piece;

typedef struct blockpage {
    blockpage_page page;
    blockpage_piece pieces[BLOCKPAGE_BLOCKS];
    blockpage_piece own;
    screenframe_member body[BLOCKPAGE_BODY_MEMBERS];
    screenframe_held room;
    core_buf_t parts;
    core_buf_t data;
    uint32_t count;
    uint32_t folded;
    uint32_t turns;
    uint32_t body_members;
    uint8_t rows_most;
    uint8_t how;
    uint8_t below;
    uint8_t ways_lost;
    bool open;
    bool has_body;
    bool body_foot;
    bool pages_plain;
    const char *said;
    char stamp[BLOCKPAGE_STAMP];
    char surface[BLOCKPAGE_KEY];
    char owners[BLOCKPAGE_OWNERS_BYTES];
    char parts_bytes[BLOCKPAGE_BUFFER_BYTES];
    char data_bytes[BLOCKPAGE_BUFFER_BYTES];
} blockpage;

__attribute__((warn_unused_result)) uint32_t blockpage_room(const blockpage_page *page);
__attribute__((warn_unused_result)) uint32_t blockpage_room_one(const blockpage_page *page);
__attribute__((warn_unused_result)) uint32_t blockpage_room_column(const blockpage_page *page, bool side);
__attribute__((warn_unused_result)) bool blockpage_open(blockpage *build, const blockpage_page *page);
__attribute__((warn_unused_result)) bool blockpage_put(blockpage *build, uint32_t index, const blockpage_block *block, core_arena_t *scratch);
__attribute__((warn_unused_result)) bool blockpage_finished(blockpage *build, const blockpage_body *body, core_arena_t *scratch);
__attribute__((warn_unused_result)) blockpage_end blockpage_close(blockpage *build, core_buf_t *lines, core_arena_t *scratch);

#endif
