#include <string.h>

#include "lib/fmt/relplan/src/relplan_internal.h"

enum {
    RELPLAN_BYTE_LEAST = 32,
    RELPLAN_BYTE_MOST = 126
};

static const char relplan_letters[] = "abcdefghijklmnopqrstuvwxyz";
static const char relplan_word_signs[] = "abcdefghijklmnopqrstuvwxyz0123456789_";

static const char *const relplan_kind_words[RELPLAN_KINDS] = {
    [RELPLAN_NO_KIND] = "",
    [RELPLAN_SHADOW] = "shadow",
    [RELPLAN_PERSON] = "person",
    [RELPLAN_COPY] = "copy",
    [RELPLAN_SHARE] = "share",
    [RELPLAN_ALL] = "all",
    [RELPLAN_ATTACH] = "attach"
};

bool relplan_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool relplan_bad_text(core_str_t text) {
    return text.ptr == NULL && text.len > 0u;
}

bool relplan_way_valid(relplan_way way) {
    return way == RELPLAN_FILE || way == RELPLAN_SWITCH;
}

const char *relplan_kind_word(relplan_kind kind) {
    if (kind <= RELPLAN_NO_KIND || kind >= RELPLAN_KINDS) {
        return "";
    }
    return relplan_kind_words[kind];
}

relplan_kind relplan_find_kind(core_str_t word) {
    for (uint32_t kind = RELPLAN_SHADOW; kind < RELPLAN_KINDS; kind++) {
        if (relplan_same(word, relplan_kind_words[kind])) {
            return kind;
        }
    }
    return RELPLAN_NO_KIND;
}

static bool only(core_str_t text, const char *signs) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(signs, text.ptr[place]) == NULL) {
            return false;
        }
    }
    return text.len > 0u;
}

static bool word_valid(core_str_t text) {
    return only(text, relplan_word_signs) && only((core_str_t){text.ptr, 1u}, relplan_letters);
}

bool relplan_name_ok(core_str_t text, size_t most, bool dots) {
    core_str_t rest = text;
    core_str_t word;
    bool more = true;
    if (text.len == 0u || text.len > most) {
        return false;
    }
    if (!dots) {
        return word_valid(text);
    }
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("."), &word, &rest);
        if (!word_valid(word)) {
            return false;
        }
    }
    return true;
}

bool relplan_line_ok(core_str_t line) {
    const unsigned char *bytes = (const unsigned char *)line.ptr;
    for (size_t place = 0; place < line.len; place++) {
        if (bytes[place] < RELPLAN_BYTE_LEAST || bytes[place] > RELPLAN_BYTE_MOST) {
            return false;
        }
    }
    return true;
}

bool relplan_refuse_at(relplan_refusal *why, relplan_reason reason, uint32_t line, core_str_t word) {
    if (why != NULL) {
        why->reason = reason;
        why->line = line;
        why->word = word;
    }
    return false;
}

bool relplan_refuse(relplan_cursor *cursor, relplan_reason reason, core_str_t word) {
    return relplan_refuse_at(cursor->why, reason, cursor->line, word);
}
