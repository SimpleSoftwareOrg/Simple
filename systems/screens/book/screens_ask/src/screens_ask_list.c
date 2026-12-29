#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { WHY_SHOWN = 72, NEXT_BYTES = 0x80, NEXT_MASK = 0xC0 };

static void put_short(const screens_ask_run *run, core_str_t reason) {
    size_t shown = reason.len;
    if (shown > WHY_SHOWN) {
        shown = WHY_SHOWN;
        while (shown > 0 && (reason.ptr[shown] & NEXT_MASK) == NEXT_BYTES) shown--;
    }
    screens_ask_put(run, (core_str_t){.ptr = reason.ptr, .len = shown});
    if (shown < reason.len) screens_ask_say(run, "...");
}

static void put_kept(const screens_ask_run *run, const screenbook_found *found, uint64_t standard) {
    const screenbook_version *version = found->version;
    screens_ask_number(run, found->number);
    screens_ask_say(run, " | ");
    screens_ask_person(run, version->person, version->doer);
    screens_ask_say(run, ", ");
    screens_ask_day(run, version->when_us);
    screens_ask_say(run, " | ");
    put_short(run, found->reason);
    if (standard == 0) screens_ask_say(run, " (not in the program)");
    if (standard != 0 && version->standard != standard) screens_ask_say(run, " (the one in the program has changed since)");
}

static void put_built_in(const screens_ask_run *run, uint8_t kind) {
    screenbook_name name = {.whose = SCREENBOOK_THE_CLUB, .kind = kind};
    core_str_t text;
    for (uint32_t index = 0; screens_of_the_club.standard_at(kind, index, &name.name, &text); index++) {
        screenbook_found found;
        screens_ask_say(run, "\n");
        screens_ask_thing(run, &name);
        screens_ask_say(run, " | ");
        if (screenbook_now(run->book, &name, &found)) {
            put_kept(run, &found, screens_ask_print(text));
        } else {
            screens_ask_say(run, "0 | in the program");
        }
    }
}

static void put_one_added(const screens_ask_run *run, const screenbook_name *name) {
    screenbook_found found;
    core_str_t text;
    if (screens_of_the_club.standard(name->kind, name->name, &text) || !screenbook_now(run->book, name, &found)) return;
    screens_ask_say(run, "\n");
    screens_ask_thing(run, name);
    screens_ask_say(run, " | ");
    put_kept(run, &found, 0);
}

static void put_added(const screens_ask_run *run, uint8_t kind) {
    for (uint32_t place = 0; place < run->book->document_count && place < SCREENBOOK_DOCUMENTS; place++) {
        const screenbook_document *document = &run->book->documents[place];
        const screenbook_name name = {.name = {.ptr = document->name, .len = document->name_bytes}, .whose = document->whose, .kind = kind};
        if (document->kind == kind && document->whose == SCREENBOOK_THE_CLUB) put_one_added(run, &name);
    }
}

static void put_try(const screens_ask_run *run, const screenbook_found *found) {
    const screenbook_name name = screens_ask_name_of(found);
    screens_ask_say(run, "\ntry of the ");
    screens_ask_thing(run, &name);
    screens_ask_say(run, " | ");
    screens_ask_number(run, found->number);
    screens_ask_say(run, " | ");
    screens_ask_person(run, found->version->person, found->version->doer);
    screens_ask_say(run, ", ");
    screens_ask_day(run, found->version->when_us);
    screens_ask_say(run, " | ");
    put_short(run, found->reason);
    screens_ask_say(run, " | ");
    const screens_look look = {.name = name.name, .text = found->text, .number = found->number, .kind = name.kind};
    screens_ask_address(run, &look);
}

static void put_tries(const screens_ask_run *run, uint8_t kind) {
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &run->book->versions[place];
        screenbook_found found;
        if (version->number == 0 || version->kept || version->kind != kind) continue;
        if (screenbook_a_version(run->book, version->number, &found)) put_try(run, &found);
    }
}

static void put_kind(const screens_ask_run *run, uint8_t kind) {
    put_built_in(run, kind);
    put_added(run, kind);
    put_tries(run, kind);
}

void screens_ask_list(screens_ask_run *run) {
    static const char *const names[] = {"kind"};
    uint8_t kind = 0;
    screens_ask_known(run, names, 1);
    if (!screens_ask_kind(run, false, &kind) || args_failing(&run->reader)) return;
    screens_ask_say(run, "what | number that stands | who and when | why");
    if (kind != SCREENBOOK_BLOCK) put_kind(run, SCREENBOOK_PAGE);
    if (kind != SCREENBOOK_PAGE) put_kind(run, SCREENBOOK_BLOCK);
    screens_ask_say(run, "\nThe store holds ");
    screens_ask_store(run);
    screens_ask_say(run, ".");
}
