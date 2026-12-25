#include "lib/view/pagelook/pageblocks.h"

#include <string.h>

#include "lib/view/pagelook/src/pageblocks_internal.h"

enum { BLOCKS_IDLE = 0, BLOCKS_PLAN, BLOCKS_READ, BLOCKS_WRITE, BLOCKS_CLOSE };

bool pageblocks_open(pageblocks *look, void *bytes, size_t capacity) {
    if (look == NULL) return false;
    memset(look, 0, sizeof *look);
    if (bytes == NULL || !core_arena_init(&look->arena, bytes, capacity)) return false;
    look->bytes = bytes;
    look->capacity = capacity;
    return true;
}

void pageblocks_drop(pageblocks *look) {
    if (look == NULL || look->phase == BLOCKS_IDLE) return;
    unsigned char *bytes = look->bytes;
    size_t capacity = look->capacity;
    memset(bytes, 0, capacity);
    (void)pageblocks_open(look, bytes, capacity);
}

static bool blocks_rules_whole(const pageblocks_rules *rules) {
    if (rules == NULL || rules->addresses == NULL || rules->documents == NULL || rules->classes == NULL || rules->class_words == NULL) return false;
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) {
        if (rules->class_words[index] == NULL) return false;
    }
    return rules->needs != NULL && rules->needs->areas != NULL;
}

bool pageblocks_begin(pageblocks *look, const pageblocks_ask *ask, const pageblocks_asks *asks) {
    if (look == NULL) return false;
    pageblocks_drop(look);
    if (look->bytes == NULL || ask == NULL || asks == NULL || ask->asking == NULL || ask->asking->person == NULL) return false;
    if (asks->plan == NULL || asks->read == NULL || !blocks_rules_whole(asks->rules)) return false;
    look->ask = *ask;
    look->asks = *asks;
    look->phase = BLOCKS_PLAN;
    return true;
}

static uint8_t blocks_after_write(const pageblocks *look) {
    return look->next < look->plan.block_count ? BLOCKS_WRITE : BLOCKS_CLOSE;
}

static pageblocks_turn blocks_write(pageblocks *look) {
    if (!look->drawn && !pageblocks_page_open(look)) return PAGEBLOCKS_BROKEN;
    look->drawn = true;
    if (look->next < look->plan.block_count && !pageblocks_write_block(look, look->next)) return PAGEBLOCKS_BROKEN;
    look->next++;
    look->phase = blocks_after_write(look);
    return PAGEBLOCKS_MORE;
}

static pageblocks_turn blocks_turn(pageblocks *look, core_buf_t *lines) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    switch (look->phase) {
        case BLOCKS_PLAN:
            if (!pageblocks_make_plan(look)) return PAGEBLOCKS_BROKEN;
            look->phase = look->unread > 0 ? BLOCKS_READ : BLOCKS_WRITE;
            return turn;
        case BLOCKS_READ:
            pageblocks_read_one(look);
            if (look->unread == 0) look->phase = BLOCKS_WRITE;
            return turn;
        case BLOCKS_WRITE:
            return blocks_write(look);
        default:
            turn = pageblocks_close(look, lines);
            look->phase = blocks_after_write(look);
            return turn;
    }
}

pageblocks_turn pageblocks_step(pageblocks *look, core_buf_t *lines) {
    if (look == NULL || lines == NULL || look->phase == BLOCKS_IDLE) return PAGEBLOCKS_BROKEN;
    pageblocks_turn turn = blocks_turn(look, lines);
    if (turn == PAGEBLOCKS_BROKEN) core_buf_truncate(lines, 0);
    if (turn != PAGEBLOCKS_MORE) pageblocks_drop(look);
    return turn;
}
