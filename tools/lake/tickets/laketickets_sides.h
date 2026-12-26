#ifndef TOOLS_LAKE_TICKETS_LAKETICKETS_SIDES_H
#define TOOLS_LAKE_TICKETS_LAKETICKETS_SIDES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "tools/lake/tickets/laketickets.h"

enum {
    LAKETICKETS_SIDES_LINE_BYTES = 65536,
    LAKETICKETS_SIDES_ARENA_BYTES = 524288,
    LAKETICKETS_SIDES_VALUES_MOST = 1024,
    LAKETICKETS_SIDES_TEXT_BYTES = 16384,
    LAKETICKETS_SIDES_AGE_MOST = 93600,
    LAKETICKETS_SIDES_AHEAD_MOST = 300,
    LAKETICKETS_SIDES_DAY_SECONDS = 86400,
    LAKETICKETS_SIDES_LAST_DAY = 84005
};

typedef enum {
    LAKETICKETS_SIDES_FINE = 0,
    LAKETICKETS_SIDES_MISSING,
    LAKETICKETS_SIDES_OLD,
    LAKETICKETS_SIDES_AHEAD,
    LAKETICKETS_SIDES_CUT,
    LAKETICKETS_SIDES_BROKEN,
    LAKETICKETS_SIDES_STOPPED
} laketickets_sides_code;

typedef enum {
    LAKETICKETS_HERE = 0,
    LAKETICKETS_THERE
} laketickets_side;

typedef enum {
    LAKETICKETS_FIELD_TICKET = 0,
    LAKETICKETS_FIELD_STATE,
    LAKETICKETS_FIELD_TITLE,
    LAKETICKETS_FIELD_WORDS,
    LAKETICKETS_FIELD_PARENT,
    LAKETICKETS_FIELD_ORDER,
    LAKETICKETS_FIELD_BOXES
} laketickets_field;

typedef enum {
    LAKETICKETS_ONLY_HERE = 0,
    LAKETICKETS_ONLY_THERE,
    LAKETICKETS_CHANGED_HERE,
    LAKETICKETS_CHANGED_THERE,
    LAKETICKETS_CHANGED_BOTH,
    LAKETICKETS_NOT_READABLE
} laketickets_why;

typedef struct laketickets_face {
    core_str_t title;
    core_str_t parent;
    core_str_t waits[FMTISSUE_NUMBERS];
    uint32_t wait_count;
    uint32_t boxes_open;
    uint32_t boxes_ticked;
    bool is_closed;
    uint8_t reserved[3];
    uint8_t digest[LAKETICKETS_DIGEST_BYTES];
} laketickets_face;

typedef struct laketickets_head {
    char names[LAKETICKETS_PROJECTS_MOST][LAKETICKETS_NAME_BYTES];
    uint32_t lengths[LAKETICKETS_PROJECTS_MOST];
    uint32_t said[LAKETICKETS_PROJECTS_MOST];
    uint32_t taken[LAKETICKETS_PROJECTS_MOST];
    uint32_t project_count;
    core_arena_t arena;
    _Alignas(16) unsigned char bytes[LAKETICKETS_SIDES_LINE_BYTES * 2];
} laketickets_head;

typedef struct laketickets_item {
    core_str_t project;
    uint64_t item;
    uint64_t made;
    uint64_t changed;
    uint64_t closed;
    uint32_t number;
    uint8_t reserved[4];
    laketickets_face now;
    laketickets_face was;
    core_arena_t arena;
    _Alignas(16) unsigned char bytes[LAKETICKETS_SIDES_ARENA_BYTES];
} laketickets_item;

typedef struct laketickets_difference {
    const laketickets_face *here;
    const laketickets_face *there;
    uint64_t item;
    uint32_t project;
    uint32_t number;
    laketickets_field field;
    laketickets_why why;
} laketickets_difference;

typedef bool (*laketickets_say_fn)(void *context, const laketickets_difference *difference);

typedef struct laketickets_sides {
    const laketickets_book *book;
    laketickets_say_fn say;
    void *context;
    uint64_t now;
    laketickets_head heads[2];
    laketickets_item item;
    laketickets_face here;
    core_buf_t text;
    char text_bytes[LAKETICKETS_SIDES_TEXT_BYTES];
    bool seen[LAKETICKETS_ROWS_MOST];
    uint32_t compared[LAKETICKETS_PROJECTS_MOST];
    uint32_t differences[LAKETICKETS_PROJECTS_MOST];
    uint64_t last_number;
    uint64_t last_item;
    uint32_t last_project;
    laketickets_sides_code code;
} laketickets_sides;

typedef struct laketickets_run {
    char name[LAKETICKETS_NAME_BYTES];
    uint32_t length;
    uint32_t equal;
    int32_t last;
    bool is_good;
    uint8_t reserved[3];
} laketickets_run;

typedef struct laketickets_days {
    laketickets_run runs[LAKETICKETS_PROJECTS_MOST];
    uint32_t run_count;
    int32_t last;
} laketickets_days;

laketickets_sides_code laketickets_head_read(laketickets_head *head, core_str_t line, uint64_t now);
laketickets_sides_code laketickets_head_take(laketickets_head *head, core_str_t name);
bool laketickets_item_read(laketickets_item *item, core_str_t line);
void laketickets_sides_start(laketickets_sides *sides, const laketickets_book *book, uint64_t now);
laketickets_sides_code laketickets_sides_head(laketickets_sides *sides, laketickets_side side, core_str_t line);
laketickets_sides_code laketickets_sides_item(laketickets_sides *sides, core_str_t line);
laketickets_sides_code laketickets_sides_finish(laketickets_sides *sides);
uint32_t laketickets_sides_differences(const laketickets_sides *sides);
int laketickets_sides_exit(laketickets_sides_code code, uint32_t differences);
bool laketickets_put_difference(const laketickets_book *book, const laketickets_difference *difference, core_buf_t *line);
bool laketickets_put_day(const laketickets_sides *sides, core_buf_t *line);
void laketickets_put_sides_fault(laketickets_sides_code code, uint64_t number, core_buf_t *line);
bool laketickets_days_line(laketickets_days *days, core_str_t line);
uint32_t laketickets_days_equal(const laketickets_days *days, uint32_t run, int32_t today);
bool laketickets_put_since(const laketickets_item *item, uint64_t start, core_buf_t *out);

#endif
