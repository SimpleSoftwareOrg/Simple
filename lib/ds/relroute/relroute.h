#ifndef LIB_DS_RELROUTE_RELROUTE_H
#define LIB_DS_RELROUTE_RELROUTE_H

#include <stdbool.h>
#include <stdint.h>

enum { RELROUTE_PROPERTIES = 4, RELROUTE_WHOLE = 10000 };

typedef enum { RELROUTE_OLD = 0, RELROUTE_NEW } relroute_version;

typedef struct relroute_share {
    uint64_t release;
    uint64_t always;
    uint64_t value;
    uint32_t property;
    uint32_t parts;
    bool all;
} relroute_share;

typedef struct relroute_known {
    uint64_t customer;
    uint64_t properties[RELROUTE_PROPERTIES];
} relroute_known;

typedef struct relroute_field {
    uint16_t offset;
    uint16_t width;
} relroute_field;

typedef struct relroute_row {
    uint16_t kind;
    relroute_field customer;
    relroute_field properties[RELROUTE_PROPERTIES];
} relroute_row;

typedef struct relroute_table {
    const relroute_row *rows;
    uint32_t count;
} relroute_table;

typedef struct relroute_event {
    const unsigned char *bytes;
    uint32_t length;
    uint16_t kind;
} relroute_event;

typedef enum { RELROUTE_READ = 0, RELROUTE_NO_ROW, RELROUTE_REFUSED } relroute_reading;

__attribute__((warn_unused_result)) relroute_reading relroute_key(const relroute_table *table, const relroute_event *event, relroute_known *known);
__attribute__((warn_unused_result)) relroute_version relroute_version_of(const relroute_share *share, const relroute_known *known);

#endif
