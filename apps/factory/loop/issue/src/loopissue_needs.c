#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/loopissue.h"
#include "apps/factory/loop/read/looptext.h"

typedef enum loopissue_part { LOOPISSUE_ELSEWHERE = 0, LOOPISSUE_ORDER, LOOPISSUE_DEPENDS } loopissue_part;

typedef struct loopissue_reader {
    core_str_t repo;
    loopissue_needs *needs;
} loopissue_reader;

static const char *const loopissue_ends[] = {"beside", "before", "which"};
static const char loopissue_after[] = "after";

static bool loopissue_letter_at(core_str_t text, size_t place) {
    return place < text.len && looptext_letter(text.ptr[place]);
}

static bool loopissue_word_at(core_str_t text, size_t place, size_t length) {
    return (place == 0 || !looptext_letter(text.ptr[place - 1u])) && !loopissue_letter_at(text, place + length);
}

static bool loopissue_in_name(char byte) {
    return looptext_letter(byte) || byte == '.' || byte == '-';
}

static size_t loopissue_name_start(core_str_t text, size_t end) {
    size_t start = end;
    while (start > 0 && loopissue_in_name(text.ptr[start - 1u])) start--;
    return start;
}

static core_str_t loopissue_repo_before(core_str_t text, size_t mark) {
    const size_t name = loopissue_name_start(text, mark);
    size_t owner;
    if (name == mark || name == 0 || text.ptr[name - 1u] != '/') return (core_str_t){NULL, 0};
    owner = loopissue_name_start(text, name - 1u);
    if (owner == name - 1u) return (core_str_t){NULL, 0};
    return (core_str_t){text.ptr + owner, mark - owner};
}

static void loopissue_keep(const loopissue_reader *reader, core_str_t repo, uint64_t number) {
    loopissue_needs *needs = reader->needs;
    if (needs->count == LOOPISSUE_NEEDS) {
        needs->cut = true;
        return;
    }
    needs->need[needs->count] = (loopissue_need){repo.len > 0 ? repo : reader->repo, number};
    needs->count++;
}

static void loopissue_numbers(const loopissue_reader *reader, core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        core_str_t rest = looptext_rest(text, place + 1u);
        uint64_t number = 0;
        if (text.ptr[place] == '#' && looptext_take_number(&rest, &number)) {
            loopissue_keep(reader, loopissue_repo_before(text, place), number);
        }
    }
}

static size_t loopissue_find_after(core_str_t line, size_t from) {
    const size_t length = strlen(loopissue_after);
    for (size_t place = from; place + length <= line.len; place++) {
        const core_str_t here = {line.ptr + place, length};
        if (looptext_same_blind(here, core_str_from_cstr(loopissue_after)) && loopissue_word_at(line, place, length)) return place;
    }
    return CORE_NPOS;
}

static bool loopissue_blank_at(core_str_t text, size_t place) {
    return place >= text.len || core_str_trim((core_str_t){text.ptr + place, 1}).len == 0;
}

static size_t loopissue_sentence(core_str_t text) {
    size_t length = 0;
    while (length < text.len && text.ptr[length] != ';') {
        if (text.ptr[length] == '.' && loopissue_blank_at(text, length + 1u)) break;
        length++;
    }
    return length;
}

static size_t loopissue_word(core_str_t text, const char *word) {
    const size_t length = strlen(word);
    size_t place = 0;
    size_t found = core_str_find(text, core_str_from_cstr(word));
    while (found != CORE_NPOS) {
        place += found;
        if (loopissue_word_at(text, place, length)) return place;
        place += length;
        found = core_str_find(looptext_rest(text, place), core_str_from_cstr(word));
    }
    return text.len;
}

static core_str_t loopissue_clause(core_str_t sentence) {
    size_t length = sentence.len;
    for (size_t index = 0; index < sizeof loopissue_ends / sizeof loopissue_ends[0]; index++) {
        const size_t place = loopissue_word(sentence, loopissue_ends[index]);
        if (place < length) length = place;
    }
    return looptext_head(sentence, length);
}

static void loopissue_sentences(const loopissue_reader *reader, core_str_t line) {
    size_t place = loopissue_find_after(line, 0);
    while (place != CORE_NPOS) {
        const core_str_t rest = looptext_rest(line, place + strlen(loopissue_after));
        const size_t length = loopissue_sentence(rest);
        loopissue_numbers(reader, loopissue_clause(looptext_head(rest, length)));
        place = loopissue_find_after(line, place + strlen(loopissue_after) + length);
    }
}

static loopissue_part loopissue_part_of(core_str_t line, loopissue_part part) {
    if (!looptext_begins(line, "## ") && !looptext_begins(line, "**")) return part;
    if (looptext_has(line, "Order")) return LOOPISSUE_ORDER;
    return looptext_has(line, "Depends on") ? LOOPISSUE_DEPENDS : LOOPISSUE_ELSEWHERE;
}

static bool loopissue_is_after_item(core_str_t line) {
    return looptext_begins(line, "- ") && loopissue_find_after(line, 0) == strlen("- ");
}

void loopissue_read_needs(core_str_t body, core_str_t repo, loopissue_needs *needs) {
    const loopissue_reader reader = {repo, needs};
    loopissue_part part = LOOPISSUE_ELSEWHERE;
    core_str_t line;
    needs->count = 0;
    needs->cut = false;
    while (looptext_line(&body, &line)) {
        part = loopissue_part_of(line, part);
        if (part == LOOPISSUE_DEPENDS || (part == LOOPISSUE_ORDER && loopissue_is_after_item(line))) {
            loopissue_numbers(&reader, line);
        } else if (part == LOOPISSUE_ORDER && !looptext_begins(line, "-")) {
            loopissue_sentences(&reader, line);
        }
    }
}
