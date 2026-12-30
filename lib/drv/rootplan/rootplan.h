#ifndef LIB_DRV_ROOTPLAN_ROOTPLAN_H
#define LIB_DRV_ROOTPLAN_ROOTPLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/rootanswer/rootanswer.h"

enum { ROOTPLAN_KEEP_MS = 60000, ROOTPLAN_TRIES = 2 };

typedef enum { ROOTPLAN_NOBODY = 0, ROOTPLAN_SERVED, ROOTPLAN_RUNNING, ROOTPLAN_ORDERED, ROOTPLAN_SOURCES } rootplan_source;
typedef enum { ROOTPLAN_LEAVES = 0, ROOTPLAN_HAS_IT, ROOTPLAN_TRIES_IT } rootplan_sight;
typedef enum { ROOTPLAN_SWITCHED = 0, ROOTPLAN_CAME_BACK, ROOTPLAN_REFUSED, ROOTPLAN_AT_START, ROOTPLAN_UNBLAMED } rootplan_end;
typedef enum { ROOTPLAN_LOADED = 0, ROOTPLAN_UNREAD, ROOTPLAN_DAMAGED } rootplan_loaded;
typedef enum { ROOTPLAN_UNCOUNTED = 0, ROOTPLAN_IN_MARK, ROOTPLAN_IN_ANSWER } rootplan_book;

typedef struct rootplan_order {
    uint64_t number;
    const char *digest;
} rootplan_order;

typedef struct rootplan_ended {
    rootplan_end end;
    const char *digest;
    const char *sentence;
} rootplan_ended;

typedef struct rootplan {
    rootanswer answer;
    char serving[ROOTANSWER_HEX_BYTES + 1];
    uint64_t after;
    uint64_t keep_ms;
    rootplan_book book;
    const char *why;
    bool failed[ROOTPLAN_SOURCES];
    bool used_up;
    bool begins_anew;
    bool tried_at_start;
    bool tries_it;
    bool owes_mark;
    bool own_end_booked;
    bool unwritten;
} rootplan;

__attribute__((warn_unused_result)) rootplan_source rootplan_first(const rootplan *plan, const rootplan_order *order);
__attribute__((warn_unused_result)) rootplan_source rootplan_instead(const rootplan *plan, const rootplan_order *order);
void rootplan_fails(rootplan *plan, rootplan_source source);
void rootplan_takes(rootplan *plan, rootplan_source source, const rootplan_order *order);
void rootplan_takes_instead(rootplan *plan, rootplan_source source, const rootplan_order *order);

void rootplan_serves(rootplan *plan, uint64_t now_ms);
__attribute__((warn_unused_result)) rootplan_sight rootplan_sees(rootplan *plan, const rootplan_order *order, uint64_t now_ms);
__attribute__((warn_unused_result)) bool rootplan_wants_back(rootplan *plan, const rootplan_order *order);
void rootplan_refuses(rootplan *plan, const char *sentence);
void rootplan_ends(rootplan *plan, const rootplan_ended *how);

__attribute__((warn_unused_result)) rootplan_loaded rootplan_load(rootplan *plan, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootplan_keep(rootplan *plan, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootplan_begins(rootplan *plan, const ports_kfs_t *data, const rootanswer_place *place);
__attribute__((warn_unused_result)) bool rootplan_settles(rootplan *plan, const ports_kfs_t *data, const rootplan_ended *how);
__attribute__((warn_unused_result)) bool rootplan_counts(rootplan *plan, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootplan_stops(rootplan *plan, const ports_kfs_t *data);
__attribute__((warn_unused_result)) bool rootplan_gives_up(rootplan *plan, const ports_kfs_t *data);

#endif
