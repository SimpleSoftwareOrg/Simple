#include "apps/club/clubd/plan/clubd_page_strip.h"

#include "lib/view/screendiff/screendiff.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "lib/view/screendiff/book/screendiff_book.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { STRIP_LINES = SCREENDIFF_LINES + 1, STRIP_WORDS_BYTES = 256, STRIP_CLEAN_BYTES = 240, STRIP_NUMBER_BYTES = 16 };

_Static_assert(SCREENDIFF_SAME == (int)BLOCKPAGE_UNMARKED && SCREENDIFF_CHANGED == (int)BLOCKPAGE_CHANGED && SCREENDIFF_MOVED == (int)BLOCKPAGE_MOVED &&
                   SCREENDIFF_ADDED == (int)BLOCKPAGE_NEW,
               "a mark of a page is the sort of the difference");
_Static_assert(SCREENDIFF_ENTRIES == (int)BLOCKPAGE_BLOCKS, "a mark for every block of a page");

typedef struct strip_work {
    clubd_plan_desk *desk;
    const clubd_plan_asked *asked;
    const clubd_try *tried;
    pageblocks_plan *plan;
    blockpage_strip *strip;
    const screendiff *found;
    core_str_t stands;
    uint32_t left_out;
    bool here;
    bool listed;
} strip_work;

static core_str_t strip_keep(const strip_work *work, core_str_t text) {
    core_buf_t kept;
    char *place = core_arena_alloc(work->plan->room, text.len + 1, 1);
    if (place == NULL || !core_buf_init(&kept, place, text.len + 1)) return (core_str_t){0};
    core_buf_put_str(&kept, text);
    return core_buf_str(&kept);
}

static core_str_t strip_said(const strip_work *work, const char *before, core_str_t text) {
    char bytes[STRIP_WORDS_BYTES];
    core_buf_t out;
    CORE_BUF_START(&out, bytes);
    core_buf_put_str(&out, core_str_from_cstr(before));
    blockpage_clean(&out, text, STRIP_CLEAN_BYTES);
    return strip_keep(work, core_buf_str(&out));
}

__attribute__((noinline)) static core_str_t strip_side(const strip_work *work, bool before) {
    char bytes[PAGEADDRESS_TEXT_BYTES + 1];
    core_buf_t out;
    core_str_t address = work->asked->ask->address;
    CORE_BUF_START(&out, bytes);
    clubd_try_put_address(&out, address, work->tried->number, before);
    if (core_buf_overflow(&out)) {
        CORE_BUF_START(&out, bytes);
        core_str_halve(address, core_str_from_cstr("?"), &address, NULL);
        clubd_try_put_address(&out, address, work->tried->number, before);
    }
    return strip_keep(work, core_buf_str(&out));
}

static core_str_t strip_day_put(core_buf_t *out, core_str_t rest, const char *word, core_str_t day) {
    core_str_t before = {0};
    core_str_t after = {0};
    if (!core_str_split_once(rest, core_str_from_cstr(word), &before, &after)) return rest;
    core_buf_put_str(out, before);
    core_buf_put_str(out, day);
    return after;
}

static core_str_t strip_address(const strip_work *work, core_str_t pattern) {
    char bytes[PAGEADDRESS_TEXT_BYTES + 1];
    char night[WORDS_DATE_BYTES];
    char month[WORDS_MONTH_BYTES];
    core_buf_t out;
    int32_t today = words_shown_day(work->asked->ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    CORE_BUF_START(&out, bytes);
    core_str_t rest = strip_day_put(&out, pattern, "{night}", (core_str_t){night, words_date_text(today, night, sizeof night)});
    rest = strip_day_put(&out, rest, "{month}", (core_str_t){month, words_month_text(today, month, sizeof month)});
    if (core_str_find(rest, core_str_from_cstr("{")) != CORE_NPOS) return (core_str_t){0};
    clubd_try_put_address(&out, rest, work->tried->number, !work->tried->given);
    return core_buf_overflow(&out) ? (core_str_t){0} : strip_keep(work, core_buf_str(&out));
}

static void strip_way(strip_work *work, const pageaddress_row *row) {
    blockpage_strip *strip = work->strip;
    if (strip->way_count == BLOCKPAGE_STRIP_WAYS) {
        work->left_out++;
        return;
    }
    strip->ways[strip->way_count] = (blockpage_strip_way){.address = strip_address(work, core_str_from_cstr(row->pattern)),
                                                          .title = strip_said(work, "", core_str_from_cstr(row->title))};
    strip->way_count++;
}

static bool strip_names(const screenfile_page *page, core_str_t block) {
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        if (core_str_eq(core_str_from_cstr(page->entries[index].block), block)) return true;
    }
    return false;
}

static bool strip_shows(const strip_work *work, const pageaddress_row *row) {
    const clubd_plan_desk *desk = work->desk;
    const clubd_page_about *about = clubd_pages_about(desk->pages, row->name);
    const screenfile_desk reading = {.program = &desk->screens->program.program, .room = work->plan->room, .scratch = work->plan->scratch};
    const clubd_choice choice = {.book = desk->book, .tried = work->tried, .page_kept = about != NULL && about->kept};
    uint8_t state = 0;
    size_t mark = core_arena_mark(reading.room);
    bool shows = strip_names(clubd_plan_document(&reading, &choice, core_str_from_cstr(row->name), &state), work->tried->found.name);
    return core_arena_reset_to(reading.room, mark) && shows;
}

static bool strip_is_open(const strip_work *work, const pageaddress_row *row) {
    const pageaddress *address = work->asked->address;
    return address != NULL && core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr(row->name));
}

static void strip_of_block(strip_work *work) {
    const clubd_pages *pages = work->desk->pages;
    for (uint32_t index = 0; index < pages->count; index++) {
        const pageaddress_row *row = &pages->rows[index];
        if (!strip_shows(work, row)) continue;
        work->listed = true;
        if (strip_is_open(work, row)) work->here = true;
        else if (clubd_plan_leads_in(work->desk, work->asked->ask->asking, row)) strip_way(work, row);
    }
}

static void strip_of_page(strip_work *work) {
    const clubd_plan_desk *desk = work->desk;
    const screenfile_desk reading = {.program = &desk->screens->program.program, .room = work->plan->room, .scratch = work->plan->scratch};
    const screenfile_page *page = screenfile_page_read(&reading, &(screenfile_ask){.name = work->tried->found.name, .text = work->tried->found.text});
    pageaddress found;
    if (page == NULL || work->found == NULL) return;
    bool open = pageaddress_read(&page->address, 1, work->asked->ask->address, &found) &&
                (work->asked->address == NULL || strip_is_open(work, &page->address));
    bool own = work->found->count > work->found->in_menu;
    work->here = open && own;
    if (own && !open && clubd_plan_sees(work->asked->ask->asking, &page->need)) strip_way(work, &page->address);
}

static const char *strip_lonely(const strip_work *work) {
    return work->tried->given ? "No page shows this block yet. In this try it stands at the end of every page." : "No page shows this block yet.";
}

static const char *strip_elsewhere(const strip_work *work) {
    bool leads = work->strip->way_count > 0;
    if (work->found != NULL && work->found->menu != SCREENDIFF_SAME) {
        return leads ? "On this page only the menu differs. See the change on:" : "On this page only the menu differs.";
    }
    return leads ? "Nothing differs on this page. It differs on:" : "Nothing differs on this page.";
}

static const char *strip_here(const strip_work *work) {
    if (work->here) return "";
    if (work->found != NULL && work->found->count == 0) return "This try is the same as what everybody has now.";
    return work->tried->kind == SCREENBOOK_BLOCK && !work->listed ? strip_lonely(work) : strip_elsewhere(work);
}

__attribute__((noinline)) static void strip_ways_end(strip_work *work) {
    char bytes[STRIP_WORDS_BYTES];
    core_buf_t out;
    if (work->here) work->strip->way_count = 0;
    if (work->here || work->left_out == 0) return;
    CORE_BUF_START(&out, bytes);
    core_buf_put_str(&out, core_str_from_cstr("and "));
    core_buf_put_u64(&out, (uint64_t)work->left_out + 1);
    core_buf_put_str(&out, core_str_from_cstr(" more pages"));
    work->strip->ways[BLOCKPAGE_STRIP_WAYS - 1] = (blockpage_strip_way){.title = strip_keep(work, core_buf_str(&out))};
}

__attribute__((noinline)) static core_str_t strip_rest(const strip_work *work, uint32_t shown) {
    char bytes[STRIP_WORDS_BYTES];
    core_buf_t more;
    if (work->found == NULL) return core_str_from_cstr("What changes could not be worked out.");
    if (shown == 0) return core_str_from_cstr("Nothing differs.");
    CORE_BUF_START(&more, bytes);
    screendiff_more(work->found, shown, &more);
    return core_buf_len(&more) == 0 ? (core_str_t){0} : strip_keep(work, core_buf_str(&more));
}

static void strip_lines(const strip_work *work) {
    blockpage_strip *strip = work->strip;
    core_str_t *lines = core_arena_alloc(work->plan->room, STRIP_LINES * sizeof *lines, _Alignof(core_str_t));
    uint32_t shown = work->found == NULL ? 0 : screendiff_shown(work->found);
    if (lines == NULL) return;
    for (uint32_t index = 0; index < shown; index++) lines[index] = strip_keep(work, screendiff_words(work->found, index));
    lines[shown] = strip_rest(work, shown);
    strip->lines = lines;
    strip->line_count = lines[shown].len > 0 ? shown + 1 : shown;
    strip->changes = work->found == NULL ? 0 : work->found->count;
}

static void strip_marks(const strip_work *work) {
    clubd_plan_marks *marks = &work->desk->now.marks;
    bool block = work->tried->kind == SCREENBOOK_BLOCK;
    marks->ends = work->tried->given && block && !work->listed;
    if (!work->tried->given || work->found == NULL || work->found->count == 0) return;
    if (block) {
        marks->block = work->stands.len == 0 || !work->listed ? BLOCKPAGE_NEW : BLOCKPAGE_CHANGED;
        return;
    }
    marks->menu = work->found->menu;
    for (uint32_t index = 0; index < SCREENDIFF_ENTRIES; index++) marks->entries[index] = work->found->entries[index];
}

__attribute__((noinline)) static const screendiff *strip_found(strip_work *work) {
    const clubd_try *tried = work->tried;
    screenbook_found now;
    core_str_t text = {0};
    bool stored = screenbook_now(work->desk->book, &(screenbook_name){.kind = tried->kind, .name = tried->found.name}, &now);
    if (stored) work->stands = now.text;
    else if (clubd_screens_standard(tried->kind, tried->found.name, &text)) work->stands = text;
    const screendiff_book_ask ask = {.book = work->desk->book, .rules = work->desk->screens->program.program.documents, .standard = clubd_screens_standard,
                                  .before = work->stands, .after = tried->found.text, .kind = tried->kind};
    return screendiff_book_read(&ask, work->plan->scratch);
}

__attribute__((noinline)) static void strip_fill(strip_work *work) {
    blockpage_strip *strip = work->strip;
    const clubd_try *tried = work->tried;
    bool stale = tried->found.version->made_from != tried->stands;
    char number_bytes[STRIP_NUMBER_BYTES];
    core_buf_t number;
    CORE_BUF_START(&number, number_bytes);
    core_buf_put_u64(&number, tried->number);
    strip->number = strip_keep(work, core_buf_str(&number));
    strip->before = strip_side(work, true);
    strip->after = strip_side(work, false);
    strip->shows_before = !tried->given;
    strip->may_drop = true;
    strip->may_keep = !stale;
    if (tried->found.reason.len > 0) strip->reason = strip_said(work, "Why: ", tried->found.reason);
    if (!stale) return;
    strip->warns = core_str_from_cstr(tried->kind == SCREENBOOK_PAGE ? "Somebody has changed this page since. Ask Claude to make the try again."
                                                                     : "Somebody has changed this block since. Ask Claude to make the try again.");
}

static void strip_all(strip_work *work) {
    *work->strip = (blockpage_strip){0};
    work->found = strip_found(work);
    strip_fill(work);
    strip_lines(work);
    if (work->tried->kind == SCREENBOOK_BLOCK) strip_of_block(work);
    else strip_of_page(work);
    strip_ways_end(work);
    work->strip->says = core_str_from_cstr(strip_here(work));
    strip_marks(work);
}

void clubd_plan_strip(clubd_plan_desk *desk, const clubd_plan_asked *asked, pageblocks_plan *plan) {
    const clubd_try *tried = &asked->facts->tried;
    strip_work work = {.desk = desk, .asked = asked, .tried = tried, .plan = plan};
    if (asked->facts->viewer || !tried->asked || desk->pages == NULL) return;
    plan->over = clubd_try_over(tried);
    if (!tried->known) return;
    size_t mark = core_arena_mark(plan->scratch);
    work.strip = core_arena_alloc(plan->room, sizeof *work.strip, _Alignof(blockpage_strip));
    if (work.strip == NULL) return;
    strip_all(&work);
    if (core_arena_reset_to(plan->scratch, mark)) plan->page.strip = work.strip;
}
