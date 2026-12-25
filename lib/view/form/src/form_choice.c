#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_text.h"

static const char choice_unknown[] = "Please choose again.";

static bool choice_find(core_str_t typed, const form_choice_rule *rule, uint8_t *found) {
    for (uint8_t index = 0; index < rule->count && index < FORM_CHOICES_MOST; index++) {
        if (core_str_eq(typed, core_str_from_cstr(rule->sent[index]))) {
            *found = index;
            return true;
        }
    }
    return false;
}

static form_rc choice_none(const form_choice_rule *rule, form_sentence *said) {
    return rule->required ? form_fault(said, "Please fill this in.") : FORM_EMPTY;
}

form_rc form_read_choice(core_str_t typed, const form_choice_rule *rule, uint8_t *picked, form_sentence *said) {
    said->text[0] = '\0';
    if (typed.len == 0) return choice_none(rule, said);
    return choice_find(typed, rule, picked) ? FORM_READ : form_fault(said, choice_unknown);
}

form_rc form_read_choices(const form_picked *typed, const form_choice_rule *rule, uint16_t *mask, form_sentence *said) {
    uint32_t found = 0;
    said->text[0] = '\0';
    if (typed->count == 0) return choice_none(rule, said);
    if (typed->count > FORM_CHOICES_MOST) return form_fault(said, choice_unknown);
    for (uint8_t item = 0; item < typed->count; item++) {
        uint8_t index = 0;
        if (!choice_find(typed->items[item], rule, &index)) return form_fault(said, choice_unknown);
        found |= UINT32_C(1) << index;
    }
    if (found > UINT16_MAX) return form_fault(said, choice_unknown);
    *mask = (uint16_t)found;
    return FORM_READ;
}

form_rc form_read_yes(core_str_t typed, bool *yes, form_sentence *said) {
    bool truth = core_str_eq(typed, core_str_from_cstr("true"));
    said->text[0] = '\0';
    if (!truth && !core_str_eq(typed, core_str_from_cstr("false"))) return form_fault(said, choice_unknown);
    *yes = truth;
    return FORM_READ;
}
