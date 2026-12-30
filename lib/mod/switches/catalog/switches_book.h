#ifndef LIB_MOD_SWITCHES_CATALOG_SWITCHES_BOOK_H
#define LIB_MOD_SWITCHES_CATALOG_SWITCHES_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/relroute/relroute.h"
#include "lib/mod/switches/catalog/switches_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum { SWITCHES_NEVER_SET = 0, SWITCHES_TAKE_OUT_DAYS = 90, SWITCHES_ABSENT_DAYS = 400, SWITCHES_DROPPED_NAMES = 8 };

enum { SWITCHES_REACH_UNKNOWN = 0, SWITCHES_TO_ONE = 1, SWITCHES_TO_A_SHARE = 2, SWITCHES_TO_ALL = 3 };

typedef struct switches_entry {
    switches_row row;
    uint64_t person;
    uint64_t question;
    int64_t set_us;
    int64_t fully_on_us;
    int64_t absent_us;
    uint64_t absent_seq;
    uint64_t order;
    uint32_t value;
    uint32_t parts;
    uint32_t set_by;
    uint8_t state;
    uint8_t property;
    bool absent;
    uint8_t reserved;
} switches_entry;

typedef struct switches_dropped {
    char name[SWITCHES_NAME_MOST];
    uint16_t name_bytes;
    uint16_t reserved[3];
} switches_dropped;

typedef struct switches_book {
    uint32_t count;
    uint32_t refused;
    uint32_t dropped;
    uint32_t finished;
    switches_dropped last_dropped[SWITCHES_DROPPED_NAMES];
    switches_entry entries[SWITCHES_MOST];
} switches_book;

typedef enum switches_answer {
    SWITCHES_TAKEN = 0,
    SWITCHES_UNKNOWN_NAME,
    SWITCHES_UNKNOWN_STATE,
    SWITCHES_WITHOUT_PERSON,
    SWITCHES_WITHOUT_VALUE,
    SWITCHES_BAD_SHARE,
    SWITCHES_IS_ABSENT,
    SWITCHES_OUT_OF_DATE
} switches_answer;

typedef struct switches_code {
    const char *name;
    const char *about;
    bool starts_on;
} switches_code;

typedef struct switches_table {
    const switches_code *codes;
    uint16_t count;
    uint16_t reserved[3];
} switches_table;

typedef struct switches_next {
    core_str_t name;
    uint8_t reach;
} switches_next;

typedef struct switches_asker {
    uint64_t customer;
    const switches_next *next;
    uint32_t next_count;
} switches_asker;

typedef struct switches_new {
    core_str_t name;
    core_str_t about;
    uint64_t order;
    uint8_t reach;
} switches_new;

_Static_assert(sizeof(switches_entry) == 288, "an entry is 288 bytes");
_Static_assert(offsetof(switches_entry, reserved) == 287, "an entry has no hidden bytes");
_Static_assert(sizeof(switches_book) == 37328, "the book is 37,328 bytes");

__attribute__((warn_unused_result)) bool switches_table_good(const switches_table *table);
__attribute__((warn_unused_result)) switches_row switches_row_of(const switches_code *code);

__attribute__((warn_unused_result)) ev_head switches_routed_head(const ev_head *head);
void switches_book_on_declared(switches_book *book, const ev_head *head, const switches_declared *event, ev_bytes tail);
void switches_book_on_set(switches_book *book, const ev_head *head, const switches_set *event, ev_bytes tail);

__attribute__((warn_unused_result)) const switches_entry *switches_find(const switches_book *book, core_str_t name);
__attribute__((warn_unused_result)) uint32_t switches_last_dropped(const switches_book *book, core_str_t *list, uint32_t room);
__attribute__((warn_unused_result)) switches_answer switches_may_set(const switches_book *book, const switches_set *event, core_str_t name);
__attribute__((warn_unused_result)) bool switches_on(const switches_book *book, core_str_t name, const relroute_known *known);
__attribute__((warn_unused_result)) uint32_t switches_list(const switches_book *book, const switches_entry **list, uint32_t room);
__attribute__((warn_unused_result)) uint32_t switches_for(const switches_book *book, const switches_asker *asker, switches_new *list, uint32_t room);
__attribute__((warn_unused_result)) uint32_t switches_to_take_out(const switches_book *book, int64_t now_us, const switches_entry **list, uint32_t room);

#endif
