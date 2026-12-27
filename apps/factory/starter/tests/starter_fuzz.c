#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/starter/starter_rules.h"

enum { KINDS = 3, ENDS = STARTER_NOT_WHOLE + 1 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char again[STARTER_NOTE_BYTES];
static starter_note note;

static void require(bool good) {
    if (!good) abort();
}

static void any_note(core_str_t text) {
    const bool good = starter_note_read(text, &note, again);
    require(good || note.run == 0);
    require(!good || (text.len < STARTER_NOTE_BYTES && memcmp(again, text.ptr, text.len) == 0));
    require(note.attached.count <= STARTER_SYSTEMS && note.left.count <= STARTER_SYSTEMS);
}

static void any_line(core_str_t line) {
    const starter_word word = starter_word_read(line);
    const starter_order order = starter_order_read(line);
    const core_str_t name = core_str_from_cstr(word.part.name);
    require(word.say < STARTER_SAYS_ATTACHED || starter_name_fits(name));
    require(word.say == STARTER_NOTHING || order.call == STARTER_NO_CALL);
}

static void any_ends(const uint8_t *data, size_t size) {
    uint32_t at_once = 0;
    memset(&note, 0, sizeof note);
    for (size_t index = 0; index < size; index++) {
        const bool attaches = (data[index] & 0x80u) != 0;
        starter_next next;
        if (attaches) (void)starter_part_put(&note.attached, core_str_from_cstr("money"), &note.digest);
        next = starter_judge(&note, (starter_end)(data[index] % ENDS));
        require(note.stage == STARTER_IDLE && note.process == 0);
        if (next == STARTER_GO_BACK) note.backs++;
        if (next == STARTER_LEAVE_SYSTEMS) note.attached.count = 0;
        if (next == STARTER_GO_BACK || next == STARTER_LEAVE_SYSTEMS) at_once++;
        require(at_once <= STARTER_BACKS_MOST + STARTER_LEAVES_MOST);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if (data[0] % KINDS == 0) any_note((core_str_t){(const char *)data + 1, size - 1u});
    if (data[0] % KINDS == 1) any_line((core_str_t){(const char *)data + 1, size - 1u});
    if (data[0] % KINDS == 2) any_ends(data + 1, size - 1u);
    return 0;
}
