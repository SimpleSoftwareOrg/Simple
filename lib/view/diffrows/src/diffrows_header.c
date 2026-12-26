#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

enum { SIDES = 2, OCTAL = 8 };

typedef enum header_part {
    PART_NOTHING,
    PART_OLD_MODE,
    PART_NEW_MODE,
    PART_OLD_NAME,
    PART_NEW_NAME,
    PART_OLD_PATH,
    PART_NEW_PATH,
    PART_DATA
} header_part;

typedef struct header_word {
    const char *word;
    header_part part;
    uint32_t notes;
} header_word;

static const header_word words[] = {
    {"index ", PART_NOTHING, 0},
    {"similarity index ", PART_NOTHING, 0},
    {"dissimilarity index ", PART_NOTHING, 0},
    {"new file mode ", PART_NOTHING, DIFFROWS_NOTE_NEW},
    {"deleted file mode ", PART_NOTHING, DIFFROWS_NOTE_DELETED},
    {"old mode ", PART_OLD_MODE, 0},
    {"new mode ", PART_NEW_MODE, 0},
    {"rename from ", PART_OLD_NAME, DIFFROWS_NOTE_RENAMED},
    {"rename to ", PART_NEW_NAME, DIFFROWS_NOTE_RENAMED},
    {"copy from ", PART_OLD_NAME, DIFFROWS_NOTE_COPIED},
    {"copy to ", PART_NEW_NAME, DIFFROWS_NOTE_COPIED},
    {"--- ", PART_OLD_PATH, 0},
    {"+++ ", PART_NEW_PATH, 0},
    {"Binary files ", PART_NOTHING, DIFFROWS_NOTE_BINARY},
    {"GIT binary patch", PART_DATA, DIFFROWS_NOTE_BINARY},
};

static const char *const prefixes[SIDES] = {"a/", "b/"};

static core_str_t bytes_of(core_str_t patch, const diffrows_name *name) {
    return (core_str_t){.ptr = patch.ptr + name->place, .len = name->length};
}

static bool read_path(core_str_t patch, core_str_t text, const char *prefix, diffrows_name *name) {
    core_str_t rest;
    if (!diffrows_read_name(patch, text, name)) return false;
    rest = bytes_of(patch, name);
    if (!diffrows_take_word(&rest, prefix)) return false;
    name->place += name->length - rest.len;
    name->length = rest.len;
    return name->length != 0;
}

static bool read_side(core_str_t patch, core_str_t text, const char *prefix, diffrows_name *name) {
    diffrows_name known = *name;
    if (core_str_eq(text, core_str_from_cstr("/dev/null"))) return true;
    if (text.len != 0 && text.ptr[text.len - 1u] == '\t') text.len--;
    if (!read_path(patch, text, prefix, name)) return false;
    return known.length == 0 || core_str_eq(bytes_of(patch, &known), bytes_of(patch, name));
}

static void read_first_line(core_str_t patch, core_str_t text, diffrows_file *file) {
    core_str_t left = {.ptr = text.ptr, .len = text.len / SIDES};
    core_str_t right = left;
    diffrows_name old_name;
    diffrows_name new_name;
    if (text.len % SIDES == 0 || text.ptr[left.len] != ' ') return;
    right.ptr += left.len + 1u;
    if (!read_path(patch, left, prefixes[0], &old_name) || !read_path(patch, right, prefixes[1], &new_name)) return;
    if (!core_str_eq(bytes_of(patch, &old_name), bytes_of(patch, &new_name))) return;
    file->old_name = old_name;
    file->new_name = new_name;
}

static bool read_mode(core_str_t patch, core_str_t text, size_t *mode) {
    if (text.len != DIFFROWS_MODE_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint32_t digit;
        if (!diffrows_digit(text.ptr[index], OCTAL, &digit)) return false;
    }
    *mode = (size_t)(text.ptr - patch.ptr);
    return true;
}

static bool is_data(core_str_t text) {
    if (diffrows_take_word(&text, "literal ") || diffrows_take_word(&text, "delta ")) return true;
    return core_str_find(text, core_str_from_cstr(" ")) == CORE_NPOS;
}

static bool pass_data(diffrows_reader *reader) {
    core_str_t patch = reader->rows->patch;
    reader->place = diffrows_after(patch, reader->place);
    while (reader->place < patch.len) {
        core_str_t text = diffrows_text_at(patch, reader->place);
        if (core_str_starts_with(text, core_str_from_cstr("diff --git "))) return true;
        if (!is_data(text)) return false;
        reader->place = diffrows_after(patch, reader->place);
    }
    return true;
}

static bool read_part(diffrows_reader *reader, header_part part, core_str_t text, diffrows_file *file) {
    core_str_t patch = reader->rows->patch;
    switch (part) {
        case PART_OLD_MODE: return read_mode(patch, text, &file->old_mode);
        case PART_NEW_MODE: return read_mode(patch, text, &file->new_mode);
        case PART_OLD_NAME: return diffrows_read_name(patch, text, &file->old_name);
        case PART_NEW_NAME: return diffrows_read_name(patch, text, &file->new_name);
        case PART_OLD_PATH: return read_side(patch, text, prefixes[0], &file->old_name);
        case PART_NEW_PATH: return read_side(patch, text, prefixes[1], &file->new_name);
        case PART_DATA:
        case PART_NOTHING: return true;
    }
    return false;
}

static const header_word *word_at(core_str_t *text) {
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (diffrows_take_word(text, words[index].word)) return &words[index];
    }
    return NULL;
}

static bool ends_header(core_str_t text) {
    return diffrows_take_word(&text, "@@ ") || diffrows_take_word(&text, "diff --git ");
}

static bool is_whole(const diffrows_file *file) {
    return file->old_name.length != 0 && file->new_name.length != 0 && (file->old_mode == 0) == (file->new_mode == 0);
}

static bool read_words(diffrows_reader *reader, diffrows_file *file) {
    core_str_t patch = reader->rows->patch;
    while (reader->place < patch.len) {
        core_str_t text = diffrows_text_at(patch, reader->place);
        const header_word *word;
        if (ends_header(text)) return true;
        word = word_at(&text);
        if (word == NULL || !read_part(reader, word->part, text, file)) return false;
        file->notes |= word->notes;
        if (word->part == PART_DATA) return pass_data(reader);
        reader->place = diffrows_after(patch, reader->place);
    }
    return true;
}

static uint32_t add_file(diffrows_reader *reader) {
    diffrows *rows = reader->rows;
    uint32_t first_span = rows->span_count;
    if (reader->files < DIFFROWS_FILES) rows->file_count++;
    reader->files++;
    reader->old_floor = 1;
    reader->new_floor = 1;
    (void)diffrows_add_span(reader, DIFFROWS_HEADING, &(diffrows_cursor){.place = reader->place});
    return first_span;
}

bool diffrows_read_header(diffrows_reader *reader) {
    diffrows *rows = reader->rows;
    size_t start = reader->place;
    core_str_t text = diffrows_text_at(rows->patch, start);
    diffrows_file file = {0};
    if (!diffrows_take_word(&text, "diff --git ")) return false;
    file.first_span = add_file(reader);
    read_first_line(rows->patch, text, &file);
    reader->place = diffrows_after(rows->patch, start);
    if (!read_words(reader, &file)) return false;
    rows->files[rows->file_count - 1u] = file;
    if (!is_whole(&file)) reader->place = start;
    return is_whole(&file);
}
