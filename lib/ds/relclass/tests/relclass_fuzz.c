#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/relclass/relclass.h"

enum { ROWS = 3, WORDS = 8, FLAGS = 8, FEW = 3, MARKS = 34, RESULTS = 6, STATES = 5, WAYS = 11 };

typedef struct fuzz_list {
    uint32_t count;
    uint32_t changed;
    uint32_t known;
} fuzz_list;

typedef struct fuzz_input {
    uint64_t steps[ROWS][2];
    uint32_t before[WORDS];
    uint32_t after[WORDS];
    uint32_t marks[ROWS];
    uint32_t folder_known[ROWS];
    uint32_t handler_known[ROWS];
    fuzz_list folders;
    fuzz_list handlers;
    uint32_t written;
    uint32_t unread;
    uint32_t kinds_known;
    uint32_t result;
    uint32_t state;
    uint32_t small;
    uint32_t way;
} fuzz_input;

static fuzz_input g_input;
static relclass_folder g_folders[ROWS];
static relclass_handler g_handlers[ROWS];
static relclass_facts g_facts;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool flag(uint32_t word) {
    return word % FLAGS != 0;
}

static bool is_small(void) {
    return g_input.small % 4 != 0;
}

static uint32_t near_zero(uint32_t word, uint32_t choices) {
    return is_small() ? word % choices : word;
}

static relclass_digest digest_of(const uint32_t words[WORDS]) {
    relclass_digest digest = {.bytes = {0}};
    uint32_t first = words[0] % FEW;
    if (is_small()) {
        memcpy(&digest, &first, sizeof first);
    } else {
        memcpy(&digest, words, sizeof digest);
    }
    return digest;
}

static uint32_t changed_of(const fuzz_list *list) {
    return is_small() ? list->count % (ROWS + 1) + (flag(list->changed) ? 0u : 1u) : list->changed;
}

static void fill_rows(void) {
    for (uint32_t index = 0; index < ROWS; index++) {
        const uint64_t *steps = g_input.steps[index];
        g_folders[index] = (relclass_folder){near_zero(g_input.marks[index], MARKS), flag(g_input.folder_known[index])};
        g_handlers[index] = (relclass_handler){steps[0], steps[1], flag(g_input.handler_known[index])};
        if (is_small()) g_handlers[index].ran %= FEW;
        if (is_small()) g_handlers[index].same %= FEW;
    }
}

static void fill(void) {
    const fuzz_list *folders = &g_input.folders;
    const fuzz_list *handlers = &g_input.handlers;
    fill_rows();
    g_facts = (relclass_facts){
        .before = digest_of(g_input.before),
        .after = digest_of(g_input.after),
        .folders = {g_folders, folders->count % (ROWS + 1), changed_of(folders), flag(folders->known)},
        .handlers = {g_handlers, handlers->count % (ROWS + 1), changed_of(handlers), flag(handlers->known)},
        .kinds = {near_zero(g_input.written, 2), near_zero(g_input.unread, 2), flag(g_input.kinds_known)},
        .result = (relclass_result)near_zero(g_input.result, RESULTS),
        .state = (relclass_state)near_zero(g_input.state, STATES),
    };
}

static uint32_t most(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static bool empty(const relclass_digest *digest) {
    uint32_t sum = 0;
    for (uint32_t index = 0; index < RELCLASS_DIGEST_BYTES; index++) sum += digest->bytes[index];
    return sum == 0;
}

static uint32_t floor_of_folders(void) {
    static const uint32_t floors[RELCLASS_MARKS_ALL + 1] = {1, 4, 4, 4, 4, 4, 4, 4, 3, 4, 4, 4, 4, 4, 4, 4,
                                                            3, 4, 4, 4, 4, 4, 4, 4, 3, 4, 4, 4, 4, 4, 4, 4};
    const relclass_folders *folders = &g_facts.folders;
    uint32_t letter = folders->known && folders->changed == folders->count ? 1 : 4;
    for (uint32_t index = 0; index < folders->count; index++) {
        const relclass_folder *row = &g_folders[index];
        letter = most(letter, row->known && row->marks <= RELCLASS_MARKS_ALL ? floors[row->marks] : 4);
    }
    return letter;
}

static uint32_t floor_of_handlers(void) {
    const relclass_handlers *handlers = &g_facts.handlers;
    uint32_t behind_switch = g_facts.state == RELCLASS_STATE_PROVEN ? 2 : 3;
    uint32_t letter = handlers->known && handlers->changed == handlers->count ? 1 : 3;
    if (handlers->count == 0) letter = most(letter, behind_switch);
    for (uint32_t index = 0; index < handlers->count; index++) {
        const relclass_handler *row = &g_handlers[index];
        if (!row->known || row->ran != row->same) letter = 3;
        if (row->ran == 0) letter = most(letter, behind_switch);
    }
    return letter;
}

static uint32_t floor_of_the_rest(void) {
    static const uint32_t with_switch[] = {4, 1, 2, 3};
    static const uint32_t without_switch[] = {4, 1, 3, 3};
    bool proven = g_facts.state == RELCLASS_STATE_PROVEN;
    uint32_t letter = g_facts.folders.changed == 0 || !g_facts.kinds.known || g_facts.kinds.unread != 0 ? 4 : 1;
    if (g_facts.result > RELCLASS_RESULT_MAY_NOT_GO) return 4;
    if (g_facts.kinds.written != 0) letter = most(letter, proven ? 2 : 3);
    if (empty(&g_facts.before) || empty(&g_facts.after)) letter = most(letter, 3);
    return most(letter, proven ? with_switch[g_facts.result] : without_switch[g_facts.result]);
}

static bool same_program(void) {
    return !empty(&g_facts.before) && memcmp(&g_facts.before, &g_facts.after, sizeof g_facts.before) == 0;
}

static uint32_t expected(void) {
    uint32_t letter = floor_of_folders();
    if (same_program()) return letter;
    return most(letter, most(floor_of_handlers(), floor_of_the_rest()));
}

static void check_order(uint32_t reasons) {
    relclass_folder folder = g_folders[0];
    relclass_handler handler = g_handlers[0];
    if (g_facts.folders.count >= 2) {
        g_folders[0] = g_folders[1];
        g_folders[1] = folder;
    }
    if (g_facts.handlers.count >= 2) {
        g_handlers[0] = g_handlers[1];
        g_handlers[1] = handler;
    }
    require(relclass_judge(&g_facts).reasons == reasons);
}

static void take_a_row_away(uint32_t way) {
    if (way == 0 && g_facts.folders.count > 1 && g_facts.folders.changed > 1) g_facts.folders.count = 1;
    if (way == 1 && g_facts.handlers.count > 1 && g_facts.handlers.changed > 1) g_facts.handlers.count = 1;
}

static void take_away(uint32_t way) {
    switch (way) {
        case 2: memset(&g_facts.before, 0, sizeof g_facts.before); break;
        case 3: memset(&g_facts.after, 0, sizeof g_facts.after); break;
        case 4: memset(&g_facts.folders, 0, sizeof g_facts.folders); break;
        case 5: memset(&g_facts.handlers, 0, sizeof g_facts.handlers); break;
        case 6: memset(&g_facts.kinds, 0, sizeof g_facts.kinds); break;
        case 7: g_facts.result = RELCLASS_RESULT_NONE; break;
        case 8: g_facts.state = RELCLASS_STATE_NOT_KNOWN; break;
        default: take_a_row_away(way);
    }
    if (way == WAYS - 2) memset(&g_folders[1], 0, sizeof g_folders[1]);
    if (way == WAYS - 1) memset(&g_handlers[1], 0, sizeof g_handlers[1]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint32_t both = RELCLASS_SAME_PROGRAM | RELCLASS_ALL_EQUAL;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    fill();
    relclass_answer answer = relclass_judge(&g_facts);
    require(answer.letter == expected());
    require(!answer.decides);
    require((answer.reasons & both) != both);
    require(answer.reasons != 0);
    check_order(answer.reasons);
    take_away(g_input.way % WAYS);
    require(relclass_judge(&g_facts).letter >= answer.letter);
    return 0;
}
