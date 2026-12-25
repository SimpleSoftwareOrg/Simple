#include "lib/view/blockpage/blockpage.h"

#include <string.h>

#include "lib/view/blockpage/src/blockpage_internal.h"

static bool page_words(const blockpage_page *page) {
    return blockpage_words_sound(page->title, BLOCKPAGE_TITLE_BYTES) && blockpage_words_sound(page->person, BLOCKPAGE_TITLE_BYTES) &&
           blockpage_words_or_none(page->as_of, BLOCKPAGE_NAME_BYTES) && blockpage_words_or_none(page->owners, BLOCKPAGE_WORDS_BYTES) &&
           blockpage_address_sound(page->route);
}

static bool page_surfaces(const blockpage_page *page) {
    char bytes[BLOCKPAGE_KEY];
    core_buf_t name;
    if (page->surface_count > BLOCKPAGE_SURFACES || page->same > page->surface_count || page->parent > page->surface_count) return false;
    if (page->stamp.len != 0 && page->stamp.len != BLOCKPAGE_STAMP) return false;
    return core_buf_init(&name, bytes, sizeof bytes) && screenframe_surface_next(&name, page->surfaces, page->surface_count);
}

bool blockpage_open(blockpage *build, const blockpage_page *page) {
    build->open = false;
    if (page->block_count > BLOCKPAGE_BLOCKS || !page_words(page) || !page_surfaces(page)) return false;
    if (!blockpage_ways_sound(page) || !blockpage_menu_sound(page) || !blockpage_notes_sound(page)) return false;
    memset(build, 0, sizeof *build);
    build->page = *page;
    build->rows_most = SCREENDOC_ROWS_MAX;
    build->folded_from = BLOCKPAGE_BLOCKS;
    build->open = core_buf_init(&build->parts, build->parts_bytes, sizeof build->parts_bytes) &&
                  core_buf_init(&build->data, build->data_bytes, sizeof build->data_bytes);
    return build->open;
}

static void put_back(blockpage *build, uint32_t index) {
    if (index == build->count) return;
    core_buf_truncate(&build->parts, build->pieces[index].parts_from);
    core_buf_truncate(&build->data, build->pieces[index].data_from);
    build->count = index;
}

static bool put_one(blockpage_work *work) {
    bool sound = blockpage_block_sound(work);
    blockpage_block_name(work, sound);
    if (sound && work->block->folded) return blockpage_line(work, NULL);
    if (sound && work->index >= work->build->folded_from) return blockpage_line(work, "too long for this page now.");
    if (sound && blockpage_block_whole(work)) return true;
    return blockpage_line(work, work->full ? "too long for this page now." : "could not be shown just now.");
}

bool blockpage_put(blockpage *build, uint32_t index, const blockpage_block *block, core_arena_t *scratch) {
    if (!build->open || build->has_body || index >= build->page.block_count || index > build->count) return false;
    size_t mark = core_arena_mark(scratch);
    blockpage_work *work = blockpage_work_new(build, index, scratch);
    bool good = work != NULL;
    if (good) {
        put_back(build, index);
        work->block = block;
        good = put_one(work);
    }
    if (good) {
        blockpage_keep(work, &build->pieces[index]);
        build->count++;
    }
    return core_arena_reset_to(scratch, mark) && good;
}

bool blockpage_finished(blockpage *build, const blockpage_body *body, core_arena_t *scratch) {
    if (!build->open || build->has_body || build->page.block_count > 0) return false;
    size_t mark = core_arena_mark(scratch);
    blockpage_work *work = blockpage_work_new(build, 0, scratch);
    bool good = work != NULL && blockpage_body_whole(work, body);
    if (good) {
        blockpage_keep(work, &build->pieces[0]);
        build->has_body = true;
        build->body_foot = body->foot;
        build->count = 1;
    } else {
        build->body_members = 0;
    }
    return core_arena_reset_to(scratch, mark) && good;
}

static bool close_whole(const blockpage *build, const blockpage_cost *sum) {
    for (uint32_t index = 0; index < build->count; index++) {
        if (build->pieces[index].absent) return false;
    }
    return blockpage_within(sum);
}

static blockpage_end close_page(blockpage_work *work, core_buf_t *lines) {
    blockpage *build = work->build;
    blockpage_cost sum;
    blockpage_end end = {.verdict = BLOCKPAGE_SPOILT};
    if (!blockpage_own(work)) return end;
    blockpage_sum(build, &sum);
    if (!close_whole(build, &sum)) return build->has_body ? end : blockpage_shorten(build);
    if (blockpage_send(work, &sum, lines)) end.verdict = BLOCKPAGE_FITS;
    return end;
}

blockpage_end blockpage_close(blockpage *build, core_buf_t *lines, core_arena_t *scratch) {
    blockpage_end end = {.verdict = BLOCKPAGE_SPOILT};
    core_buf_truncate(lines, 0);
    if (!build->open || build->count == 0 || (!build->has_body && build->count < build->page.block_count)) return end;
    size_t mark = core_arena_mark(scratch);
    blockpage_work *work = blockpage_work_new(build, build->count, scratch);
    if (work != NULL) end = close_page(work, lines);
    if (!core_arena_reset_to(scratch, mark)) end.verdict = BLOCKPAGE_SPOILT;
    return end;
}
