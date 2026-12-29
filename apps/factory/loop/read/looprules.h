#ifndef APPS_FACTORY_LOOP_READ_LOOPRULES_H
#define APPS_FACTORY_LOOP_READ_LOOPRULES_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/read/loopread.h"
#include "lib/base/core/str.h"

typedef enum looprules_kind {
    LOOPRULES_GOOD = 0,
    LOOPRULES_LIMIT,
    LOOPRULES_LOGIN,
    LOOPRULES_NETWORK,
    LOOPRULES_MACHINE,
    LOOPRULES_LOST,
    LOOPRULES_SILENT,
    LOOPRULES_FAILED,
    LOOPRULES_EMPTY,
    LOOPRULES_REFUSED,
    LOOPRULES_CONFLICT,
    LOOPRULES_STEPS,
    LOOPRULES_SECRET,
    LOOPRULES_UNFIT,
    LOOPRULES_PERSON,
    LOOPRULES_UNKNOWN,
    LOOPRULES_KINDS,
    LOOPRULES_WORKS,
    LOOPRULES_PUBLISH,
    LOOPRULES_PUBLISHED
} looprules_kind;

typedef enum looprules_then { LOOPRULES_READ = 0, LOOPRULES_AGAIN, LOOPRULES_ON, LOOPRULES_ASIDE, LOOPRULES_STOP } looprules_then;

typedef struct looprules_next {
    looprules_then then;
    bool bad;
    int64_t wait;
} looprules_next;

extern const char looprules_only_starts[];
extern const char looprules_ends_runs[];

__attribute__((warn_unused_result)) const char *looprules_name(looprules_kind kind);
__attribute__((warn_unused_result)) looprules_kind looprules_kind_of(core_str_t name);
__attribute__((warn_unused_result)) bool looprules_together(looprules_kind kind);
__attribute__((warn_unused_result)) looprules_kind looprules_ending(const loopread_view *view);
__attribute__((warn_unused_result)) looprules_next looprules_rule(looprules_kind kind, uint32_t before);
__attribute__((warn_unused_result)) bool looprules_publish_again(core_str_t state, uint32_t before);

#endif
