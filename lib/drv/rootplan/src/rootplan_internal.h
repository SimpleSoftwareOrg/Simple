#ifndef LIB_DRV_ROOTPLAN_SRC_ROOTPLAN_INTERNAL_H
#define LIB_DRV_ROOTPLAN_SRC_ROOTPLAN_INTERNAL_H

#include "lib/drv/rootplan/rootplan.h"

typedef enum { ROOTPLAN_MARKED = 0, ROOTPLAN_NO_ROOM, ROOTPLAN_NO_MARK } rootplan_wrote;

typedef struct rootplan_mark {
    uint64_t number;
    uint64_t tries;
    uint64_t ends;
} rootplan_mark;

void rootplan_open(rootplan *plan, const rootanswer *answer, const rootplan_mark *mark);
__attribute__((warn_unused_result)) rootplan_mark rootplan_next_mark(const rootplan *plan);
void rootplan_marked(rootplan *plan, rootplan_wrote wrote);
__attribute__((warn_unused_result)) bool rootplan_unmark(const ports_kfs_t *data);
__attribute__((warn_unused_result)) rootplan_book rootplan_takes_back(rootplan *plan);

__attribute__((warn_unused_result)) bool rootplan_same(const char *left, const char *right);
void rootplan_name(char *into, const char *digest);
void rootplan_state(rootplan *plan, rootanswer_state state, const char *sentence);
void rootplan_forget_served(rootplan *plan);
void rootplan_now_serves(rootplan *plan, const char *digest, const char *sentence);
__attribute__((warn_unused_result)) bool rootplan_can(const rootplan *plan, rootplan_source source);
__attribute__((warn_unused_result)) bool rootplan_is_used_up(const rootplan *plan, const rootplan_order *order);
void rootplan_number(rootplan *plan, uint64_t number);

#endif
