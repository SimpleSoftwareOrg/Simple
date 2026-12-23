#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/disk_book/disk_book.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static disk_book fuzz_book;

static void fuzz_check_row(uint32_t idx) {
    const disk_book_row *row = &fuzz_book.rows[idx];
    uint32_t other;
    if (row->name_bytes > RUN_DISK_NAME_MAX || row->root >= DISK_BOOK_ROOTS) {
        abort();
    }
    if (fuzz_book.roots[row->root].path_bytes == 0u || fuzz_book.roots[row->root].state == RUN_DISK_STATE_GONE) {
        abort();
    }
    if (row->label == RUN_DISK_LABEL_GARBAGE && row->state != RUN_DISK_STATE_WHOLE) {
        abort();
    }
    for (other = idx + 1u; other < DISK_BOOK_ROWS; other++) {
        if (fuzz_book.rows[other].used && fuzz_book.rows[other].number == row->number) {
            abort();
        }
    }
}

static void fuzz_check_invariants(void) {
    uint32_t counted = 0u;
    uint32_t idx;
    if (fuzz_book.used > DISK_BOOK_ROWS) {
        abort();
    }
    for (idx = 0u; idx < DISK_BOOK_ROOTS; idx++) {
        if (fuzz_book.roots[idx].path_bytes > RUN_DISK_PATH_MAX) {
            abort();
        }
    }
    for (idx = 0u; idx < DISK_BOOK_ROWS; idx++) {
        if (fuzz_book.rows[idx].used) {
            counted++;
            fuzz_check_row(idx);
        }
    }
    if (counted != fuzz_book.used) {
        abort();
    }
}

static void fuzz_apply_one(uint8_t kind, int64_t time_us, const uint8_t *bytes, uint32_t len) {
    ev_head head;
    ev_bytes payload;
    (void)memset(&head, 0, sizeof head);
    head.len = len;
    head.time_us = time_us;
    payload.bytes = bytes;
    payload.len = len;
    payload.reserved = 0u;
    if (kind == 0u) {
        disk_book_on_free(&fuzz_book, &head, payload);
    } else if (kind == 1u) {
        disk_book_on_size(&fuzz_book, &head, payload);
    } else {
        disk_book_on_same(&fuzz_book, &head, payload);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0u;
    disk_book_init(&fuzz_book);
    while (pos + 10u <= size) {
        uint8_t kind = data[pos] % 3u;
        uint32_t len = (uint32_t)data[pos + 1u];
        int64_t time_us = 0;
        (void)memcpy(&time_us, data + pos + 2u, sizeof time_us);
        pos += 10u;
        if (len > size - pos) {
            len = (uint32_t)((size - pos) & UINT32_MAX);
        }
        fuzz_apply_one(kind, time_us, data + pos, len);
        fuzz_check_invariants();
        pos += len;
    }
    return 0;
}
