#ifndef LIB_VIEW_MOCKUP_MOCKUP_H
#define LIB_VIEW_MOCKUP_MOCKUP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/a2ui/a2ui.h"

enum {
    MOCKUP_VARIANTS_MAX = 3,
    MOCKUP_SCREENS_MAX = 8,
    MOCKUP_FILES_MAX = 25,
    MOCKUP_TAPS_MAX = 40,
    MOCKUP_PARTS_MAX = 300,
    MOCKUP_OWN_PARTS = 2,
    MOCKUP_DATA_MAX = 64,
    MOCKUP_AROUND_MAX = 8,
    MOCKUP_DEPTH_MAX = 32,
    MOCKUP_VALUES_MAX = 6144,
    MOCKUP_SCREEN_MAX = 32,
    MOCKUP_NAME_MAX = 60,
    MOCKUP_TITLE_MAX = 80,
    MOCKUP_WHY_MAX = 160,
    MOCKUP_ABOUT_MAX = 16384,
    MOCKUP_PAGE_MAX = 49152,
    MOCKUP_DRAWN_MAX = 57344,
    MOCKUP_JSON_BYTES = 65536,
    MOCKUP_ARENA_BYTES = 1048576,
    MOCKUP_PLACE_BYTES = 128,
    MOCKUP_FILE_BYTES = 64,
    MOCKUP_FAULT_BYTES = 512,
    MOCKUP_STAYS = 255
};

typedef struct mockup_file {
    core_str_t name;
    core_str_t text;
} mockup_file;

typedef struct mockup_files {
    const mockup_file *rows;
    uint32_t count;
    uint8_t reserved[4];
} mockup_files;

typedef struct mockup_jump {
    char part[MOCKUP_NAME_MAX + 4];
    uint32_t screen;
    uint32_t next;
} mockup_jump;

typedef struct mockup_set {
    core_str_t pages[MOCKUP_VARIANTS_MAX][MOCKUP_SCREENS_MAX];
    size_t bytes[MOCKUP_VARIANTS_MAX][MOCKUP_SCREENS_MAX];
    mockup_jump jumps[MOCKUP_TAPS_MAX];
    char screens[MOCKUP_SCREENS_MAX][MOCKUP_SCREEN_MAX + 4];
    char title[MOCKUP_TITLE_MAX + 4];
    char why[MOCKUP_VARIANTS_MAX][MOCKUP_WHY_MAX + 4];
    uint32_t parts[MOCKUP_VARIANTS_MAX][MOCKUP_SCREENS_MAX];
    uint32_t variant_count;
    uint32_t screen_count;
    uint32_t jump_count;
    uint32_t start;
} mockup_set;

typedef struct mockup_node {
    const json_value_t *json;
    core_str_t name;
    uint32_t component;
    uint32_t parent;
    bool listed;
    bool in_list;
    uint8_t reserved[6];
} mockup_node;

typedef struct mockup_datum {
    core_str_t name;
    const json_value_t *json;
} mockup_datum;

typedef struct mockup_page {
    mockup_node nodes[MOCKUP_PARTS_MAX];
    mockup_datum data[MOCKUP_DATA_MAX];
    core_str_t surface;
    uint32_t node_count;
    uint32_t data_count;
    uint32_t root;
    bool begun;
    uint8_t reserved[3];
} mockup_page;

typedef struct mockup_frame {
    const json_value_t *json;
    size_t next;
    size_t place;
    uint32_t form;
    bool template;
    uint8_t reserved[3];
} mockup_frame;

typedef struct mockup_room {
    core_arena_t arena;
    json_writer_t writer;
    core_buf_t json;
    core_buf_t words;
    core_buf_t place;
    mockup_page page;
    mockup_frame frames[MOCKUP_DEPTH_MAX];
    char place_bytes[MOCKUP_PLACE_BYTES];
    char file_bytes[MOCKUP_FILE_BYTES];
    char json_bytes[MOCKUP_JSON_BYTES];
    char words_bytes[MOCKUP_JSON_BYTES];
    _Alignas(8) unsigned char bytes[MOCKUP_ARENA_BYTES];
} mockup_room;

typedef struct mockup_look {
    const mockup_set *set;
    mockup_room *room;
    uint32_t variant;
    uint32_t screen;
} mockup_look;

typedef struct mockup_spot {
    core_str_t part;
    uint32_t variant;
    uint8_t reserved[4];
} mockup_spot;

typedef struct mockup_part {
    core_str_t name;
    core_str_t kind;
    core_str_t label;
} mockup_part;

typedef struct mockup_parts {
    mockup_part rows[MOCKUP_AROUND_MAX];
    uint32_t count;
    uint8_t reserved[4];
} mockup_parts;

__attribute__((warn_unused_result)) bool mockup_read(mockup_set *set, const mockup_files *files, mockup_room *room, core_buf_t *fault);
__attribute__((warn_unused_result)) a2ui_view_rc_t mockup_draw(const mockup_look *look, a2ui_view_surface_t *surface, a2ui_view_scratch_t *scratch);
__attribute__((warn_unused_result)) bool mockup_split(core_str_t label, mockup_spot *spot);
__attribute__((warn_unused_result)) uint32_t mockup_screen(const mockup_set *set, core_str_t name);
__attribute__((warn_unused_result)) uint32_t mockup_tap(const mockup_set *set, uint32_t screen, core_str_t part);
__attribute__((warn_unused_result)) bool mockup_parents(const mockup_look *look, core_str_t part, mockup_parts *parts);

#endif
