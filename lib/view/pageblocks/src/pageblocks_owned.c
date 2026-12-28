#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum {
    OWNED_ICON = 32,
    OWNED_CLOSING = 1,
    OWNED_PAGE = 3 * BLOCKPAGE_TITLE_BYTES + 2 * BLOCKPAGE_WORDS_BYTES + 3 * (BLOCKPAGE_ADDRESS_BYTES + BLOCKPAGE_TITLE_BYTES) + 11,
    OWNED_ENTRY = BLOCKPAGE_ADDRESS_BYTES + BLOCKPAGE_TITLE_BYTES + OWNED_ICON + 5,
    OWNED_BUTTON = BLOCKPAGE_TITLE_BYTES + BLOCKPAGE_ACTION_BYTES + 3,
    OWNED_NOTE = BLOCKPAGE_NAME_BYTES + BLOCKPAGE_WORDS_BYTES + BLOCKPAGE_NOTE_BUTTONS * OWNED_BUTTON + 3,
    OWNED_BLOCK = BLOCKPAGE_KEY + BLOCKPAGE_TITLE_BYTES + 2 * BLOCKPAGE_WORDS_BYTES + BLOCKPAGE_ADDRESS_BYTES + 2 * (BLOCKPAGE_LEADS_BYTES + 1) + 7,
    OWNED_WORDS = 4 * BLOCKPAGE_TITLE_BYTES + BLOCKPAGE_WORDS_BYTES + 5,
    OWNED_VALUE = 2 * (SCREENDOC_ARGUMENT_BYTES + 2),
    OWNED_VALUES = SCREENDOC_PARAMETERS_MAX + BLOCKPAGE_BLOCKS * PAGEBLOCKS_SETTINGS,
    OWNED_LINK = SCREENDOC_LINK_NAME_BYTES + SCREENFRAME_LINK_BYTES + 4
};

_Static_assert(OWNED_PAGE + PAGEBLOCKS_ENTRIES * OWNED_ENTRY + PAGEBLOCKS_NOTES * OWNED_NOTE + BLOCKPAGE_BLOCKS * OWNED_BLOCK +
                       PAGEBLOCKS_SOURCES * OWNED_WORDS + OWNED_VALUES * OWNED_VALUE + PAGEBLOCKS_LINKS * OWNED_LINK + BLOCKPAGE_ADDRESS_BYTES + 2 <
                   PAGEBLOCKS_SAID_BYTES,
               "the longest texts of a plan fit together");

static core_str_t owned_end(core_buf_t *out, size_t from) {
    core_str_t all = core_buf_str(out);
    core_str_t own = {.ptr = all.ptr + from, .len = all.len - from};
    core_buf_put_char(out, '\0');
    return own;
}

static void owned_words(core_buf_t *out, core_str_t *text, size_t most) {
    size_t from = core_buf_len(out);
    blockpage_clean(out, *text, most);
    *text = owned_end(out, from);
}

static void owned_name(core_buf_t *out, core_str_t *text, size_t most) {
    size_t from = core_buf_len(out);
    core_buf_put_str(out, (core_str_t){.ptr = text->ptr, .len = text->len > most ? most + OWNED_CLOSING : text->len});
    *text = owned_end(out, from);
}

static void owned_literal(core_buf_t *out, const char **text, size_t most) {
    if (*text == NULL) return;
    core_str_t own = core_str_from_cstr(*text);
    owned_words(out, &own, most);
    *text = own.ptr;
}

static void owned_way(core_buf_t *out, blockpage_way *way) {
    owned_name(out, &way->address, BLOCKPAGE_ADDRESS_BYTES);
    owned_words(out, &way->says, BLOCKPAGE_TITLE_BYTES);
}

static void owned_page(core_buf_t *out, blockpage_page *page) {
    owned_words(out, &page->title, BLOCKPAGE_TITLE_BYTES);
    owned_words(out, &page->as_of, BLOCKPAGE_TITLE_BYTES);
    owned_words(out, &page->person, BLOCKPAGE_TITLE_BYTES);
    owned_words(out, &page->owners, BLOCKPAGE_WORDS_BYTES);
    owned_words(out, &page->empty, BLOCKPAGE_WORDS_BYTES);
    owned_way(out, &page->back);
    owned_way(out, &page->earlier);
    owned_way(out, &page->later);
}

static void owned_entries(pageblocks *look, blockpage_page *page) {
    core_buf_t *out = &look->said_text;
    uint32_t count = page->entries == NULL ? 0 : page->entry_count;
    if (count > PAGEBLOCKS_ENTRIES) count = PAGEBLOCKS_ENTRIES;
    for (uint32_t index = 0; index < count; index++) {
        blockpage_entry *entry = &look->entries[index];
        *entry = page->entries[index];
        owned_name(out, &entry->address, BLOCKPAGE_ADDRESS_BYTES);
        owned_words(out, &entry->title, BLOCKPAGE_TITLE_BYTES);
        owned_name(out, &entry->icon, OWNED_ICON);
    }
    page->entries_left += page->entry_count - count;
    page->entry_count = count;
    page->entries = look->entries;
}

static void owned_links(pageblocks *look, blockpage_page *page) {
    core_buf_t *out = &look->said_text;
    uint32_t count = page->links == NULL ? 0 : page->link_count;
    if (count > PAGEBLOCKS_LINKS) count = PAGEBLOCKS_LINKS;
    for (uint32_t index = 0; index < count; index++) {
        look->links[index] = page->links[index];
        owned_name(out, &look->links[index].name, SCREENDOC_LINK_NAME_BYTES);
        owned_name(out, &look->links[index].address, SCREENFRAME_LINK_BYTES);
    }
    page->link_count = count;
    page->links = look->links;
}

static void owned_values(core_buf_t *out, pageblocks_value *values, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        owned_name(out, &values[index].name, SCREENDOC_ARGUMENT_BYTES);
        owned_name(out, &values[index].value, SCREENDOC_ARGUMENT_BYTES);
    }
}

static void owned_note(core_buf_t *out, blockpage_note *note) {
    owned_name(out, &note->name, BLOCKPAGE_NAME_BYTES);
    owned_words(out, &note->words, BLOCKPAGE_WORDS_BYTES);
    for (uint32_t index = 0; index < BLOCKPAGE_NOTE_BUTTONS; index++) {
        owned_words(out, &note->buttons[index].words, BLOCKPAGE_TITLE_BYTES);
        owned_name(out, &note->buttons[index].action, BLOCKPAGE_ACTION_BYTES);
    }
}

static void owned_notes(pageblocks *look, blockpage_page *page) {
    uint32_t count = page->notes == NULL ? 0 : page->note_count;
    if (count > PAGEBLOCKS_NOTES) count = PAGEBLOCKS_NOTES;
    for (uint32_t index = 0; index < count; index++) {
        look->notes[index] = page->notes[index];
        owned_note(&look->said_text, &look->notes[index]);
    }
    page->notes_left += page->note_count - count;
    page->note_count = count;
    page->notes = look->notes;
}

static void owned_source_words(pageblocks *look, pageblocks_block *block, uint32_t first) {
    core_buf_t *out = &look->said_text;
    const pageblocks_part *part = pageblocks_part_of(block);
    if (block->words == NULL || part == NULL) return;
    uint32_t count = pageblocks_shown(part);
    for (uint32_t place = 0; place < count; place++) {
        pageblocks_words *words = &look->block_words[first + place];
        *words = block->words[place];
        owned_literal(out, &words->name, BLOCKPAGE_TITLE_BYTES);
        owned_literal(out, &words->area, BLOCKPAGE_TITLE_BYTES);
        owned_literal(out, &words->calm, BLOCKPAGE_WORDS_BYTES);
        owned_literal(out, &words->one, BLOCKPAGE_TITLE_BYTES);
        owned_literal(out, &words->many, BLOCKPAGE_TITLE_BYTES);
        owned_literal(out, &words->more, BLOCKPAGE_TITLE_BYTES);
    }
    block->words = &look->block_words[first];
}

static void owned_block(pageblocks *look, uint32_t index) {
    core_buf_t *out = &look->said_text;
    pageblocks_block *block = &look->plan.blocks[index];
    owned_name(out, &block->key, BLOCKPAGE_KEY);
    owned_words(out, &block->title, BLOCKPAGE_TITLE_BYTES);
    owned_words(out, &block->foot, BLOCKPAGE_WORDS_BYTES);
    owned_words(out, &block->line, BLOCKPAGE_WORDS_BYTES);
    owned_name(out, &block->open, BLOCKPAGE_ADDRESS_BYTES);
    owned_words(out, &block->leads[0], BLOCKPAGE_LEADS_BYTES);
    owned_words(out, &block->leads[1], BLOCKPAGE_LEADS_BYTES);
    owned_values(out, block->values, block->value_count);
    owned_source_words(look, block, index * SCREENBLOCK_SOURCES);
}

bool pageblocks_own_plan(pageblocks *look) {
    pageblocks_plan *plan = &look->plan;
    if (!core_buf_init(&look->said_text, look->said, sizeof look->said)) return false;
    owned_page(&look->said_text, &plan->page);
    owned_entries(look, &plan->page);
    owned_notes(look, &plan->page);
    owned_name(&look->said_text, &plan->thing, BLOCKPAGE_ADDRESS_BYTES);
    owned_values(&look->said_text, plan->values, plan->value_count);
    owned_links(look, &plan->page);
    for (uint32_t index = 0; index < plan->block_count; index++) owned_block(look, index);
    return !core_buf_overflow(&look->said_text);
}

static core_str_t owned_given(char *place, size_t room, core_str_t text) {
    core_buf_t out;
    size_t taken = text.len < room ? text.len : room - 1;
    if (!core_buf_init(&out, place, room)) return (core_str_t){0};
    core_buf_put_str(&out, (core_str_t){.ptr = text.ptr, .len = taken});
    return core_buf_str(&out);
}

void pageblocks_own_ask(pageblocks *look, const pageblocks_ask *ask) {
    pageblocks_own *own = &look->own;
    own->ask = *ask;
    own->ask.address = owned_given(own->address, sizeof own->address, ask->address);
    own->ask.from = owned_given(own->from, sizeof own->from, ask->from);
    own->ask.holds = ask->holds.len < sizeof own->holds ? owned_given(own->holds, sizeof own->holds, ask->holds) : (core_str_t){0};
    own->asking = *ask->asking;
    if (!pageblocks_viewing(look)) own->asking.person = &own->moment.person;
    own->ask.asking = &own->asking;
}
