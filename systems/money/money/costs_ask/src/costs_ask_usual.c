#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

enum {
    COSTS_ASK_HUNDREDTHS_MAX = 25000000,
    COSTS_ASK_HUNDREDTHS_PER_QUARTER = 100 / MONEY_COSTS_QUARTERS,
    COSTS_ASK_CREW_LINES = 24,
    COSTS_ASK_MISSING_ROOM = 3600
};

typedef struct costs_ask_crew {
    costs_ask_from from;
    uint32_t count;
    money_costs_usual_set *said;
} costs_ask_crew;

static bool takes_a_crew(uint8_t how) {
    return how != MONEY_COSTS_PER_MONTH && how != MONEY_COSTS_SHARE_OF_DOOR;
}

static bool repeated(const costs_ask_crew *crew, uint32_t line) {
    for (uint32_t index = 0; index < crew->count; index++) {
        if (crew->said[index].line == line) return true;
    }
    return false;
}

static bool may_crew(costs_ask_work *work, const costs_ask_crew *crew, uint32_t line) {
    if (costs_comes_once(work->input->book, line) || !takes_a_crew(work->input->book->line[line - 1].how)) {
        costs_ask_refuse(work, "no usual crew for a cost that comes once, a line per month or a share of the door: \"");
        core_buf_put_str(work->text, costs_words_name(work->input->book, line));
        costs_words_text(work->text, "\". Nothing changed.");
        return false;
    }
    if (!repeated(crew, line)) return true;
    costs_ask_refuse(work, "a line stands twice in this sentence. Nothing changed.");
    return false;
}

static bool read_number(costs_ask_work *work, uint32_t *quarters) {
    int64_t hundredths = 0;
    bool given = costs_ask_hundredths(work, "number", COSTS_ASK_HUNDREDTHS_MAX, &hundredths);
    if (given && hundredths % COSTS_ASK_HUNDREDTHS_PER_QUARTER == 0) {
        *quarters = core_at_most_u32((uint64_t)(hundredths / COSTS_ASK_HUNDREDTHS_PER_QUARTER),
                                     COSTS_ASK_HUNDREDTHS_MAX / COSTS_ASK_HUNDREDTHS_PER_QUARTER);
        return true;
    }
    if (!args_failing(work->input->reader)) args_fail(work->input->reader, "number: required, in whole quarters.");
    return false;
}

static void keep_one(costs_ask_crew *crew, uint32_t line, uint32_t number) {
    crew->said[crew->count] = (money_costs_usual_set){.line = line, .number = number};
    crew->count++;
}

static bool read_one(costs_ask_work *work, costs_ask_crew *crew, const json_value_t *element) {
    static const char *const names[] = {"line", "number"};
    args_reader *outer = work->input->reader;
    args_reader inner = *outer;
    costs_ask_in own = *work->input;
    costs_ask_work one = *work;
    uint32_t line = 0;
    uint32_t number = 0;
    bool good = false;
    inner.root = element;
    own.reader = &inner;
    one.input = &own;
    if (json_type(element) != JSON_OBJECT) args_fail(&inner, "lines: each entry is {line, number}.");
    if (!args_failing(&inner) && costs_ask_known(&one, names, sizeof names / sizeof names[0])) line = costs_ask_line(&one, "line");
    good = line != 0 && read_number(&one, &number) && may_crew(&one, crew, line);
    outer->failed = inner.failed;
    if (good) keep_one(crew, line, number);
    return good;
}

static bool read_lines(costs_ask_work *work, costs_ask_crew *crew) {
    const json_value_t *lines = args_value(work->input->reader, "lines");
    if (json_type(lines) != JSON_ARRAY || json_len(lines) == 0) {
        args_fail(work->input->reader, "lines: a list of {line, number}, at least one.");
        return false;
    }
    if (json_len(lines) > COSTS_ASK_CREW_LINES) {
        args_fail(work->input->reader, "lines: at most 24 in one sentence; say the others in a second one.");
        return false;
    }
    for (size_t index = 0; index < json_len(lines); index++) {
        if (!read_one(work, crew, json_at(lines, index))) return false;
    }
    return true;
}

static bool line_as_said(const costs_ask_work *work, const money_costs_usual_set *said) {
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        costs_when when = {.day = said->since_day, .weekday = (day & UINT8_MAX)};
        uint32_t number = 0;
        memcpy(when.series, said->series, sizeof when.series);
        if ((said->days & (1u << day)) == 0) continue;
        if (!costs_usual_own(work->input->book, said->line, &when, &number) || number != said->number) return false;
    }
    return true;
}

static bool without_number(const costs_ask_work *work, const costs_ask_crew *crew, uint32_t line) {
    const costs_line *held = &work->input->book->line[line - 1];
    costs_when when = {.day = crew->from.since, .weekday = 0};
    uint32_t number = 0;
    memcpy(when.series, crew->from.series, sizeof when.series);
    if (held->result == MONEY_COSTS_IS_ONCE || held->how > MONEY_COSTS_PER_HOUR || repeated(crew, line)) return false;
    if (costs_line_ended(work->input->book, line, crew->from.since)) return false;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) {
        when.weekday = (day & UINT8_MAX);
        if ((crew->from.days & (1u << day)) == 0) continue;
        if (!costs_usual_for(work->input->book, line, &when, &number)) return true;
    }
    return false;
}

static void put_missing(costs_ask_work *work, const costs_ask_crew *crew) {
    const char *before = "\nStill without a number: ";
    uint32_t left = 0;
    for (uint32_t line = 1; line <= work->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (!without_number(work, crew, line)) continue;
        if (core_buf_len(work->text) > COSTS_ASK_MISSING_ROOM) {
            left++;
            continue;
        }
        costs_words_text(work->text, before);
        core_buf_put_str(work->text, costs_words_name(work->input->book, line));
        before = ", ";
    }
    if (left == 0) return;
    costs_words_text(work->text, " and ");
    costs_words_number(work->text, left);
    costs_words_text(work->text, " more");
}

static void describe(costs_ask_work *work, const costs_ask_crew *crew) {
    costs_words_text(work->text, "Usual crew, without people on a monthly pay, from ");
    costs_words_day(work->text, crew->from.since);
    costs_words_text(work->text, ", ");
    costs_words_weekdays(work->text, crew->from.days);
    costs_words_text(work->text, ", ");
    costs_words_kind(work->text, work->input->venue, crew->from.series);
    costs_words_text(work->text, ":");
    for (uint32_t index = 0; index < crew->count; index++) {
        costs_words_text(work->text, "\n");
        core_buf_put_str(work->text, costs_words_name(work->input->book, crew->said[index].line));
        costs_words_text(work->text, " ");
        costs_words_quarters(work->text, crew->said[index].number);
        crew->said[index].fact = costs_ask_next(work) + index;
        costs_ask_usual_effect(work, &crew->said[index]);
    }
    costs_words_text(work->text, "\nIn brackets: nights with income since then; their sums are not known here.");
    put_missing(work, crew);
}

static uint32_t newest_of(const costs_ask_work *work, const costs_ask_crew *crew) {
    uint32_t newest = 0;
    for (uint32_t index = 0; index < crew->count; index++) {
        uint32_t fact = work->input->book->line[crew->said[index].line - 1].fact;
        if (fact > newest) newest = fact;
    }
    return newest;
}

static bool complete(const costs_ask_work *work, costs_ask_crew *crew) {
    bool all = true;
    for (uint32_t index = 0; index < crew->count; index++) {
        money_costs_usual_set *said = &crew->said[index];
        said->since_day = crew->from.since;
        said->days = crew->from.days;
        said->state = MONEY_COSTS_USUAL_IS_SET;
        memcpy(said->series, crew->from.series, sizeof said->series);
        all = all && line_as_said(work, said);
    }
    return all;
}

static void write_crew(costs_ask_work *work, const costs_ask_crew *crew) {
    for (uint32_t index = 0; index < crew->count; index++) {
        crew->said[index].fact = costs_ask_next(work) + index;
        crew->said[index].person = work->input->person;
    }
    work->plan->kind = MONEY_COSTS_USUAL_SET;
    work->plan->count = crew->count;
}

static void apply(costs_ask_work *work, costs_ask_crew *crew) {
    if (complete(work, crew)) {
        costs_ask_unchanged(work);
        return;
    }
    if (!costs_ask_room(work, work->input->book->n_usual, COSTS_USUAL_CAP, crew->count)) return;
    describe(work, crew);
    if (costs_ask_settle(work, newest_of(work, crew))) write_crew(work, crew);
}

void costs_ask_usual(costs_ask_work *work) {
    static const char *const names[] = {"lines", "from", "days", "kind", "confirm", "seen", "take_back", "line"};
    costs_ask_crew crew = {.said = work->plan->usual};
    if (!costs_ask_known(work, names, work->back ? sizeof names / sizeof names[0] : sizeof names / sizeof names[0] - 1u)) return;
    if (work->back) {
        costs_ask_usual_back(work);
        return;
    }
    costs_ask_date(work, "from", &crew.from.since);
    costs_ask_days(work, &crew.from.days);
    if (args_failing(work->input->reader) || !costs_ask_series(work, crew.from.series)) return;
    if (read_lines(work, &crew)) apply(work, &crew);
}
