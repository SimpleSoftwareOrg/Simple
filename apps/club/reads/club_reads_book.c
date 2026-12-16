#include "apps/club/reads/club_reads_book.h"

#include <stddef.h>
#include <string.h>

enum { SEPARATORS = 4 };

typedef struct book_line {
    const char *head;
    bool (*take)(club_reads_book *book, core_str_t rest);
} book_line;

static core_str_t person;
static const char *const separators[SEPARATORS] = {" | ", "; ", ", ", ": "};

static core_str_t after(core_str_t text, size_t skip) {
    return (core_str_t){text.ptr + skip, text.len - skip};
}

static club_reads_call *open_call(club_reads_book *book) {
    return book->call_count == 0u ? NULL : &book->calls[book->call_count - 1u];
}

static bool take_person(club_reads_book *book, core_str_t rest) {
    if (rest.len == 0u || club_reads_has_person(book, rest)) return false;
    person = rest;
    return true;
}

static bool add_word(club_reads_book *book, core_str_t text, bool hidden) {
    if (text.len == 0u || book->word_count == CLUB_READS_WORDS) return false;
    book->words[book->word_count] = (club_reads_word){.text = text, .hidden = hidden};
    book->word_count++;
    return true;
}

static bool take_never(club_reads_book *book, core_str_t rest) {
    return add_word(book, rest, false);
}

static bool take_hidden(club_reads_book *book, core_str_t rest) {
    return add_word(book, rest, true);
}

static bool add_call(club_reads_book *book, core_str_t name, bool erased) {
    const club_reads_call *last = open_call(book);
    club_reads_call call = {.person = person, .name = name, .first = book->row_count, .erased = erased};
    if (person.len == 0u || name.len == 0u || book->call_count == CLUB_READS_CALLS) return false;
    if ((last != NULL && !last->answered) || club_reads_find(book, &call) != NULL) return false;
    book->calls[book->call_count] = call;
    book->call_count++;
    return true;
}

static bool take_call(club_reads_book *book, core_str_t rest) {
    return add_call(book, rest, false);
}

static bool take_erased(club_reads_book *book, core_str_t rest) {
    return add_call(book, rest, true);
}

static bool take_answer(club_reads_book *book, core_str_t rest) {
    club_reads_call *call = open_call(book);
    bool error = core_str_eq(rest, core_str_from_cstr("error"));
    if (call == NULL || call->answered || (!error && !core_str_eq(rest, core_str_from_cstr("shown")))) return false;
    call->answered = true;
    call->error = error;
    return true;
}

static bool take_row(club_reads_book *book, core_str_t rest) {
    club_reads_call *call = open_call(book);
    if (call == NULL || !call->answered || book->row_count == CLUB_READS_ROWS) return false;
    book->rows[book->row_count] = rest;
    book->row_count++;
    call->count++;
    return true;
}

static const book_line lines[] = {{"> ", take_row},         {"call ", take_call},    {"erased ", take_erased},
                                  {"answer ", take_answer}, {"person ", take_person}, {"never ", take_never},
                                  {"hidden ", take_hidden}};

static bool take_line(club_reads_book *book, core_str_t line) {
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        core_str_t head = core_str_from_cstr(lines[index].head);
        if (core_str_starts_with(line, head)) return lines[index].take(book, after(line, head.len));
    }
    return false;
}

bool club_reads_fill(club_reads_book *book, core_str_t text) {
    core_str_t rest = text;
    core_str_t line;
    const club_reads_call *last;
    memset(book, 0, sizeof *book);
    person = (core_str_t){0};
    while (rest.len > 0u) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest) || !take_line(book, line)) return false;
    }
    last = open_call(book);
    return last != NULL && last->answered && book->word_count > 0u;
}

const club_reads_call *club_reads_find(const club_reads_book *book, const club_reads_call *wanted) {
    for (uint32_t index = 0; index < book->call_count; index++) {
        const club_reads_call *call = &book->calls[index];
        if (core_str_eq(call->person, wanted->person) && core_str_eq(call->name, wanted->name)) return call;
    }
    return NULL;
}

bool club_reads_has_person(const club_reads_book *book, core_str_t name) {
    for (uint32_t index = 0; index < book->call_count; index++) {
        if (core_str_eq(book->calls[index].person, name)) return true;
    }
    return false;
}

static core_str_t next_field(core_str_t *rest) {
    core_str_t field = *rest;
    size_t skip = rest->len;
    for (uint32_t index = 0; index < SEPARATORS; index++) {
        core_str_t separator = core_str_from_cstr(separators[index]);
        size_t place = core_str_find(*rest, separator);
        if (place >= field.len) continue;
        field.len = place;
        skip = place + separator.len;
    }
    *rest = after(*rest, skip);
    return field;
}

bool club_reads_row_covers(core_str_t before, core_str_t wanted) {
    core_str_t have = before;
    core_str_t want = wanted;
    while (want.len > 0u) {
        core_str_t field = next_field(&want);
        bool found = field.len == 0u;
        while (!found && have.len > 0u) found = core_str_eq(next_field(&have), field);
        if (!found) return false;
    }
    return true;
}
