#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { BANS_KEYS = 1 };

static const char *const bans_keys[BANS_KEYS] = {"offset"};

void cases_ask_bans(const cases_ask_run *run) {
    cases_file_show_bans list = {.book = run->facts.book, .people = run->facts.people, .actions = run->facts.actions, .tonight = run->tonight};
    rows_reply reply = {.fill = cases_file_show_fill_bans, .subject = &list};
    cases_ask_known(run, bans_keys, BANS_KEYS);
    list.offset = cases_words_offset(run->reader);
    if (cases_ask_allowed(run, HOUSE_CASE_BANS)) cases_file_show_count_bans(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = core_at_most_u16(list.shown, CASES_WORDS_PAGE);
    cases_ask_reply(run, &reply);
}
