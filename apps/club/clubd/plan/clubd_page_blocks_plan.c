#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"

#include <string.h>

#include "apps/club/face/face_day_words.h"
#include "apps/club/face/face_knowhow_words.h"
#include "apps/club/face/reach/face_costs.h"
#include "apps/club/face/reach/face_viewer.h"
#include "apps/club/screens/clubd_screens.h"
#include "systems/front/system/front_needs.h"

enum { BLOCKS_NEW_FROM = 10000, BLOCKS_COPY_MOST = 9, BLOCKS_TEXTS = 3 };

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
    return strcmp(name, wanted) == 0;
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

static uint32_t blocks_texts(const clubd_choice *choice, uint8_t kind, core_str_t name, core_str_t texts[BLOCKS_TEXTS]) {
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

const screenfile_page *clubd_plan_document(const screenfile_desk *desk, const clubd_choice *choice, core_str_t page) {
    core_str_t texts[BLOCKS_TEXTS] = {0};
    uint32_t count = blocks_texts(choice, SCREENBOOK_PAGE, page, texts);
    for (uint32_t index = 0; index < count; index++) {
        const screenfile_page *found = screenfile_page_read(desk, &(screenfile_ask){.name = page, .text = texts[index]});
        if (found != NULL) return found;
    }
    return NULL;
}

static void blocks_note(blocks_work *work, core_str_t block, bool replaced) {
    clubd_blocks_room *room = work->room;
    uint32_t place = room->note_count;
    core_buf_t name;
    core_buf_t words;
    if (place == CLUBD_BLOCKS_NOTES) return;
    if (!core_buf_init(&name, room->note_names[place], CLUBD_BLOCKS_KEY_BYTES)) return;
    if (!core_buf_init(&words, room->note_words[place], CLUBD_BLOCKS_NOTE_BYTES)) return;
    core_buf_put_str(&name, core_str_from_cstr("misfit"));
    core_buf_put_u64(&name, place + 1);
    core_buf_put_str(&words, core_str_from_cstr("The stored block \""));
    core_buf_put_str(&words, block);
    core_buf_put_str(&words, core_str_from_cstr(replaced ? "\" does not fit this program any more. The one that comes with it stands here."
                                                         : "\" is not here, or does not fit this program. It is left out."));
    room->notes[place] = (blockpage_note){.name = core_buf_str(&name), .words = core_buf_str(&words), .warns = true};
    room->note_count++;
}

static void blocks_entries(blocks_work *work) {
    const screenfile_page *page = work->asked->page;
    const clubd_try *tried = work->asked->choice.tried;
    clubd_blocks_room *room = work->room;
    bool stands = !tried->given || tried->kind != SCREENBOOK_BLOCK;
    for (uint32_t index = 0; index < page->entry_count; index++) {
        room->entries[index] = page->entries[index];
        room->entry_count++;
        stands = stands || clubd_try_is(tried, SCREENBOOK_BLOCK, core_str_from_cstr(page->entries[index].block));
    }
    if (stands || room->entry_count == BLOCKPAGE_BLOCKS) return;
    size_t bytes = tried->found.name.len;
    char *name = core_arena_alloc(work->plan->room, bytes + 1, 1);
    if (name == NULL) return;
    memcpy(name, tried->found.name.ptr, bytes);
    name[bytes] = '\0';
    room->entries[room->entry_count] = (screenfile_entry){.block = name, .title = ""};
    room->entry_count++;
}

static bool blocks_viewer_gets(const screenfile_glance *glance) {
    for (uint32_t index = 0; index < glance->look_count; index++) {
        if (!glance->extra[index] && !face_viewer_reads(glance->looks[index])) return false;
    }
    return true;
}

static bool blocks_glance(const blocks_work *work, const screenfile_entry *entry, screenfile_glance *glance) {
    core_str_t name = core_str_from_cstr(entry->block);
    core_str_t texts[BLOCKS_TEXTS] = {0};
    uint32_t count = blocks_texts(&work->asked->choice, SCREENBOOK_BLOCK, name, texts);
    for (uint32_t index = 0; index < count; index++) {
        if (screenfile_glance_at(&work->desk, &(screenfile_ask){.name = name, .text = texts[index]}, glance)) return true;
    }
    return false;
}

static void blocks_width(uint8_t width, screenblock_row *row) {
    if (width == SCREENFILE_OWN) return;
    row->beside = width == SCREENFILE_HALF;
    row->aside = width == SCREENFILE_THIRD;
    row->broad = width == SCREENFILE_BROAD;
}

static bool blocks_stands(const blocks_work *work, const screenfile_entry *entry, const screenfile_glance *glance) {
    const clubd_plan_facts *facts = work->asked->facts;
    if (!work->asked->outside && blocks_named(entry->block, "links")) return false;
    if (facts->viewer && !blocks_viewer_gets(glance)) return false;
    return clubd_plan_sees(work->asked->asking, &glance->need) && face_costs_keeps(work->asked->page->address.name, entry->block, facts->costs);
}

static bool blocks_row(blocks_work *work, const screenfile_entry *entry, screenblock_row *row) {
    screenfile_glance glance;
    if (!blocks_glance(work, entry, &glance)) {
        blocks_note(work, core_str_from_cstr(entry->block), false);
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
    core_str_t texts[BLOCKS_TEXTS] = {0};
    uint32_t count = blocks_texts(&work->asked->choice, SCREENBOOK_BLOCK, name, texts);
    screenfile_ask ask = {.name = name, .form = blocks_form(work, entry), .number = clubd_screens_standard_number(SCREENBOOK_BLOCK, name)};
    for (uint32_t index = 0; index < count; index++) {
        ask.text = texts[index];
        const screenfile_block *found = screenfile_block_read(&work->desk, &ask);
        if (found == NULL) continue;
        if (index > 0) blocks_note(work, name, true);
        return found;
    }
    blocks_note(work, name, false);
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

static core_str_t blocks_value(const screenfile_entry *entry, const screenblock_setting *setting) {
    static char room[CLUBD_BLOCKS_NOTE_BYTES];
    core_buf_t sentence;
    for (uint32_t index = 0; index < entry->value_count; index++) {
        core_str_t value = core_str_from_cstr(entry->values[index].value);
        if (!blocks_named(entry->values[index].key, setting->key) || !core_buf_init(&sentence, room, sizeof room)) continue;
        if (screenblock_setting_takes(setting, value, &sentence)) return value;
    }
    return core_str_from_cstr(setting->first);
}

static void blocks_values(const screenfile_entry *entry, const screenblock_row *row, pageblocks_block *block) {
    for (uint32_t index = 0; index < row->setting_count && index < PAGEBLOCKS_SETTINGS; index++) {
        const screenblock_setting *setting = &row->settings[index];
        block->values[index] = (pageblocks_value){.name = core_str_from_cstr(setting->key), .value = blocks_value(entry, setting)};
        block->value_count++;
    }
}

static core_str_t blocks_held(const pageblocks_block *block, const char *name) {
    for (uint32_t index = 0; index < block->value_count; index++) {
        if (core_str_eq(block->values[index].name, core_str_from_cstr(name))) return block->values[index].value;
    }
    return (core_str_t){0};
}

static uint32_t blocks_days(const pageblocks_block *block) {
    core_str_t held = blocks_held(block, "days");
    uint32_t days = 0;
    for (size_t place = 0; place < held.len; place++) days = days * 10 + ((unsigned char)held.ptr[place] - '0');
    return days;
}

static bool blocks_viewer_words(pageblocks_block *block, const char *name) {
    if (blocks_named(name, "my_shifts")) block->words = face_words_viewer_shifts;
    if (blocks_named(name, "must_read")) block->words = face_words_viewer_must_read;
    return !blocks_named(name, "coming");
}

static void blocks_words(const blocks_work *work, const char *name, pageblocks_block *block) {
    const clubd_plan_facts *facts = work->asked->facts;
    uint32_t place = work->plan->block_count;
    core_buf_t calm;
    if (facts->viewer && blocks_viewer_words(block, name)) return;
    if (blocks_named(name, "coming") && core_str_eq(blocks_held(block, "later"), core_str_from_cstr("1"))) block->words = face_words_coming_later;
    if (!blocks_named(name, "my_shifts") || !core_buf_init(&calm, work->room->calm_text[place], CLUBD_BLOCKS_CALM_BYTES)) return;
    if (!face_day_no_shift(blocks_days(block), facts->works_tonight, &calm)) return;
    work->room->calm[place] = face_words_my_shifts[0];
    work->room->calm[place].calm = core_buf_cstr(&calm);
    block->words = &work->room->calm[place];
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

__attribute__((noinline)) static void blocks_put(blocks_work *work, uint32_t place) {
    const screenfile_entry *entry = &work->room->entries[place];
    const screenfile_block *found = blocks_read(work, entry);
    pageblocks_block *block = &work->plan->blocks[work->plan->block_count];
    if (found == NULL || !blocks_may(work, found)) return;
    screenblock_row row = found->row;
    blocks_width(entry->width, &row);
    *block = (pageblocks_block){.bound = &found->bound, .card = row.card, .beside = row.beside, .aside = row.aside, .broad = row.broad};
    block->key = blocks_key(work, place, row.number);
    block->title = blocks_title(work, entry, &row);
    for (uint32_t index = 0; index < 2; index++) block->leads[index] = core_str_from_cstr(row.leads[index] == NULL ? "" : row.leads[index]);
    block->self_titled = row.self_titled || entry->self_titled || blocks_alone(work, row.name);
    block->counts = found->counts || entry->counts;
    if (row.quiet) block->quiet = BLOCKPAGE_QUIET_UNNAMED;
    blocks_values(entry, &row, block);
    if (!found->own_words) blocks_words(work, row.name, block);
    work->plan->block_count++;
}

bool clubd_plan_blocks(const clubd_blocks_ask *asked, pageblocks_plan *plan, clubd_blocks_room *room) {
    blocks_work work = {.asked = asked, .plan = plan, .room = room, .desk = {.program = clubd_program(), .room = plan->room, .scratch = plan->scratch}};
    blocks_entries(&work);
    blocks_columns(&work);
    for (uint32_t place = 0; place < room->entry_count; place++) blocks_put(&work, place);
    return plan->block_count <= BLOCKPAGE_BLOCKS;
}
