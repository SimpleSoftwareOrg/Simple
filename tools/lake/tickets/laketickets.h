#ifndef TOOLS_LAKE_TICKETS_LAKETICKETS_H
#define TOOLS_LAKE_TICKETS_LAKETICKETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/issuetext/issuetext.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    LAKETICKETS_PROJECTS_MOST = 64,
    LAKETICKETS_NAME_BYTES = 64,
    LAKETICKETS_REPOSITORY_BYTES = 140,
    LAKETICKETS_MEMBERS_MOST = 1024,
    LAKETICKETS_LOGIN_BYTES = 64,
    LAKETICKETS_ROWS_MOST = 2048,
    LAKETICKETS_CLOSED_MOST = 32768,
    LAKETICKETS_TIES_MOST = (LAKETICKETS_ROWS_MOST + 1) * FMTISSUE_NUMBERS,
    LAKETICKETS_TITLE_BYTES = 200,
    LAKETICKETS_DIGEST_BYTES = 32,
    LAKETICKETS_RING_MOST = 16,
    LAKETICKETS_TEXT_BYTES = 262144,
    LAKETICKETS_CHUNK_BYTES = 65536,
    LAKETICKETS_LINE_BYTES = 32768
};

typedef enum {
    LAKETICKETS_DONE = 0,
    LAKETICKETS_UNREAD,
    LAKETICKETS_NO_LIST,
    LAKETICKETS_TOO_MANY
} laketickets_code;

typedef enum {
    LAKETICKETS_OPEN = 0,
    LAKETICKETS_CLOSED,
    LAKETICKETS_MISSING,
    LAKETICKETS_NOT_GIVEN
} laketickets_state;

typedef enum {
    LAKETICKETS_LOOK = 0,
    LAKETICKETS_TREE,
    LAKETICKETS_PART,
    LAKETICKETS_TASK,
    LAKETICKETS_NOTE
} laketickets_future;

typedef enum {
    LAKETICKETS_UNREADABLE = 1,
    LAKETICKETS_TOO_LONG = 2,
    LAKETICKETS_TWICE = 4,
    LAKETICKETS_RING = 8,
    LAKETICKETS_PARENT_RING = 16,
    LAKETICKETS_TWO_PARENTS = 32,
    LAKETICKETS_CUT = 64,
    LAKETICKETS_PARENT_CLOSED = 128,
    LAKETICKETS_PARENT_MISSING = 256,
    LAKETICKETS_PARENT_NOT_GIVEN = 512,
    LAKETICKETS_ORDER_MISSING = 1024,
    LAKETICKETS_ORDER_NOT_GIVEN = 2048,
    LAKETICKETS_NO_GOAL = 4096,
    LAKETICKETS_NO_DONE = 8192
} laketickets_reason;

typedef struct laketickets_project {
    core_str_t name;
    core_str_t repository;
    uint32_t place;
    bool is_private;
} laketickets_project;

typedef struct laketickets_tie {
    uint32_t project;
    uint32_t number;
    uint32_t row;
    laketickets_state state;
    bool is_child;
} laketickets_tie;

typedef struct laketickets_row {
    uint64_t length;
    uint32_t project;
    uint32_t number;
    uint32_t title_length;
    uint32_t first_tie;
    uint32_t tie_count;
    uint32_t boxes_open;
    uint32_t boxes_ticked;
    uint32_t look;
    uint32_t ring_length;
    uint32_t ring[LAKETICKETS_RING_MOST];
    laketickets_tie parent;
    laketickets_future becomes;
    bool has_parent;
    bool is_listed;
    bool has_digest;
    bool is_user;
    bool is_main;
    bool has_goal;
    bool has_done;
    uint8_t digest[LAKETICKETS_DIGEST_BYTES];
    char title[LAKETICKETS_TITLE_BYTES];
} laketickets_row;

typedef struct laketickets_count {
    uint32_t listed;
    uint32_t closed;
    uint32_t rows;
} laketickets_count;

typedef struct laketickets_number {
    uint32_t project;
    uint32_t number;
} laketickets_number;

typedef size_t (*laketickets_read_fn)(void *context, char *place, size_t room);

typedef struct laketickets_source {
    laketickets_read_fn read;
    void *context;
} laketickets_source;

typedef struct laketickets_book {
    laketickets_project projects[LAKETICKETS_PROJECTS_MOST];
    laketickets_count counts[LAKETICKETS_PROJECTS_MOST];
    core_str_t members[LAKETICKETS_MEMBERS_MOST];
    laketickets_row rows[LAKETICKETS_ROWS_MOST];
    laketickets_number closed[LAKETICKETS_CLOSED_MOST];
    laketickets_tie ties[LAKETICKETS_TIES_MOST];
    uint32_t project_count;
    uint32_t member_count;
    uint32_t row_count;
    uint32_t closed_count;
    uint32_t tie_count;
    uint32_t seen_fields;
    bool is_closed;
    laketickets_code code;
    laketickets_source source;
    laketickets_row now;
    fmtissue parts;
    jpull_t pull;
    jpull_tok_t token;
    char text[LAKETICKETS_TEXT_BYTES];
    char chunk[LAKETICKETS_CHUNK_BYTES];
    uint32_t queue[LAKETICKETS_ROWS_MOST];
    uint32_t came[LAKETICKETS_ROWS_MOST];
    uint32_t depth[LAKETICKETS_ROWS_MOST];
    uint32_t seen[LAKETICKETS_ROWS_MOST];
} laketickets_book;

void laketickets_start(laketickets_book *book);
bool laketickets_add_project(laketickets_book *book, const laketickets_project *project);
bool laketickets_add_members(laketickets_book *book, core_str_t text, uint32_t *line);
laketickets_code laketickets_read(laketickets_book *book, uint32_t project, const laketickets_source *source);
void laketickets_finish(laketickets_book *book);
void laketickets_put_fault(laketickets_code code, const char *path, core_buf_t *line);
void laketickets_put_head(core_buf_t *line);
bool laketickets_put_row(const laketickets_book *book, uint32_t row, core_buf_t *line);
bool laketickets_put_json(const laketickets_book *book, uint32_t row, core_buf_t *line);

#endif
