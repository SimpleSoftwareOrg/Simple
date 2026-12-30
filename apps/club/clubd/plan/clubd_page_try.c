#include "apps/club/clubd/plan/clubd_page_try.h"

#include "lib/base/core/parse.h"

static bool try_word(core_str_t rest, core_str_t *word) {
    core_str_t one = {0};
    core_str_t name = {0};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(","), &one, &rest);
        if (core_str_split_once(one, core_str_from_cstr("="), &name, word) && core_str_eq(name, core_str_from_cstr("try"))) return true;
    }
    return false;
}

static bool try_asked(core_str_t address, core_str_t *word) {
    core_str_t rest = {0};
    return core_str_split_once(address, core_str_from_cstr("?"), NULL, &rest) && try_word(rest, word);
}

static uint32_t try_number(core_str_t word, bool *before) {
    core_str_t side = {0};
    uint64_t read = 0;
    *before = core_str_split_once(word, core_str_from_cstr("."), &word, &side);
    if (*before && !core_str_eq(side, core_str_from_cstr("before"))) return 0;
    return core_parse_u64(word, &read) && read <= UINT32_MAX ? read & UINT32_MAX : 0;
}

static bool try_was_kept(const screenbook_book *book, uint32_t number) {
    screenbook_found found;
    return screenbook_a_version(book, number, &found) && found.version->kept;
}

void clubd_try_read(clubd_try *tried, const screenbook_book *book, const screenbook_asker *asker, core_str_t address) {
    screenbook_found stands;
    core_str_t word = {0};
    bool before = false;
    *tried = (clubd_try){.asked = try_asked(address, &word)};
    if (!tried->asked || book == NULL || asker->person == 0 || !asker->owner) return;
    tried->number = try_number(word, &before);
    tried->known = screenbook_a_try(book, tried->number, asker, &tried->found);
    tried->was_kept = !tried->known && try_was_kept(book, tried->number);
    if (!tried->known) return;
    tried->given = !before;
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

core_str_t clubd_try_over(const clubd_try *tried) {
    if (!tried->asked || tried->known) return (core_str_t){0};
    if (tried->was_kept) return core_str_from_cstr("This try was kept. You see what everybody has now.");
    return core_str_from_cstr("This try is not here any more, or it is not yours. You see what everybody has now.");
}

void clubd_try_put_address(core_buf_t *out, core_str_t address, uint32_t number, bool before) {
    core_str_t rest = {0};
    core_str_t one = {0};
    bool more = core_str_split_once(address, core_str_from_cstr("?"), &address, &rest);
    core_buf_put_str(out, address);
    core_buf_put_char(out, '?');
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(","), &one, &rest);
        if (core_str_starts_with(one, core_str_from_cstr("try="))) continue;
        core_buf_put_str(out, one);
        core_buf_put_char(out, ',');
    }
    core_buf_put_str(out, core_str_from_cstr("try="));
    core_buf_put_u64(out, number);
    if (before) core_buf_put_str(out, core_str_from_cstr(".before"));
}
