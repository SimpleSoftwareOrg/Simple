#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { BOOK_MODE = 0600 };

_Static_assert(offsetof(tailcopy_drop_row, check) == 0, "the check of a row stands before the bytes it covers");

static core_str_t tailcopy_book_name(void) { return core_str_from_cstr("drops"); }

static uint32_t tailcopy_row_sum(const tailcopy_drop_row *row) {
    const unsigned char *bytes = (const unsigned char *)row;
    uint8_t digest[SHA256_BYTES];
    sha256_must(bytes + sizeof row->check, TAILCOPY_BOOK_ROW - sizeof row->check, digest);
    return core_load_le32(digest);
}

static bool tailcopy_row_valid(const tailcopy_drop_row *row) {
    return row->state <= TAILCOPY_DROP_ENDED && row->length <= TAILCOPY_NAME_MOST && row->check == tailcopy_row_sum(row);
}

static void tailcopy_recalc_end(tailcopy *copy) {
    copy->drop_end = 0;
    for (uint32_t idx = 0; idx < TAILCOPY_DROPS; idx++) {
        if (copy->drops[idx].state != TAILCOPY_NO_DROP) copy->drop_end = idx + 1u;
    }
}

static bool tailcopy_apply_row(tailcopy *copy, const tailcopy_drop_row *row, uint64_t now_ms) {
    uint32_t idx = tailcopy_drop_find_index(copy, tailcopy_drop_name(row));
    if (row->state == TAILCOPY_NO_DROP) {
        if (idx < TAILCOPY_DROPS) memset(&copy->drops[idx], 0, sizeof copy->drops[idx]);
        return true;
    }
    if (idx == TAILCOPY_DROPS) {
        for (uint32_t slot = 0; slot < TAILCOPY_DROPS && idx == TAILCOPY_DROPS; slot++) {
            if (copy->drops[slot].state == TAILCOPY_NO_DROP) idx = slot;
        }
    }
    if (idx == TAILCOPY_DROPS) return false;
    copy->drops[idx] = *row;
    copy->times[idx] = (tailcopy_drop_time){.since_ms = now_ms, .all_ms = now_ms, .from = tailcopy_name_machine(tailcopy_drop_name(row))};
    if (idx + 1u > copy->drop_end) copy->drop_end = idx + 1u;
    return true;
}

static tailcopy_rc tailcopy_book_trunc(const tailcopy *copy, uint64_t size) {
    ports_kfs_t book = copy->config.book;
    return book.ops->truncate(book.ctx, tailcopy_book_name(), size) == PORTS_KFS_OK ? TAILCOPY_OK : TAILCOPY_DISK;
}

static tailcopy_rc tailcopy_book_bad_row(const tailcopy *copy, size_t got, uint64_t base_off, uint32_t row_off) {
    uint64_t row_pos = base_off + (uint64_t)row_off;
    unsigned char probe = 0;
    size_t extra = 0;
    if (got % TAILCOPY_BOOK_ROW != 0u) return TAILCOPY_DAMAGED;
    if (got < TAILCOPY_WORK_BYTES) return tailcopy_book_trunc(copy, row_pos);
    if (copy->config.book.ops->read_at(copy->config.book.ctx, tailcopy_book_name(),
            (ports_kfs_window_t){base_off + got, &probe, 1u}, &extra) != PORTS_KFS_OK) return TAILCOPY_DISK;
    return extra == 0u ? tailcopy_book_trunc(copy, row_pos) : TAILCOPY_DAMAGED;
}

static tailcopy_rc tailcopy_book_chunk(tailcopy *copy, size_t got, uint64_t base_off, uint64_t now_ms) {
    uint32_t count = 0;
    if (got > TAILCOPY_WORK_BYTES || !core_narrow_u32(got / TAILCOPY_BOOK_ROW, &count)) return TAILCOPY_DISK;
    for (uint32_t idx = 0; idx < count; idx++) {
        tailcopy_drop_row row;
        memcpy(&row, copy->work + (size_t)idx * TAILCOPY_BOOK_ROW, sizeof row);
        if (!tailcopy_row_valid(&row)) {
            return idx + 1u == count ? tailcopy_book_bad_row(copy, got, base_off, idx * TAILCOPY_BOOK_ROW) : TAILCOPY_DAMAGED;
        }
        if (!tailcopy_apply_row(copy, &row, now_ms)) return TAILCOPY_DAMAGED;
        copy->records++;
    }
    return got % TAILCOPY_BOOK_ROW != 0u ? tailcopy_book_trunc(copy, base_off + (uint64_t)count * TAILCOPY_BOOK_ROW) : TAILCOPY_OK;
}

tailcopy_rc tailcopy_book_load(tailcopy *copy, uint64_t now_ms) {
    ports_kfs_t book = copy->config.book;
    uint64_t offset = 0;
    size_t got = TAILCOPY_WORK_BYTES;
    if (book.ops == NULL) return TAILCOPY_OK;
    while (got == TAILCOPY_WORK_BYTES) {
        ports_kfs_err_t err = book.ops->read_at(book.ctx, tailcopy_book_name(), (ports_kfs_window_t){offset, copy->work, TAILCOPY_WORK_BYTES}, &got);
        tailcopy_rc res;
        if (err == PORTS_KFS_E_NOT_FOUND) return TAILCOPY_OK;
        if (err != PORTS_KFS_OK) return TAILCOPY_DISK;
        if (got == 0u) break;
        res = tailcopy_book_chunk(copy, got, offset, now_ms);
        if (res != TAILCOPY_OK) return res;
        offset += got;
    }
    tailcopy_recalc_end(copy);
    return TAILCOPY_OK;
}

static tailcopy_rc tailcopy_book_compact(tailcopy *copy) {
    ports_kfs_t book = copy->config.book;
    size_t bytes = (size_t)copy->drop_end * TAILCOPY_BOOK_ROW;
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) copy->drops[idx].check = tailcopy_row_sum(&copy->drops[idx]);
    if (book.ops->replace(book.ctx, tailcopy_book_name(), (ports_bytes_t){copy->drops, bytes}, BOOK_MODE) != PORTS_KFS_OK) return TAILCOPY_DISK;
    copy->records = copy->drop_end;
    return TAILCOPY_OK;
}

tailcopy_rc tailcopy_book_append(tailcopy *copy, tailcopy_drop_row *row) {
    ports_kfs_t book = copy->config.book;
    row->check = tailcopy_row_sum(row);
    if (book.ops == NULL) return TAILCOPY_OK;
    if (copy->records > TAILCOPY_BOOK_LIMIT && tailcopy_book_compact(copy) != TAILCOPY_OK) return TAILCOPY_DISK;
    if (book.ops->append_sync(book.ctx, tailcopy_book_name(), row, TAILCOPY_BOOK_ROW) != PORTS_KFS_OK) return TAILCOPY_DISK;
    copy->records++;
    return TAILCOPY_OK;
}
