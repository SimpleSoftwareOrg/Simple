#ifndef APPS_FACTORY_STARTER_SRC_STARTER_SHELF_H
#define APPS_FACTORY_STARTER_SRC_STARTER_SHELF_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/starter/starter_rules.h"
#include "lib/drv/verstore/verstore.h"
#include "lib/ds/verbook/verbook.h"

enum { STARTER_PERSON = 1 };

typedef struct starter_shelf {
    verstore store;
    verbook book;
    verbook next;
    verstore_version versions[VERSTORE_VERSIONS];
    char text[VERBOOK_TEXT_MOST];
    const char *said;
    bool whole;
    bool no_way;
} starter_shelf;

typedef struct starter_act {
    uint64_t time_ms;
    uint64_t who;
    const char *reason;
} starter_act;

void starter_shelf_open(starter_shelf *shelf, ports_kfs_t files);
__attribute__((warn_unused_result)) bool starter_shelf_current(const starter_shelf *shelf, verbook_digest *digest);
__attribute__((warn_unused_result)) bool starter_shelf_back(starter_shelf *shelf, const starter_act *act, uint64_t *tried);
__attribute__((warn_unused_result)) bool starter_shelf_take(starter_shelf *shelf, const starter_act *act, const verbook_digest *digest);
__attribute__((warn_unused_result)) bool starter_shelf_rule(starter_shelf *shelf, const starter_act *act, starter_call call);

#endif
