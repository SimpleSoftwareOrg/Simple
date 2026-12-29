#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { SHOWN_MOST = 30000, NEXT_BYTES = 0x80, NEXT_MASK = 0xC0 };

static size_t end_of_part(core_str_t text, size_t from) {
    size_t end = from + SHOWN_MOST;
    if (end >= text.len) return text.len;
    while (end > from && (text.ptr[end] & NEXT_MASK) == NEXT_BYTES) end--;
    return end;
}

static void put_document(screens_ask_run *run, core_str_t text, uint32_t from) {
    if (from != 0 && (from >= text.len || (text.ptr[from] & NEXT_MASK) == NEXT_BYTES)) {
        screens_ask_refuse(run, "from is a number the part before gave, inside the document.");
        return;
    }
    size_t end = end_of_part(text, from);
    if (from != 0 || end < text.len) {
        screens_ask_say(run, "\nThis is a part, bytes ");
        screens_ask_number(run, from);
        screens_ask_say(run, " to ");
        screens_ask_number(run, end);
        screens_ask_say(run, " of ");
        screens_ask_number(run, text.len);
        screens_ask_say(run, end < text.len ? ". The next part: the same call with from " : ". It is the last one; put the parts together as they are.");
        if (end < text.len) screens_ask_number(run, end);
    }
    screens_ask_say(run, "\n\n");
    screens_ask_put(run, (core_str_t){.ptr = text.ptr + from, .len = end - from});
}

static void show_number(screens_ask_run *run, uint32_t number, uint32_t from) {
    screenbook_found found;
    if (!screenbook_a_version(run->book, number, &found)) {
        screens_ask_refuse(run, "Not found: there is no such number here any more.");
        return;
    }
    const screenbook_name name = screens_ask_name_of(&found);
    screens_ask_say(run, "The ");
    screens_ask_thing(run, &name);
    screens_ask_say(run, found.version->kept ? ", " : ", a try: ");
    screens_ask_standing(run, number);
    screens_ask_say(run, ", made from ");
    screens_ask_number(run, found.version->made_from);
    screens_ask_say(run, ".");
    screens_ask_reason(run, found.reason);
    put_document(run, found.text, from);
}

static void tell_one(screens_ask_run *run, const screenbook_name *name, const screens_ask_stands *stands, uint32_t from) {
    screens_ask_say(run, "The ");
    screens_ask_thing(run, name);
    screens_ask_say(run, ": ");
    screens_ask_standing(run, stands->number);
    screens_ask_say(run, ". To change it, try the changed text with made_from ");
    screens_ask_number(run, stands->number);
    screens_ask_say(run, ".");
    put_document(run, stands->text, from);
}

static void show_name(screens_ask_run *run, const screenbook_name *name, uint32_t from) {
    bool built_in = screens_ask_flag(run, "built_in");
    if (args_failing(&run->reader)) return;
    screens_ask_stands stands = screens_ask_stands_now(run, name);
    if (built_in && stands.built_in) {
        stands.number = 0;
        if (!screens_of_the_club.standard(name->kind, name->name, &stands.text)) return;
    }
    if (stands.built_in || (stands.stored && !built_in)) {
        tell_one(run, name, &stands, from);
    } else {
        screens_ask_refuse(run, "Not found: there is no such one. See list for the names.");
    }
}

void screens_ask_show(screens_ask_run *run) {
    static const char *const names[] = {"kind", "name", "number", "built_in", "from"};
    static const args_field field = {.name = "number", .wrong = "number is a number from list or history.", .low = 1, .high = UINT32_MAX};
    static const args_field part = {.name = "from", .wrong = "from is the number the part before gave.", .low = 0, .high = SCREENBOOK_TEXT_BYTES};
    screenbook_name name;
    uint32_t number = 0;
    uint32_t from = 0;
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    args_rc got = screens_ask_count(run, &field, &number);
    if (got == ARGS_FAILED || screens_ask_count(run, &part, &from) == ARGS_FAILED) return;
    if (got == ARGS_GIVEN) {
        show_number(run, number, from);
    } else if (screens_ask_name(run, &name)) {
        show_name(run, &name, from);
    }
}

static void put_step(const screens_ask_run *run, const screenbook_step *step) {
    screens_ask_say(run, "\n");
    screens_ask_number(run, step->number);
    screens_ask_say(run, " | ");
    screens_ask_day(run, step->when_us);
    screens_ask_say(run, " | ");
    screens_ask_person(run, step->person, step->doer);
    screens_ask_say(run, step->how == SCREENBOOK_TAKEN_OUT ? " | taken away" : step->how == SCREENBOOK_KEPT_AGAIN ? " | back again" : " | kept");
    screens_ask_say(run, " | before ");
    screens_ask_number(run, step->before);
    screens_ask_say(run, " | ");
    screens_ask_put(run, (core_str_t){.ptr = step->reason, .len = step->reason_bytes});
}

void screens_ask_history(screens_ask_run *run) {
    static const char *const names[] = {"kind", "name"};
    screenbook_name name;
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    if (!screens_ask_name(run, &name)) return;
    const screenbook_document *document = screenbook_document_of(run->book, &name);
    if (document == NULL) {
        screens_ask_say(run, "Nothing was ever kept for this name.");
        return;
    }
    screens_ask_say(run, "The ");
    screens_ask_thing(run, &name);
    screens_ask_say(run, ", newest change first: number | day | who | what | what stood before | why");
    for (uint32_t back = 0; back < screenbook_steps_held(document); back++) put_step(run, &document->steps[back]);
}
