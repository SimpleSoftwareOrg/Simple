#include <stdlib.h>
#include <string.h>

#include "lib/fmt/talkform/tests/talkform_kit.h"

enum { FUZZ_EDITS = 24, FUZZ_EDIT_BYTES = 4, FUZZ_LENGTH_STEP = 8 };

static talkform fuzz_form;
static talkform_kit_text fuzz_text;
static talkform_kit_text fuzz_written;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void splice(size_t place, size_t length, core_str_t piece) {
    size_t used = core_buf_len(&fuzz_text.buf);
    if (length > used - place) length = used - place;
    if (used - length + piece.len >= sizeof fuzz_text.room) return;
    memmove(fuzz_text.room + place + piece.len, fuzz_text.room + place + length, used - place - length);
    memcpy(fuzz_text.room + place, piece.ptr, piece.len);
    fuzz_text.buf.len = used - length + piece.len;
}

static void edit(const uint8_t *bytes) {
    static const char *const pieces[] = {"\n", " ", ": ", "to: a\n", "choice: no\n",  "default: yes\n", "undo: yes\n",
                                         "0",  "4", "/",  "..",      "\xE2\x80\x8B", ""};
    core_str_t piece = core_str_from_cstr(pieces[bytes[2] % (sizeof pieces / sizeof pieces[0])]);
    size_t used = core_buf_len(&fuzz_text.buf);
    size_t place = used == 0 ? 0 : (bytes[0] * 256u + bytes[1]) % used;
    if ((bytes[3] & 1u) != 0u) {
        while (place > 0 && fuzz_text.room[place - 1u] != '\n') place--;
    }
    splice(place, bytes[3] / FUZZ_LENGTH_STEP, piece);
}

static void make_text(const uint8_t *data, size_t size) {
    (void)core_buf_init(&fuzz_text.buf, fuzz_text.room, sizeof fuzz_text.room);
    uint32_t start = data[0] % TALKFORM_KINDS;
    if (start == TALKFORM_NO_KIND) {
        core_buf_put(&fuzz_text.buf, data + 1, size - 1u);
        return;
    }
    core_buf_put_str(&fuzz_text.buf, core_str_from_cstr(talkform_kit_examples[start]));
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES; place += FUZZ_EDIT_BYTES) edit(data + place);
}

static bool in_text(core_str_t text, const talkform_refusal *why) {
    core_str_t rest = text;
    core_str_t line;
    bool more = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
    for (uint32_t number = 1; number < why->line; number++) {
        if (!more) return false;
        more = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
    }
    return why->line >= 1 && why->column >= 1 && why->column <= line.len + 1u;
}

static void question_holds(void) {
    require(fuzz_form.choice_count >= TALKFORM_CHOICES_LEAST && fuzz_form.choice_count <= TALKFORM_CHOICES_MOST);
    require(fuzz_form.default_choice >= 1 && fuzz_form.default_choice <= fuzz_form.choice_count);
    require(fuzz_form.minutes >= TALKFORM_MINUTES_LEAST && fuzz_form.minutes <= TALKFORM_MINUTES_MOST);
    require(fuzz_form.undo == TALKFORM_UNDO_YES ||
            core_str_eq(fuzz_form.choices[fuzz_form.default_choice - 1u], core_str_from_cstr("no")));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    talkform_refusal why;
    if (size == 0) return 0;
    make_text(data, size);
    core_str_t text = core_buf_str(&fuzz_text.buf);
    if (!talkform_read(text, &fuzz_form, &why)) {
        require(why.reason != TALKFORM_OK && talkform_kit_is_empty(&fuzz_form) && in_text(text, &why));
        return 0;
    }
    if (fuzz_form.kind == TALKFORM_QUESTION) question_holds();
    (void)core_buf_init(&fuzz_written.buf, fuzz_written.room, sizeof fuzz_written.room);
    require(talkform_write(&fuzz_form, &fuzz_written.buf));
    require(core_str_eq(core_buf_str(&fuzz_written.buf), text));
    return 0;
}
