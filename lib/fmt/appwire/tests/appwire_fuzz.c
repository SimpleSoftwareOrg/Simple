#include <stdlib.h>
#include <string.h>

#include "lib/fmt/appwire/tests/appwire_kit.h"

enum { FUZZ_WAYS = 3, FUZZ_EDITS = 8, FUZZ_EDIT_BYTES = 3, FUZZ_HEAD = 16, FUZZ_ROOM = 4096, POISON = 0x5A };

typedef struct fuzz_spaces {
    size_t least;
    size_t most;
} fuzz_spaces;

static const fuzz_spaces spaces[APPWIRE_KINDS] = {
    [APPWIRE_OPEN] = {1, 1},
    [APPWIRE_LOAD] = {1, 1},
    [APPWIRE_USER] = {1, 1},
    [APPWIRE_LEAVE] = {1, 1},
    [APPWIRE_SAY] = {2, SIZE_MAX},
    [APPWIRE_WAIT] = {1, 1},
    [APPWIRE_OUTSIDE] = {3, 3},
    [APPWIRE_CRASH] = {0, 1},
    [APPWIRE_WALL] = {1, 1},
    [APPWIRE_OUT] = {2, SIZE_MAX},
    [APPWIRE_SEEN] = {2, 2},
    [APPWIRE_FOUND] = {3, SIZE_MAX},
    [APPWIRE_JUDGED] = {2, 2},
    [APPWIRE_STOPPED] = {1, SIZE_MAX},
    [APPWIRE_DONE] = {1, 1},
};

static char fuzz_room[FUZZ_ROOM];
static char fuzz_written[APPWIRE_KIT_ROOM];
static core_buf_t fuzz_text;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static size_t count_of(core_str_t text, char sign) {
    size_t count = 0;
    for (size_t place = 0; place < text.len; place++) count += text.ptr[place] == sign;
    return count;
}

static void look_again(core_str_t text, const appwire_line *line) {
    size_t found = count_of(text, ' ');
    core_buf_t into;
    require(line->kind > APPWIRE_NO_KIND && line->kind < APPWIRE_KINDS);
    require(count_of(text, '\n') == 1 && text.ptr[text.len - 1u] == '\n');
    require(found >= spaces[line->kind].least && found <= spaces[line->kind].most);
    (void)core_buf_init(&into, fuzz_written, sizeof fuzz_written);
    require(appwire_write(&into, line));
    require(core_str_eq(core_buf_str(&into), text));
}

static bool accepts(core_str_t text, appwire_side side) {
    appwire_line nothing = {0};
    appwire_line line;
    memset(&line, POISON, sizeof line);
    appwire_reason reason = appwire_read(text, side, &line);
    if (reason == APPWIRE_FINE) {
        look_again(text, &line);
        return true;
    }
    require(reason < APPWIRE_REASONS && appwire_reason_text(reason)[0] != '\0');
    require(appwire_kit_same(&line, &nothing));
    return false;
}

static void read_both(core_str_t text) {
    bool order = accepts(text, APPWIRE_TO_APP);
    bool answer = accepts(text, APPWIRE_FROM_APP);
    require(!order || !answer);
}

static void edit(const uint8_t *bytes) {
    static const char *const pieces[] = {" ", "\n", "0", "9", ".", "A", "\t", "\x7F", "unchecked", "r1", ""};
    core_str_t piece = core_str_from_cstr(pieces[bytes[1] % (sizeof pieces / sizeof pieces[0])]);
    size_t used = core_buf_len(&fuzz_text);
    size_t place = bytes[0] % (used + 1u);
    size_t length = bytes[2] % 4u;
    if (length > used - place) length = used - place;
    memmove(fuzz_room + place + piece.len, fuzz_room + place + length, used - place - length);
    memcpy(fuzz_room + place, piece.ptr, piece.len);
    fuzz_text.len = used - length + piece.len;
}

static void read_edited(const uint8_t *data, size_t size) {
    (void)core_buf_init(&fuzz_text, fuzz_room, sizeof fuzz_room);
    core_buf_put_str(&fuzz_text, core_str_from_cstr(appwire_kit_examples[data[0] % APPWIRE_KIT_EXAMPLES].line));
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES; place += FUZZ_EDIT_BYTES) edit(data + place);
    read_both(core_buf_str(&fuzz_text));
}

static void bend_texts(const uint8_t *data, size_t size, appwire_line *line) {
    size_t start = FUZZ_HEAD + data[3] % (size - FUZZ_HEAD + 1u);
    core_str_t slice = {(const char *)data + start, size - start};
    if ((data[1] & 1u) != 0u) line->text = slice;
    if ((data[1] & 2u) != 0u) line->word = slice;
    if ((data[1] & 4u) != 0u) line->place = slice;
}

static void bend_numbers(const uint8_t *data, appwire_line *line) {
    if ((data[1] & 8u) != 0u) line->kind = (appwire_kind)(data[4] % (APPWIRE_KINDS + 2u));
    if ((data[1] & 16u) != 0u) line->user = data[5] % (APPWIRE_USERS + 2u);
    if ((data[1] & 32u) != 0u) line->count = data[6] * 5u;
    if ((data[1] & 64u) != 0u) memcpy(&line->number, data + 8, sizeof line->number);
    if ((data[1] & 64u) != 0u) line->number >>= data[2] & 63u;
    if ((data[1] & 128u) != 0u) line->unchecked = !line->unchecked;
}

static void write_record(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return;
    appwire_line line = appwire_kit_record(&appwire_kit_examples[data[0] % APPWIRE_KIT_EXAMPLES]);
    appwire_line back;
    core_buf_t into;
    bend_texts(data, size, &line);
    bend_numbers(data, &line);
    (void)core_buf_init(&into, fuzz_written, sizeof fuzz_written);
    core_buf_put_char(&into, 'x');
    if (!appwire_write(&into, &line)) {
        require(core_str_eq(core_buf_str(&into), core_str_from_cstr("x")) && !core_buf_overflow(&into));
        return;
    }
    core_str_t text = {fuzz_written + 1, core_buf_len(&into) - 1u};
    require(fuzz_written[0] == 'x');
    require(appwire_read(text, line.kind < APPWIRE_OUT ? APPWIRE_TO_APP : APPWIRE_FROM_APP, &back) == APPWIRE_FINE);
    require(appwire_kit_same(&line, &back));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2) return 0;
    if (data[0] % FUZZ_WAYS == 0) read_both((core_str_t){(const char *)data + 1, size - 1u});
    if (data[0] % FUZZ_WAYS == 1) read_edited(data + 1, size - 1u);
    if (data[0] % FUZZ_WAYS == 2) write_record(data + 1, size - 1u);
    return 0;
}
