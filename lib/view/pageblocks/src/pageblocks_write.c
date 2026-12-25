#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { WRITE_WORD_BITS = 64 };

typedef struct write_work {
    pageblocks *look;
    const pageblocks_bound *bound;
    const pageblocks_block *block;
    screendoc *doc;
    screenframe_source *shown;
    uint32_t first;
    uint32_t count;
} write_work;

static core_str_t write_word(const char *word) {
    return word != NULL ? core_str_from_cstr(word) : (core_str_t){0};
}

static bool write_document(write_work *work) {
    core_buf_t reasons;
    core_arena_t *arena = &work->look->arena;
    const screenblock_drawn *drawn = work->bound->part->drawn;
    screendoc_rules rules = {0};
    screendoc_input input = {.text = write_word(drawn->document), .screen = write_word(drawn->name), .rules = &rules, .arena = arena};
    if (!pageblocks_documents(&rules, work->bound->part, work->look->own.asks.rules->documents, arena)) return false;
    work->doc = core_arena_alloc(arena, sizeof *work->doc, _Alignof(screendoc));
    work->shown = core_arena_alloc(arena, sizeof *work->shown * SCREENBLOCK_SOURCES, _Alignof(screenframe_source));
    if (work->doc == NULL || work->shown == NULL) return false;
    if (!core_buf_init(&reasons, (char *)work->look->answer, SCREENDOC_REASONS_BYTES)) return false;
    return screendoc_check(work->doc, &input, &reasons) && work->doc->source_count == work->count;
}

static void write_source(write_work *work, uint32_t place) {
    const pageblocks *look = work->look;
    const pageblocks_slot *slot = &look->slots[work->first + place];
    const pageblocks_words *words = work->block->words != NULL ? &work->block->words[place] : &work->bound->part->words[place];
    screenframe_source *shown = &work->shown[place];
    json_limits_t limits = json_limits_default();
    limits.max_elements = PAGEBLOCKS_VALUES_MAX;
    *shown = (screenframe_source){.name = write_word(words->name), .area = write_word(words->area), .calm = write_word(words->calm),
                                  .one = write_word(words->one), .many = write_word(words->many), .before = slot->before, .state = slot->state,
                                  .rest = slot->rest, .cut = slot->cut, .gone = slot->gone};
    if (slot->state != SCREENFRAME_ROWS && slot->state != SCREENFRAME_NONE) return;
    core_str_t text = {.ptr = (const char *)look->kept + slot->from, .len = slot->bytes};
    if (slot->state == SCREENFRAME_NONE) text = write_word("[]");
    if (json_parse(&work->look->arena, text, &limits, &shown->rows, NULL) != JSON_OK) shown->state = SCREENFRAME_FAILED;
}

static uint32_t write_classes(const write_work *work) {
    uint32_t classes = 0;
    for (uint32_t place = 0; place < work->count; place++) {
        const rows_table *table = pageblocks_table(work->bound, place);
        const uint64_t *columns = work->bound->sources[place].columns;
        if (work->shown[place].state != SCREENFRAME_ROWS) continue;
        for (uint32_t index = 0; index < table->column_count && index < ROWS_BOUND_COLUMNS; index++) {
            bool shown = (columns[index / WRITE_WORD_BITS] >> (index % WRITE_WORD_BITS) & 1) == 1;
            if (shown && table->columns[index].kind != ROWS_COLUMN_LINK) classes |= UINT32_C(1) << table->columns[index].class;
        }
    }
    return classes & work->look->classes_left_out;
}

static void write_class_words(const pageblocks *look, uint32_t classes, core_buf_t *out) {
    const char *const *words = look->own.asks.rules->class_words;
    bool first = true;
    for (uint32_t class = 1; class <= SCREENBLOCK_CLASSES; class++) {
        if ((classes >> class & 1) == 0) continue;
        if (!first) core_buf_put_str(out, core_str_from_cstr(" and "));
        core_buf_put_str(out, core_str_from_cstr(words[class - 1]));
        first = false;
    }
}

static void write_closed(const pageblocks *look, uint32_t classes, core_buf_t *out) {
    const blockpage_page *page = &look->plan.page;
    bool person = page->closed.len == 0;
    if (core_buf_len(out) > 0) core_buf_put_char(out, ' ');
    core_buf_put_str(out, person ? core_str_from_cstr("You do not have access to ") : page->closed);
    write_class_words(look, classes, out);
    if (person) core_buf_put_str(out, core_str_from_cstr(page->owners.len > 0 ? ". An owner can give it to you: " : ". An owner can give it to you"));
    if (person) core_buf_put_str(out, page->owners);
    core_buf_put_char(out, '.');
}

static core_str_t write_missing(const write_work *work) {
    core_buf_t out;
    pageblocks *look = work->look;
    uint32_t classes = write_classes(work);
    if (!core_buf_init(&out, look->missing, sizeof look->missing)) return (core_str_t){0};
    if (look->slots[work->first].part_only) core_buf_put_str(&out, core_str_from_cstr("Some of this could not be read just now. Load the page again."));
    if (classes != 0) write_closed(look, classes, &out);
    return core_buf_str(&out);
}

static uint32_t write_denied(const write_work *work) {
    uint32_t denied = 0;
    for (uint32_t place = 0; place < work->count; place++) denied += work->look->slots[work->first + place].denied ? 1 : 0;
    return denied;
}

static bool write_open(const write_work *work) {
    return !work->block->folded || (work->count > 0 && write_denied(work) == work->count);
}

static void write_folded(const write_work *work, blockpage_block *shown) {
    if (work->bound == NULL) shown->folded = false;
    if (work->bound != NULL && write_denied(work) > 0) shown->line = shown->title;
}

static bool write_whole(write_work *work, blockpage_block *shown) {
    if (work->bound == NULL || !write_open(work) || !write_document(work)) return false;
    for (uint32_t place = 0; place < work->count; place++) {
        write_source(work, place);
        if (work->look->slots[work->first + place].ends) shown->ends_here |= UINT32_C(1) << place;
    }
    shown->doc = work->doc;
    shown->plain = pageblocks_link_plain(work->look, work->bound, work->doc);
    shown->sources = work->shown;
    shown->source_count = work->count;
    shown->missing = write_missing(work);
    return true;
}

bool pageblocks_write_block(pageblocks *look, uint32_t index) {
    const pageblocks_block *block = &look->plan.blocks[index];
    write_work work = {.look = look, .block = block, .bound = pageblocks_bound_of(look, index), .first = index * SCREENBLOCK_SOURCES};
    blockpage_block shown = {.key = block->key, .title = block->title, .foot = block->foot, .line = block->line, .open = block->open,
                             .folded = block->folded, .fresh = block->fresh, .self_titled = block->self_titled, .quiet = block->quiet};
    size_t mark = core_arena_mark(&look->arena);
    if (work.bound != NULL) work.count = pageblocks_shown(work.bound->part);
    write_folded(&work, &shown);
    (void)write_whole(&work, &shown);
    bool good = blockpage_put(&look->page, index, &shown, &look->arena);
    if (!core_arena_reset_to(&look->arena, mark)) return false;
    if (good) return true;
    shown.doc = NULL;
    shown.sources = NULL;
    shown.source_count = 0;
    return blockpage_put(&look->page, index, &shown, &look->arena);
}
