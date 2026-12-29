#include <stdbool.h>
#include <stdint.h>

#include "systems/screens/book/screens_ask/src/screens_ask_part.h"
#include "systems/screens/book/screens_club/screens_club.h"

static void show_number(screens_ask_run *run, uint32_t number) {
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
    screens_ask_say(run, "\n\n");
    screens_ask_put(run, found.text);
}

static void show_name(screens_ask_run *run, const screenbook_name *name, bool built_in) {
    screens_ask_stands stands = screens_ask_stands_now(run, name);
    if (built_in && stands.built_in) {
        stands.number = 0;
        if (!screens_of_the_club.standard(name->kind, name->name, &stands.text)) return;
    }
    if (built_in ? !stands.built_in : !stands.built_in && !stands.stored) {
        screens_ask_refuse(run, "Not found: there is no such one. See list for the names.");
        return;
    }
    screens_ask_say(run, "The ");
    screens_ask_thing(run, name);
    screens_ask_say(run, ": ");
    screens_ask_standing(run, stands.number);
    screens_ask_say(run, ". To change it, try the changed text with made_from ");
    screens_ask_number(run, stands.number);
    screens_ask_say(run, ".\n\n");
    screens_ask_put(run, stands.text);
}

void screens_ask_show(screens_ask_run *run) {
    static const char *const names[] = {"kind", "name", "number", "built_in"};
    static const args_field field = {.name = "number", .wrong = "number is a number from list or history.", .low = 1, .high = UINT32_MAX};
    screenbook_name name;
    uint32_t number = 0;
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    args_rc got = screens_ask_count(run, &field, &number);
    if (got == ARGS_FAILED) return;
    if (got == ARGS_GIVEN) {
        show_number(run, number);
    } else if (screens_ask_name(run, &name)) {
        bool built_in = screens_ask_flag(run, "built_in");
        if (!args_failing(&run->reader)) show_name(run, &name, built_in);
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
