#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/readers/readers.h"

enum { BYTES = 12, POINTS = 9, NUMBERS = 3, CODES = 5, WORDS = 4, GUARDS = 6, ALL = 255 };

static const uint32_t g_shares_of_all[2] = {1431655765, 536870912};
static readers_answer g_answer;
static const readers_answer g_nothing;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static readers_change facts_of(const uint8_t *bytes) {
    return (readers_change){
        .author = {.number = bytes[0] % NUMBERS,
                   .model = bytes[1] % NUMBERS,
                   .person = (bytes[2] & 1) != 0,
                   .owner = (bytes[2] & 2) != 0},
        .modules = bytes[3] == ALL ? UINT32_MAX : bytes[3],
        .code_modules = bytes[4] % CODES,
        .behaviour = (readers_word)(bytes[5] % WORDS),
        .contract = (readers_word)(bytes[6] % WORDS),
        .expectation = (readers_word)(bytes[7] % WORDS),
        .money = (readers_word)(bytes[8] % WORDS),
        .sign_in = (readers_word)(bytes[9] % WORDS),
        .deleting = (readers_word)(bytes[10] % WORDS),
        .guards = (readers_guards)(bytes[11] % GUARDS),
    };
}

static uint32_t plain_class(const readers_change *facts) {
    static const uint32_t plain[WORDS] = {2, 1, 2, 2};
    static const uint32_t grave[WORDS] = {1, 1, 3, 1};
    static const uint32_t lifts[WORDS] = {1, 0, 0, 1};
    static const uint32_t guards[GUARDS] = {2, 1, 1, 2, 3, 2};
    uint32_t points[POINTS] = {
        facts->code_modules > 1 ? 2 : 1, plain[facts->behaviour], plain[facts->contract],
        plain[facts->expectation],       grave[facts->money],     grave[facts->sign_in],
        grave[facts->deleting],          guards[facts->guards],   1,
    };
    uint32_t lift = lifts[facts->money] | lifts[facts->sign_in] | lifts[facts->deleting];
    uint32_t largest = 0;
    if (facts->guards == READERS_GUARDS_UNKNOWN || facts->guards > READERS_GUARDS_LOOSER) lift = 1;
    for (uint32_t index = 0; index < POINTS; index++) largest = points[index] > largest ? points[index] : largest;
    return largest + lift > 3 ? 3 : largest + lift;
}

static uint32_t plain_share(uint32_t modules, uint32_t most) {
    uint32_t readers = 0;
    uint32_t room = 0;
    if (modules == UINT32_MAX) return g_shares_of_all[most == READERS_PART_MODULES ? 0 : 1];
    for (uint32_t index = 0; index < modules; index++) {
        if (room == 0) {
            readers++;
            room = most;
        }
        room--;
    }
    return readers;
}

static void check_parts(uint32_t parts, uint32_t modules, readers_role role, uint32_t most) {
    uint32_t next = 0;
    uint32_t smallest = UINT32_MAX;
    uint32_t largest = 0;
    for (uint32_t index = 0; index < parts; index++) {
        const readers_task *task = &g_answer.tasks[index];
        require(task->role == role && task->first == next && !task->other_model);
        next += task->count;
        smallest = task->count < smallest ? task->count : smallest;
        largest = task->count > largest ? task->count : largest;
    }
    require(parts == 0 || (next == modules && largest <= most && smallest > 0 && largest - smallest <= 1));
}

static void check_task(uint32_t place, readers_role role, uint32_t modules, bool other_model) {
    const readers_task *task = &g_answer.tasks[place];
    require(task->role == role && task->first == 0 && task->count == modules && task->other_model == other_model);
}

static bool check_shape(const readers_who *author, uint32_t wanted) {
    size_t used = g_answer.count * sizeof(readers_task);
    require(g_answer.wanted == wanted);
    require(g_answer.rc == (wanted > READERS_TASKS_MOST ? READERS_SPLIT : READERS_LISTED));
    require(g_answer.count == (wanted > READERS_TASKS_MOST ? 0 : wanted));
    require(memcmp(&g_answer.tasks[g_answer.count], g_nothing.tasks, sizeof g_answer.tasks - used) == 0);
    for (uint32_t index = 0; index < g_answer.count; index++) {
        require(!readers_may_take(&g_answer.tasks[index], author, author));
    }
    return g_answer.rc == READERS_LISTED;
}

static void check_nobody(void) {
    readers_answer nobody = {.rc = READERS_NO_AUTHOR};
    require(memcmp(&g_answer, &nobody, sizeof nobody) == 0);
}

static void check_design(const readers_change *facts) {
    uint32_t modules = facts->modules == 0 ? 1 : facts->modules;
    uint32_t parts = plain_share(modules, READERS_CRITIC_MODULES);
    require(readers_of_design(&facts->author, facts->modules, &g_answer) == g_answer.rc);
    if (facts->author.number == 0) {
        check_nobody();
        return;
    }
    require(g_answer.class == READERS_NO_CLASS);
    if (!check_shape(&facts->author, parts + 1)) return;
    check_parts(parts, modules, READERS_CRITIC, READERS_CRITIC_MODULES);
    check_task(parts, READERS_EXAMPLES, modules, false);
}

static void check_change(const readers_change *facts) {
    uint32_t touched = facts->code_modules > facts->modules ? facts->code_modules : facts->modules;
    uint32_t modules = touched == 0 ? 1 : touched;
    uint32_t parts = modules == 1 ? 0 : plain_share(modules, READERS_PART_MODULES);
    uint32_t class = plain_class(facts);
    require(readers_of_change(facts, &g_answer) == g_answer.rc);
    if (facts->author.number == 0) {
        check_nobody();
        return;
    }
    require(g_answer.class == class);
    if (!check_shape(&facts->author, parts + 1 + (class == 3 ? 1 : 0))) return;
    check_parts(parts, modules, READERS_PART, READERS_PART_MODULES);
    check_task(parts, modules == 1 ? READERS_PART_AND_WHOLE : READERS_WHOLE, modules, class > 1);
    if (class == 3) check_task(parts + 1, READERS_OWNER, modules, false);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t bytes[BYTES] = {0};
    readers_change facts;
    memcpy(bytes, data, size < sizeof bytes ? size : sizeof bytes);
    facts = facts_of(bytes);
    check_design(&facts);
    check_change(&facts);
    return 0;
}
