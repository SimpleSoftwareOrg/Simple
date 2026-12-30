#include "systems/posting/editorial/post_step/post_step.h"

#include <string.h>

static bool acts(const post_step_facts *facts, uint8_t right) {
    return right == POST_STEP_YES && facts->value[POST_STEP_PLACE] == POST_STEP_PLACE_SAME &&
           facts->value[POST_STEP_NUMBER] == POST_STEP_NUMBER_KNOWN;
}

static uint8_t leaves(const post_step_facts *facts, bool deletes) {
    const uint8_t deletion = facts->value[POST_STEP_DELETION];
    const uint8_t wanted = facts->value[POST_STEP_WANTED];
    if (facts->value[POST_STEP_MESSAGE] != POST_STEP_MESSAGE_ONLINE || wanted == POST_STEP_WANTED_THIS) return POST_STEP_LEAVES_NOT;
    if (deletion == POST_STEP_DELETION_RUNS) return POST_STEP_LEAVES_BY_ITSELF;
    if (deletion != POST_STEP_DELETION_NONE) return POST_STEP_LEAVES_BY_A_PERSON;
    if (deletes && wanted == POST_STEP_WANTED_NEWER && facts->value[POST_STEP_EVENT] == POST_STEP_EVENT_AHEAD) return POST_STEP_LEAVES_BY_ITSELF;
    return POST_STEP_LEAVES_NOT_ASKED;
}

bool post_step_fits(const uint8_t when[POST_STEP_FACTS], const uint8_t value[POST_STEP_FACTS]) {
    for (size_t fact = 0; fact < POST_STEP_FACTS; fact++) {
        if (when[fact] != 0 && (when[fact] & value[fact]) == 0) return false;
    }
    return true;
}

void post_step_values(const post_step_facts *facts, uint8_t value[POST_STEP_FACTS]) {
    const bool changes = acts(facts, facts->value[POST_STEP_CAN_EDIT]);
    const bool deletes = acts(facts, facts->value[POST_STEP_CAN_DELETE]);
    memcpy(value, facts->value, sizeof facts->value);
    value[POST_STEP_CHANGES] = changes ? POST_STEP_YES : POST_STEP_NO;
    value[POST_STEP_DELETES] = deletes ? POST_STEP_YES : POST_STEP_NO;
    value[POST_STEP_LEAVES] = leaves(facts, deletes);
}

const post_step_row *post_step_of(const post_step_facts *facts) {
    uint8_t value[POST_STEP_FACTS];
    size_t count = 0;
    const post_step_row *rows = post_step_rows(&count);
    post_step_values(facts, value);
    for (size_t index = 0; index < count; index++) {
        if (post_step_fits(rows[index].when, value)) return &rows[index];
    }
    return NULL;
}
