#ifndef LIB_DRV_FIGUREFILE_FIGUREFILE_H
#define LIB_DRV_FIGUREFILE_FIGUREFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"

enum {
    FIGUREFILE_FILES = 8,
    FIGUREFILE_ROWS = 256,
    FIGUREFILE_COLUMNS = 32,
    FIGUREFILE_LINE_BYTES = 4096,
    FIGUREFILE_BYTES = 65536,
    FIGUREFILE_NAME_BYTES = 32,
    FIGUREFILE_ADDRESS_BYTES = 1023,
    FIGUREFILE_LOOK_MS = 5000,
    FIGUREFILE_ONLY_TO_LOOK_AT = 1
};

_Static_assert(FIGUREFILE_ONLY_TO_LOOK_AT == 1, "figures for a screen: none is stored as an event, and nothing may decide on them");

static const uint32_t FIGUREFILE_NO_COLUMN = UINT32_MAX;

typedef enum figurefile_state {
    FIGUREFILE_NOT_KNOWN = 0,
    FIGUREFILE_GOOD,
    FIGUREFILE_GONE,
    FIGUREFILE_REFUSED
} figurefile_state;

typedef enum figurefile_refusal {
    FIGUREFILE_FINE = 0,
    FIGUREFILE_CANNOT_OPEN,
    FIGUREFILE_NOT_PLAIN,
    FIGUREFILE_TOO_BIG,
    FIGUREFILE_NO_HEAD,
    FIGUREFILE_HALF_LINE,
    FIGUREFILE_MANY_ROWS,
    FIGUREFILE_LONG_LINE,
    FIGUREFILE_BAD_BYTE,
    FIGUREFILE_MANY_COLUMNS,
    FIGUREFILE_BAD_HEAD,
    FIGUREFILE_OTHER_COLUMNS
} figurefile_refusal;

typedef struct figurefile_fault {
    figurefile_refusal refusal;
    uint32_t line;
} figurefile_fault;

typedef struct figurefile_table {
    uint32_t file;
    uint32_t columns;
    uint32_t rows;
    core_str_t name;
    int64_t written_ms;
    core_str_t line[FIGUREFILE_ROWS + 1];
} figurefile_table;

typedef struct figurefile_report {
    figurefile_state state;
    figurefile_fault fault;
    uint32_t rows;
    bool has_rows;
    bool age_known;
    int64_t written_ms;
    uint64_t age_ms;
} figurefile_report;

typedef struct figurefile_mark {
    uint64_t size;
    uint64_t number;
    int64_t changed_s;
    int64_t changed_ns;
    bool plain;
} figurefile_mark;

typedef struct figurefile_reading {
    char *bytes;
    size_t capacity;
    size_t length;
    figurefile_mark mark;
} figurefile_reading;

typedef struct figurefile_sys {
    int64_t (*see)(void *context, const char *address, figurefile_mark *mark);
    int64_t (*read)(void *context, const char *address, figurefile_reading *reading);
} figurefile_sys;

extern const figurefile_sys figurefile_sys_libc;

typedef struct figurefile_place {
    core_str_t name;
    core_str_t address;
} figurefile_place;

typedef struct figurefile_take_ops {
    void (*take)(void *context, const figurefile_table *table);
} figurefile_take_ops;

typedef struct figurefile_config {
    const figurefile_sys *sys;
    void *sys_context;
    ports_clock_t mono;
    ports_wall_t wall;
    const figurefile_place *places;
    uint32_t count;
    const figurefile_take_ops *take;
    void *take_context;
} figurefile_config;

typedef struct figurefile_slot {
    char name[FIGUREFILE_NAME_BYTES + 1];
    char address[FIGUREFILE_ADDRESS_BYTES + 1];
    figurefile_mark seen;
    figurefile_mark done;
    figurefile_state state;
    figurefile_fault fault;
    uint32_t rows;
    bool is_seen;
    bool is_done;
    bool has_rows;
    int64_t written_ms;
} figurefile_slot;

typedef struct figurefile {
    figurefile_config config;
    figurefile_slot slot[FIGUREFILE_FILES];
    figurefile_table table;
    uint64_t looked_ms;
    bool looked;
    char bytes[FIGUREFILE_BYTES];
} figurefile;

__attribute__((warn_unused_result)) bool figurefile_init(figurefile *files, const figurefile_config *config);
__attribute__((warn_unused_result)) drv figurefile_driver(figurefile *files);
void figurefile_turn(figurefile *files);
__attribute__((warn_unused_result)) figurefile_report figurefile_report_of(const figurefile *files, uint32_t file);

__attribute__((warn_unused_result)) figurefile_fault figurefile_read(core_str_t text, figurefile_table *table);
__attribute__((warn_unused_result)) core_str_t figurefile_cell(const figurefile_table *table, uint32_t row, uint32_t column);
__attribute__((warn_unused_result)) uint32_t figurefile_column(const figurefile_table *table, core_str_t name);

#endif
