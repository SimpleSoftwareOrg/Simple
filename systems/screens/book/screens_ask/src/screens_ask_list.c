#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"
#include "systems/screens/book/screens_club/screens_club.h"

static void put_kept(const screens_ask_run *run, const screenbook_found *found, uint64_t standard) {
    const screenbook_version *version = found->version;
    screens_ask_number(run, found->number);
    screens_ask_say(run, " | ");
    screens_ask_person(run, version->person, version->doer);
    screens_ask_say(run, ", ");
    screens_ask_day(run, version->when_us);
    screens_ask_say(run, " | ");
    screens_ask_put(run, found->reason);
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

static void put_added(const screens_ask_run *run, uint8_t kind) {
    core_str_t names[SCREENBOOK_DOCUMENTS];
    uint32_t count = screenbook_names(run->book, kind, names, SCREENBOOK_DOCUMENTS);
    for (uint32_t index = 0; index < count; index++) {
        const screenbook_name name = {.name = names[index], .whose = SCREENBOOK_THE_CLUB, .kind = kind};
        screenbook_found found;
        core_str_t text;
        if (screens_of_the_club.standard(kind, name.name, &text) || !screenbook_now(run->book, &name, &found)) continue;
        screens_ask_say(run, "\n");
        screens_ask_thing(run, &name);
        screens_ask_say(run, " | ");
        put_kept(run, &found, 0);
    }
}

static void put_tries(const screens_ask_run *run, uint8_t kind) {
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &run->book->versions[place];
        screenbook_found found;
        if (version->number == 0 || version->kept || version->kind != kind) continue;
        if (!screenbook_a_version(run->book, version->number, &found)) continue;
        const screenbook_name name = screens_ask_name_of(&found);
        screens_ask_say(run, "\ntry of the ");
        screens_ask_thing(run, &name);
        screens_ask_say(run, " | ");
        screens_ask_number(run, found.number);
        screens_ask_say(run, " | ");
        screens_ask_person(run, version->person, version->doer);
        screens_ask_say(run, ", ");
        screens_ask_day(run, version->when_us);
        screens_ask_say(run, " | ");
        screens_ask_put(run, found.reason);
        screens_ask_say(run, " | ");
        if (!screens_of_the_club.address(kind, name.name, found.text, found.number, run->text)) screens_ask_say(run, "(no address)");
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
}
