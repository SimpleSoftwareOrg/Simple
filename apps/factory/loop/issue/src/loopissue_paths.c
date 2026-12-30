#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/src/loopissue_parts.h"
#include "apps/factory/loop/read/looptext.h"

static bool loopissue_in_path(char byte) {
    return looptext_letter(byte) || byte == '.' || byte == '/' || byte == '-';
}

static bool loopissue_ends_judge(core_str_t text, size_t place, bool file) {
    if (!file) return place < text.len && text.ptr[place] == '/';
    return place >= text.len || !(looptext_letter(text.ptr[place]) || text.ptr[place] == '-');
}

static bool loopissue_names(core_str_t text, core_str_t judge) {
    const bool file = looptext_has(looptext_rest(judge, 1), ".");
    size_t place = 0;
    size_t found = core_str_find(text, judge);
    while (found != CORE_NPOS) {
        place += found;
        if ((place == 0 || !loopissue_in_path(text.ptr[place - 1u])) && loopissue_ends_judge(text, place + judge.len, file)) return true;
        place++;
        found = core_str_find(looptext_rest(text, place), judge);
    }
    return false;
}

bool loopissue_names_judge(core_str_t text, const loopconf_words *judges) {
    for (uint32_t index = 0; index < judges->count; index++) {
        if (loopissue_names(text, judges->word[index])) return true;
    }
    return false;
}

bool loopissue_wanted_judge(core_str_t body, const loopconf_words *judges) {
    bool wanted = false;
    core_str_t line;
    while (looptext_line(&body, &line)) {
        if (looptext_begins(line, "## ")) wanted = looptext_begins(line, "## Scope") || looptext_begins(line, "## Done when");
        if (wanted && loopissue_names_judge(line, judges)) return true;
    }
    return false;
}

static size_t loopissue_last(core_str_t text, char byte) {
    size_t place = text.len;
    while (place > 0 && text.ptr[place - 1u] != byte) place--;
    return place;
}

static bool loopissue_all(core_str_t text, bool letters_only) {
    for (size_t index = 0; index < text.len; index++) {
        const char byte = text.ptr[index];
        const bool small = looptext_between(byte, 'a', 'z');
        if (!small && (letters_only || !(looptext_letter(byte) || byte == '-'))) return false;
    }
    return text.len > 0;
}

enum { LOOPISSUE_SHORTEST_FOLDER = sizeof "a/" - 1 };

static bool loopissue_is_path(core_str_t word) {
    const size_t dot = loopissue_last(word, '.');
    const size_t slash = loopissue_last(looptext_head(word, dot), '/');
    if (dot == 0 || slash < LOOPISSUE_SHORTEST_FOLDER || slash >= dot) return false;
    return loopissue_all(looptext_rest(word, dot), true)
           && loopissue_all((core_str_t){word.ptr + slash, dot - 1u - slash}, false);
}

static bool loopissue_next_path(core_str_t *text, core_str_t *path) {
    while (core_str_split_once(*text, core_str_from_cstr("`"), NULL, text)) {
        size_t length = 0;
        while (length < text->len && loopissue_in_path(text->ptr[length])) length++;
        *path = looptext_head(*text, length);
        if (length == text->len || text->ptr[length] != '`' || !loopissue_is_path(*path)) continue;
        *text = looptext_rest(*text, length + 1u);
        return true;
    }
    return false;
}

static bool loopissue_ends_with(core_str_t text, const char *word) {
    const size_t length = strlen(word);
    return text.len >= length && looptext_is(looptext_rest(text, text.len - length), word);
}

bool loopissue_next_file(core_str_t *text, core_str_t *file) {
    while (loopissue_next_path(text, file)) {
        if (!looptext_begins(*file, "docs/") && !loopissue_ends_with(*file, "README.md")) return true;
    }
    return false;
}

static bool loopissue_changes(const loopissue_pull *pull, core_str_t path) {
    for (uint32_t index = 0; index < pull->files; index++) {
        if (core_str_eq(pull->file[index], path)) return true;
    }
    return false;
}

bool loopissue_smaller(core_str_t left, core_str_t right) {
    const size_t both = left.len < right.len ? left.len : right.len;
    const int order = both == 0 ? 0 : memcmp(left.ptr, right.ptr, both);
    return order < 0 || (order == 0 && left.len < right.len);
}

static core_str_t loopissue_shared_path(core_str_t body, const loopissue_pull *pull) {
    core_str_t best = {NULL, 0};
    core_str_t path;
    while (!pull->draft && loopissue_next_file(&body, &path)) {
        if (loopissue_changes(pull, path) && (best.len == 0 || loopissue_smaller(path, best))) best = path;
    }
    return best;
}

static bool loopissue_names_issue(core_str_t body, uint64_t issue) {
    static const char *const words[] = {"Closes #", "Fixes #", "Part of #"};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        core_str_t rest = body;
        while (core_str_split_once(rest, core_str_from_cstr(words[index]), NULL, &rest)) {
            uint64_t number = 0;
            core_str_t tail = rest;
            if (!looptext_take_number(&tail, &number) || number != issue) continue;
            if (tail.len == 0 || !looptext_letter(tail.ptr[0])) return true;
        }
    }
    return false;
}

static void loopissue_put_pull(core_buf_t *why, const loopissue_pull *pull, const char *words) {
    looptext_put(why, "pull request #");
    core_buf_put_u64(why, (uint64_t)pull->number);
    looptext_put(why, words);
}

const loopissue_pull *loopissue_waits_for_pull(const loopissue *issue, const loopissue_pulls *pulls, core_buf_t *why) {
    for (uint32_t index = 0; index < pulls->count; index++) {
        const loopissue_pull *pull = &pulls->pull[index];
        core_str_t path;
        if (loopissue_names_issue(pull->body, (uint64_t)issue->number)) {
            loopissue_put_pull(why, pull, " is open for it");
            return pull;
        }
        path = loopissue_shared_path(issue->body, pull);
        if (path.len == 0) continue;
        loopissue_put_pull(why, pull, " changes ");
        core_buf_put_str(why, path);
        return pull;
    }
    return NULL;
}
