#include "lib/view/blockpage/blockpage.h"

#include <string.h>

#include "lib/view/blockpage/body/blockpage_body.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

static bool page_surfaces(const blockpage_page *page) {
    char bytes[BLOCKPAGE_KEY];
    core_buf_t name;
    if (page->surface_count > BLOCKPAGE_SURFACES || page->same > page->surface_count || page->parent > page->surface_count) return false;
    if (page->stamp.len != 0 && page->stamp.len != BLOCKPAGE_STAMP) return false;
    return core_buf_init(&name, bytes, sizeof bytes) && screenframe_surface_next(&name, page->surfaces, page->surface_count);
}

static bool page_buffers(blockpage *build) {
    core_buf_t owners;
    if (!core_buf_init(&owners, build->owners, sizeof build->owners)) return false;
    blockpage_clean(&owners, build->page.owners, BLOCKPAGE_WORDS_BYTES);
    build->page.owners = core_buf_str(&owners);
    return core_buf_init(&build->parts, build->parts_bytes, sizeof build->parts_bytes) &&
           core_buf_init(&build->data, build->data_bytes, sizeof build->data_bytes);
}

bool blockpage_open(blockpage *build, const blockpage_page *page) {
    build->open = false;
    if (page->block_count > BLOCKPAGE_BLOCKS || !blockpage_says(page->person) || !page_surfaces(page)) return false;
    if (!blockpage_address_sound(page->route)) return false;
    memset(build, 0, sizeof *build);
    build->page = *page;
    build->rows_most = SCREENDOC_ROWS_MAX;
    blockpage_ways_keep(build);
    build->open = page_buffers(build);
    return build->open;
}

static void put_back(blockpage *build, uint32_t index) {
    if (index == build->count) return;
    core_buf_truncate(&build->parts, build->pieces[index].parts_from);
    core_buf_truncate(&build->data, build->pieces[index].data_from);
    build->count = index;
}

static const char page_long[] = "This is too long to be shown here now.";
static const char page_rest[] = "The rest of this page is too long to be shown here now.";

static bool put_one(blockpage_work *work) {
    bool sound = blockpage_block_name(work) && blockpage_block_sound(work);
    if (sound && work->block->folded && !blockpage_block_denied(work)) return blockpage_line(work, NULL);
    if (sound && (work->build->folded >> work->index & 1) == 1) return blockpage_line(work, "too long for this page now.");
    if (sound && blockpage_block_whole(work)) return true;
    return blockpage_line(work, work->full ? "too long for this page now." : "could not be shown just now. Load the page again.");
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

static bool blockpage_body_whole(blockpage_work *work, const blockpage_body *body) {
    blockpage_body_in input = {.parts = body->parts, .data = body->data, .foot = body->foot};
    blockpage_body_out out = {.arena = work->arena, .parts = &work->parts, .data = &work->data, .kept_data = &work->build->data,
                              .data_bytes = work->build->data_bytes, .members = work->build->body, .members_max = BLOCKPAGE_BODY_MEMBERS,
                              .name_max = BLOCKPAGE_NAME_BYTES, .full = work->full};
    bool good = blockpage_body_check(&input, &out);
    work->build->body_members = out.member_count;
    work->full = out.full;
    if (!good) return false;
    work->full = core_buf_overflow(&work->parts) || core_buf_overflow(&work->data);
    if (!blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 0)) return false;
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS];
    work->piece.all.cost[BLOCKPAGE_VALUES]--;
    return true;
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
        build->said = NULL;
    } else {
        build->body_members = 0;
        build->said = work != NULL && work->full ? page_long : "This could not be shown just now. Load the page again.";
    }
    return core_arena_reset_to(scratch, mark) && good;
}

static bool close_whole(const blockpage *build, const blockpage_cost *sum) {
    for (uint32_t index = 0; index < build->count; index++) {
        if (build->pieces[index].absent) return false;
    }
    return blockpage_within(sum);
}

static bool close_sum(blockpage_work *work, blockpage_cost *sum) {
    if (!blockpage_own(work)) return false;
    blockpage_sum(work->build, sum);
    return true;
}

static void close_less(blockpage_work *work) {
    blockpage *build = work->build;
    uint32_t left = build->has_body || build->count == 0 ? 0 : build->count - 1;
    build->has_body = false;
    build->body_foot = false;
    build->body_members = 0;
    build->said = left == 0 ? page_long : page_rest;
    put_back(build, left);
    work->index = left;
    blockpage_work_again(work);
}

static bool close_until_whole(blockpage_work *work, blockpage_cost *sum) {
    blockpage *build = work->build;
    while (build->has_body || build->count > 0) {
        close_less(work);
        if (!close_sum(work, sum)) return false;
        if (close_whole(build, sum)) return true;
    }
    return false;
}

static blockpage_end close_page(blockpage_work *work, core_buf_t *lines) {
    blockpage *build = work->build;
    blockpage_cost sum;
    blockpage_end end = {.verdict = BLOCKPAGE_SPOILT};
    if (!close_sum(work, &sum)) return end;
    bool whole = close_whole(build, &sum);
    if (!whole && !build->has_body) end = blockpage_shorten(build);
    if (end.verdict != BLOCKPAGE_SPOILT) return end;
    whole = whole || close_until_whole(work, &sum);
    if (whole && blockpage_send(work, &sum, lines)) end.verdict = BLOCKPAGE_FITS;
    return end;
}

blockpage_end blockpage_close(blockpage *build, core_buf_t *lines, core_arena_t *scratch) {
    blockpage_end end = {.verdict = BLOCKPAGE_SPOILT};
    core_buf_truncate(lines, 0);
    if (!build->open || (!build->has_body && build->count < build->page.block_count)) return end;
    size_t mark = core_arena_mark(scratch);
    blockpage_work *work = blockpage_work_new(build, build->count, scratch);
    if (work != NULL) end = close_page(work, lines);
    if (!core_arena_reset_to(scratch, mark)) end.verdict = BLOCKPAGE_SPOILT;
    return end;
}
