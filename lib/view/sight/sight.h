#ifndef LIB_VIEW_SIGHT_SIGHT_H
#define LIB_VIEW_SIGHT_SIGHT_H

#include <stdbool.h>
#include <stdint.h>

enum { SIGHT_ASKERS = 3, SIGHT_ROWS = 10 };

typedef enum { SIGHT_OWNER = 1, SIGHT_MEMBER, SIGHT_AGENT } sight_who;

typedef enum {
    SIGHT_WORK = 1,
    SIGHT_VERSION,
    SIGHT_ACCOUNT,
    SIGHT_MACHINE,
    SIGHT_PERSON,
    SIGHT_KEY_NAME,
    SIGHT_CONTENT,
    SIGHT_REPORT,
    SIGHT_TEAM_DOCUMENT,
    SIGHT_OWNER_DOCUMENT
} sight_kind;

typedef enum {
    SIGHT_ALWAYS = 1,
    SIGHT_OWN = 2,
    SIGHT_SHARED = 4,
    SIGHT_OF_TASK = 8,
    SIGHT_OF_PROJECT = 16,
    SIGHT_MAY_USE = 32,
    SIGHT_WITH_REASON = 64
} sight_when;

typedef struct sight_cell {
    uint32_t whole;
    uint32_t shape;
} sight_cell;

typedef struct sight_row {
    sight_kind kind;
    sight_cell cells[SIGHT_ASKERS];
} sight_row;

typedef struct sight_table {
    const sight_row *rows;
    uint32_t count;
} sight_table;

typedef struct sight_asker {
    uint32_t person;
    sight_who who;
} sight_asker;

typedef struct sight_thing {
    const uint32_t *shared_with;
    uint32_t shared_count;
    uint32_t whose;
    sight_kind kind;
    bool of_task;
    bool of_project;
    bool may_use;
    bool with_reason;
} sight_thing;

typedef enum { SIGHT_NOT_AT_ALL = 0, SIGHT_WITHOUT_CONTENT, SIGHT_WHOLE } sight_answer;

extern const sight_table sight_first;

__attribute__((warn_unused_result)) sight_answer sight_see(const sight_table *table, const sight_asker *asker, const sight_thing *thing);

#endif
