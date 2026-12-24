#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

typedef struct loose_place {
    size_t text;
    size_t term;
} loose_place;

static size_t one_wide_sign_end(rules_span text, size_t offset, bool wanted) {
    bool wide = false;
    return wanted ? offset + rules_sign_at(text, offset, &wide) : offset;
}

static bool pass_signs(rules_span text, rules_span term, loose_place *at) {
    const rules_signs asked = rules_signs_from(term, at->term);
    if (!asked.any) {
        at->text = at->term == 0 ? at->text : rules_narrow_skip(text, at->text);
        return true;
    }
    const rules_signs found = rules_signs_from(text, at->text);
    if (asked.wide && !found.any) return false;
    at->term = asked.end;
    at->text = asked.end < term.length ? found.end : one_wide_sign_end(text, at->text, asked.wide);
    return true;
}

static bool same_letter(rules_span text, rules_span term, loose_place *at) {
    uint32_t text_cp = 0;
    uint32_t term_cp = 0;
    size_t term_width = rules_utf8_next(term.bytes, term.length, at->term, &term_cp);
    size_t text_width = rules_utf8_next(text.bytes, text.length, at->text, &text_cp);
    if (term_width == 0 || text_width == 0 || rules_fold_cp(text_cp) != rules_fold_cp(term_cp)) return false;
    at->term += term_width;
    at->text += text_width;
    return true;
}

bool rules_loose_term_at(rules_span text, size_t start, rules_span term, size_t *out_end) {
    loose_place at = {.text = start};
    size_t letters = 0;
    while (at.term < term.length) {
        if (!pass_signs(text, term, &at)) return false;
        if (at.term >= term.length) break;
        if (!same_letter(text, term, &at)) return false;
        letters += 1u;
    }
    *out_end = at.text;
    return letters > 0;
}
