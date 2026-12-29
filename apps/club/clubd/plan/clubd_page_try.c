#include "apps/club/clubd/plan/clubd_page_try.h"

#include "lib/base/core/parse.h"

static bool try_number(core_str_t address, uint32_t *number) {
    core_str_t path = {0};
    core_str_t rest = {0};
    core_str_t one = {0};
    core_str_t word = {0};
    uint64_t read = 0;
    if (!core_str_split_once(address, core_str_from_cstr("?"), &path, &rest)) return false;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr(","), &one, &rest)) {
            one = rest;
            rest = (core_str_t){0};
        }
        if (!core_str_starts_with(one, core_str_from_cstr("try=")) || !core_str_split_once(one, core_str_from_cstr("="), &path, &word)) continue;
        if (!core_parse_u64(word, &read) || read == 0 || read > UINT32_MAX) return false;
        *number = read & UINT32_MAX;
        return true;
    }
    return false;
}

void clubd_try_read(clubd_try *tried, const screenbook_book *book, const screenbook_asker *asker, core_str_t address) {
    screenbook_found stands;
    *tried = (clubd_try){.owner = asker->owner};
    tried->asked = try_number(address, &tried->number);
    if (!tried->asked || book == NULL || asker->person == 0 || !screenbook_a_try(book, tried->number, asker, &tried->found)) return;
    tried->given = true;
    tried->kind = tried->found.version->kind;
    if (screenbook_now(book, &(screenbook_name){.kind = tried->kind, .name = tried->found.name}, &stands)) tried->stands = stands.number;
}

bool clubd_try_is(const clubd_try *tried, uint8_t kind, core_str_t name) {
    return tried->given && tried->kind == kind && core_str_eq(tried->found.name, name);
}

bool clubd_try_text(const clubd_try *tried, uint8_t kind, core_str_t name, core_str_t *text) {
    if (!clubd_try_is(tried, kind, name)) return false;
    *text = tried->found.text;
    return true;
}

static bool try_button(const clubd_try *tried, clubd_try_note *room, blockpage_note *note) {
    core_buf_t action;
    if (!core_buf_init(&action, room->action, sizeof room->action)) return false;
    core_buf_put_str(&action, core_str_from_cstr("screens.keep."));
    core_buf_put_u64(&action, tried->number);
    core_buf_put_char(&action, '.');
    core_buf_put_u64(&action, tried->stands);
    note->buttons[0] = (blockpage_button){.words = core_str_from_cstr("Keep"), .action = core_buf_str(&action)};
    return !core_buf_overflow(&action);
}

bool clubd_try_note_of(const clubd_try *tried, clubd_try_note *room, blockpage_note *note) {
    core_buf_t words;
    if (!tried->asked || (tried->given && tried->stands == tried->number)) return false;
    *note = (blockpage_note){.name = core_str_from_cstr("try"), .warns = true};
    if (!tried->given) {
        note->words = core_str_from_cstr("This try is not here, or it is not yours. You see what is kept.");
        return true;
    }
    if (!core_buf_init(&words, room->words, sizeof room->words)) return false;
    core_buf_put_str(&words, core_str_from_cstr(tried->kind == SCREENBOOK_PAGE ? "This is a try of the page \"" : "This is a try of the block \""));
    core_buf_put_str(&words, tried->found.name);
    core_buf_put_str(&words, core_str_from_cstr("\", not kept. Only you and the owners see it here."));
    if (tried->owner && !try_button(tried, room, note)) return false;
    note->words = core_buf_str(&words);
    return !core_buf_overflow(&words);
}
