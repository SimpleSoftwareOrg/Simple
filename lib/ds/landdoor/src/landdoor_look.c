#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/src/landdoor_internal.h"

static const landdoor_reason reasons[] = {
    LANDDOOR_OTHER_WRITER,
    LANDDOOR_OLD_NUMBER,
    LANDDOOR_ONE_COPY,
    LANDDOOR_WRONG_TREE,
    LANDDOOR_ANSWER_WITHDRAWN,
    LANDDOOR_STOPPED,
    LANDDOOR_GOOD_BEHIND,
};

bool landdoor_must_be_told(uint32_t reason) {
    return reason == LANDDOOR_OTHER_WRITER || reason == LANDDOOR_ONE_COPY;
}

bool landdoor_stands(const landdoor *door, uint32_t reason) {
    landdoor_word word = door->rows[reason].word;
    return word == LANDDOOR_HOLDS || (word == LANDDOOR_NOT_TOLD && landdoor_must_be_told(reason));
}

void landdoor_look(const landdoor *door, landdoor_view *view) {
    *view = (landdoor_view){.way = LANDDOOR_OPEN};
    for (uint32_t index = 0; index < sizeof reasons / sizeof reasons[0]; index++) {
        landdoor_reason reason = reasons[index];
        const landdoor_row *row = &door->rows[reason];
        if (!landdoor_stands(door, reason)) continue;
        view->held[view->count] = (landdoor_held){reason, row->word, row->since_s};
        view->count++;
        if (reason != LANDDOOR_GOOD_BEHIND) view->way = LANDDOOR_SHUT;
        if (view->way == LANDDOOR_OPEN) view->way = LANDDOOR_ONLY_REPAIRS;
    }
}
