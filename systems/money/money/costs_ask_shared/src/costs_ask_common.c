#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_ask_shared/costs_ask_shared.h"
#include "systems/money/money/costs_words/costs_words.h"

void costs_ask_refuse(costs_ask_work *work, const char *words) {
    work->plan->outcome = MONEY_OUTCOME_REFUSED;
    work->plan->kind = 0;
    work->plan->count = 0;
    core_buf_truncate(work->text, 0);
    costs_words_text(work->text, "Refused: ");
    costs_words_text(work->text, words);
}

void costs_ask_refuse_name(costs_ask_work *work, const char *words, core_str_t name) {
    costs_ask_refuse(work, words);
    costs_words_text(work->text, "\"");
    args_put_shown(work->text, name, ARGS_ECHO_QUESTION);
    costs_words_text(work->text, "\". Nothing changed.");
}

void costs_ask_unchanged(costs_ask_work *work) {
    work->plan->outcome = MONEY_OUTCOME_UNCHANGED;
    work->plan->kind = 0;
    work->plan->count = 0;
    core_buf_truncate(work->text, 0);
    costs_words_text(work->text, "Unchanged: it is so already.");
}

static void put_names(costs_ask_work *work, const uint32_t *matches, uint32_t count) {
    const char *between = "";
    for (uint32_t index = 0; index < count; index++) {
        costs_words_text(work->text, between);
        core_buf_put_str(work->text, costs_words_name(work->input->book, matches[index]));
        between = ", ";
    }
}

uint32_t costs_ask_line(costs_ask_work *work, const char *argument) {
    core_str_t name = {0};
    uint32_t matches[COSTS_WORDS_MATCHES_MAX];
    uint32_t count = 0;
    if (!costs_ask_string(work, argument, &name, "line: the name of the cost line is required.")) return 0;
    count = costs_words_find(work->input->book, name, matches);
    if (count == 1) return matches[0];
    if (count == 0) {
        costs_ask_refuse_name(work, "there is no cost line ", name);
        return 0;
    }
    costs_ask_refuse(work, "more than one line fits: ");
    put_names(work, matches, count);
    costs_words_text(work->text, ". Nothing changed.");
    return 0;
}

static void look(costs_ask_work *work, uint32_t current) {
    work->plan->outcome = MONEY_OUTCOME_READ;
    work->plan->kind = 0;
    work->plan->count = 0;
    costs_words_text(work->text, "\nNothing is changed yet. To do it, call again with confirm true and seen ");
    costs_words_number(work->text, current);
    costs_words_text(work->text, ".");
}

static void newer(costs_ask_work *work, uint32_t current) {
    costs_ask_refuse(work, "not the newest state. Meanwhile ");
    costs_words_change(work->text, work->input->book, current);
    costs_words_text(work->text, ". Look again without confirm. Nothing changed.");
}

bool costs_ask_settle(costs_ask_work *work, uint32_t current) {
    if (!work->confirmed) {
        look(work, current);
        return false;
    }
    if (!work->has_seen) {
        costs_ask_refuse(work, "confirm needs seen, the number the look before gave. Nothing changed.");
        return false;
    }
    if (work->seen != (int64_t)current) {
        newer(work, current);
        return false;
    }
    work->plan->outcome = MONEY_OUTCOME_CHANGED;
    costs_words_text(work->text, "\nDone.");
    return true;
}

bool costs_ask_room(costs_ask_work *work, uint32_t used, uint32_t cap, uint32_t more) {
    bool numbered = (uint64_t)work->input->book->last_fact + more <= MONEY_COSTS_FACT_MAX;
    if (numbered && used < cap && more <= cap - used) return true;
    costs_ask_refuse(work, "the book of the costs is full for this. Nothing changed.");
    return false;
}

uint32_t costs_ask_next(const costs_ask_work *work) {
    return work->input->book->last_fact + 1u;
}
