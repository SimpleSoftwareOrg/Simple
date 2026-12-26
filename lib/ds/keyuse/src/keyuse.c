#include "lib/ds/keyuse/keyuse.h"

#include <stddef.h>

static bool belongs(const keyuse_row *row, const keyuse_use *use) {
    return row->open.key == use->key && row->open.version == use->version && row->open.place == use->place;
}

static keyuse_row *row_for(keyuse_row *rows, uint32_t capacity, const keyuse_use *use) {
    keyuse_row *oldest = NULL;
    for (uint32_t index = 0; index < capacity; index++) {
        keyuse_row *row = &rows[index];
        if (row->open.key == 0 || belongs(row, use)) return row;
        if (oldest == NULL || row->open.last_us < oldest->open.last_us) oldest = row;
    }
    return oldest;
}

static keyuse_answer push(keyuse_row *row, keyuse_report *pushed) {
    if (row->open.times == 0) return KEYUSE_ADDED;
    *pushed = row->open;
    row->open.times = 0;
    return KEYUSE_PUSHED;
}

static void count(keyuse_row *row, const keyuse_use *use) {
    row->open.times++;
    if (use->at_us > row->open.last_us) row->open.last_us = use->at_us;
}

keyuse_answer keyuse_add(keyuse_row *rows, uint32_t capacity, const keyuse_use *use, keyuse_report *pushed) {
    keyuse_answer answer = KEYUSE_ADDED;
    keyuse_row *row;
    *pushed = (keyuse_report){0};
    if (use->key == 0 || use->at_us <= 0) return KEYUSE_REFUSED;
    row = row_for(rows, capacity, use);
    if (row == NULL) {
        *pushed = (keyuse_report){use->at_us, 1, use->version, use->key, use->place};
        return KEYUSE_PUSHED;
    }
    if (!belongs(row, use) || row->open.times == UINT32_MAX) answer = push(row, pushed);
    if (!belongs(row, use)) *row = (keyuse_row){.open = {.version = use->version, .key = use->key, .place = use->place}};
    count(row, use);
    return answer;
}

static bool is_due(const keyuse_row *row, int64_t now_us) {
    if (row->open.times == 0) return false;
    return row->told_us == 0 || now_us < row->told_us || now_us - row->told_us >= KEYUSE_HOUR_US;
}

bool keyuse_take(keyuse_row *rows, uint32_t capacity, int64_t now_us, keyuse_report *next) {
    *next = (keyuse_report){0};
    if (now_us <= 0) return false;
    for (uint32_t index = 0; index < capacity && rows[index].open.key != 0; index++) {
        keyuse_row *row = &rows[index];
        if (!is_due(row, now_us)) continue;
        *next = row->open;
        row->open.times = 0;
        row->told_us = now_us;
        return true;
    }
    return false;
}
