#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/blockpage/words/blockpage_words.h"
#include "systems/screens/book/screens_ask/src/screens_ask_part.h"

enum { MICROSECONDS = 1000000, SOFIA_OFFSET_S = 7200, NEXT_BYTES = 0x80, NEXT_MASK = 0xC0 };

void screens_ask_put(const screens_ask_run *run, core_str_t words) {
    core_buf_put_str(run->text, words);
}

void screens_ask_say(const screens_ask_run *run, const char *words) {
    core_buf_put_str(run->text, core_str_from_cstr(words));
}

void screens_ask_number(const screens_ask_run *run, uint64_t number) {
    core_buf_put_u64(run->text, number);
}

void screens_ask_refuse(screens_ask_run *run, const char *words) {
    if (args_failing(&run->reader)) return;
    core_buf_truncate(run->text, 0);
    args_fail(&run->reader, words);
}

void screens_ask_person(const screens_ask_run *run, uint32_t person, uint8_t doer) {
    core_str_t name = screens_people_name(run->people, person);
    if (name.len == 0) {
        screens_ask_say(run, "person ");
        screens_ask_number(run, person);
    } else {
        screens_ask_put(run, name);
    }
    if (doer == SCREENBOOK_BY_AGENT) screens_ask_say(run, " (by Claude)");
}

static core_str_t words_day(int64_t when_us, char day[EUTIME_DAY_TEXT_BYTES + 1]) {
    size_t bytes = eutime_day_to_text(eutime_local_day(when_us / MICROSECONDS, SOFIA_OFFSET_S), day, EUTIME_DAY_TEXT_BYTES + 1);
    return (core_str_t){.ptr = day, .len = bytes};
}

void screens_ask_day(const screens_ask_run *run, int64_t when_us) {
    char day[EUTIME_DAY_TEXT_BYTES + 1];
    screens_ask_put(run, words_day(when_us, day));
}

void screens_ask_thing(const screens_ask_run *run, const screenbook_name *name) {
    screens_ask_say(run, name->kind == SCREENBOOK_PAGE ? "page " : "block ");
    screens_ask_put(run, name->name);
}

bool screens_ask_goes_on(core_str_t text, size_t place) {
    return ((unsigned char)text.ptr[place] & NEXT_MASK) == NEXT_BYTES;
}

void screens_ask_reason(const screens_ask_run *run, core_str_t reason) {
    if (reason.len == 0) return;
    screens_ask_say(run, "\nWhy: ");
    screens_ask_one_line(run, reason, SCREENBOOK_REASON_BYTES);
}

void screens_ask_one_line(const screens_ask_run *run, core_str_t reason, size_t most) {
    blockpage_clean(run->text, reason, most);
}

void screens_ask_standing(const screens_ask_run *run, uint32_t number) {
    screenbook_found found;
    if (number == 0) {
        screens_ask_say(run, "the one in the program (0)");
        return;
    }
    screens_ask_say(run, "number ");
    screens_ask_number(run, number);
    if (!screenbook_a_version(run->book, number, &found)) return;
    screens_ask_say(run, " of ");
    screens_ask_person(run, found.version->person, found.version->doer);
    screens_ask_say(run, ", ");
    screens_ask_day(run, found.version->when_us);
}

void screens_ask_address(const screens_ask_run *run, const screens_look *look) {
    char day[EUTIME_DAY_TEXT_BYTES + 1];
    screens_look asked = *look;
    asked.book = run->book;
    asked.today = words_day(run->now_us, day);
    asked.room = run->scratch->club;
    asked.room_bytes = sizeof run->scratch->club;
    if (!screens_of_the_club.address(&asked, run->text)) screens_ask_say(run, "(no address)");
}
