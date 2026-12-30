#include "tools/crew/dispatch/dispatch_read.h"

#include <stddef.h>

#include "lib/base/core/parse.h"
#include "lib/ds/crewrole/crewrole.h"
#include "lib/fmt/eutime/eutime.h"

enum { DAY_FIELDS = 4, EVENT_FIELDS = 7, FIELDS_MOST = EVENT_FIELDS };

typedef struct word_list {
    uint32_t first;
    uint32_t count;
    const char *const *words;
} word_list;

static const char *const g_whats[] = {"run", "check", "landing", "asked", "answered", "limit", "place", "interface", "other"};
static const char *const g_states[] = {"done", "failed", "lost", "lost_again"};
static const char *const g_jobs[] = {"none",         "analyst", "designer", "critic", "coder", "reader",
                                     "investigator", "clerk",   "lead",     "answerer"};
static const char *const g_touches[] = {"nothing", "money", "rights", "deleting", "outside"};
static const char *const g_open[] = {"no", "yes"};
static const char *const g_whole[] = {"part", "whole"};
static const char *const g_answers[] = {"next_step", "wake", "repeat", "tell", "own"};
static const char *const g_did[] = {"", "next_step", "wake", "repeat", "tell", "own"};

_Static_assert(sizeof g_whats / sizeof g_whats[0] == DISPATCHRULE_OTHER, "every kind has a word");
_Static_assert(sizeof g_states / sizeof g_states[0] == DISPATCHRULE_LOST_AGAIN, "every state has a word");
_Static_assert(sizeof g_jobs / sizeof g_jobs[0] == CREWROLE_JOBS + 1, "every job has a word");
_Static_assert(sizeof g_touches / sizeof g_touches[0] == DISPATCHRULE_TOUCHES_OUTSIDE, "every border has a word");
_Static_assert(sizeof g_answers / sizeof g_answers[0] == DISPATCHRULE_LEAD, "every answer has a word");

static bool take_until(core_str_t *rest, const char *mark, core_str_t *part) {
    return core_str_split_once(*rest, core_str_from_cstr(mark), part, rest);
}

static bool split(core_str_t line, core_str_t *fields, uint32_t count) {
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!take_until(&line, "\t", &fields[index])) return false;
    }
    fields[count - 1u] = line;
    return true;
}

static bool number_of(core_str_t field, uint64_t most, uint64_t *number) {
    if (field.len > 1 && field.ptr[0] == '0') return false;
    return core_parse_u64(field, number) && *number <= most;
}

static bool word_of(core_str_t field, const word_list *list, uint32_t *number) {
    for (uint32_t index = 0; index < list->count; index++) {
        *number = list->first + index;
        if (core_str_eq(field, core_str_from_cstr(list->words[index]))) return true;
    }
    return false;
}

static bool take_day(core_str_t line, dispatch_day *day, uint64_t *announced) {
    static const word_list whole = {0, 2, g_whole};
    core_str_t fields[FIELDS_MOST];
    uint32_t number = 0;
    if (!split(line, fields, DAY_FIELDS) || !core_str_eq(fields[0], core_str_from_cstr("day"))) return false;
    if (!eutime_day_from_text(fields[1], &day->date) || !word_of(fields[2], &whole, &number)) return false;
    day->whole = number == 1;
    return number_of(fields[3], DISPATCH_EVENTS_MOST, announced);
}

static bool take_event(core_str_t line, dispatch_case *row) {
    static const word_list lists[EVENT_FIELDS] = {{1, DISPATCHRULE_OTHER, g_whats},  {1, DISPATCHRULE_LOST_AGAIN, g_states}, {0, 0, NULL},
                                                  {0, CREWROLE_JOBS + 1, g_jobs},    {0, 2, g_open},
                                                  {1, DISPATCHRULE_TOUCHES_OUTSIDE, g_touches}, {0, DISPATCHRULE_LEAD + 1, g_did}};
    core_str_t fields[FIELDS_MOST];
    uint32_t numbers[EVENT_FIELDS] = {0};
    if (!split(line, fields, EVENT_FIELDS) || !number_of(fields[2], UINT64_MAX, &row->event.item)) return false;
    for (uint32_t index = 0; index < EVENT_FIELDS; index++) {
        if (lists[index].words != NULL && !word_of(fields[index], &lists[index], &numbers[index])) return false;
    }
    row->event.what = (dispatchrule_what)numbers[0];
    row->event.state = (dispatchrule_state)numbers[1];
    row->event.job = (crewrole_job)numbers[3];
    row->event.open = numbers[4] == 1;
    row->event.touches = (dispatchrule_touches)numbers[5];
    row->did = (dispatchrule_answer)numbers[6];
    return true;
}

uint32_t dispatch_read(core_str_t text, dispatch_day *day) {
    static const char header[] = "what\tstate\titem\tjob\topen\ttouches\tdid";
    core_str_t line;
    uint64_t announced = 0;
    day->count = 0;
    if (!take_until(&text, "\n", &line) || !take_day(line, day, &announced)) return 1;
    if (!take_until(&text, "\n", &line) || !core_str_eq(line, core_str_from_cstr(header))) return 2;
    while (day->count < announced) {
        if (!take_until(&text, "\n", &line) || !take_event(line, &day->rows[day->count])) return day->count + DISPATCH_FIRST_LINE;
        day->count++;
    }
    return text.len == 0 ? 0 : day->count + DISPATCH_FIRST_LINE;
}

const char *dispatch_what_name(dispatchrule_what what) {
    uint32_t number = what;
    return number >= 1 && number <= DISPATCHRULE_OTHER ? g_whats[number - 1u] : "none";
}

const char *dispatch_answer_name(dispatchrule_answer answer) {
    uint32_t number = answer;
    return number >= 1 && number <= DISPATCHRULE_LEAD ? g_answers[number - 1u] : "none";
}
