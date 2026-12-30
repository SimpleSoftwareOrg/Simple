#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

typedef struct costs_ask_choice {
    const char *word;
    uint8_t value;
} costs_ask_choice;

static const costs_ask_choice hows[] = {
    {"per_person_night", MONEY_COSTS_PER_PERSON_NIGHT}, {"per_person_event", MONEY_COSTS_PER_PERSON_EVENT},
    {"per_hour", MONEY_COSTS_PER_HOUR},                 {"per_night", MONEY_COSTS_PER_NIGHT},
    {"per_month", MONEY_COSTS_PER_MONTH},               {"share_of_door", MONEY_COSTS_SHARE_OF_DOOR}};

static const costs_ask_choice results[] = {{"cost", MONEY_COSTS_IS_COST},
                                           {"set_aside", MONEY_COSTS_IS_SET_ASIDE},
                                           {"investment", MONEY_COSTS_IS_INVESTMENT},
                                           {"once", MONEY_COSTS_IS_ONCE}};

static uint8_t choose(const costs_ask_choice *choices, uint32_t count, core_str_t word) {
    for (uint32_t index = 0; index < count; index++) {
        if (costs_words_same(word, core_str_from_cstr(choices[index].word))) return choices[index].value;
    }
    return 0;
}

static bool how_and_result(costs_ask_work *work, money_costs_line_added *added) {
    core_str_t how = {0};
    core_str_t result = core_str_from_cstr("cost");
    if (!costs_ask_string(work, "how", &how, "how: required.")) return false;
    if (!costs_ask_string(work, "result", &result, NULL) && args_failing(work->input->reader)) return false;
    added->how = choose(hows, sizeof hows / sizeof hows[0], how);
    added->result = choose(results, sizeof results / sizeof results[0], result);
    if (added->how != 0 && added->result != 0) return true;
    args_fail(work->input->reader, "how: per_person_night, per_person_event, per_hour, per_night, per_month or "
                                "share_of_door. result: cost, set_aside, investment or once.");
    return false;
}

static bool name_free(costs_ask_work *work, core_str_t name, uint32_t except) {
    uint32_t matches[COSTS_WORDS_MATCHES_MAX];
    uint32_t count = costs_words_find(work->input->book, name, matches);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t line = matches[index];
        if (line == except || !costs_words_same(costs_words_name(work->input->book, line), name)) continue;
        costs_ask_refuse_name(work, "there is already a line called ", name);
        return false;
    }
    return true;
}

static void describe_new(costs_ask_work *work, core_str_t name, const money_costs_line_added *added) {
    costs_words_text(work->text, "A new cost line \"");
    core_buf_put_str(work->text, name);
    costs_words_text(work->text, "\": ");
    costs_words_text(work->text, costs_words_how(added->how));
    costs_words_text(work->text, ", ");
    costs_words_text(work->text, costs_words_result(added->result));
    costs_words_text(work->text, ". How and result stay for its life. No night changes until it has a rate, a crew or a "
                                 "position.");
}

static void write_new(costs_ask_work *work, core_str_t name) {
    money_costs_line_added *added = &work->plan->added;
    added->fact = costs_ask_next(work);
    added->line = work->input->book->n_lines + 1u;
    added->person = work->input->person;
    added->name_bytes = core_at_most_u16(name.len, MONEY_COSTS_NAME_MAX);
    work->plan->tail = name;
    work->plan->kind = MONEY_COSTS_LINE_ADDED;
    work->plan->count = 1;
}

static bool read_new(costs_ask_work *work, core_str_t *name) {
    bool given = costs_ask_words(work, "name", MONEY_COSTS_NAME_MAX, name);
    bool chosen = how_and_result(work, &work->plan->added);
    if (!given && !args_failing(work->input->reader)) args_fail(work->input->reader, "name: required.");
    return given && chosen && !args_failing(work->input->reader);
}

void costs_ask_add(costs_ask_work *work) {
    static const char *const names[] = {"name", "how", "result", "confirm", "seen"};
    core_str_t name = {0};
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0]) || !read_new(work, &name) || !name_free(work, name, 0)) return;
    if (!costs_ask_room(work, work->input->book->n_lines, COSTS_LINES_CAP, 1)) return;
    describe_new(work, name, &work->plan->added);
    if (costs_ask_settle(work, work->input->book->last_fact)) write_new(work, name);
}

static void write_rename(costs_ask_work *work, uint32_t line, core_str_t name) {
    money_costs_line_renamed *renamed = &work->plan->renamed;
    renamed->fact = costs_ask_next(work);
    renamed->line = line;
    renamed->person = work->input->person;
    renamed->name_bytes = core_at_most_u16(name.len, MONEY_COSTS_NAME_MAX);
    work->plan->tail = name;
    work->plan->kind = MONEY_COSTS_LINE_RENAMED;
    work->plan->count = 1;
}

static bool read_renamed(costs_ask_work *work, uint32_t line, core_str_t *name) {
    bool given = costs_ask_words(work, "name", MONEY_COSTS_NAME_MAX, name);
    if (!given && !args_failing(work->input->reader)) args_fail(work->input->reader, "name: required.");
    return given && name_free(work, *name, line);
}

static void describe_renamed(costs_ask_work *work, uint32_t line, core_str_t name) {
    costs_words_text(work->text, "The line \"");
    core_buf_put_str(work->text, costs_words_name(work->input->book, line));
    costs_words_text(work->text, "\" will be called \"");
    core_buf_put_str(work->text, name);
    costs_words_text(work->text, "\". Nothing but the name changes, on every night.");
}

void costs_ask_rename(costs_ask_work *work) {
    static const char *const names[] = {"line", "name", "confirm", "seen"};
    core_str_t name = {0};
    uint32_t line = 0;
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    line = costs_ask_line(work, "line");
    if (line == 0 || !read_renamed(work, line, &name)) return;
    if (core_str_eq(costs_words_name(work->input->book, line), name)) {
        costs_ask_unchanged(work);
        return;
    }
    if (!costs_ask_room(work, 0, 1, 1)) return;
    describe_renamed(work, line, name);
    if (costs_ask_settle(work, work->input->book->line[line - 1].fact)) write_rename(work, line, name);
}
