#include "lib/drv/listframe/listframe.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/listframe/src/listframe_internal.h"

typedef struct listframe_head {
    uint32_t length;
    uint16_t kind;
    uint16_t zero;
    uint32_t sum;
    uint32_t rest;
} listframe_head;

_Static_assert(sizeof(listframe_head) == LISTFRAME_HEAD_BYTES, "the head of a frame has no gaps");

static uint32_t listframe_append(unsigned char *target, const void *bytes, uint32_t count) {
    if (count > 0u) {
        memcpy(target, bytes, count);
    }
    return count;
}

listframe_rc listframe_write(unsigned char frame[LISTFRAME_MOST_BYTES], uint32_t *length, const listframe *from) {
    const listframe_row *row = listframe_row_of(from->kind);
    listframe_rc judged = row == NULL ? LISTFRAME_BAD_KIND : listframe_judge(row, from);
    listframe_head head = {.kind = from->kind & UINT16_MAX};
    uint32_t used = LISTFRAME_HEAD_BYTES;
    *length = 0;
    if (judged != LISTFRAME_OK) {
        return judged;
    }
    used += listframe_put_fields(row, frame + used, from);
    used += listframe_append(frame + used, from->name.ptr, from->name.len & UINT16_MAX);
    used += listframe_append(frame + used, from->bytes, from->count);
    head.length = used;
    head.sum = listframe_sum(frame + LISTFRAME_HEAD_BYTES, used - LISTFRAME_HEAD_BYTES);
    memcpy(frame, &head, sizeof head);
    *length = used;
    return LISTFRAME_OK;
}

static listframe_rc listframe_open(const unsigned char *frame, uint32_t length, listframe_head *head) {
    if (length < LISTFRAME_HEAD_BYTES || length > LISTFRAME_MOST_BYTES) {
        return LISTFRAME_BAD_LENGTH;
    }
    memcpy(head, frame, sizeof *head);
    if (head->length != length) {
        return LISTFRAME_BAD_LENGTH;
    }
    if (head->zero != 0u || head->rest != 0u) {
        return LISTFRAME_BAD_ZERO;
    }
    if (listframe_row_of(head->kind) == NULL) {
        return LISTFRAME_BAD_KIND;
    }
    return listframe_sum(frame + LISTFRAME_HEAD_BYTES, length - LISTFRAME_HEAD_BYTES) == head->sum ? LISTFRAME_OK : LISTFRAME_BAD_CRC;
}

static listframe_rc listframe_take(const listframe_row *row, const unsigned char *body, uint32_t size, listframe *into) {
    uint32_t used = 0;
    uint32_t held = 0;
    if (size < listframe_fixed(row)) {
        return LISTFRAME_BAD_SIZE;
    }
    used = listframe_take_fields(row, body, into);
    held = into->name.len & UINT16_MAX;
    if (held > size - used) {
        return LISTFRAME_BAD_SIZE;
    }
    into->kind = row->kind;
    into->count = size - used - held;
    into->name.ptr = held > 0u ? (const char *)body + used : NULL;
    into->bytes = into->count > 0u ? body + used + held : NULL;
    return listframe_judge(row, into);
}

listframe_rc listframe_read(const unsigned char *frame, uint32_t length, listframe *into) {
    listframe_head head = {0};
    listframe_rc found = listframe_open(frame, length, &head);
    memset(into, 0, sizeof *into);
    if (found != LISTFRAME_OK) {
        return found;
    }
    found = listframe_take(listframe_row_of(head.kind), frame + LISTFRAME_HEAD_BYTES, length - LISTFRAME_HEAD_BYTES, into);
    if (found != LISTFRAME_OK) {
        memset(into, 0, sizeof *into);
    }
    return found;
}
