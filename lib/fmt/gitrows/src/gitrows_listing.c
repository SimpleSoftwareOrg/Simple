#include "lib/fmt/gitrows/src/gitrows_internal.h"

enum { FIELD_WIDTH = 7 };

typedef struct row_words {
    core_str_t mode;
    core_str_t type;
    core_str_t size;
} row_words;

typedef struct mode_words {
    const char *mode;
    const char *type;
    gitrows_mode meaning;
} mode_words;

static const mode_words g_modes[] = {
    {"100644", "blob", GITROWS_PLAIN},
    {"100755", "blob", GITROWS_EXECUTABLE},
    {"120000", "blob", GITROWS_LINK},
    {"160000", "commit", GITROWS_REPOSITORY},
};

static bool split_row(core_str_t line, row_words *words, gitrows_row *row) {
    core_str_t blank = core_str_from_cstr(" ");
    if (!core_str_split_once(line, blank, &words->mode, &line)) return false;
    if (!core_str_split_once(line, blank, &words->type, &line)) return false;
    if (!core_str_split_once(line, blank, &row->object, &line)) return false;
    if (!core_str_split_once(line, core_str_from_cstr("\t"), &words->size, &row->path)) return false;
    return words->size.len >= FIELD_WIDTH && row->path.len != 0 && gitrows_object_ok(row->object);
}

static const mode_words *mode_of(core_str_t text) {
    for (size_t index = 0; index < sizeof g_modes / sizeof g_modes[0]; index++) {
        if (core_str_eq(text, core_str_from_cstr(g_modes[index].mode))) return &g_modes[index];
    }
    return NULL;
}

static bool read_size(core_str_t text, gitrows_row *row) {
    size_t blanks = 0;
    while (text.len == FIELD_WIDTH && blanks < text.len && text.ptr[blanks] == ' ') blanks++;
    gitrows_pass(&text, blanks);
    if (row->mode == GITROWS_REPOSITORY) return core_str_eq(text, core_str_from_cstr("-"));
    return gitrows_number(text, &row->size);
}

static gitrows_answer read_row(core_str_t line, gitrows_row *row) {
    row_words words;
    const mode_words *mode;
    if (!split_row(line, &words, row)) return GITROWS_BAD_ROW;
    mode = mode_of(words.mode);
    if (mode == NULL) return GITROWS_UNKNOWN_MODE;
    row->mode = mode->meaning;
    if (!core_str_eq(words.type, core_str_from_cstr(mode->type))) return GITROWS_BAD_ROW;
    if (!read_size(words.size, row)) return GITROWS_BAD_ROW;
    if (row->path.len > GITROWS_PATH_MOST) return GITROWS_PATH_TOO_LONG;
    if (row->size > GITROWS_CONTENT_MOST) return GITROWS_CONTENT_TOO_LONG;
    return GITROWS_ROW;
}

gitrows_answer gitrows_listing_next(gitrows_listing *listing, core_str_t *rest, gitrows_row *row) {
    gitrows_answer answer;
    *row = (gitrows_row){.number = listing->number};
    if (listing->refused != GITROWS_MORE) return listing->refused;
    if (!gitrows_gather(&listing->line, rest, '\0')) return GITROWS_MORE;
    listing->number++;
    answer = read_row((core_str_t){listing->line.bytes, listing->line.length}, row);
    if (answer != GITROWS_ROW) {
        *row = (gitrows_row){0};
        listing->refused = answer;
    }
    row->number = listing->number;
    return answer;
}

bool gitrows_listing_over(const gitrows_listing *listing) {
    return listing->refused == GITROWS_MORE && (listing->line.ended || listing->line.length == 0);
}
