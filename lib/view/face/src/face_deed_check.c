#include <string.h>

#include "lib/view/face/src/face_deed_internal.h"

typedef struct deed_rule {
    bool (*holds)(const deed_work *work);
    const char *says;
    face_deed_rc code;
    uint8_t reserved[4];
} deed_rule;

const face_deed *face_deed_named(const face_deeds *deeds, const char *action) {
    for (size_t part = 0; part < deeds->part_count; part++) {
        for (size_t row = 0; row < deeds->part_counts[part]; row++) {
            if (deed_same(deeds->parts[part][row].action, action)) return &deeds->parts[part][row];
        }
    }
    return NULL;
}

static uint32_t deed_rows_of(const face_deeds *deeds, const char *action) {
    uint32_t found = 0;
    for (size_t part = 0; part < deeds->part_count; part++) {
        for (size_t row = 0; row < deeds->part_counts[part]; row++) {
            if (deed_same(deeds->parts[part][row].action, action)) found++;
        }
    }
    return found;
}

static const face_deed_action *deed_action(const face_deed_facts *facts, const char *name) {
    for (size_t index = 0; index < facts->action_count; index++) {
        if (deed_same(facts->actions[index].name, name)) return &facts->actions[index];
    }
    return NULL;
}

static bool deed_listed(const face_deed_names *names, const char *action) {
    for (size_t index = 0; index < names->count; index++) {
        if (deed_same(names->rows[index], action)) return true;
    }
    return false;
}

static bool deed_is_never(const deed_work *work) {
    return work->deed->danger == FACE_NOT_OFFERED;
}

static bool deed_is_open(const deed_work *work) {
    return !deed_is_never(work) && work->deed->served != 0;
}

static uint8_t deed_danger_most(const face_deed *deed) {
    uint8_t most = deed->danger;
    for (uint32_t index = 0; index < FACE_RAISES; index++) {
        if (deed->raise[index].argument != NULL && deed->raise[index].danger > most) most = deed->raise[index].danger;
    }
    return most;
}

static bool deed_is_a_change(const deed_work *work) {
    const face_deed_action *action = deed_action(work->facts, work->deed->action);
    return action != NULL && action->writes;
}

static bool deed_never_has_reason(const deed_work *work) {
    return !deed_is_never(work) || deed_letters(work->deed->never_reason) > 0;
}

static bool deed_shaped(const deed_work *work) {
    const face_deed *deed = work->deed;
    if (deed->danger > FACE_NOT_OFFERED) return false;
    if (deed_is_never(work)) return deed->served == 0;
    if (deed_letters(deed->verb) == 0 || deed_letters(deed->verb) > FACE_VERB_LETTERS) return false;
    if (deed->twice < FACE_HARMLESS || deed->twice > FACE_BOOKS_TWICE) return false;
    return deed->finish >= FACE_AT_ONCE && deed->finish <= FACE_REQUESTED;
}

static bool deed_says_how_to_ask(const deed_work *work) {
    return deed_is_never(work) || work->deed->served != 0 || deed_letters(work->deed->ask) > 0;
}

static bool deed_open_has_reason(const deed_work *work) {
    const char *reason = work->deed->refusal_open_reason;
    return reason == NULL || deed_letters(reason) > 0;
}

static bool deed_books_with_number(const deed_work *work) {
    return deed_is_never(work) || work->deed->twice != FACE_BOOKS_TWICE || work->deed->numbered != 0;
}

static bool deed_warns(const deed_work *work) {
    return deed_is_never(work) || deed_danger_most(work->deed) != FACE_TYPED_FIRST || deed_letters(work->deed->warning) > 0;
}

static bool deed_sends_exact_ids(const deed_work *work) {
    for (size_t index = 0; index < work->facts->exact_count; index++) {
        const face_deed_exact *exact = &work->facts->exact[index];
        if (deed_is_never(work) || !deed_same(exact->action, work->deed->action)) continue;
        if (!deed_fixes(work->deed, exact->argument)) return false;
    }
    return true;
}

static bool deed_fixed_have_columns(const deed_work *work) {
    for (uint32_t index = 0; index < FACE_FIXED; index++) {
        const face_fixed *fixed = &work->deed->fixed[index];
        if ((fixed->argument == NULL) != (deed_letters(fixed->column) == 0)) return false;
    }
    return true;
}

static bool deed_books_only_asked(const deed_work *work) {
    return work->deed->twice != FACE_BOOKS_TWICE || work->deed->danger != FACE_DONE_AT_ONCE;
}

static bool deed_raise_stands(const face_deed *deed, const face_raise *raise) {
    if (raise->argument == NULL) return raise->danger == 0 && raise->value == NULL;
    if (raise->danger < FACE_ASKED_ONCE || raise->danger > FACE_TYPED_FIRST || raise->danger == deed->danger) return false;
    if (deed->field_count > 0 && deed_field_named(deed, raise->argument) == NULL) return false;
    if (raise->danger > deed->danger) return true;
    return raise->danger == FACE_ASKED_ONCE && deed_same(raise->value, "false");
}

static bool deed_raises_stand(const deed_work *work) {
    for (uint32_t index = 0; index < FACE_RAISES; index++) {
        if (!deed_raise_stands(work->deed, &work->deed->raise[index])) return false;
    }
    return true;
}

static bool deed_for_people(const deed_work *work) {
    const face_deed *deed = work->deed;
    const char *const texts[] = {deed->verb, deed->ask, deed->warning, deed->never_reason};
    for (size_t index = 0; index < sizeof texts / sizeof *texts; index++) {
        if (!face_deed_word_for_people(texts[index])) return false;
    }
    return deed_fields_for_people(work);
}

static bool deed_typed_when_grave(const deed_work *work) {
    return deed_is_never(work) || (deed_danger_most(work->deed) == FACE_TYPED_FIRST) == (deed_letters(work->deed->typed) > 0);
}

static bool deed_undo_served(const deed_work *work) {
    if (work->deed->undo == NULL) return true;
    const face_deed *undo = face_deed_named(work->deeds, work->deed->undo);
    return undo != NULL && undo->danger != FACE_NOT_OFFERED && undo->served >= work->deed->served;
}

static bool deed_state_before(const deed_work *work) {
    return deed_is_never(work) || work->deed->proof_read != NULL || work->deed->twice != FACE_HARMLESS;
}

static bool deed_tried(const deed_work *work) {
    return !deed_is_open(work) || deed_listed(&work->facts->tried, work->deed->action);
}

static bool deed_has_place(const deed_work *work) {
    return !deed_is_open(work) || deed_listed(&work->facts->places, work->deed->action);
}

static const deed_rule deed_rules[] = {
    {.holds = deed_is_a_change, .code = FACE_DEED_NOT_A_CHANGE, .says = "the row names no declared action that changes something"},
    {.holds = deed_shaped, .code = FACE_DEED_BAD_ROW, .says = "verb, danger, twice or finish has no allowed value"},
    {.holds = deed_never_has_reason, .code = FACE_DEED_NEVER_WITHOUT_REASON, .says = "never needs a reason"},
    {.holds = deed_says_how_to_ask, .code = FACE_DEED_NOT_SAID_HOW_TO_ASK, .says = "without a button the row says how to ask"},
    {.holds = deed_open_has_reason, .code = FACE_DEED_OPEN_WITHOUT_REASON, .says = "keeping what a refusal said needs a reason"},
    {.holds = deed_fields_shaped, .code = FACE_DEED_BAD_FIELD, .says = "a field has no allowed value, or stands twice"},
    {.holds = deed_old_values_seen, .code = FACE_DEED_OLD_VALUE_UNSEEN, .says = "a field that clears what is left out needs the old value"},
    {.holds = deed_books_with_number, .code = FACE_DEED_BOOKS_WITHOUT_NUMBER, .says = "what books twice needs a form number"},
    {.holds = deed_warns, .code = FACE_DEED_NO_WARNING, .says = "danger 3 needs a warning written by hand"},
    {.holds = deed_sends_exact_ids, .code = FACE_DEED_ID_NOT_SENT, .says = "the exact id must go along"},
    {.holds = deed_fixed_have_columns, .code = FACE_DEED_FIXED_WITHOUT_COLUMN, .says = "a fixed id has a column"},
    {.holds = deed_books_only_asked, .code = FACE_DEED_BOOKS_UNASKED, .says = "what books twice is never done without a question"},
    {.holds = deed_fields_fit, .code = FACE_DEED_TOO_MANY_FIELDS, .says = "at most 14 fields stand on one part at one time"},
    {.holds = deed_raises_stand, .code = FACE_DEED_RAISE_WRONG, .says = "danger falls only to 1 and only by switching off"},
    {.holds = deed_for_people, .code = FACE_DEED_WORD_NOT_FOR_PEOPLE, .says = "a word of ours stands in words for people"},
    {.holds = deed_money_has_unit, .code = FACE_DEED_MONEY_WITHOUT_UNIT, .says = "a money field says cents or euro"},
    {.holds = deed_typed_when_grave, .code = FACE_DEED_TYPED_WRONG, .says = "a word to type stands exactly at danger 3"},
    {.holds = deed_undo_served, .code = FACE_DEED_UNDO_NOT_SERVED, .says = "the way back is an action that is served"},
    {.holds = deed_state_before, .code = FACE_DEED_NO_STATE_BEFORE, .says = "without a state before, twice is refused or books twice"},
    {.holds = deed_text_stands, .code = FACE_DEED_TEXT_WRONG, .says = "text_of stands exactly at a text field with an old value"},
    {.holds = deed_agrees_with_schema, .code = FACE_DEED_SCHEMA_DIFFERS, .says = "a field differs from what the action takes"},
    {.holds = deed_tried, .code = FACE_DEED_NOT_TRIED, .says = "a served row has a good example"},
    {.holds = deed_has_place, .code = FACE_DEED_NO_PLACE, .says = "a served row has a place where its button stands"},
};

static face_deed_rc deed_broken(face_deed_fault *fault, const char *action, const deed_rule *rule) {
    *fault = (face_deed_fault){.action = action, .says = rule->says, .code = rule->code};
    return rule->code;
}

static face_deed_rc deed_judge(const deed_work *work, face_deed_fault *fault) {
    for (size_t index = 0; index < sizeof deed_rules / sizeof *deed_rules; index++) {
        if (!deed_rules[index].holds(work)) return deed_broken(fault, work->deed->action, &deed_rules[index]);
    }
    return FACE_DEED_SOUND;
}

static face_deed_rc deed_count_rows(const face_deeds *deeds, const face_deed_facts *facts, face_deed_fault *fault) {
    static const deed_rule none = {.code = FACE_DEED_NO_ROW, .says = "an action that changes something has no row"};
    static const deed_rule two = {.code = FACE_DEED_TWO_ROWS, .says = "an action has two rows"};
    for (size_t index = 0; index < facts->action_count; index++) {
        const face_deed_action *action = &facts->actions[index];
        uint32_t rows = deed_rows_of(deeds, action->name);
        if (rows > 1) return deed_broken(fault, action->name, &two);
        if (action->writes && rows == 0) return deed_broken(fault, action->name, &none);
    }
    return FACE_DEED_SOUND;
}

static face_deed_rc deed_judge_looks(const face_deed_facts *facts, face_deed_fault *fault) {
    static const deed_rule changes = {.code = FACE_DEED_LOOK_CHANGES, .says = "a look names an action that changes something"};
    for (size_t index = 0; index < facts->looks.count; index++) {
        const face_deed_action *action = deed_action(facts, facts->looks.rows[index]);
        if (action == NULL || action->writes) return deed_broken(fault, facts->looks.rows[index], &changes);
    }
    return FACE_DEED_SOUND;
}

face_deed_rc face_deeds_check(const face_deeds *deeds, const face_deed_facts *facts, face_deed_fault *fault) {
    face_deed_rc code = deed_count_rows(deeds, facts, fault);
    if (code == FACE_DEED_SOUND) code = deed_judge_looks(facts, fault);
    for (size_t part = 0; part < deeds->part_count; part++) {
        for (size_t row = 0; row < deeds->part_counts[part] && code == FACE_DEED_SOUND; row++) {
            deed_work work = {.deeds = deeds, .facts = facts, .deed = &deeds->parts[part][row]};
            code = deed_judge(&work, fault);
        }
    }
    return code;
}
