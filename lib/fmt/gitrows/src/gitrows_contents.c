#include "lib/base/core/narrow.h"
#include "lib/fmt/gitrows/src/gitrows_internal.h"

typedef struct type_word {
    const char *word;
    gitrows_type meaning;
} type_word;

static const type_word g_types[] = {
    {"blob", GITROWS_BLOB},
    {"tree", GITROWS_TREE},
    {"commit", GITROWS_COMMIT},
    {"tag", GITROWS_TAG},
};

static gitrows_type type_of(core_str_t text) {
    for (size_t index = 0; index < sizeof g_types / sizeof g_types[0]; index++) {
        if (core_str_eq(text, core_str_from_cstr(g_types[index].word))) return g_types[index].meaning;
    }
    return GITROWS_NO_TYPE;
}

static gitrows_answer read_size(gitrows_contents *contents, core_str_t text) {
    core_str_t type;
    core_str_t size;
    if (!core_str_split_once(text, core_str_from_cstr(" "), &type, &size)) return GITROWS_BAD_ROW;
    contents->type = type_of(type);
    if (contents->type == GITROWS_NO_TYPE || !gitrows_number(size, &contents->size)) return GITROWS_BAD_ROW;
    if (contents->size > GITROWS_CONTENT_MOST) return GITROWS_CONTENT_TOO_LONG;
    contents->left = contents->size;
    contents->in_object = true;
    return GITROWS_OBJECT;
}

static gitrows_answer take_head(gitrows_contents *contents, core_str_t *rest) {
    core_str_t object;
    core_str_t text;
    if (!gitrows_gather(&contents->line, rest, '\n')) return GITROWS_MORE;
    contents->number++;
    contents->type = GITROWS_NO_TYPE;
    contents->size = 0;
    text = (core_str_t){contents->line.bytes, contents->line.length};
    if (!core_str_split_once(text, core_str_from_cstr(" "), &object, &text)) return GITROWS_BAD_ROW;
    if (!gitrows_object_ok(object)) return GITROWS_BAD_ROW;
    if (!core_narrow_u32(object.len, &contents->object_length)) return GITROWS_BAD_ROW;
    if (core_str_eq(text, core_str_from_cstr("missing"))) return GITROWS_MISSING;
    return read_size(contents, text);
}

static gitrows_answer take_object(gitrows_contents *contents, core_str_t *rest, core_str_t *bytes) {
    size_t length = contents->left < rest->len ? contents->left : rest->len;
    if (contents->left == 0) {
        if (rest->ptr[0] != '\n') return GITROWS_BAD_ROW;
        gitrows_pass(rest, 1);
        contents->in_object = false;
        return GITROWS_WHOLE;
    }
    *bytes = (core_str_t){rest->ptr, length};
    gitrows_pass(rest, length);
    if (!core_narrow_u32(contents->left - length, &contents->left)) return GITROWS_BAD_ROW;
    return GITROWS_BYTES;
}

gitrows_answer gitrows_contents_next(gitrows_contents *contents, core_str_t *rest, gitrows_piece *piece) {
    core_str_t bytes = {0};
    gitrows_answer answer = contents->refused;
    if (answer == GITROWS_MORE && rest->len != 0) {
        answer = contents->in_object ? take_object(contents, rest, &bytes) : take_head(contents, rest);
    }
    *piece = (gitrows_piece){.number = contents->number, .bytes = bytes};
    if (answer > GITROWS_MISSING) contents->refused = answer;
    if (answer == GITROWS_MORE || answer > GITROWS_MISSING) return answer;
    piece->object = (core_str_t){contents->line.bytes, contents->object_length};
    piece->type = contents->type;
    piece->size = contents->size;
    return answer;
}

bool gitrows_contents_over(const gitrows_contents *contents) {
    if (contents->refused != GITROWS_MORE || contents->in_object) return false;
    return contents->line.ended || contents->line.length == 0;
}
