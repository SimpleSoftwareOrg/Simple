#include "lib/view/pageblocks/pageblocks.h"

#include <stddef.h>
#include <string.h>

#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { BLOCKS_IDLE = 0, BLOCKS_PLAN, BLOCKS_READ, BLOCKS_WRITE, BLOCKS_CLOSE };

static void blocks_open(pageblocks *look, void *bytes, size_t capacity) {
    memset(look, 0, sizeof *look);
    if (bytes == NULL || !core_arena_init(&look->arena, bytes, capacity)) return;
    look->bytes = bytes;
    look->capacity = capacity;
}

bool pageblocks_open(pageblocks *look, void *bytes, size_t capacity) {
    if (look == NULL) return false;
    blocks_open(look, bytes, capacity);
    return look->bytes != NULL;
}

void pageblocks_drop(pageblocks *look) {
    if (look == NULL || look->phase == BLOCKS_IDLE) return;
    unsigned char *bytes = look->bytes;
    size_t capacity = look->capacity;
    memset(bytes, 0, capacity);
    blocks_open(look, bytes, capacity);
}

static bool blocks_anew(pageblocks *look) {
    void *all = look;
    unsigned char *place = all;
    unsigned char *bytes = look->bytes;
    size_t capacity = look->capacity;
    memset(bytes, 0, capacity);
    memset(place + offsetof(pageblocks, plan), 0, sizeof *look - offsetof(pageblocks, plan));
    look->bytes = bytes;
    look->capacity = capacity;
    look->phase = BLOCKS_PLAN;
    look->own.anew++;
    return core_arena_init(&look->arena, bytes, capacity);
}

static bool blocks_rules_whole(const pageblocks_rules *rules) {
    if (rules == NULL || rules->addresses == NULL || rules->documents == NULL || rules->classes == NULL || rules->class_words == NULL) return false;
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) {
        if (rules->class_words[index] == NULL) return false;
    }
    return rules->needs != NULL && rules->needs->areas != NULL;
}

static bool blocks_ask_whole(const pageblocks_ask *ask) {
    if (ask == NULL || ask->asking == NULL) return false;
    return (ask->asking->person == NULL) == (ask->asking->caller == MAY_CALLER_VIEWER);
}

static bool blocks_asks_whole(const pageblocks_asks *asks) {
    if (asks == NULL || asks->ops == NULL || asks->ops->plan == NULL || asks->ops->read == NULL || asks->ops->now == NULL) return false;
    return blocks_rules_whole(asks->rules);
}

bool pageblocks_begin(pageblocks *look, const pageblocks_ask *ask, const pageblocks_asks *asks) {
    if (look == NULL) return false;
    pageblocks_drop(look);
    if (look->bytes == NULL || !blocks_ask_whole(ask) || !blocks_asks_whole(asks)) return false;
    pageblocks_own_ask(look, ask);
    look->own.asks = *asks;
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

static pageblocks_turn blocks_plan(pageblocks *look, core_buf_t *lines) {
    if (!pageblocks_make_plan(look)) return PAGEBLOCKS_BROKEN;
    look->phase = look->unread > 0 ? BLOCKS_READ : BLOCKS_WRITE;
    if (look->own.anew <= PAGEBLOCKS_ANEW) return PAGEBLOCKS_MORE;
    if (!pageblocks_page_open(look)) return PAGEBLOCKS_BROKEN;
    return pageblocks_close(look, lines) == PAGEBLOCKS_DONE ? PAGEBLOCKS_DONE : PAGEBLOCKS_BROKEN;
}

static pageblocks_turn blocks_turn(pageblocks *look, core_buf_t *lines) {
    pageblocks_turn turn = PAGEBLOCKS_MORE;
    switch (look->phase) {
        case BLOCKS_PLAN:
            return blocks_plan(look, lines);
        case BLOCKS_READ:
            pageblocks_read_one(look);
            if (look->unread == 0) look->phase = BLOCKS_WRITE;
            return look->waits ? PAGEBLOCKS_WAITS : turn;
        case BLOCKS_WRITE:
            return blocks_write(look);
        default:
            turn = pageblocks_close(look, lines);
            look->phase = blocks_after_write(look);
            return turn;
    }
}

static bool blocks_in_time(pageblocks *look) {
    pageblocks_time time = pageblocks_moment_take(look, look->phase != BLOCKS_PLAN);
    if (time == PAGEBLOCKS_TIME_CHANGED) return blocks_anew(look);
    return time == PAGEBLOCKS_TIME_SAME;
}

pageblocks_turn pageblocks_step(pageblocks *look, core_buf_t *lines) {
    if (look == NULL || lines == NULL || look->phase == BLOCKS_IDLE) return PAGEBLOCKS_BROKEN;
    pageblocks_turn turn = blocks_in_time(look) ? blocks_turn(look, lines) : PAGEBLOCKS_BROKEN;
    if (turn == PAGEBLOCKS_BROKEN) core_buf_truncate(lines, 0);
    if (turn == PAGEBLOCKS_DONE || turn == PAGEBLOCKS_BROKEN) pageblocks_drop(look);
    return turn;
}
