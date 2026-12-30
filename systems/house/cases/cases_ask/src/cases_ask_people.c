#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { PEOPLE_KEYS = 1 };

static const char *const people_keys[PEOPLE_KEYS] = {"offset"};

void cases_ask_people(const cases_ask_run *run) {
    cases_file_viewer viewer = cases_ask_viewer(run);
    cases_file_show_people list = {.viewer = &viewer};
    rows_reply reply = {.fill = cases_file_show_fill_people, .subject = &list};
    cases_ask_known(run, people_keys, PEOPLE_KEYS);
    list.offset = cases_words_offset(run->reader);
    if (cases_ask_allowed(run, HOUSE_CASE_PEOPLE)) cases_file_show_count_people(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = core_at_most_u16(list.shown, CASES_WORDS_PAGE);
    cases_ask_reply(run, &reply);
}
