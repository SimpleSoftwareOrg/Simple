#include "tools/nodelab/labline.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/nodelab/labdigest.h"

enum { LAB_WORDS = 7 };

static const char *const forms[LAB_KINDS] = {
    [LAB_START] = "start K J node=N pid=P at=A",
    [LAB_FINISH] = "end K J code=C at=A",
    [LAB_TWICE] = "twice K J node=N",
    [LAB_KILLED] = "killed node=N from=F to=T",
    [LAB_MORTAL] = "mortal J",
    [LAB_WANTED] = "R job_wanted Q D",
    [LAB_PLACED] = "R placed J node=N",
    [LAB_ENDED] = "R ended K J U C M D",
    [LAB_NOT_STARTED] = "R not_started K J",
    [LAB_DROPPED] = "R job_dropped J",
    [LAB_HEALTH] = "R node N H",
};

static const char letters[] = "RJNPACFTQUMH";

static const char *const choices[LAB_PARTS - LAB_CLASS][LAB_WORDS] = {
    {"pure", "exclusive"},
    {"exit", "wall", "memory", "disk", "stopped", "reboot", "lost"},
    {"counts", "extra"},
    {"healthy", "suspect", "away"},
};

static bool number_of(core_str_t text, uint64_t *number) {
    bool padded = text.len > 1 && text.ptr[0] == '0';
    return !padded && core_parse_u64(text, number) && *number <= INT64_MAX;
}

bool labline_key(core_str_t text, uint64_t *placed) {
    core_str_t cluster;
    core_str_t epoch;
    uint64_t ignored;
    if (!core_str_split_once(text, core_str_from_cstr("-"), &cluster, &text) || !number_of(cluster, &ignored)) return false;
    if (!core_str_split_once(text, core_str_from_cstr("-"), &epoch, &text) || !number_of(epoch, &ignored)) return false;
    return number_of(text, placed);
}

static bool is_digest(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '\0' || strchr("0123456789abcdef", text.ptr[index]) == NULL) return false;
    }
    return text.len == LAB_DIGITS;
}

static bool choice_of(const char *const *words, core_str_t text, uint64_t *number) {
    for (uint32_t index = 0; index < LAB_WORDS && words[index] != NULL; index++) {
        *number = index;
        if (core_str_eq(text, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static bool part_of(char letter, core_str_t text, labline *line) {
    size_t place = core_str_find(core_str_from_cstr(letters), (core_str_t){&letter, 1});
    if (letter == 'D') line->digest = text;
    if (letter == 'D') return is_digest(text);
    if (letter == 'K') line->key = text;
    if (letter == 'K') return labline_key(text, &line->placed);
    return place < LAB_CLASS ? number_of(text, &line->part[place]) : choice_of(choices[place - LAB_CLASS], text, &line->part[place]);
}

static bool word_fits(core_str_t wish, core_str_t word, labline *line) {
    core_str_t before = {wish.ptr, wish.len - 1};
    char letter = wish.ptr[before.len];
    if (letter < 'A' || letter > 'Z') return core_str_eq(wish, word);
    return core_str_starts_with(word, before) && part_of(letter, (core_str_t){word.ptr + before.len, word.len - before.len}, line);
}

static bool line_fits(labkind kind, core_str_t text, labline *line) {
    core_str_t form = core_str_from_cstr(forms[kind]);
    core_str_t space = core_str_from_cstr(" ");
    bool more = true;
    *line = (labline){.kind = kind};
    while (more) {
        core_str_t wish;
        core_str_t word;
        more = core_str_split_once(form, space, &wish, &form);
        if (core_str_split_once(text, space, &word, &text) != more || !word_fits(wish, word, line)) return false;
    }
    return true;
}

bool labline_next(core_str_t *rest, labkind first, labkind last, labline *line) {
    core_str_t text;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &text, rest)) return false;
    for (labkind kind = first; kind <= last; kind++) {
        if (line_fits(kind, text, line)) return true;
    }
    return false;
}
