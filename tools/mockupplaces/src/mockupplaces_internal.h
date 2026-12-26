#ifndef TOOLS_MOCKUPPLACES_SRC_MOCKUPPLACES_INTERNAL_H
#define TOOLS_MOCKUPPLACES_SRC_MOCKUPPLACES_INTERNAL_H

#include <stddef.h>

#include "lib/fmt/jdom/jdom.h"
#include "tools/mockupplaces/mockupplaces.h"

enum {
    MOCKUPPLACES_ROWS = 64,
    MOCKUPPLACES_PLACE_BYTES = 64,
    MOCKUPPLACES_STACK = 128,
    MOCKUPPLACES_STEPS = 4096,
    MOCKUPPLACES_DEPTH = 16
};

typedef enum {
    MOCKUPPLACES_OPEN = 0,
    MOCKUPPLACES_PART,
    MOCKUPPLACES_PARTS,
    MOCKUPPLACES_ACTION,
    MOCKUPPLACES_BOUND,
    MOCKUPPLACES_PLAIN
} mockupplaces_kind;

typedef struct mockupplaces_step {
    const json_value_t *schema;
    const json_value_t *document;
    char place[MOCKUPPLACES_PLACE_BYTES];
    uint32_t depth;
    uint8_t reserved[4];
} mockupplaces_step;

typedef struct mockupplaces_row {
    char place[MOCKUPPLACES_PLACE_BYTES];
    mockupplaces_kind kind;
} mockupplaces_row;

typedef struct mockupplaces_job {
    core_buf_t *source;
    core_buf_t *fault;
    const json_value_t *common;
    const json_value_t *extensions;
    const json_value_t *functions;
    const json_value_t *catalogs[MOCKUPPLACES_CATALOGS];
    core_str_t owner;
    uint32_t catalog_count;
    uint32_t row_count;
    uint32_t waiting;
    uint32_t first;
    uint32_t components;
    uint32_t marked;
    mockupplaces_row rows[MOCKUPPLACES_ROWS];
    mockupplaces_step stack[MOCKUPPLACES_STACK];
} mockupplaces_job;

const json_value_t *mockupplaces_get(const json_value_t *value, const char *key);
core_str_t mockupplaces_text(const json_value_t *value);
bool mockupplaces_is(const json_value_t *value, const char *text);
bool mockupplaces_sound(core_str_t name, const char *more);
bool mockupplaces_fail(const mockupplaces_job *job, core_str_t place, const char *why);
bool mockupplaces_fail_type(const mockupplaces_job *job, core_str_t place, core_str_t type);

bool mockupplaces_put(mockupplaces_job *job, const mockupplaces_step *step, mockupplaces_kind kind);
bool mockupplaces_push(mockupplaces_job *job, const mockupplaces_step *from, const json_value_t *schema);
bool mockupplaces_follow(mockupplaces_job *job, const mockupplaces_step *step);
bool mockupplaces_walk(mockupplaces_job *job, const json_value_t *document, const json_value_t *schema, const json_value_t *more);

void mockupplaces_print_head(const mockupplaces_job *job);
void mockupplaces_print_places(const mockupplaces_job *job);
void mockupplaces_print_component(const mockupplaces_job *job, core_str_t name, uint32_t catalog);
void mockupplaces_print_function(const mockupplaces_job *job, core_str_t name, uint32_t catalog, const char *effect);
void mockupplaces_print_open(const mockupplaces_job *job, const char *what);
void mockupplaces_print_close(const mockupplaces_job *job, const char *what, uint32_t count);

#endif
