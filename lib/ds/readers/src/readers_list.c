#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/src/readers_internal.h"

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static uint32_t share(uint32_t modules, uint32_t most) {
    return modules / most + (modules % most != 0 ? 1u : 0u);
}

static void add(readers_answer *answer, readers_role role, uint32_t first, uint32_t count) {
    answer->tasks[answer->count] = (readers_task){.role = role, .first = first, .count = count};
    answer->count++;
}

static void add_parts(readers_answer *answer, readers_role role, uint32_t modules, uint32_t readers) {
    uint32_t first = 0;
    for (uint32_t index = 0; index < readers; index++) {
        uint32_t count = modules / readers + (index < modules % readers ? 1u : 0u);
        add(answer, role, first, count);
        first += count;
    }
}

static bool begins(const readers_who *author, readers_answer *answer) {
    memset(answer, 0, sizeof *answer);
    if (author->number == 0) answer->rc = READERS_NO_AUTHOR;
    return author->number != 0;
}

static bool fits(readers_answer *answer) {
    if (answer->wanted > READERS_TASKS_MOST) answer->rc = READERS_SPLIT;
    return answer->rc == READERS_LISTED;
}

readers_rc readers_of_design(const readers_who *author, uint32_t modules, readers_answer *answer) {
    uint32_t all = larger(modules, 1);
    uint32_t parts = share(all, READERS_CRITIC_MODULES);
    if (!begins(author, answer)) return answer->rc;
    answer->wanted = parts + 1;
    if (!fits(answer)) return answer->rc;
    add_parts(answer, READERS_CRITIC, all, parts);
    add(answer, READERS_EXAMPLES, 0, all);
    return answer->rc;
}

readers_rc readers_of_change(const readers_change *facts, readers_answer *answer) {
    uint32_t all = larger(larger(facts->modules, facts->code_modules), 1);
    uint32_t parts = share(all, READERS_PART_MODULES);
    if (!begins(&facts->author, answer)) return answer->rc;
    answer->class = readers_class_of(facts);
    answer->wanted = parts + (all > 1 ? 1u : 0u) + (answer->class == READERS_CLASS_3 ? 1u : 0u);
    if (!fits(answer)) return answer->rc;
    if (all > 1) add_parts(answer, READERS_PART, all, parts);
    add(answer, all > 1 ? READERS_WHOLE : READERS_PART_AND_WHOLE, 0, all);
    answer->tasks[answer->count - 1].other_model = answer->class != READERS_CLASS_1;
    if (answer->class == READERS_CLASS_3) add(answer, READERS_OWNER, 0, all);
    return answer->rc;
}
