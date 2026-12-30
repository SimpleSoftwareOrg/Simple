#include <string.h>

#include "lib/view/blockpage/src/blockpage_internal.h"

enum {
    WORK_PARTS_BYTES = 49152,
    WORK_DATA_BYTES = 65536,
    WORK_WORDS_BYTES = 4096,
    WORK_TEXT_BYTES = 8192,
    WORK_BYTES = WORK_PARTS_BYTES + WORK_DATA_BYTES + WORK_WORDS_BYTES + WORK_TEXT_BYTES
};

static bool work_buffers(blockpage_work *work) {
    char *data = work->parts_bytes + WORK_PARTS_BYTES;
    char *words = data + WORK_DATA_BYTES;
    return core_buf_init(&work->parts, work->parts_bytes, WORK_PARTS_BYTES) && core_buf_init(&work->data, data, WORK_DATA_BYTES) &&
           core_buf_init(&work->words, words, WORK_WORDS_BYTES) && core_buf_init(&work->text, words + WORK_WORDS_BYTES, WORK_TEXT_BYTES);
}

bool blockpage_good(const blockpage_work *work) {
    bool lost = core_buf_overflow(&work->parts) || core_buf_overflow(&work->data);
    return !work->broken && !lost && !core_buf_overflow(&work->words) && !core_buf_overflow(&work->text);
}

static void work_before(blockpage_work *work) {
    const blockpage *build = work->build;
    work->pictures = 0;
    work->filled = false;
    for (uint32_t index = 0; index < work->index; index++) {
        work->pictures += build->pieces[index].pictures;
        work->filled = work->filled || build->pieces[index].filled;
    }
}

blockpage_work *blockpage_work_new(blockpage *build, uint32_t index, core_arena_t *arena) {
    blockpage_work *work = core_arena_alloc(arena, sizeof *work, _Alignof(blockpage_work));
    if (work == NULL) return NULL;
    memset(work, 0, sizeof *work);
    work->build = build;
    work->arena = arena;
    work->index = index;
    work->parts_bytes = core_arena_alloc(arena, WORK_BYTES, 1);
    if (work->parts_bytes == NULL || !work_buffers(work)) return NULL;
    work->mark = core_arena_mark(arena);
    work_before(work);
    return work;
}

void blockpage_work_again(blockpage_work *work) {
    blockpage_piece *piece = &work->piece;
    memset(&piece->all, 0, sizeof piece->all);
    memset(piece->rows, 0, sizeof piece->rows);
    piece->pictures = 0;
    piece->filled = false;
    work->extra = 0;
    work->charts = (screenchart_out){.json = &work->data, .text = &work->text};
    work_before(work);
    work->broken = !work_buffers(work) || !core_arena_reset_to(work->arena, work->mark);
}

static bool work_room(const core_buf_t *into, size_t bytes) {
    size_t used = core_buf_len(into);
    return used < BLOCKPAGE_BUFFER_BYTES && bytes < BLOCKPAGE_BUFFER_BYTES - used;
}

void blockpage_keep(blockpage_work *work, blockpage_piece *piece) {
    blockpage *build = work->build;
    core_str_t parts = core_buf_str(&work->parts);
    core_str_t data = core_buf_str(&work->data);
    work->piece.parts_from = core_buf_len(&build->parts);
    work->piece.data_from = core_buf_len(&build->data);
    work->piece.absent = !work_room(&build->parts, parts.len) || !work_room(&build->data, data.len);
    if (!work->piece.absent) {
        core_buf_put_str(&build->parts, parts);
        core_buf_put_str(&build->data, data);
        work->piece.value = (core_str_t){.ptr = build->data_bytes + work->piece.data_from, .len = data.len};
    }
    *piece = work->piece;
}
