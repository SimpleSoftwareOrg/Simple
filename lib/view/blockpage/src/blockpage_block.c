#include <string.h>

#include "lib/view/blockpage/lead/blockpage_lead.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

enum { ROWS_HALVES = 2 };

static const char block_state[] = ",{'id':'_~__state','component':'Column','children':{'path':'/~/_state','componentId':'_state'}}";

static const char block_title[] = ",{'id':'_~__title','component':'Text','text':{'@path':'/~/_title'}}";
static const char block_count[] =
    ",{'id':'_~__head','component':'Row','align':'center','children':['_~__title','_~__count']}"
    ",{'id':'_~__title','component':'Text','weight':1,'text':{'@path':'/~/_title'}}"
    ",{'id':'_~__count','component':'Text','juiTone':'quiet','juiVerbatim':true,'text':{'@path':'/~/_count'}}";
static const char block_foot[] = ",{'id':'_~__foot','component':'Text','variant':'caption','juiVerbatim':true,'text':{'@path':'/~/_foot'}}";
static const char block_open[] =
    ",{'id':'_~__open_t','component':'Text','text':'Open'}"
    ",{'id':'_~__open','component':'Button','variant':'borderless','child':'_~__open_t','@accessibility':{'label':{'@path':'/~/_open'}}";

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

static void block_title_clean(blockpage_work *work) {
    blockpage_piece *piece = &work->piece;
    core_buf_truncate(&work->words, 0);
    blockpage_clean(&work->words, work->block->title, BLOCKPAGE_TITLE_BYTES);
    piece->title_bytes = core_buf_len(&work->words);
    memcpy(piece->title, core_buf_str(&work->words).ptr, piece->title_bytes);
}

static void block_standing_set(blockpage_work *work) {
    blockpage_piece *piece = &work->piece;
    piece->card = work->block->card;
    piece->beside = work->block->beside;
    piece->aside = work->block->aside;
}

static void block_chart_set(blockpage_work *work) {
    work->chart = (screenchart){.doc = work->block->doc, .key = work->key, .today = work->build->page.today,
                                .classes_left_out = work->build->page.classes_left_out, .told = work->build->page.charts_told};
}

bool blockpage_block_name(blockpage_work *work) {
    bool sound = blockpage_key_sound(work->block->key) && block_new_key(work);
    blockpage_piece *piece = &work->piece;
    core_buf_t key;
    char bytes[BLOCKPAGE_KEY + 1];
    CORE_BUF_START(&key, bytes);
    if (sound) {
        core_buf_put_str(&key, work->block->key);
    } else {
        core_buf_put_str(&key, core_str_from_cstr("line__"));
        core_buf_put_u64(&key, work->index);
    }
    piece->key_bytes = core_buf_len(&key);
    memcpy(piece->key, bytes, piece->key_bytes);
    work->key = (core_str_t){.ptr = piece->key, .len = piece->key_bytes};
    block_chart_set(work);
    block_standing_set(work);
    block_title_clean(work);
    return sound;
}

bool blockpage_rule_waits(const blockpage_work *work) {
    for (uint32_t index = 0; index < work->index; index++) {
        if (!work->build->pieces[index].quiet) return false;
    }
    return work->index > 0;
}

bool blockpage_pair_asked(const blockpage *build) {
    return build->page.pair && build->page.wide >= BLOCKPAGE_PAIR_FROM && !build->has_body;
}

bool blockpage_ruled(const blockpage_work *work) {
    if (work->index == 0 || work->block->card || blockpage_pair_asked(work->build)) return false;
    return !work->build->pieces[work->index - 1].card;
}

static void block_rule(blockpage_work *work) {
    if (!blockpage_ruled(work)) return;
    if (!blockpage_rule_waits(work)) {
        frame_put(&work->parts, ",{'id':'_~__rule','component':'Divider'}", work->key);
        return;
    }
    frame_put(&work->parts, ",{'id':'_~__rule','component':'Column','children':{'path':'/~/_rule','componentId':'_~__ruled'}}", work->key);
    frame_put(&work->parts, ",{'id':'_~__ruled','component':'Divider'}", work->key);
}

static void block_box(blockpage_work *work, bool quiet) {
    const char *outer = quiet ? ",{'id':'_~__body'" : ",{'id':'_~'";
    frame_put(&work->parts, outer, work->key);
    if (work->block->card) frame_put(&work->parts, ",'component':'Card','child':'_~__in'},{'id':'_~__in'", work->key);
}

static void block_title_slot(blockpage_work *work, bool leads) {
    const blockpage_block *block = work->block;
    if (leads) frame_put(&work->parts, "'_~__heads',", work->key);
    else if (!block->self_titled || work->denied) {
        frame_put(&work->parts, block->counts && !work->denied ? "'_~__head'," : "'_~__title',", work->key);
    } else if (block->mark != BLOCKPAGE_UNMARKED) frame_put(&work->parts, "'_~__mark',", work->key);
}

static void block_children(blockpage_work *work, bool leads) {
    const blockpage_block *block = work->block;
    if (leads) blockpage_lead_box(&work->parts, work->key, block->quiet);
    else block_box(work, block->quiet);
    frame_put(&work->parts, ",'component':'Column','children':[", work->key);
    if (blockpage_ruled(work)) frame_put(&work->parts, "'_~__rule',", work->key);
    block_title_slot(work, leads);
    frame_put(&work->parts, "'_~__state'", work->key);
    if (!work->denied) frame_put(&work->parts, ",'~__root'", work->key);
    frame_put(&work->parts, blockpage_says(block->foot) && !work->denied ? ",'_~__foot']}" : "]}", work->key);
}

static void block_named(blockpage_work *work, bool leads) {
    const blockpage_block *block = work->block;
    if (!block->self_titled || work->denied) {
        frame_put(&work->parts, block->counts && !work->denied && !leads ? block_count : block_title, work->key);
        return;
    }
    if (block->mark == BLOCKPAGE_UNMARKED) return;
    frame_put(&work->parts, ",{'id':'_~__mark','component':'Text','variant':'caption','text':'", work->key);
    frame_put(&work->parts, "~'}", core_str_from_cstr(blockpage_mark_words(work->block->mark)));
}

static void block_parts(blockpage_work *work) {
    const blockpage_block *block = work->block;
    bool leads = !work->denied && blockpage_lead_active(block);
    if (block->quiet) frame_put(&work->parts, ",{'id':'_~','component':'Column','children':{'path':'/~/_seen','componentId':'_~__body'}}", work->key);
    block_children(work, leads);
    block_rule(work);
    block_named(work, leads);
    frame_put(&work->parts, block_state, work->key);
    if (work->denied) return;
    blockpage_document(work);
    if (blockpage_says(block->foot)) frame_put(&work->parts, block_foot, work->key);
}

static void block_view(blockpage_work *work) {
    const blockpage_block *block = work->block;
    memset(&work->view, 0, sizeof work->view);
    work->view.doc = block->doc;
    work->view.sources = block->sources;
    work->view.source_count = block->source_count;
    work->view.owners = work->build->page.owners;
    work->view.closed = work->build->page.closed;
}

bool blockpage_block_denied(const blockpage_work *work) {
    screenframe_page view = {.sources = work->block->sources, .source_count = work->block->source_count};
    return view.sources != NULL && view.source_count <= SCREENDOC_SOURCES_MAX && frame_all_denied(&view);
}

bool blockpage_block_sound(const blockpage_work *work) {
    const blockpage_block *block = work->block;
    if (work->piece.title_bytes == 0) return false;
    return block->folded && !blockpage_block_denied(work) ? blockpage_says(block->line) : block_sources_sound(block);
}

static void block_begin(blockpage_work *work) {
    const blockpage_block *block = work->block;
    uint32_t calm = 0;
    block_view(work);
    work->denied = frame_all_denied(&work->view);
    for (uint32_t index = 0; index < block->source_count; index++) {
        screenframe_state state = frame_state(&block->sources[index]);
        uint8_t wanted = state == SCREENFRAME_ROWS ? frame_wanted(&block->doc->sources[index], &block->sources[index]) : 0;
        work->feed.rows[index] = wanted < work->rows_most ? wanted : work->rows_most & UINT8_MAX;
        work->piece.shown[index] = work->feed.rows[index];
        if (state == SCREENFRAME_NONE) calm++;
    }
    work->piece.quiet = block->quiet;
    work->piece.nothing = block->source_count > 0 && calm == block->source_count && !blockpage_says(block->missing) ? block->quiet : 0;
}

bool blockpage_block_whole(blockpage_work *work) {
    work->rows_most = work->build->rows_most;
    while (!work->broken) {
        blockpage_work_again(work);
        block_begin(work);
        block_parts(work);
        blockpage_block_data(work);
        if (!core_buf_overflow(&work->data) && !core_buf_overflow(&work->text)) return blockpage_good(work) && blockpage_weigh_block(work);
        work->full = work->rows_most <= BLOCKPAGE_ROWS_LEAST;
        if (work->full) return false;
        work->rows_most = work->rows_most / ROWS_HALVES > BLOCKPAGE_ROWS_LEAST ? work->rows_most / ROWS_HALVES : BLOCKPAGE_ROWS_LEAST;
    }
    return false;
}

static core_str_t block_why(blockpage_work *work, const char *why) {
    core_buf_truncate(&work->words, 0);
    if (why == NULL) {
        blockpage_clean(&work->words, work->block->line, BLOCKPAGE_WORDS_BYTES);
        return core_buf_str(&work->words);
    }
    core_buf_put_str(&work->words, (core_str_t){.ptr = work->piece.title, .len = work->piece.title_bytes});
    if (work->piece.title_bytes == 0) core_buf_put_str(&work->words, core_str_from_cstr("A part of this page"));
    core_buf_put_str(&work->words, core_str_from_cstr(work->piece.title_bytes == 0 ? " " : ": "));
    core_buf_put_str(&work->words, core_str_from_cstr(why));
    return core_buf_str(&work->words);
}

static void block_line_parts(blockpage_work *work, bool open) {
    block_box(work, false);
    frame_put(&work->parts, ",'component':'Column','align':'start','children':[", work->key);
    if (blockpage_ruled(work)) frame_put(&work->parts, "'_~__rule',", work->key);
    frame_put(&work->parts, open ? "'_~__line','_~__open']}" : "'_~__line']}", work->key);
    block_rule(work);
    frame_put(&work->parts, ",{'id':'_~__line','component':'Text','juiVerbatim':true,'text':{'@path':'/~/_line'}}", work->key);
    if (!open) return;
    frame_put(&work->parts, block_open, work->key);
    blockpage_go(&work->parts, "_go", work->block->open);
}

static core_str_t blockpage_block_denied_area(const blockpage_work *work) {
    const blockpage_block *block = work->block;
    if (block->sources != NULL && block->source_count > 0 && block->source_count <= SCREENDOC_SOURCES_MAX &&
        blockpage_says(block->sources[0].area)) {
        return block->sources[0].area;
    }
    return core_str_from_cstr("this");
}

static core_str_t blockpage_block_denied_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    bool person = page->closed.len == 0;
    core_str_t area = blockpage_block_denied_area(work);
    core_buf_truncate(&work->words, 0);
    core_buf_put_str(&work->words, person ? core_str_from_cstr("You do not have access to ") : page->closed);
    blockpage_clean(&work->words, area, BLOCKPAGE_TITLE_BYTES);
    if (person && page->owners.len > 0) {
        core_buf_put_str(&work->words, core_str_from_cstr(". "));
        core_buf_put_str(&work->words, page->owners);
        core_buf_put_str(&work->words, core_str_from_cstr(" can give it to you."));
    } else if (person) {
        core_buf_put_str(&work->words, core_str_from_cstr(". Ask an owner of the club."));
    } else {
        core_buf_put_char(&work->words, '.');
    }
    return core_buf_str(&work->words);
}

bool blockpage_line(blockpage_work *work, const char *why) {
    bool denied = blockpage_block_denied(work);
    bool open = !denied && work->piece.title_bytes > 0 && blockpage_address_sound(work->block->open);
    blockpage_work_again(work);
    memset(work->piece.shown, 0, sizeof work->piece.shown);
    work->piece.line = true;
    work->piece.quiet = false;
    work->piece.nothing = 0;
    block_line_parts(work, open);
    blockpage_line_data(work, denied ? blockpage_block_denied_words(work) : block_why(work, why), open);
    if (!blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 1 + work->key.len)) return false;
    blockpage_weigh_name(work);
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS];
    return true;
}
