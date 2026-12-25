#include "lib/fmt/designform/src/designform_internal.h"

enum {
    ANALYSIS = 1u << DESIGNFORM_ANALYSIS,
    DESIGN = 1u << DESIGNFORM_DESIGN,
    CARD = 1u << DESIGNFORM_CARD,
    TREE = 1u << DESIGNFORM_TREE,
    SET = 1u << DESIGNFORM_SET,
    RESULT = 1u << DESIGNFORM_RESULT,
    AGREED = ANALYSIS | DESIGN | CARD,
    EVERY = AGREED | TREE | SET | RESULT,
    EXAMPLE_EVENTS = DESIGNFORM_EXAMPLES * DESIGNFORM_EXAMPLE_EVENTS,
    THINGS = 5
};

const char *const designform_kind_words[DESIGNFORM_KINDS] = {"", "analysis", "design", "card", "tree", "set", "result"};

const designform_row designform_rows[DESIGNFORM_WORDS] = {
    [DESIGNFORM_NAME] = {"name", EVERY, MANY, 1, 1, {SLOT_NAME}},
    [DESIGNFORM_GOAL] = {"goal", EVERY, MANY, 1, 1, {SLOT_TEXT}},
    [DESIGNFORM_FROM] = {"from", TREE | RESULT, MANY, 1, 1, {SLOT_HASH}},
    [DESIGNFORM_APP] = {"app", RESULT, MANY, 1, 1, {SLOT_APP}},
    [DESIGNFORM_COMMIT] = {"commit", RESULT, MANY, 1, 1, {SLOT_ID}},
    [DESIGNFORM_TREE_ID] = {"tree", RESULT, MANY, 1, 1, {SLOT_ID}},
    [DESIGNFORM_CHANGES] = {"changes", ANALYSIS, ONE_NAME, THINGS, THINGS, {SLOT_THING, SLOT_ANSWER}},
    [DESIGNFORM_SEEN] = {"seen", ANALYSIS, MANY, 1, 1, {WORD_OUTSIDE, SLOT_ANSWER}},
    [DESIGNFORM_ONE_PERSON] = {"one", ANALYSIS | DESIGN | TREE, MANY, 1, 1, {WORD_PERSON, SLOT_ANSWER, SLOT_REASON}},
    [DESIGNFORM_RELEASE] = {"release", ANALYSIS, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_IN] = {"in", DESIGN, ONE_PAIR, 0, DESIGNFORM_EVENTS, {SLOT_NAME, WORD_FROM, SLOT_OTHER}},
    [DESIGNFORM_OUT] = {"out", DESIGN, ONE_PAIR, 0, DESIGNFORM_EVENTS, {SLOT_NAME, WORD_TO, SLOT_PARTNER}},
    [DESIGNFORM_ON] = {"on", DESIGN, ONE_NAME, 0, DESIGNFORM_EVENTS, {SLOT_NAME, WORD_GIVES, SLOT_LIST}},
    [DESIGNFORM_EVENT] = {"event", DESIGN, ONE_NAME, 0, DESIGNFORM_DRAFTS, {SLOT_NAME, WORD_DRAFT, SLOT_TYPES}},
    [DESIGNFORM_KEEPS] = {"keeps", DESIGN, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_LIMIT] = {"limit", DESIGN, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_CHILD] = {"child", DESIGN, ONE_NAME, 0, DESIGNFORM_CHILDREN, {SLOT_NAME}},
    [DESIGNFORM_MODULE] = {"module", DESIGN, MANY, 0, 1, {SLOT_FOLDER}},
    [DESIGNFORM_OUTSIDE] = {"outside", DESIGN, MANY, 0, DESIGNFORM_INTERFACES, {SLOT_TEXT}},
    [DESIGNFORM_RISK] = {"risk", DESIGN, MANY, 1, 1, {SLOT_RISK, SLOT_TEXT}},
    [DESIGNFORM_SCREEN] = {"screen", DESIGN, ONE_NAME, 0, DESIGNFORM_PLACES, {SLOT_NAME}},
    [DESIGNFORM_SWITCH] = {"switch", DESIGN, MANY, 0, 1, {SLOT_NAME}},
    [DESIGNFORM_SKELETON] = {"skeleton", DESIGN, MANY, 0, 1, {SLOT_END}},
    [DESIGNFORM_FOLDER] = {"folder", ANALYSIS | DESIGN, ONE_NAME, 0, DESIGNFORM_PLACES, {SLOT_FOLDER}},
    [DESIGNFORM_RULE] = {"rule", AGREED, ONE_NAME, 0, DESIGNFORM_RULES, {SLOT_RULE, SLOT_TEXT}},
    [DESIGNFORM_RULE_RESULT] = {"rule", RESULT, ONE_NAME, 0, DESIGNFORM_RULES, {SLOT_RULE, SLOT_CHECKED, SLOT_PROOF}},
    [DESIGNFORM_EXAMPLE] = {"example", AGREED, ONE_NAME, 0, DESIGNFORM_EXAMPLES, {SLOT_EXAMPLE, WORD_FOR, SLOT_OF_RULE}},
    [DESIGNFORM_GIVEN] = {"given", AGREED, MANY, 0, EXAMPLE_EVENTS, {SLOT_NAME, SLOT_VALUES}},
    [DESIGNFORM_WHEN] = {"when", AGREED, MANY, 0, EXAMPLE_EVENTS, {SLOT_NAME, SLOT_VALUES}},
    [DESIGNFORM_THEN] = {"then", AGREED, MANY, 0, EXAMPLE_EVENTS, {SLOT_NAME, SLOT_VALUES}},
    [DESIGNFORM_NEVER] = {"never", AGREED, MANY, 0, EXAMPLE_EVENTS, {SLOT_NAME, SLOT_SOME_VALUES}},
    [DESIGNFORM_WHERE] = {"where", CARD, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_DONE] = {"done", CARD, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_NOT] = {"not", CARD, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_NEEDS] = {"needs", CARD, MANY, 0, DESIGNFORM_NOTES, {SLOT_TEXT}},
    [DESIGNFORM_PART] = {"part", TREE, ONE_NAME, 1, DESIGNFORM_PARTS,
                         {SLOT_NAME, SLOT_HASH, WORD_PARENT, SLOT_PARENT, WORD_RISK, SLOT_RISK, WORD_OUTSIDE, SLOT_OUTSIDE, WORD_SCREEN,
                          SLOT_SCREEN, WORD_SKELETON, SLOT_SKELETON, WORD_GOAL, SLOT_TEXT}},
    [DESIGNFORM_FILE] = {"file", SET, ONE_NAME, 0, DESIGNFORM_FILES, {SLOT_PATH, SLOT_HASH, SLOT_BYTES}},
};

static const char *const choices[SLOT_COUNT][DESIGNFORM_UNKNOWN] = {
    [SLOT_ANSWER] = {"yes", "no", "unknown"},
    [SLOT_CHECKED] = {"checked", "not checked"},
    [SLOT_RISK] = {"low", "high"},
    [SLOT_OUTSIDE] = {"yes", "no"},
    [SLOT_SCREEN] = {"yes", "no"},
    [SLOT_SKELETON] = {"yes", "no"},
    [WORD_PERSON] = {"person"},
    [WORD_OUTSIDE] = {"outside"},
    [WORD_FROM] = {"from"},
    [WORD_TO] = {"to"},
    [WORD_GIVES] = {"gives"},
    [WORD_DRAFT] = {"draft"},
    [WORD_FOR] = {"for"},
    [WORD_PARENT] = {"parent"},
    [WORD_RISK] = {"risk"},
    [WORD_SCREEN] = {"screen"},
    [WORD_SKELETON] = {"skeleton"},
    [WORD_GOAL] = {"goal"},
};

bool designform_fits_kind(const designform_row *row, designform_kind kind) {
    return ((uint32_t)row->kinds >> (uint32_t)kind & 1u) != 0u;
}

const char *designform_choice(uint32_t slot, uint32_t value) {
    return value >= 1u && value <= DESIGNFORM_UNKNOWN ? choices[slot][value - 1u] : NULL;
}

const char *designform_stand_in(uint32_t slot) {
    if (slot == SLOT_PARTNER) return "record";
    return slot == SLOT_PARENT || slot == SLOT_APP ? "none" : NULL;
}

core_str_t *designform_span(designform_line *line, uint32_t slot) {
    if (slot <= SLOT_ID) return &line->name;
    if (slot <= SLOT_OF_RULE) return &line->other;
    return slot <= SLOT_LIST ? &line->text : NULL;
}

uint8_t *designform_mark(designform_line *line, uint32_t slot) {
    if (slot == SLOT_ANSWER || slot == SLOT_CHECKED) return &line->answer;
    if (slot == SLOT_RISK) return &line->risk;
    if (slot == SLOT_OUTSIDE) return &line->outside;
    if (slot == SLOT_SCREEN) return &line->screen;
    return slot == SLOT_SKELETON ? &line->skeleton : NULL;
}

bool designform_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool designform_is_example_event(uint32_t word) {
    return word >= DESIGNFORM_GIVEN && word <= DESIGNFORM_NEVER;
}
