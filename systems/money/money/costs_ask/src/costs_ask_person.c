#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/units.h"
#include "systems/money/money/costs_ask/src/costs_ask_part.h"

/* Two people called the same are enough to ask which one is meant. */
enum { COSTS_ASK_NAMESAKES = 2 };

static uint32_t people_held(const costs_ask_work *work) {
    uint32_t held = money_venue_person_count(work->input->venue);
    return held < PEOPLE_CAP ? held : PEOPLE_CAP;
}

static uint32_t digits_of(core_str_t text) {
    uint32_t number = 0;
    for (size_t index = 0; index < text.len && number <= PEOPLE_CAP; index++) {
        uint32_t digit = (uint32_t)(unsigned char)text.ptr[index] - (uint32_t)'0';
        if (digit >= CORE_DECIMAL_BASE) return 0;
        number = number * CORE_DECIMAL_BASE + digit;
    }
    return number <= PEOPLE_CAP ? number : 0;
}

static bool is_called(const costs_ask_work *work, uint32_t person, core_str_t given) {
    core_str_t name = money_venue_person_name(work->input->venue, person);
    core_str_t email = money_venue_person_email(work->input->venue, person);
    return costs_words_same(name, given) || (email.len != 0 && costs_words_same(email, given));
}

static uint32_t called(const costs_ask_work *work, core_str_t given, uint32_t matches[COSTS_ASK_NAMESAKES]) {
    uint32_t count = 0;
    for (uint32_t person = 1; person <= people_held(work) && count < COSTS_ASK_NAMESAKES; person++) {
        if (!money_venue_person_exists(work->input->venue, person) || !is_called(work, person, given)) continue;
        matches[count] = person;
        count++;
    }
    return count;
}

static void put_person(costs_ask_work *work, uint32_t person) {
    core_buf_put_str(work->text, money_venue_person_name(work->input->venue, person));
    costs_words_text(work->text, " (number ");
    costs_words_number(work->text, person);
    costs_words_text(work->text, ")");
}

static void refuse_two(costs_ask_work *work, core_str_t given) {
    const char *between = "";
    costs_ask_refuse(work, "more than one person is called so: ");
    for (uint32_t person = 1; person <= people_held(work); person++) {
        if (!money_venue_person_exists(work->input->venue, person) || !is_called(work, person, given)) continue;
        costs_words_text(work->text, between);
        put_person(work, person);
        between = ", ";
    }
    costs_words_text(work->text, ". Give the number as person. Nothing changed.");
}

static uint32_t asked_person(costs_ask_work *work) {
    core_str_t given = {0};
    uint32_t matches[COSTS_ASK_NAMESAKES];
    uint32_t count = 0;
    uint32_t number = 0;
    if (!costs_ask_string(work, "person", &given, "person: required (a name, an e-mail or the number in the staff list).")) {
        return 0;
    }
    number = digits_of(given);
    if (number != 0 && money_venue_person_exists(work->input->venue, number)) return number;
    count = called(work, given, matches);
    if (count == 1) return matches[0];
    if (count == 0) costs_ask_refuse_name(work, "the staff list has nobody called ", given);
    else refuse_two(work, given);
    return 0;
}

static bool read_monthly(costs_ask_work *work, money_costs_person_set *said) {
    args_field monthly = {.name = "monthly", .missing = "monthly: required, true or false.",
                          .wrong = "monthly: true or false."};
    bool covered = false;
    if (args_bool(work->input->reader, &monthly, &covered) != ARGS_GIVEN) return false;
    said->state = covered ? MONEY_COSTS_PERSON_IS_COVERED : MONEY_COSTS_PERSON_COUNTS_AGAIN;
    return true;
}

static bool read_replaced(costs_ask_work *work, money_costs_person_set *said) {
    args_field field = {.name = "replaces", .wrong = "replaces: the number of the change to take back.",
                        .low = 1, .high = MONEY_COSTS_FACT_MAX};
    int64_t fact = 0;
    args_rc given = args_i64(work->input->reader, &field, &fact);
    if (given == ARGS_GIVEN) said->replaces = (fact & MONEY_COSTS_FACT_MAX);
    return !args_failing(work->input->reader);
}

static bool names_a_change(const costs_ask_work *work, uint32_t whom, uint32_t fact) {
    for (uint32_t index = 0; index < work->input->book->n_salaried && index < COSTS_SALARIED_CAP; index++) {
        const money_costs_person_set *held = &work->input->book->salaried[index];
        if (held->whom == whom && held->fact == fact) return true;
    }
    return false;
}

static uint32_t newest_for(const costs_ask_work *work, uint32_t whom) {
    uint32_t newest = 0;
    for (uint32_t index = 0; index < work->input->book->n_salaried && index < COSTS_SALARIED_CAP; index++) {
        const money_costs_person_set *held = &work->input->book->salaried[index];
        if (held->whom == whom && held->fact > newest) newest = held->fact;
    }
    return newest;
}

static bool monthly_rate(const costs_ask_work *work, int32_t day) {
    costs_when when = {.day = day};
    for (uint32_t line = 1; line <= work->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (work->input->book->line[line - 1].how != MONEY_COSTS_PER_MONTH) continue;
        if (costs_rate_for(work->input->book, line, &when).kind == COSTS_RATE_AMOUNT) return true;
    }
    return false;
}

static bool has_usual(const costs_ask_work *work, uint32_t line) {
    for (uint32_t index = 0; index < work->input->book->n_usual && index < COSTS_USUAL_CAP; index++) {
        const money_costs_usual_set *held = &work->input->book->usual[index];
        if (held->line == line && held->state == MONEY_COSTS_USUAL_IS_SET && held->number != 0) return true;
    }
    return false;
}

static void put_usual_lines(costs_ask_work *work) {
    const char *before = "\nLook at the usual crew of: ";
    for (uint32_t line = 1; line <= work->input->book->n_lines && line <= COSTS_LINES_CAP; line++) {
        if (work->input->book->line[line - 1].how > MONEY_COSTS_PER_HOUR || !has_usual(work, line)) continue;
        costs_words_text(work->text, before);
        core_buf_put_str(work->text, costs_words_name(work->input->book, line));
        before = ", ";
    }
}

static void describe(costs_ask_work *work, const money_costs_person_set *said) {
    costs_words_text(work->text, "From ");
    costs_words_day(work->text, said->since_day);
    costs_words_text(work->text, said->state == MONEY_COSTS_PERSON_IS_COVERED
                                     ? " a monthly pay covers the shifts of "
                                     : " the shifts count again for ");
    put_person(work, said->whom);
    costs_words_text(work->text, ".");
    if (said->replaces != 0) {
        costs_words_text(work->text, " Change ");
        costs_words_number(work->text, said->replaces);
        costs_words_text(work->text, " is taken back for all days.");
    }
    if (said->state != MONEY_COSTS_PERSON_IS_COVERED) return;
    if (!monthly_rate(work, said->since_day)) {
        costs_words_text(work->text,
                         "\nNo monthly pay is entered, so this person's work costs nothing anywhere.");
    }
    put_usual_lines(work);
}

static bool already(const costs_ask_work *work, const money_costs_person_set *said) {
    bool covered = costs_person_salaried(work->input->book, said->whom, said->since_day);
    return said->replaces == 0 && covered == (said->state == MONEY_COSTS_PERSON_IS_COVERED);
}

static void write_person(costs_ask_work *work, money_costs_person_set said) {
    said.fact = costs_ask_next(work);
    said.person = work->input->person;
    work->plan->person = said;
    work->plan->kind = MONEY_COSTS_PERSON_SET;
    work->plan->count = 1;
}

static void apply(costs_ask_work *work, money_costs_person_set said) {
    if (already(work, &said)) {
        costs_ask_unchanged(work);
        return;
    }
    if (said.replaces != 0 && !names_a_change(work, said.whom, said.replaces)) {
        costs_ask_refuse(work, "replaces names no change of this person. Nothing changed.");
        return;
    }
    if (!costs_ask_room(work, work->input->book->n_salaried, COSTS_SALARIED_CAP, 1)) return;
    describe(work, &said);
    costs_ask_person_effect(work, &said);
    if (costs_ask_settle(work, newest_for(work, said.whom))) write_person(work, said);
}

void costs_ask_person(costs_ask_work *work) {
    static const char *const names[] = {"person", "from", "monthly", "replaces", "confirm", "seen"};
    money_costs_person_set said = {0};
    if (!costs_ask_known(work, names, sizeof names / sizeof names[0])) return;
    said.whom = asked_person(work);
    if (said.whom == 0) return;
    (void)costs_ask_date(work, "from", &said.since_day);
    if (!read_monthly(work, &said) || !read_replaced(work, &said)) return;
    if (!args_failing(work->input->reader)) apply(work, said);
}
