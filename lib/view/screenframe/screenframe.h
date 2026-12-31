#ifndef LIB_VIEW_SCREENFRAME_SCREENFRAME_H
#define LIB_VIEW_SCREENFRAME_SCREENFRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenweight/screenweight.h"

enum {
    SCREENFRAME_SIGNS_VERSION = 1,
    SCREENFRAME_SIGNS_BYTES_MAX = 262144,
    SCREENFRAME_FACES_MAX = 8,
    SCREENFRAME_NAME_MAX = 32,
    SCREENFRAME_SPANS_MAX = 512,
    SCREENFRAME_WIDTHS_MAX = 8192,
    SCREENFRAME_BLANKS_MAX = 64,
    SCREENFRAME_SPACES_MAX = 16,
    SCREENFRAME_LETTER_UNITS = 10000,
    SCREENFRAME_TEXT_MAX = 8192,
    SCREENFRAME_LINE_LEAST = 6,
    SCREENFRAME_LINE_MOST = 80,
    SCREENFRAME_PIECE_LINES = 21,
    SCREENFRAME_PART_PIECES = 64,
    SCREENFRAME_PART_BYTES = 2000,
    SCREENFRAME_PARTS_MAX = 99,
    SCREENFRAME_LINES_MAX = 98304,
    SCREENFRAME_CAPABILITIES_MAX = 16384,
    SCREENFRAME_BUNDLE_NAME = 64,
    SCREENFRAME_ROOM_VALUES = 1000,
    SCREENFRAME_ROOM_BYTES = 24576,
    SCREENFRAME_ROOM_COMPONENTS = 480,
    SCREENFRAME_ROOM_DRAWN = 500,
    SCREENFRAME_ROOM_TEXT = 8192,
    SCREENFRAME_ROOM_KEY = 255,
    SCREENFRAME_AROUND_KEPT = 10240,
    SCREENFRAME_ROOM_KEPT = 65536,
    SCREENFRAME_ROOM_SENT = 172032,
    SCREENFRAME_ROOM_MESSAGE = 196608,
    SCREENFRAME_ALL_COMPONENTS = 512,
    SCREENFRAME_ALL_VALUES = 2047,
    SCREENFRAME_ALL_BYTES = 32768,
    SCREENFRAME_ALL_KEPT = 81920,
    SCREENFRAME_SURFACE_LAST = 999999,
    SCREENFRAME_SURFACES_MAX = 16,
    SCREENFRAME_DROPS_MAX = 2,
    SCREENFRAME_MEMBERS_MAX = 16,
    SCREENFRAME_PICTURES_MAX = 12,
    SCREENFRAME_NOTES_MAX = 4,
    SCREENFRAME_NOTE_NAME_MAX = 32,
    SCREENFRAME_LINKS_MAX = 4,
    SCREENFRAME_LINK_BYTES = 200
};

_Static_assert(SCREENFRAME_ROOM_KEPT >= SCREENDOC_KEPT_MAX + SCREENFRAME_AROUND_KEPT, "a page holds one document and its frame");
_Static_assert(SCREENFRAME_ROOM_DRAWN < SCREENFRAME_ALL_COMPONENTS, "the renderer lays out 512 parts at once");
_Static_assert(SCREENFRAME_ALL_KEPT >= SCREENFRAME_ROOM_KEPT, "all kept settings hold at least one page");

typedef struct screenframe_range {
    uint64_t first;
    uint64_t last;
} screenframe_range;

typedef struct screenframe_span {
    uint64_t first;
    uint64_t count;
    uint64_t start;
} screenframe_span;

typedef struct screenframe_face {
    char family[SCREENFRAME_NAME_MAX];
    char weight[SCREENFRAME_NAME_MAX];
    size_t family_bytes;
    size_t weight_bytes;
    uint32_t span_start;
    uint32_t span_count;
} screenframe_face;

typedef struct screenframe_signs {
    screenframe_face faces[SCREENFRAME_FACES_MAX];
    screenframe_span spans[SCREENFRAME_SPANS_MAX];
    screenframe_range blanks[SCREENFRAME_BLANKS_MAX];
    screenframe_range spaces[SCREENFRAME_SPACES_MAX];
    uint64_t widths[SCREENFRAME_WIDTHS_MAX];
    uint32_t face_count;
    uint32_t span_count;
    uint32_t blank_count;
    uint32_t space_count;
    uint32_t width_count;
    uint8_t reserved[4];
} screenframe_signs;

typedef struct screenframe_letters {
    const screenframe_signs *signs;
    core_str_t family;
    core_str_t weight;
    bool of_this_page;
    bool as_they_stand;
    uint8_t reserved[6];
} screenframe_letters;

typedef enum { SCREENFRAME_CANNOT = 0, SCREENFRAME_HIDDEN, SCREENFRAME_SHOWN } screenframe_showing;

typedef struct screenframe_text {
    core_str_t words;
    screenframe_letters letters;
    uint32_t line;
    uint32_t part;
} screenframe_text;

typedef struct screenframe_part {
    core_str_t pieces[SCREENFRAME_PART_PIECES];
    uint32_t piece_count;
    uint32_t parts;
} screenframe_part;

typedef struct screenframe_bundle {
    char name[SCREENFRAME_BUNDLE_NAME];
} screenframe_bundle;

typedef struct screenframe_room {
    uint64_t values;
    uint64_t bytes;
    uint64_t components;
    screenweight weight;
    uint64_t data_lines;
    uint64_t message;
} screenframe_room;

typedef struct screenframe_held {
    uint64_t components;
    uint64_t values;
    uint64_t bytes;
    uint64_t kept;
} screenframe_held;

typedef enum { SCREENFRAME_NEW = 0, SCREENFRAME_OVER, SCREENFRAME_STAY } screenframe_how;

typedef struct screenframe_member {
    core_str_t name;
    core_str_t value;
} screenframe_member;

typedef struct screenframe_message {
    core_str_t surface;
    core_str_t parts;
    const screenframe_member *members;
    core_str_t drops[SCREENFRAME_DROPS_MAX];
    uint32_t member_count;
    uint32_t drop_count;
    uint8_t how;
    bool drop_first;
    uint8_t reserved[6];
} screenframe_message;

typedef enum { SCREENFRAME_FAILED = 0, SCREENFRAME_DENIED, SCREENFRAME_NONE, SCREENFRAME_ROWS } screenframe_state;

typedef struct screenframe_source {
    const json_value_t *rows;
    core_str_t name;
    core_str_t area;
    core_str_t calm;
    core_str_t one;
    core_str_t many;
    core_str_t more;
    uint32_t before;
    uint32_t rest;
    uint8_t state;
    bool cut;
    bool gone;
    uint8_t batch;
    uint8_t reserved[4];
} screenframe_source;

typedef struct screenframe_tab {
    core_str_t screen;
    core_str_t title;
    core_str_t icon;
} screenframe_tab;

typedef struct screenframe_alerts {
    core_str_t read;
    uint32_t open;
    uint8_t state;
    bool drawn_here;
    uint8_t reserved[2];
} screenframe_alerts;

typedef struct screenframe_note {
    core_str_t name;
    core_str_t words;
    core_str_t button;
    core_str_t action;
    bool warns;
    uint8_t reserved[7];
} screenframe_note;

typedef struct screenframe_link {
    core_str_t words;
    core_str_t address;
} screenframe_link;

typedef struct screenframe_page {
    screendoc *doc;
    const screenframe_source *sources;
    const screenframe_tab *tabs;
    const screenframe_note *notes;
    const screenframe_link *links;
    core_str_t title;
    core_str_t read_at;
    core_str_t screen;
    core_str_t person;
    core_str_t owners;
    core_str_t advice;
    core_str_t maker;
    core_str_t made;
    core_str_t said;
    core_str_t shown;
    core_str_t closed;
    screenframe_alerts alerts;
    uint32_t source_count;
    uint32_t tab_count;
    uint32_t note_count;
    uint32_t link_count;
    bool trying;
    bool next_answered;
    uint8_t reserved[6];
} screenframe_page;

__attribute__((warn_unused_result)) bool screenframe_page_write(core_buf_t *lines, const screenframe_page *page, core_arena_t *arena);
__attribute__((warn_unused_result)) bool screenframe_signs_read(screenframe_signs *signs, core_str_t file, core_arena_t *arena);
__attribute__((warn_unused_result)) bool screenframe_letters_known(const screenframe_letters *letters);
__attribute__((warn_unused_result)) bool screenframe_empty(const screenframe_letters *letters, core_str_t text);
__attribute__((warn_unused_result)) bool screenframe_long(const screenframe_letters *letters, core_str_t text, uint32_t line);
__attribute__((warn_unused_result)) screenframe_showing screenframe_judge(const screenframe_letters *letters, core_str_t text);
__attribute__((warn_unused_result)) bool screenframe_plain(const screenframe_letters *letters, core_str_t text, core_buf_t *out);
__attribute__((warn_unused_result)) bool screenframe_text_part(const screenframe_text *text, core_buf_t *room, screenframe_part *part);
__attribute__((warn_unused_result)) bool screenframe_room_of(screenframe_room *room, core_str_t lines, core_arena_t *arena);
__attribute__((warn_unused_result)) bool screenframe_room_refresh(screenframe_room *room, core_str_t lines, core_arena_t *arena);
__attribute__((warn_unused_result)) bool screenframe_room_enough(const screenframe_room *room);
__attribute__((warn_unused_result)) bool screenframe_room_at_once(const screenframe_room *room);
__attribute__((warn_unused_result)) bool screenframe_room_beside(const screenframe_room *room, const screenframe_held *held);
__attribute__((warn_unused_result)) bool screenframe_surface_next(core_buf_t *name, const core_str_t *held, uint32_t count);
__attribute__((warn_unused_result)) bool screenframe_message_write(core_buf_t *lines, const screenframe_message *message);
__attribute__((warn_unused_result)) bool screenframe_bundle_read(screenframe_bundle *bundle, core_str_t sums);
__attribute__((warn_unused_result)) bool screenframe_bundle_is(const screenframe_bundle *bundle, core_str_t told);
__attribute__((warn_unused_result)) bool screenframe_draws_verbatim(core_str_t capabilities, core_arena_t *arena);

#endif
