#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/screenfile/src/screenfile_internal.h"

static const char block_keys[] = "name title says family need any pages needs_place self_titled quiet counts settings sources join weight document "
                                 "narrow pressed icon card beside aside broad leads";

enum { BLOCK_LEADS = sizeof ((screenblock_row *)0)->leads / sizeof (const char *) };

static bool block_plain_words(core_str_t words) {
    static const char refused[] = "0123456789.*_#`[]~>|\\";
    for (size_t index = 0; index < words.len; index++) {
        if (memchr(refused, words.ptr[index], sizeof refused) != NULL) return false;
    }
    return words.len > 0 && words.len <= SCREENBLOCK_LEADS_BYTES;
}

static void block_leads(screenfile_work *work, const json_value_t *root, screenblock_row *row) {
    const json_value_t *leads = screenfile_list(work, root, "leads", BLOCK_LEADS);
    if (screenfile_get(root, "leads") == NULL) return;
    if (json_len(leads) != BLOCK_LEADS) screenfile_say(work, "leads", "is a list of two texts, for one and for many.");
    for (size_t index = 0; index < BLOCK_LEADS; index++) {
        core_str_t words = screenfile_text(json_at(leads, index));
        if (!block_plain_words(words)) screenfile_say(work, "leads", "are texts of 1 to 60 bytes without digits, full stops and signs of Markdown.");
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
                                        .arena = work->desk->scratch, .why = work->desk->why,
                                        .kept = work->desk->keeps ? work->desk->room : NULL};
    block->part = (pageblocks_part){.drawn = &block->drawn, .words = block->words, .settings = block->row.settings,
                                    .setting_count = block->row.setting_count};
    return pageblocks_bind_why(&block->bound, &block->part, &block->row.need, &binding);
}

static uint32_t block_form(const screenfile_block *block, uint32_t form) {
    if ((form & SCREENFILE_NARROW) != 0 && block->has_narrow) return SCREENFILE_NARROW;
    return (form & SCREENFILE_PRESSED) != 0 && block->has_pressed ? SCREENFILE_PRESSED : SCREENFILE_WIDE;
}

static void block_fill(screenfile_work *work, const screenfile_ask *ask, screenfile_block *block) {
    const json_value_t *root = screenfile_open(work, ask->name, ask->text);
    if (root == NULL) return;
    screenfile_keys(work, root, block_keys);
    block_row(work, root, &block->row);
    if (!core_narrow_u16(ask->number, &block->row.number)) screenfile_say(work, "number", "is a whole number inside its limits.");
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
    if (!core_arena_reset_to(desk->room, kept)) screenfile_say(&work, "document", "leaves its room behind.");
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

static void block_glance(screenfile_work *work, const json_value_t *root, screenfile_glance *glance) {
    const json_value_t *list = screenfile_get(root, "sources");
    screenfile_need(work, root, &glance->need);
    glance->beside = screenfile_flag(work, root, "beside");
    glance->aside = screenfile_flag(work, root, "aside");
    glance->broad = screenfile_flag(work, root, "broad");
    for (size_t index = 0; index < json_len(list) && index < SCREENBLOCK_SOURCES; index++) {
        const json_value_t *source = json_at(list, index);
        const face_look *look = screenfile_look_of(work->desk->program, screenfile_text(screenfile_get(source, "read")));
        if (look == NULL) continue;
        glance->extra[glance->look_count] = screenfile_flag(work, source, "extra");
        glance->looks[glance->look_count] = look;
        glance->look_count++;
    }
}

bool screenfile_glance_at(const screenfile_desk *desk, const screenfile_ask *ask, screenfile_glance *glance) {
    screenfile_work work = {.desk = desk, .good = true};
    size_t mark = core_arena_mark(desk->scratch);
    const json_value_t *root = screenfile_open(&work, ask->name, ask->text);
    *glance = (screenfile_glance){0};
    if (root != NULL) block_glance(&work, root, glance);
    return core_arena_reset_to(desk->scratch, mark) && work.good;
}
