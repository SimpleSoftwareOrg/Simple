#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

enum { SIGN_BYTES = 3, HEADING_ROOM = 332, FIRST_SHOWN = 0x20, DELETE = 0x7F, NOTES = 5 };

typedef struct note_word {
    diffrows_note note;
    const char *word;
} note_word;

static const char unreadable[] = "\xEF\xBF\xBD";
static const char goes_on[] = "\xE2\x80\xA6";
static const note_word note_words[NOTES] = {{DIFFROWS_NOTE_NEW, "new"},
                                            {DIFFROWS_NOTE_DELETED, "deleted"},
                                            {DIFFROWS_NOTE_RENAMED, "renamed"},
                                            {DIFFROWS_NOTE_COPIED, "copied"},
                                            {DIFFROWS_NOTE_BINARY, "binary"}};

static bool is_shown(const unsigned char *bytes, size_t length, size_t place, size_t size) {
    if (size == 1) return bytes[place] == '\t' || (bytes[place] >= FIRST_SHOWN && bytes[place] != DELETE);
    return size != 0 && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, length, place));
}

static void put_bytes(diffrows_line *line, const void *bytes, size_t count) {
    memcpy(line->text + line->length, bytes, count);
    line->length += count;
}

void diffrows_put_text(diffrows_line *line, core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len && !line->cut) {
        size_t size = json_utf8_seq_len(bytes + place, text.len - place);
        bool shown = is_shown(bytes, text.len, place, size);
        size_t count = shown ? size : SIGN_BYTES;
        line->cut = line->length + count > DIFFROWS_TEXT_BYTES;
        if (line->cut) break;
        put_bytes(line, shown ? text.ptr + place : unreadable, count);
        place += size == 0 ? 1u : size;
    }
    if (line->cut) put_bytes(line, goes_on, SIGN_BYTES);
    line->text[line->length] = '\0';
}

static void put_word(core_buf_t *heading, const char *word) {
    if (core_buf_len(heading) != 0) core_buf_put_str(heading, core_str_from_cstr(", "));
    core_buf_put_str(heading, core_str_from_cstr(word));
}

static void put_mode(core_str_t patch, size_t mode, core_buf_t *heading) {
    core_buf_put(heading, patch.ptr + mode, DIFFROWS_MODE_BYTES);
}

static void put_notes(core_str_t patch, const diffrows_file *file, core_buf_t *heading) {
    for (size_t index = 0; index < NOTES; index++) {
        if ((file->notes & note_words[index].note) != 0) put_word(heading, note_words[index].word);
    }
    if (file->old_mode != 0) {
        put_word(heading, "mode ");
        put_mode(patch, file->old_mode, heading);
        core_buf_put_str(heading, core_str_from_cstr(" to "));
        put_mode(patch, file->new_mode, heading);
    }
    if (core_buf_len(heading) != 0) core_buf_put_str(heading, core_str_from_cstr(": "));
}

void diffrows_put_heading(const diffrows *rows, uint32_t number, diffrows_line *line) {
    const diffrows_file *file = &rows->files[number];
    char room[HEADING_ROOM];
    core_buf_t heading;
    if (!core_buf_init(&heading, room, sizeof room)) return;
    put_notes(rows->patch, file, &heading);
    diffrows_put_name(rows->patch, &file->new_name, &heading);
    if ((file->notes & (DIFFROWS_NOTE_RENAMED | DIFFROWS_NOTE_COPIED)) != 0) {
        core_buf_put_str(&heading, core_str_from_cstr(", from "));
        diffrows_put_name(rows->patch, &file->old_name, &heading);
    }
    diffrows_put_text(line, core_buf_str(&heading));
}
