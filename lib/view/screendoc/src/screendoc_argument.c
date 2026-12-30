#include "lib/fmt/eutime/eutime.h"
#include "lib/view/screendoc/src/screendoc_internal.h"
#include "lib/view/screentext/screentext.h"

typedef struct argument_spot {
    screendoc_judge *judge;
    const screendoc_argument *argument;
    const json_value_t *given;
    core_str_t text;
    screendoc_where where;
} argument_spot;

static const char *const argument_keys[] = {"param"};
static const char *const argument_ranges[] = {"week", "month", "last_month"};

static void argument_say(const argument_spot *spot, const char *words) {
    screendoc_say(spot->judge, spot->where, words);
}

static const screendoc_parameter *argument_parameter(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->parameter_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->parameters[index].name))) return &rules->parameters[index];
    }
    return NULL;
}

static void argument_from_address(const argument_spot *spot) {
    core_str_t name = screendoc_text(screendoc_get(spot->given, argument_keys[0]));
    if (!screendoc_only(spot->judge, spot->where, spot->given, screendoc_names_text(argument_keys, 1))) return;
    if (name.ptr == NULL) {
        argument_say(spot, "needs the name of a value in the address as text: {\"param\":\"...\"}.");
        return;
    }
    const screendoc_parameter *parameter = argument_parameter(spot->judge->rules, name);
    if (parameter != NULL && parameter->kind == spot->argument->kind) return;
    screendoc_reason reason = {.before = "", .given = name, .after = " is another kind of value in the address of this page."};
    if (parameter == NULL) {
        reason.after = " is not a value in the address of this page.";
        reason.names = screendoc_names_parameters(spot->judge->rules);
        reason.close = true;
    }
    screendoc_refuse(spot->judge, spot->where, &reason);
}

static void argument_number(const argument_spot *spot) {
    const screendoc_argument *argument = spot->argument;
    if (screendoc_within(spot->given, argument->least, argument->most)) return;
    screendoc_refuse_range(spot->judge, spot->where, (uint32_t)argument->least, (uint32_t)argument->most);
}

static void argument_night(const argument_spot *spot) {
    int32_t day = 0;
    if (!eutime_day_from_text(spot->text, &day)) argument_say(spot, "must be a night as text, like 2026-12-31.");
}

static void argument_month(const argument_spot *spot) {
    int32_t day = 0;
    if (!eutime_month_from_text(spot->text, &day)) argument_say(spot, "must be a month as text, like 2026-12.");
}

static void argument_one_of(const argument_spot *spot, screendoc_names names) {
    if (spot->text.ptr != NULL && screendoc_names_have(&names, spot->text)) return;
    screendoc_reason reason = {.before = "is chosen by name. Possible: ", .after = "", .names = names};
    screendoc_refuse(spot->judge, spot->where, &reason);
}

static void argument_range(const argument_spot *spot) {
    argument_one_of(spot, screendoc_names_text(argument_ranges, sizeof argument_ranges / sizeof *argument_ranges));
}

static void argument_choice(const argument_spot *spot) {
    argument_one_of(spot, screendoc_names_text(spot->argument->choices, spot->argument->choice_count));
}

static bool argument_fits(const argument_spot *spot) {
    size_t least = (size_t)spot->argument->least;
    size_t most = (size_t)spot->argument->most;
    return spot->text.ptr != NULL && spot->text.len >= least && spot->text.len <= most;
}

static bool argument_id_letter(unsigned char letter) {
    if ((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z')) return true;
    return (letter >= '0' && letter <= '9') || letter == '.' || letter == '_' || letter == '-';
}

static void argument_pick(const argument_spot *spot) {
    bool sound = argument_fits(spot);
    for (size_t index = 0; sound && index < spot->text.len; index++) sound = argument_id_letter((unsigned char)spot->text.ptr[index]);
    if (!sound) argument_say(spot, "must be the id of one thing as text, as a read gives it.");
}

static void argument_words(const argument_spot *spot) {
    if (argument_fits(spot) && !screentext_blank(spot->text) && !screentext_has_hidden(spot->text)) return;
    argument_say(spot, "must be words as text, neither empty nor too long, without marks nobody sees.");
}

static void argument_place(const argument_spot *spot) {
    argument_say(spot, "comes only from the address of the page: {\"param\":\"...\"}.");
}

void screendoc_argument_judge(screendoc_judge *judge, screendoc_where where, const screendoc_argument *argument, const json_value_t *given) {
    static void (*const judges[])(const argument_spot *) = {
        [SCREENDOC_ARGUMENT_NUMBER] = argument_number, [SCREENDOC_ARGUMENT_NIGHT] = argument_night,
        [SCREENDOC_ARGUMENT_RANGE] = argument_range,   [SCREENDOC_ARGUMENT_MONTH] = argument_month,
        [SCREENDOC_ARGUMENT_CHOICE] = argument_choice, [SCREENDOC_ARGUMENT_PICK] = argument_pick,
        [SCREENDOC_ARGUMENT_WORDS] = argument_words,   [SCREENDOC_ARGUMENT_PLACE] = argument_place,
    };
    argument_spot spot = {.judge = judge, .argument = argument, .given = given, .text = screendoc_text(given), .where = where};
    if (screendoc_get(given, argument_keys[0]) != NULL) {
        argument_from_address(&spot);
    } else if (argument->kind < sizeof judges / sizeof *judges) {
        judges[argument->kind](&spot);
    }
}
