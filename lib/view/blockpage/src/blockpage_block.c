#include <string.h>

#include "lib/view/blockpage/src/blockpage_internal.h"

static const char block_state[] = ",{'id':'_~__state','component':'Column','children':{'path':'/~/_state','componentId':'_state'}}";

static bool block_new_key(const blockpage_work *work) {
    for (uint32_t index = 0; index < work->index; index++) {
        const blockpage_piece *piece = &work->build->pieces[index];
        if (core_str_eq((core_str_t){.ptr = piece->key, .len = piece->key_bytes}, work->block->key)) return false;
    }
    return true;
}

static bool block_sources_sound(const blockpage_block *block) {
    if (block->doc == NULL || block->doc->part_count == 0) return false;
    if (block->source_count != block->doc->source_count || block->source_count > SCREENDOC_SOURCES_MAX) return false;
    return block->source_count == 0 || block->sources != NULL;
}

bool blockpage_block_sound(const blockpage_work *work) {
    const blockpage_block *block = work->block;
    if (!blockpage_words_sound(block->title, BLOCKPAGE_TITLE_BYTES) || !blockpage_words_or_none(block->foot, BLOCKPAGE_WORDS_BYTES)) return false;
    if (block->open.len > 0 && !blockpage_address_sound(block->open)) return false;
    return block->folded ? blockpage_words_sound(block->line, BLOCKPAGE_WORDS_BYTES) : block_sources_sound(block);
}

bool blockpage_block_name(blockpage_work *work) {
    bool sound = blockpage_key_sound(work->block->key) && block_new_key(work);
    blockpage_piece *piece = &work->piece;
    core_buf_t key;
    char bytes[BLOCKPAGE_KEY + 1];
    core_buf_init(&key, bytes, sizeof bytes);
    if (sound) {
        core_buf_put_str(&key, work->block->key);
    } else {
        core_buf_put_str(&key, core_str_from_cstr("line__"));
        core_buf_put_u64(&key, work->index);
    }
    piece->key_bytes = core_buf_len(&key);
    memcpy(piece->key, bytes, piece->key_bytes);
    work->key = (core_str_t){.ptr = piece->key, .len = piece->key_bytes};
    if (blockpage_words_sound(work->block->title, BLOCKPAGE_TITLE_BYTES)) {
        piece->title_bytes = work->block->title.len;
        memcpy(piece->title, work->block->title.ptr, piece->title_bytes);
    }
    return sound;
}

static void block_text(blockpage_work *work, const char *pattern, core_str_t words) {
    frame_put(&work->parts, pattern, work->key);
    frame_put_string(&work->parts, words);
    core_buf_put_char(&work->parts, '}');
}

static void block_title(blockpage_work *work) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr("### "));
    core_buf_put_str(&work->words, work->block->title);
    if (work->block->fresh) core_buf_put_str(&work->words, core_str_from_cstr(" \u00b7 New"));
    block_text(work, ",{'id':'_~__title','component':'Text','text':", core_buf_str(&work->words));
}

static void block_children(blockpage_work *work) {
    const blockpage_block *block = work->block;
    frame_put(&work->parts, block->quiet ? ",{'id':'_~__body'" : ",{'id':'_~'", work->key);
    frame_put(&work->parts, ",'component':'Column','children':[", work->key);
    if (work->index > 0) frame_put(&work->parts, "'_~__rule',", work->key);
    if (!block->self_titled || work->denied) frame_put(&work->parts, "'_~__title',", work->key);
    frame_put(&work->parts, "'_~__state'", work->key);
    if (!work->denied) frame_put(&work->parts, ",'~__root'", work->key);
    if (block->foot.len > 0) frame_put(&work->parts, ",'_~__foot'", work->key);
    frame_put(&work->parts, "]}", work->key);
}

static void block_parts(blockpage_work *work) {
    const blockpage_block *block = work->block;
    if (block->quiet) frame_put(&work->parts, ",{'id':'_~','component':'Column','children':{'path':'/~/_seen','componentId':'_~__body'}}", work->key);
    block_children(work);
    if (work->index > 0) frame_put(&work->parts, ",{'id':'_~__rule','component':'Divider'}", work->key);
    if (!block->self_titled || work->denied) block_title(work);
    frame_put(&work->parts, block_state, work->key);
    if (!work->denied) blockpage_document(work);
    if (block->foot.len > 0) block_text(work, ",{'id':'_~__foot','component':'Text','variant':'caption','juiVerbatim':true,'text':", block->foot);
}

static void block_begin(blockpage_work *work) {
    const blockpage_block *block = work->block;
    uint32_t calm = 0;
    work->view = (screenframe_page){.doc = block->doc, .sources = block->sources, .source_count = block->source_count, .owners = work->build->page.owners};
    work->denied = frame_all_denied(&work->view);
    for (uint32_t index = 0; index < block->source_count; index++) {
        screenframe_state state = frame_state(&block->sources[index]);
        uint8_t wanted = state == SCREENFRAME_ROWS ? frame_wanted(&block->doc->sources[index], &block->sources[index]) : 0;
        work->feed.rows[index] = wanted < work->rows_most ? wanted : work->rows_most & UINT8_MAX;
        work->piece.shown[index] = work->feed.rows[index];
        if (state == SCREENFRAME_NONE) calm++;
    }
    work->piece.quiet = block->quiet;
    work->piece.nothing = block->quiet && block->source_count > 0 && calm == block->source_count;
}

bool blockpage_block_whole(blockpage_work *work) {
    work->rows_most = work->build->rows_most;
    while (!work->broken) {
        blockpage_work_again(work);
        block_begin(work);
        block_parts(work);
        blockpage_block_data(work);
        if (!core_buf_overflow(&work->data)) return blockpage_good(work) && blockpage_weigh_block(work);
        work->full = work->rows_most <= BLOCKPAGE_ROWS_LEAST;
        if (work->full) return false;
        work->rows_most = work->rows_most / 2 > BLOCKPAGE_ROWS_LEAST ? work->rows_most / 2 : BLOCKPAGE_ROWS_LEAST;
    }
    return false;
}

static void block_open(blockpage_work *work) {
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, core_str_from_cstr("Open "));
    core_buf_put_str(&work->words, work->block->title);
    frame_put(&work->parts, ",{'id':'_~__open','component':'Button','variant':'borderless','child':'_~__open_t','@accessibility':{'label':", work->key);
    frame_put_string(&work->parts, core_buf_str(&work->words));
    core_buf_put_char(&work->parts, '}');
    blockpage_go(&work->parts, work->block->open);
    frame_put(&work->parts, ",{'id':'_~__open_t','component':'Text','text':'Open'}", work->key);
}

static core_str_t block_why(blockpage_work *work, const char *why) {
    if (why == NULL) return work->block->line;
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, (core_str_t){.ptr = work->piece.title, .len = work->piece.title_bytes});
    if (work->piece.title_bytes == 0) core_buf_put_str(&work->words, core_str_from_cstr("A part of this page"));
    core_buf_put_str(&work->words, core_str_from_cstr(work->piece.title_bytes == 0 ? " " : ": "));
    core_buf_put_str(&work->words, core_str_from_cstr(why));
    return core_buf_str(&work->words);
}

bool blockpage_line(blockpage_work *work, const char *why) {
    bool open = work->piece.title_bytes > 0 && blockpage_address_sound(work->block->open);
    blockpage_work_again(work);
    memset(work->piece.shown, 0, sizeof work->piece.shown);
    work->piece.line = true;
    work->piece.quiet = false;
    work->piece.nothing = false;
    frame_put(&work->parts, ",{'id':'_~','component':'Column','align':'start','children':[", work->key);
    if (work->index > 0) frame_put(&work->parts, "'_~__rule',", work->key);
    frame_put(&work->parts, open ? "'_~__line','_~__open']}" : "'_~__line']}", work->key);
    if (work->index > 0) frame_put(&work->parts, ",{'id':'_~__rule','component':'Divider'}", work->key);
    block_text(work, ",{'id':'_~__line','component':'Text','juiVerbatim':true,'text':", block_why(work, why));
    if (open) block_open(work);
    if (!blockpage_good(work) || !blockpage_weigh_parts(work)) return false;
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS];
    return true;
}
