#ifndef LIB_DS_RELLINE_RELLINE_H
#define LIB_DS_RELLINE_RELLINE_H

#include <stdbool.h>
#include <stdint.h>

enum { RELLINE_DIGEST_BYTES = 32, RELLINE_APPS = 16, RELLINE_ALL_APPS = 65535, RELLINE_RELEASES = 64 };
enum { RELLINE_CHANGES = 512, RELLINE_SYSTEMS = 16, RELLINE_REPAIRS = 16 };

typedef struct relline_digest {
    uint8_t bytes[RELLINE_DIGEST_BYTES];
} relline_digest;

typedef struct relline_system {
    relline_digest digest;
    uint32_t system;
} relline_system;

typedef struct relline_change {
    uint64_t approval;
    uint32_t number;
    uint32_t version;
} relline_change;

typedef struct relline_landed {
    relline_change change;
    uint32_t apps;
} relline_landed;

typedef struct relline_order {
    const relline_landed *landed;
    const relline_system *systems;
    relline_digest program;
    uint32_t landed_count;
    uint32_t system_count;
    uint32_t from;
    uint32_t version;
    uint32_t repair;
} relline_order;

typedef struct relline_release {
    relline_change changes[RELLINE_CHANGES];
    relline_change repairs[RELLINE_REPAIRS];
    relline_system systems[RELLINE_SYSTEMS];
    relline_digest program;
    uint32_t number;
    uint32_t from;
    uint32_t version;
    uint32_t change_count;
    uint32_t repair_count;
    uint32_t system_count;
    uint32_t unapproved;
} relline_release;

typedef struct relline {
    relline_release releases[RELLINE_RELEASES];
    uint32_t app;
    uint32_t newest;
    uint32_t kept;
} relline;

typedef enum {
    RELLINE_DONE = 0,
    RELLINE_RELEASES_FULL,
    RELLINE_NO_SUCH_RELEASE,
    RELLINE_OLDER_PLACE,
    RELLINE_REPAIRS_FULL,
    RELLINE_SYSTEMS_FULL,
    RELLINE_NO_DIGEST,
    RELLINE_BAD_ROW,
    RELLINE_CHANGES_FULL,
    RELLINE_TWICE,
    RELLINE_NO_REPAIR,
    RELLINE_LAST_ONE,
    RELLINE_NOT_KEPT,
    RELLINE_NO_ROOM
} relline_rc;

typedef struct relline_answer {
    relline_rc rc;
    uint32_t number;
    uint32_t unapproved;
    bool complete;
} relline_answer;

typedef struct relline_list {
    relline_change *rows;
    uint32_t room;
    uint32_t count;
} relline_list;

typedef struct relline_difference {
    relline_list gained;
    relline_list lost;
} relline_difference;

__attribute__((warn_unused_result)) bool relline_begin(relline *line, uint32_t app);
__attribute__((warn_unused_result)) relline_answer relline_cut(relline *line, const relline_order *order);
__attribute__((warn_unused_result)) relline_rc relline_forget(relline *line);
__attribute__((warn_unused_result)) const relline_release *relline_find(const relline *line, uint32_t number);
__attribute__((warn_unused_result)) const relline_change *relline_unapproved(const relline_release *release, uint32_t place);
__attribute__((warn_unused_result)) relline_rc relline_between(const relline *line, uint32_t before, uint32_t after, relline_difference *difference);

#endif
