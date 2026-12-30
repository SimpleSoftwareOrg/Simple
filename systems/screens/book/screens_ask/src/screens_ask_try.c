#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

typedef struct try_ask {
    screenbook_name name;
    screens_ask_stands stands;
    core_str_t text;
    core_str_t reason;
    uint32_t made_from;
    uint8_t reserved[4];
} try_ask;

static bool take_document(screens_ask_run *run, try_ask *ask) {
    const json_value_t *given = args_value(&run->reader, "document");
    core_buf_t text;
    core_buf_start(&text, run->scratch->document, sizeof run->scratch->document);
    if (json_type(given) == JSON_NONE) screens_ask_refuse(run, "document is missing: the whole JSON document, as show gives it.");
    if (json_type(given) == JSON_OBJECT) {
        bool written = json_write(&text, given);
        ask->text = written ? core_buf_str(&text) : (core_str_t){.len = SIZE_MAX};
    } else if (!json_get_str(given, &ask->text)) {
        screens_ask_refuse(run, "document is a JSON object or its text. Nothing was stored.");
    }
    if (ask->text.len > SCREENBOOK_TEXT_BYTES) screens_ask_refuse(run, "document is longer than 32768 bytes. Nothing was stored.");
    if (ask->text.len == 0) screens_ask_refuse(run, "document is empty. Nothing was stored.");
    return !args_failing(&run->reader);
}

static uint32_t kept_below(const screens_ask_run *run, uint32_t number) {
    screenbook_found found;
    if (!screenbook_a_version(run->book, number, &found) || found.version->kept) return number;
    return found.version->made_from;
}

static bool take_origin(screens_ask_run *run, try_ask *ask) {
    static const args_field field = {.name = "made_from", .wrong = "made_from is the number show gave.", .low = 0, .high = UINT32_MAX};
    args_rc got = screens_ask_count(run, &field, &ask->made_from);
    if (got == ARGS_FAILED) return false;
    ask->made_from = kept_below(run, ask->made_from);
    if (ask->made_from == ask->stands.number) return true;
    screens_ask_refuse(run, "Refused: ");
    screens_ask_standing(run, ask->stands.number);
    screens_ask_say(run, " stands now, and made_from does not say this number. Show it, put your change into that text and try again with "
                         "made_from ");
    screens_ask_number(run, ask->stands.number);
    screens_ask_say(run, ". So nobody's change gets lost. Nothing was stored.");
    return false;
}

static bool send_tried(screens_ask_run *run, const try_ask *ask) {
    const screenbook_tried event = {.standard = ask->stands.standard, .number = screenbook_next_number(run->book),
                                    .made_from = ask->made_from, .whose = ask->name.whose, .person = run->call->ticket.person,
                                    .kind = ask->name.kind, .doer = screens_ask_doer(run),
                                    .name_bytes = core_at_most_u16(ask->name.name.len, SCREENBOOK_NAME_BYTES),
                                    .reason_bytes = core_at_most_u16(ask->reason.len, SCREENBOOK_REASON_BYTES),
                                    .text_bytes = core_at_most_u16(ask->text.len, SCREENBOOK_TEXT_BYTES)};
    uint32_t before = (uint32_t)event.name_bytes + event.reason_bytes;
    unsigned char *tail = screens_ask_emit_tried(run->out, &event, before + event.text_bytes);
    if (tail == NULL) {
        screens_ask_refuse(run, "Failed: there is no room to write this now. Nothing was stored.");
        return false;
    }
    memcpy(tail, ask->name.name.ptr, event.name_bytes);
    memcpy(tail + event.name_bytes, ask->reason.ptr, event.reason_bytes);
    memcpy(tail + before, ask->text.ptr, event.text_bytes);
    ev_commit(run->out);
    return true;
}

static void tell_way(const screens_ask_run *run, const try_ask *ask, uint32_t number) {
    if (ask->name.kind == SCREENBOOK_PAGE && !ask->stands.stored && !ask->stands.built_in) {
        screens_ask_say(run, "\nIt is a new page: an owner keeps it by pressing Keep at that address.");
        return;
    }
    screens_ask_say(run, "\nTo put it there for everybody: keep with number ");
    screens_ask_number(run, number);
    screens_ask_say(run, ".");
}

static void tell(const screens_ask_run *run, const try_ask *ask) {
    uint32_t number = screenbook_next_number(run->book);
    screens_ask_say(run, "Try ");
    screens_ask_number(run, number);
    screens_ask_say(run, " of the ");
    screens_ask_thing(run, &ask->name);
    screens_ask_say(run, " is stored. Look at it: ");
    const screens_look look = {.name = ask->name.name, .text = ask->text, .number = number, .kind = ask->name.kind};
    screens_ask_address(run, &look);
    screens_ask_changes(run, &ask->stands, ask->name.kind, ask->text);
    screens_ask_say(run, "\nOnly the owners can see it there. For everybody else ");
    if (ask->stands.stored || ask->stands.built_in) {
        screens_ask_standing(run, ask->stands.number);
        screens_ask_say(run, " still stands.");
    } else {
        screens_ask_say(run, "nothing has changed; it is new.");
    }
    tell_way(run, ask, number);
    screens_ask_leaving(run);
}

void screens_ask_try(screens_ask_run *run) {
    static const char *const names[] = {"kind", "name", "document", "made_from", "reason"};
    try_ask ask = {0};
    screens_ask_known(run, names, sizeof names / sizeof names[0]);
    if (!screens_ask_name(run, &ask.name)) return;
    ask.reason = screens_ask_why(run, "reason is missing: what changes and why, in one sentence.");
    ask.stands = screens_ask_stands_now(run, &ask.name);
    if (!take_document(run, &ask) || !take_origin(run, &ask)) return;
    if (!screens_ask_fits(run, &ask.name, ask.text) ||
        !screens_ask_has_room(run, core_at_most_u16(ask.text.len, SCREENBOOK_TEXT_BYTES))) return;
    if (send_tried(run, &ask)) tell(run, &ask);
}
