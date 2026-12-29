#ifndef APPS_FACTORY_LOOP_ISSUE_LOOPGITHUB_H
#define APPS_FACTORY_LOOP_ISSUE_LOOPGITHUB_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/issue/loopissue.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { LOOPGITHUB_CHECKS = 100, LOOPGITHUB_PARENTS = 3 };

extern const char loopgithub_pull_query[];
extern const char loopgithub_queue_query[];

typedef struct loopgithub_pull {
    core_str_t node;
    core_str_t state;
    core_str_t head;
    core_str_t tree;
    core_str_t parent[LOOPGITHUB_PARENTS];
    core_str_t bad[LOOPGITHUB_CHECKS];
    int64_t run[LOOPGITHUB_CHECKS];
    core_str_t failed;
    int64_t job;
    uint32_t parents;
    uint32_t bads;
    uint32_t runs;
    bool conflict;
    bool queued;
    bool green;
    bool red;
} loopgithub_pull;

__attribute__((warn_unused_result)) bool loopgithub_read_issue(core_arena_t *arena, core_str_t text, loopissue *issue);
__attribute__((warn_unused_result)) bool loopgithub_read_state(core_arena_t *arena, core_str_t text, core_str_t *state);
__attribute__((warn_unused_result)) bool loopgithub_read_deploy(core_arena_t *arena, core_str_t text, core_str_t *conclusion);
__attribute__((warn_unused_result)) bool loopgithub_read_pulls(core_arena_t *arena, core_str_t text, loopissue_pulls *pulls);
__attribute__((warn_unused_result)) bool loopgithub_read_pull(core_arena_t *arena, core_str_t text, core_str_t required, loopgithub_pull *pull);
void loopgithub_put_log(core_str_t log, size_t most, core_buf_t *into);

#endif
