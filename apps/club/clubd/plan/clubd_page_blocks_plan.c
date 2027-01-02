#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"

#include <string.h>

#include "apps/club/face/reach/face_costs.h"
#include "apps/club/face/reach/face_viewer.h"
#include "apps/club/screens/clubd_screens.h"
#include "apps/club/screens/clubd_screens_blocks.h"
#include "systems/front/system/front_needs.h"

enum { BLOCKS_NEW_FROM = 10000, BLOCKS_COPY_MOST = 9 };
enum { BLOCKS_LEADS = sizeof ((pageblocks_block *)0)->leads / sizeof (core_str_t) };

typedef enum { BLOCKS_REPLACED = 0, BLOCKS_LEFT_OUT, BLOCKS_PAGE, BLOCKS_BARE, BLOCKS_FULL } blocks_said;

typedef struct blocks_work {
    const clubd_blocks_ask *asked;
    pageblocks_plan *plan;
    clubd_blocks_room *room;
    screenfile_desk desk;
} blocks_work;

typedef struct blocks_counts {
    uint32_t kept;
    uint32_t side;
    uint32_t beside;
} blocks_counts;

static bool blocks_named(const char *name, const char *wanted) {
    return core_str_eq(core_str_from_cstr(name), core_str_from_cstr(wanted));
}

static bool blocks_holds_areas(const may_asking *asking, const screenblock_need *need) {
    uint32_t held = 0;
    if (need->kind != SCREENBLOCK_AREA || need->term_count == 0) return false;
    for (uint32_t index = 0; index < need->term_count && index < SCREENBLOCK_TERMS; index++) {
        if (may_holds(front_needs.areas, asking, need->terms[index].area, need->terms[index].level)) held++;
    }
    return need->rule == SCREENBLOCK_ANY ? held > 0 : held == need->term_count;
}

bool clubd_plan_sees(const may_asking *asking, const screenblock_need *need) {
    const may_person *person = clubd_plan_asker(asking);
    if (person == NULL || (person->flags & MAY_IS_ACTIVE) == 0) return false;
    if (need->kind == SCREENBLOCK_BASIC || need->kind == SCREENBLOCK_OWN) return true;
    if (need->kind == SCREENBLOCK_OWNER) return (person->flags & MAY_IS_OWNER) != 0;
    return blocks_holds_areas(asking, need);
}

uint32_t clubd_plan_texts(const clubd_choice *choice, uint8_t kind, core_str_t name, core_str_t texts[CLUBD_PLAN_TEXTS]) {
    screenbook_found kept;
    uint32_t count = 0;
    bool stored = choice->book != NULL && (kind == SCREENBOOK_BLOCK || choice->page_kept);
    if (clubd_try_text(choice->tried, kind, name, &texts[count])) count++;
    if (stored && screenbook_now(choice->book, &(screenbook_name){.kind = kind, .name = name}, &kept)) {
        texts[count] = kept.text;
        count++;
    }
    if (clubd_screens_standard(kind, name, &texts[count])) count++;
    return count;
}

screenfile_ask clubd_plan_ask(core_str_t name, core_str_t text) {
    return (screenfile_ask){.name = name, .text = text, .number = clubd_screens_standard_number(SCREENBOOK_BLOCK, name)};
}

static bool blocks_page_replaced(const clubd_choice *choice, core_str_t page, core_str_t shown) {
    screenbook_found kept;
    core_str_t built_in = {0};
    if (!clubd_screens_standard(SCREENBOOK_PAGE, page, &built_in) || built_in.ptr != shown.ptr) return false;
    return choice->book != NULL && screenbook_now(choice->book, &(screenbook_name){.kind = SCREENBOOK_PAGE, .name = page}, &kept);
}

static bool blocks_readable(const screenfile_desk *desk, const clubd_choice *choice, core_str_t name) {
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(choice, SCREENBOOK_BLOCK, name, texts);
    size_t mark = core_arena_mark(desk->room);
    bool good = false;
    for (uint32_t index = 0; !good && index < count; index++) {
        const screenfile_ask ask = clubd_plan_ask(name, texts[index]);
        good = screenshelf_block(choice->shelf, desk, &ask) != NULL;
    }
    return core_arena_reset_to(desk->room, mark) && good;
}

static bool blocks_any_readable(const screenfile_desk *desk, const clubd_choice *choice, const screenfile_page *page) {
    for (uint32_t index = 0; index < page->entry_count; index++) {
        if (blocks_readable(desk, choice, core_str_from_cstr(page->entries[index].block))) return true;
    }
    return false;
}

const screenfile_page *clubd_plan_document(const screenfile_desk *desk, const clubd_choice *choice, core_str_t page, uint8_t *state) {
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(choice, SCREENBOOK_PAGE, page, texts);
    const screenfile_page *bare = NULL;
    *state = CLUBD_PAGE_STANDS;
    for (uint32_t index = 0; index < count; index++) {
        const screenfile_page *found = screenshelf_page(choice->shelf, desk, &(screenfile_ask){.name = page, .text = texts[index]});
        if (found == NULL) continue;
        if (index + 1 == count || blocks_any_readable(desk, choice, found)) {
            if (clubd_try_is(choice->tried, SCREENBOOK_PAGE, page) && index == 0) *state = CLUBD_PAGE_TRIED;
            if (blocks_page_replaced(choice, page, texts[index])) *state = bare == NULL ? CLUBD_PAGE_UNFIT : CLUBD_PAGE_BARE;
            return found;
        }
        bare = found;
    }
    return bare;
}

static const char *const blocks_before[] = {[BLOCKS_REPLACED] = "The stored block \"",
                                            [BLOCKS_LEFT_OUT] = "The stored block \"",
                                            [BLOCKS_PAGE] = "The stored page \"",
                                            [BLOCKS_BARE] = "The stored page \"",
                                            [BLOCKS_FULL] = "The tried block \""};
static const char *const blocks_after[] = {[BLOCKS_REPLACED] = "\" does not fit this program any more. The one that comes with it stands here.",
                                           [BLOCKS_LEFT_OUT] = "\" is not here, or does not fit this program. It is left out.",
                                           [BLOCKS_PAGE] = "\" does not fit this program any more. The one that comes with it stands here.",
                                           [BLOCKS_BARE] = "\" has no block now that can be shown. The one that comes with it stands here.",
                                           [BLOCKS_FULL] = "\" finds no place here: this page has 12 blocks already."};

static void blocks_note(blocks_work *work, core_str_t named, blocks_said said) {
    clubd_blocks_room *room = work->room;
    uint32_t place = room->note_count;
    core_buf_t name;
    core_buf_t words;
    if (place == CLUBD_BLOCKS_NOTES) return;
    if (!core_buf_init(&name, room->note_names[place], CLUBD_BLOCKS_KEY_BYTES)) return;
    if (!core_buf_init(&words, room->note_words[place], CLUBD_BLOCKS_NOTE_BYTES)) return;
    core_buf_put_str(&name, core_str_from_cstr("misfit"));
    core_buf_put_u64(&name, place + 1);
    core_buf_put_str(&words, core_str_from_cstr(blocks_before[said]));
    core_buf_put_str(&words, named);
    core_buf_put_str(&words, core_str_from_cstr(blocks_after[said]));
    room->notes[place] = (blockpage_note){.name = core_buf_str(&name), .words = core_buf_str(&words), .warns = true};
    room->note_count++;
}

static void blocks_append(blocks_work *work, core_str_t named) {
    clubd_blocks_room *room = work->room;
    if (room->entry_count == BLOCKPAGE_BLOCKS) {
        blocks_note(work, named, BLOCKS_FULL);
        return;
    }
    char *name = core_arena_alloc(work->plan->room, named.len + 1, 1);
    if (name == NULL) return;
    memcpy(name, named.ptr, named.len);
    name[named.len] = '\0';
    room->entries[room->entry_count] = (screenfile_entry){.block = name, .title = ""};
    room->marks[room->entry_count] = work->asked->marks->block;
    room->entry_count++;
}

static uint8_t blocks_mark(const blocks_work *work, uint32_t index) {
    const clubd_blocks_ask *asked = work->asked;
    if (asked->page_state == CLUBD_PAGE_TRIED) return asked->marks->entries[index];
    return clubd_try_is(asked->choice.tried, SCREENBOOK_BLOCK, core_str_from_cstr(asked->page->entries[index].block)) ? asked->marks->block : 0;
}

static void blocks_entries(blocks_work *work) {
    const screenfile_page *page = work->asked->page;
    const clubd_try *tried = work->asked->choice.tried;
    clubd_blocks_room *room = work->room;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        room->entries[index] = page->entries[index];
        room->marks[index] = blocks_mark(work, index);
        room->entry_count++;
    }
    if (work->asked->marks->ends) blocks_append(work, tried->found.name);
}

static bool blocks_viewer_gets(const screenfile_glance *glance) {
    for (uint32_t index = 0; index < glance->look_count; index++) {
        if (!glance->extra[index] && !face_viewer_reads(glance->looks[index])) return false;
    }
    return true;
}

static bool blocks_glance(const blocks_work *work, const screenfile_entry *entry, screenfile_glance *glance) {
    core_str_t name = core_str_from_cstr(entry->block);
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(&work->asked->choice, SCREENBOOK_BLOCK, name, texts);
    for (uint32_t index = 0; index < count; index++) {
        const screenfile_ask ask = clubd_plan_ask(name, texts[index]);
        if (screenshelf_glance(work->asked->choice.shelf, &work->desk, &ask, glance)) return true;
    }
    return false;
}

static void blocks_width(uint8_t width, screenblock_row *row) {
    if (width == SCREENFILE_OWN) return;
    row->beside = width == SCREENFILE_HALF;
    row->aside = width == SCREENFILE_THIRD;
    row->broad = width == SCREENFILE_BROAD;
}

static bool blocks_room_broad(blockpage_page *page) {
    bool was = page->broad;
    page->broad = true;
    uint32_t room = blockpage_room(page);
    page->broad = was;
    return room >= BLOCKPAGE_ROOM_BROAD;
}

static bool blocks_when_fits(blockpage_page *page, uint8_t when) {
    bool narrow = page->wide < BLOCKPAGE_NARROW_BELOW;
    if (when == SCREENFILE_WHEN_WIDE) return !narrow;
    if (when == SCREENFILE_WHEN_NARROW) return narrow;
    if (when == SCREENFILE_WHEN_BROAD) return blocks_room_broad(page);
    if (when == SCREENFILE_WHEN_NOT_BROAD) return !blocks_room_broad(page);
    return true;
}

static bool blocks_stands(const blocks_work *work, const screenfile_entry *entry, const screenfile_glance *glance) {
    const clubd_plan_facts *facts = work->asked->facts;
    if (!blocks_when_fits(&work->plan->page, entry->when)) return false;
    if (!work->asked->outside && blocks_named(entry->block, "links")) return false;
    if (facts->viewer && !blocks_viewer_gets(glance)) return false;
    return clubd_plan_sees(work->asked->asking, &glance->need) && face_costs_keeps(work->asked->page->address.name, entry->block, facts->costs);
}

static bool blocks_row(blocks_work *work, const screenfile_entry *entry, screenblock_row *row) {
    screenfile_glance glance;
    if (!blocks_glance(work, entry, &glance)) {
        blocks_note(work, core_str_from_cstr(entry->block), BLOCKS_LEFT_OUT);
        return false;
    }
    *row = (screenblock_row){.beside = glance.beside, .aside = glance.aside, .broad = glance.broad};
    blocks_width(entry->width, row);
    return blocks_stands(work, entry, &glance);
}

static void blocks_counted(const screenblock_row *row, blocks_counts *counts) {
    counts->kept++;
    counts->side += row->beside || row->aside ? 1 : 0;
    counts->beside += row->beside ? 1 : 0;
}

static void blocks_columns(blocks_work *work) {
    clubd_blocks_room *room = work->room;
    blockpage_page *page = &work->plan->page;
    blocks_counts counts = {0};
    for (uint32_t index = 0; index < room->entry_count; index++) {
        const screenfile_entry entry = room->entries[index];
        screenblock_row row;
        if (!blocks_row(work, &entry, &row)) continue;
        room->entries[counts.kept] = entry;
        room->marks[counts.kept] = room->marks[index];
        blocks_counted(&row, &counts);
        page->broad = page->broad || row.broad;
    }
    room->entry_count = counts.kept;
    page->pair = page->wide >= BLOCKPAGE_PAIR_FROM && counts.side > 0 && counts.side < counts.kept;
    page->thirds = page->pair && counts.beside == 0;
}

static bool blocks_side(const blocks_work *work, const screenfile_entry *entry) {
    screenfile_glance glance;
    if (entry->width != SCREENFILE_OWN) return entry->width == SCREENFILE_HALF || entry->width == SCREENFILE_THIRD;
    return blocks_glance(work, entry, &glance) && (glance.beside || glance.aside);
}

static uint32_t blocks_form(const blocks_work *work, const screenfile_entry *entry) {
    const blockpage_page *page = &work->plan->page;
    uint32_t room = page->pair ? blockpage_room_column(page, blocks_side(work, entry)) : page->wide;
    uint32_t form = room < BLOCKPAGE_NARROW_BELOW ? SCREENFILE_NARROW : SCREENFILE_WIDE;
    return work->asked->facts->knowhow_pressed ? form | SCREENFILE_PRESSED : form;
}

static const screenfile_block *blocks_read(blocks_work *work, const screenfile_entry *entry) {
    core_str_t name = core_str_from_cstr(entry->block);
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(&work->asked->choice, SCREENBOOK_BLOCK, name, texts);
    uint32_t form = blocks_form(work, entry);
    for (uint32_t index = 0; index < count; index++) {
        screenfile_ask ask = clubd_plan_ask(name, texts[index]);
        ask.form = form;
        const screenfile_block *found = screenshelf_block(work->asked->choice.shelf, &work->desk, &ask);
        if (found == NULL) continue;
        if (index > 0) blocks_note(work, name, BLOCKS_REPLACED);
        return found;
    }
    blocks_note(work, name, BLOCKS_LEFT_OUT);
    return NULL;
}

static core_str_t blocks_key(const blocks_work *work, uint32_t entry, uint32_t number) {
    const clubd_blocks_room *room = work->room;
    uint32_t place = work->plan->block_count;
    uint32_t copy = 1;
    core_buf_t key;
    for (uint32_t before = 0; before < entry; before++) {
        if (blocks_named(room->entries[before].block, room->entries[entry].block)) copy++;
    }
    if (copy > BLOCKS_COPY_MOST || !core_buf_init(&key, work->room->keys[place], CLUBD_BLOCKS_KEY_BYTES)) return (core_str_t){0};
    core_buf_put_char(&key, 'b');
    core_buf_put_u64(&key, number == 0 ? BLOCKS_NEW_FROM + entry : number);
    if (copy > 1) {
        core_buf_put_char(&key, 'x');
        core_buf_put_u64(&key, copy);
    }
    return core_buf_str(&key);
}

static core_str_t blocks_value(const blocks_work *work, const screenfile_entry *entry, const screenblock_setting *setting) {
    clubd_blocks_room *room = work->room;
    core_buf_t sentence;
    for (uint32_t index = 0; index < entry->value_count; index++) {
        core_str_t value = core_str_from_cstr(entry->values[index].value);
        if (!blocks_named(entry->values[index].key, setting->key) || !core_buf_init(&sentence, room->unsaid, sizeof room->unsaid)) continue;
        if (screenblock_setting_takes(setting, value, &sentence)) return value;
    }
    return core_str_from_cstr(setting->first);
}

static void blocks_values(const blocks_work *work, const screenfile_entry *entry, const screenblock_row *row, pageblocks_block *block) {
    for (uint32_t index = 0; index < row->setting_count && index < PAGEBLOCKS_SETTINGS; index++) {
        const screenblock_setting *setting = &row->settings[index];
        block->values[index] = (pageblocks_value){.name = core_str_from_cstr(setting->key), .value = blocks_value(work, entry, setting)};
        block->value_count++;
    }
}

static void blocks_words(const blocks_work *work, const screenfile_block *found, pageblocks_block *block) {
    const clubd_plan_facts *facts = work->asked->facts;
    const screenfile_now now = {.values = block->values, .value_count = block->value_count, .viewer = facts->viewer, .closed = facts->posts_closed,
                                .tonight = facts->works_tonight};
    block->words = screenfile_words_now(found, &now, work->plan->room);
}

static core_str_t blocks_title(const blocks_work *work, const screenfile_entry *entry, const screenblock_row *row) {
    if (entry->title[0] != '\0') return core_str_from_cstr(entry->title);
    return core_str_from_cstr(face_costs_title(work->asked->page->address.name, row->name, row->title, work->asked->facts->costs));
}

static bool blocks_alone(const blocks_work *work, const char *name) {
    return !work->asked->facts->costs && blocks_named(work->asked->page->address.name, "money_night") && blocks_named(name, "night_money");
}

static bool blocks_may(const blocks_work *work, const screenfile_block *block) {
    if (work->asked->facts->viewer && !face_viewer_gets_drawn(&block->drawn)) return false;
    return clubd_plan_sees(work->asked->asking, &block->row.need);
}

static bool blocks_usable(blocks_work *work, const screenfile_block *found) {
    if (found == NULL || !blocks_may(work, found)) return false;
    if (pageblocks_bound_fits_place(&found->bound, clubd_screens_page_places(&work->asked->page->address))) return true;
    blocks_note(work, core_str_from_cstr(found->row.name), BLOCKS_LEFT_OUT);
    return false;
}

__attribute__((noinline)) static void blocks_put(blocks_work *work, uint32_t place) {
    const screenfile_entry *entry = &work->room->entries[place];
    const screenfile_block *found = blocks_read(work, entry);
    pageblocks_block *block = &work->plan->blocks[work->plan->block_count];
    if (!blocks_usable(work, found)) return;
    screenblock_row row = found->row;
    blocks_width(entry->width, &row);
    *block = (pageblocks_block){.bound = &found->bound, .card = row.card, .beside = row.beside, .aside = row.aside, .broad = row.broad};
    block->key = blocks_key(work, place, row.number);
    block->title = blocks_title(work, entry, &row);
    for (uint32_t index = 0; index < BLOCKS_LEADS; index++) block->leads[index] = core_str_from_cstr(row.leads[index] == NULL ? "" : row.leads[index]);
    block->self_titled = row.self_titled || entry->self_titled || blocks_alone(work, row.name);
    block->counts = found->counts || entry->counts;
    block->mark = work->room->marks[place];
    if (row.quiet) block->quiet = BLOCKPAGE_QUIET_UNNAMED;
    blocks_values(work, entry, &row, block);
    blocks_words(work, found, block);
    work->plan->block_count++;
}

bool clubd_plan_blocks(const clubd_blocks_ask *asked, pageblocks_plan *plan, clubd_blocks_room *room) {
    blocks_work work = {.asked = asked, .plan = plan, .room = room, .desk = {.program = asked->program, .room = plan->room, .scratch = plan->scratch}};
    if (asked->page_state == CLUBD_PAGE_UNFIT || asked->page_state == CLUBD_PAGE_BARE) {
        blocks_note(&work, core_str_from_cstr(asked->page->address.name), asked->page_state == CLUBD_PAGE_BARE ? BLOCKS_BARE : BLOCKS_PAGE);
    }
    blocks_entries(&work);
    blocks_columns(&work);
    for (uint32_t place = 0; place < room->entry_count; place++) blocks_put(&work, place);
    return plan->block_count <= BLOCKPAGE_BLOCKS;
}
