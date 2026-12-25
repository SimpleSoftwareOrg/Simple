#include <stdlib.h>
#include <string.h>

#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { FUZZ_BLOCKS_EDIT = 3, FUZZ_BLOCKS_WAYS = 4, FUZZ_BLOCKS_ARENA = 400000 };
enum { FUZZ_PARTS = 4, FUZZ_PAGES = 4 };
enum { FUZZ_HOLDS = 0, FUZZ_ADDRESS, FUZZ_ANSWER, FUZZ_EDITED };

typedef struct fuzz_blocks {
    const uint8_t *data;
    size_t size;
    uint32_t way;
    uint8_t reserved[4];
    pageblocks_asks whole;
} fuzz_blocks;

static void blocks_require(bool good) {
    if (!good) abort();
}

static void blocks_edit(const fuzz_blocks *raw, pageblocks_answer *answer) {
    blocks_require(answer->bytes > 0);
    for (size_t place = 0; place + FUZZ_BLOCKS_EDIT <= raw->size; place += FUZZ_BLOCKS_EDIT) {
        uint32_t target = raw->data[place] | (uint32_t)raw->data[place + 1] << 8u;
        answer->place[target % answer->bytes] = raw->data[place + 2];
    }
}

static pageblocks_found blocks_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const fuzz_blocks *raw = context;
    return raw->whole.plan(raw->whole.context, address, ask, plan);
}

static bool blocks_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const fuzz_blocks *raw = context;
    return raw->whole.now(raw->whole.context, ask, moment);
}

static pageblocks_state blocks_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    const fuzz_blocks *raw = context;
    if (raw->way == FUZZ_ANSWER) {
        if (raw->size > 0) memcpy(answer->place, raw->data, raw->size);
        answer->bytes = (uint32_t)raw->size;
        return PAGEBLOCKS_READ;
    }
    pageblocks_state state = raw->whole.read(raw->whole.context, ask, source, answer);
    if (raw->way == FUZZ_EDITED) blocks_edit(raw, answer);
    return state;
}

static void blocks_page(blocks_kit *kit, uint8_t first) {
    static const uint32_t parts[FUZZ_PARTS] = {PART_LOANS, PART_TEAM, PART_ALL, PART_WIDE};
    static const uint8_t pages[FUZZ_PAGES] = {15, 3, 4, 8};
    uint32_t page = first / FUZZ_BLOCKS_WAYS % FUZZ_PAGES;
    for (uint32_t index = 0; index < FUZZ_PARTS; index++) {
        if ((pages[page] >> index & 1) == 1) blocks_kit_block(kit, parts[index]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint8_t none[1] = {0};
    blocks_kit *kit = blocks_kit_begin();
    const uint8_t first = size > 0 ? data[0] : 0;
    const uint8_t *rest = size > 1 ? data + 1 : none;
    fuzz_blocks raw = {.data = rest, .size = size > 1 ? size - 1 : 0, .way = first % FUZZ_BLOCKS_WAYS, .whole = kit->asks};
    core_str_t text = {.ptr = (const char *)rest, .len = raw.size};
    if (raw.size > PAGEBLOCKS_ANSWER_BYTES) raw.size = PAGEBLOCKS_ANSWER_BYTES;
    blocks_page(kit, first);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_READERS);
    kit->arena = FUZZ_BLOCKS_ARENA;
    kit->ask.from = kit->ask.address;
    if (raw.way == FUZZ_HOLDS) kit->ask.holds = text;
    if (raw.way == FUZZ_ADDRESS) kit->ask.from = text;
    kit->asks = (pageblocks_asks){.context = &raw, .rules = &kit->rules, .now = blocks_now, .plan = blocks_plan, .read = blocks_read};
    blocks_require(blocks_kit_run(kit) == PAGEBLOCKS_DONE);
    blocks_require(blocks_kit_sound() && blocks_kit_clean());
    blocks_require(!blocks_kit_says("\"secret\":") && !blocks_kit_says("\"fee\":"));
    if (raw.way != FUZZ_EDITED) blocks_require(!blocks_kit_leaks());
    return 0;
}
