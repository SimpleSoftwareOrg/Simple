#include <string.h>

#include "apps/club/screens/clubd_screens_room.h"

typedef enum { HOME_NONE = 0, HOME_ONE_OF_MANY, HOME_BY_DAY, HOME_PLAIN } home_rank;

enum { HOME_MONTH_BYTES = 7 };

typedef struct home_best {
    char address[PAGEADDRESS_TEXT_BYTES];
    home_rank rank;
} home_best;

typedef struct home_search {
    const screenfile_desk *desk;
    const clubd_screens_try *tried;
    home_best *best;
} home_search;

static bool home_holds(core_str_t pattern, const char *word) {
    return core_str_find(pattern, core_str_from_cstr(word)) != CORE_NPOS;
}

static home_rank home_rank_of(core_str_t pattern) {
    if (!home_holds(pattern, "{")) return HOME_PLAIN;
    return home_holds(pattern, "{night}") || home_holds(pattern, "{month}") ? HOME_BY_DAY : HOME_ONE_OF_MANY;
}

static bool home_has(const screenfile_page *page, core_str_t block) {
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        if (core_str_eq(core_str_from_cstr(page->entries[index].block), block)) return true;
    }
    return false;
}

static void home_weigh(home_best *best, core_str_t pattern) {
    home_rank rank = home_rank_of(pattern);
    if (rank <= best->rank || pattern.len >= sizeof best->address) return;
    memcpy(best->address, pattern.ptr, pattern.len);
    best->address[pattern.len] = '\0';
    best->rank = rank;
}

static bool home_look(const home_search *search, core_str_t name, core_str_t text) {
    const screenbook_name asked = {.kind = SCREENBOOK_PAGE, .name = name, .whose = SCREENBOOK_THE_CLUB};
    size_t mark = core_arena_mark(search->desk->room);
    screenbook_found kept;
    if (search->tried->book != NULL && screenbook_now(search->tried->book, &asked, &kept)) text = kept.text;
    const screenfile_page *page = text.len == 0 ? NULL : screenfile_page_read(search->desk, &(screenfile_ask){.name = name, .text = text});
    if (home_has(page, search->tried->name)) home_weigh(search->best, core_str_from_cstr(page->address.pattern));
    return core_arena_reset_to(search->desk->room, mark) && search->best->rank < HOME_PLAIN;
}

static void home_of_block(const home_search *search) {
    const screenbook_book *book = search->tried->book;
    core_str_t name = {0};
    core_str_t text = {0};
    bool goes_on = true;
    for (uint32_t index = 0; goes_on && clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) goes_on = home_look(search, name, text);
    for (uint32_t place = 0; goes_on && book != NULL && place < book->document_count && place < SCREENBOOK_DOCUMENTS; place++) {
        const screenbook_document *document = &book->documents[place];
        if (document->kind != SCREENBOOK_PAGE || document->whose != SCREENBOOK_THE_CLUB) continue;
        goes_on = home_look(search, (core_str_t){.ptr = document->name, .len = document->name_bytes}, (core_str_t){0});
    }
    if (search->best->rank == HOME_NONE) home_weigh(search->best, core_str_from_cstr("/menu"));
}

static core_str_t home_put_day(core_buf_t *out, core_str_t rest, const char *word, core_str_t day) {
    core_str_t before = {0};
    core_str_t after = {0};
    if (day.len == 0 || !core_str_split_once(rest, core_str_from_cstr(word), &before, &after)) return rest;
    core_buf_put_str(out, before);
    core_buf_put_str(out, day);
    return after;
}

static void home_put(const clubd_screens_try *tried, const home_best *best, core_buf_t *out) {
    core_str_t rest = core_str_from_cstr(best->address);
    core_str_t month = {.ptr = tried->today.ptr, .len = tried->today.len < HOME_MONTH_BYTES ? 0 : HOME_MONTH_BYTES};
    rest = home_put_day(out, rest, "{night}", tried->today);
    core_buf_put_str(out, home_put_day(out, rest, "{month}", month));
    core_buf_put_str(out, core_str_from_cstr("?try="));
    core_buf_put_u64(out, tried->number);
    if (best->rank == HOME_BY_DAY) core_buf_put_str(out, core_str_from_cstr(" (with any other day too)"));
    if (best->rank != HOME_ONE_OF_MANY) return;
    core_buf_put_str(out, core_str_from_cstr(" (open one of these pages and put ?try="));
    core_buf_put_u64(out, tried->number);
    core_buf_put_str(out, core_str_from_cstr(" behind its address)"));
}

bool clubd_screens_try_address_in(clubd_screens_room *held, const clubd_screens_try *tried, core_buf_t *out) {
    home_best best = {0};
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    if (tried->number == 0) return false;
    clubd_screens_desk_in(held, &desk, &room, &scratch);
    if (tried->kind == SCREENBOOK_BLOCK) {
        home_of_block(&(home_search){.desk = &desk, .tried = tried, .best = &best});
    } else {
        const screenfile_page *page = screenfile_page_read(&desk, &(screenfile_ask){.name = tried->name, .text = tried->text});
        if (page == NULL) return false;
        home_weigh(&best, core_str_from_cstr(page->address.pattern));
    }
    home_put(tried, &best, out);
    return !core_buf_overflow(out);
}
