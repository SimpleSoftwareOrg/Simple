#include <stddef.h>
#include <string.h>

#include "lib/view/screenfile/src/screenfile_internal.h"

static const char block_keys[] = "name title says family need any pages needs_place self_titled quiet counts settings sources join weight document "
                                 "narrow pressed icon card beside aside broad leads";

static void block_leads(screenfile_work *work, const json_value_t *root, screenblock_row *row) {
    const json_value_t *leads = screenfile_list(work, root, "leads", 2);
    if (leads == NULL) return;
    for (size_t index = 0; index < 2; index++) {
        core_str_t words = screenfile_text(json_at(leads, index));
        if (words.len == 0 || words.len > SCREENBLOCK_LEADS_BYTES) screenfile_say(work, "leads", "is a list of two texts of 1 to 60 bytes.");
        row->leads[index] = screenfile_kept(work, words);
    }
    if (!row->card || row->self_titled) screenfile_say(work, "leads", "needs 'card' true and 'self_titled' false.");
}

static void block_row(screenfile_work *work, const json_value_t *root, screenblock_row *row) {
    row->name = screenfile_word(work, root, (screenfile_field){.key = "name", .most = SCREENFILE_NAME_BYTES, .needed = true});
    row->title = screenfile_word(work, root, (screenfile_field){.key = "title", .most = SCREENFILE_TITLE_BYTES, .needed = true});
    row->says = screenfile_word(work, root, (screenfile_field){.key = "says", .most = SCREENFILE_SAYS_BYTES});
    row->self_titled = screenfile_flag(work, root, "self_titled");
    row->quiet = screenfile_flag(work, root, "quiet");
    row->card = screenfile_flag(work, root, "card");
    row->beside = screenfile_flag(work, root, "beside");
    row->aside = screenfile_flag(work, root, "aside");
    row->broad = screenfile_flag(work, root, "broad");
    if (row->beside && row->aside) screenfile_say(work, "beside", "and 'aside' cannot both be true.");
    block_leads(work, root, row);
    screenfile_need(work, root, &row->need);
}

static bool block_bind(screenfile_work *work, screenfile_block *block) {
    const pageblocks_binding binding = {.documents = work->desk->program->documents, .rights = work->desk->program->rights,
                                        .arena = work->desk->scratch, .why = work->desk->why};
    block->part = (pageblocks_part){.drawn = &block->drawn, .words = block->words, .settings = block->row.settings,
                                    .setting_count = block->row.setting_count};
    return pageblocks_bind_why(&block->bound, &block->part, &block->row.need, &binding);
}

static screenfile_form block_form(const screenfile_block *block, screenfile_form form) {
    if (form == SCREENFILE_NARROW && !block->has_narrow) return SCREENFILE_WIDE;
    return form == SCREENFILE_PRESSED && !block->has_pressed ? SCREENFILE_WIDE : form;
}

static void block_fill(screenfile_work *work, const screenfile_ask *ask, screenfile_block *block) {
    const json_value_t *root = screenfile_open(work, ask->name, ask->text);
    if (root == NULL) return;
    screenfile_keys(work, root, block_keys);
    block_row(work, root, &block->row);
    block->row.number = ask->number & UINT16_MAX;
    block->counts = screenfile_flag(work, root, "counts");
    block->has_narrow = screenfile_get(root, "narrow") != NULL;
    block->has_pressed = screenfile_get(root, "pressed") != NULL;
    screenfile_settings(work, root, block);
    screenfile_sources(work, root, block);
    screenfile_words(work, root, block);
    block->drawn.name = block->row.name;
    block->drawn.number = block->row.number;
    if (work->good) block->drawn.document = screenfile_document(work, root, block_form(block, ask->form));
}

const screenfile_block *screenfile_block_read(const screenfile_desk *desk, const screenfile_ask *ask) {
    screenfile_work work = {.desk = desk, .good = true};
    size_t mark = core_arena_mark(desk->scratch);
    size_t kept = core_arena_mark(desk->room);
    screenfile_block *block = screenfile_room(&work, sizeof *block, _Alignof(screenfile_block));
    if (block == NULL) return NULL;
    block_fill(&work, ask, block);
    bool good = core_arena_reset_to(desk->scratch, mark) && work.good && block_bind(&work, block);
    if (good) return block;
    (void)core_arena_reset_to(desk->room, kept);
    return NULL;
}

bool screenfile_block_check(const screenfile_desk *desk, const screenfile_ask *ask) {
    size_t mark = core_arena_mark(desk->room);
    screenfile_ask asked = *ask;
    asked.form = SCREENFILE_WIDE;
    const screenfile_block *wide = screenfile_block_read(desk, &asked);
    if (wide == NULL) return false;
    bool narrow = wide->has_narrow;
    bool pressed = wide->has_pressed;
    asked.form = SCREENFILE_NARROW;
    bool good = core_arena_reset_to(desk->room, mark) && (!narrow || screenfile_block_read(desk, &asked) != NULL);
    asked.form = SCREENFILE_PRESSED;
    good = good && core_arena_reset_to(desk->room, mark) && (!pressed || screenfile_block_read(desk, &asked) != NULL);
    return core_arena_reset_to(desk->room, mark) && good;
}
