#ifndef TOOLS_WHATSHIPS_WHATSHIPS_H
#define TOOLS_WHATSHIPS_WHATSHIPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/relclass/relclass.h"

enum { WHATSHIPS_APPS = 8, WHATSHIPS_ROOMS = 64, WHATSHIPS_SYSTEMS = 16, WHATSHIPS_PARTS = 16384, WHATSHIPS_FOLDERS = 512 };
enum { WHATSHIPS_FINE = 0, WHATSHIPS_TOO_MUCH = 5, WHATSHIPS_NOT_WRITTEN = 6 };

typedef struct whatships_part {
    core_str_t system;
    core_str_t label;
    relclass_digest digest;
} whatships_part;

typedef struct whatships_app {
    core_str_t name;
    relclass_digest digest;
    uint64_t room_bytes;
    uint32_t rooms;
    uint32_t systems;
    uint32_t first;
    uint32_t count;
} whatships_app;

typedef struct whatships_shot {
    core_str_t commit;
    uint32_t app_count;
    uint32_t part_count;
    whatships_app apps[WHATSHIPS_APPS];
    whatships_part parts[WHATSHIPS_PARTS];
} whatships_shot;

typedef enum { WHATSHIPS_SAME = 1, WHATSHIPS_CHANGED, WHATSHIPS_NEW, WHATSHIPS_GONE } whatships_program;

typedef struct whatships_change {
    const whatships_app *before;
    const whatships_app *after;
    whatships_program program;
    uint32_t system_count;
    uint32_t folder_count;
    uint32_t folders_changed;
    uint32_t modules;
    core_str_t systems[2 * WHATSHIPS_SYSTEMS];
    core_str_t folders[WHATSHIPS_FOLDERS];
    relclass_folder marks[WHATSHIPS_FOLDERS];
} whatships_change;

typedef struct whatships_walk {
    const whatships_shot *before;
    const whatships_shot *after;
    uint32_t at_before;
    uint32_t at_after;
} whatships_walk;

typedef struct whatships_mark {
    const char *path;
    uint32_t marks;
} whatships_mark;

typedef struct whatships_limit {
    const char *app;
    uint64_t bytes;
} whatships_limit;

typedef struct whatships_limits {
    const whatships_limit *rows;
    uint32_t count;
} whatships_limits;

extern const whatships_mark whatships_mark_table[];
extern const uint32_t whatships_mark_count;
extern const whatships_limit whatships_limit_table[];
extern const uint32_t whatships_limit_count;

int whatships_order(core_str_t one, core_str_t other);
uint32_t whatships_read(core_str_t text, whatships_shot *shot);
bool whatships_next(whatships_walk *walk, whatships_change *change);
relclass_folder whatships_marks_of(const whatships_mark *table, uint32_t count, core_str_t folder);
bool whatships_is_module(core_str_t folder);
void whatships_facts(const whatships_change *change, relclass_facts *facts);
uint64_t whatships_limit_of(const whatships_limits *limits, core_str_t app);
uint64_t whatships_too_much(const whatships_change *change, uint64_t limit_bytes);
void whatships_write(const whatships_change *change, core_buf_t *text);
void whatships_write_memory(const whatships_change *change, uint64_t limit_bytes, core_buf_t *text);
int whatships_show(whatships_walk *walk, const whatships_limits *limits, whatships_change *change, core_buf_t *text);

#endif
