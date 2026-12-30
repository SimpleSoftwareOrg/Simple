#ifndef LIB_DS_LANDBOOK_LANDBOOK_H
#define LIB_DS_LANDBOOK_LANDBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDBOOK_REDS = 8, LANDBOOK_MACHINES = 32, LANDBOOK_SLOTS = 8 };

typedef struct landbook_key {
    uint64_t tree;
    uint32_t check;
} landbook_key;

typedef enum { LANDBOOK_MACHINE_FAILED = 0, LANDBOOK_RED, LANDBOOK_GREEN } landbook_said;

typedef struct landbook_run {
    landbook_key key;
    uint32_t number;
    uint32_t machine;
    landbook_said said;
} landbook_run;

typedef struct landbook_row {
    uint64_t tree;
    uint32_t check;
    uint32_t newest;
    uint32_t red_runs[LANDBOOK_REDS];
    uint8_t red_machines[LANDBOOK_REDS];
    uint32_t reds;
    uint32_t green_machines;
} landbook_row;

_Static_assert(sizeof(landbook_row) == 64, "a row is 64 bytes");

typedef enum { LANDBOOK_ADDED = 0, LANDBOOK_SEEN, LANDBOOK_FULL, LANDBOOK_PUSHED_OUT } landbook_rc;

typedef struct landbook_seen {
    uint32_t reds;
    uint32_t red_machines;
    bool green;
} landbook_seen;

__attribute__((warn_unused_result)) landbook_rc landbook_add(landbook_row *rows, uint32_t capacity, const landbook_run *run);
__attribute__((warn_unused_result)) landbook_seen landbook_look(const landbook_row *rows, uint32_t capacity, const landbook_key *key);
__attribute__((warn_unused_result)) bool landbook_unsteady(const landbook_row *rows, uint32_t capacity, uint32_t check);
__attribute__((warn_unused_result)) uint32_t landbook_doubts(const landbook_row *rows, uint32_t capacity, uint32_t machine);

#endif
