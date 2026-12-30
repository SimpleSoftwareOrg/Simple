#include <stdint.h>
#include <string.h>

#include "lib/ds/landdoor/landdoor.h"
#include "lib/ds/landdoor/src/landdoor_internal.h"

static uint32_t index_of(const landdoor *door, const uint8_t *question) {
    uint32_t index = 0;
    while (index < door->count && memcmp(door->answers[index].question, question, LANDDOOR_QUESTION_BYTES) != 0) index++;
    return index;
}

landdoor_rc landdoor_withdraw(landdoor *door, const landdoor_fact *fact) {
    landdoor_withdrawn *answer;
    if (index_of(door, fact->question) != door->count) return LANDDOOR_ALREADY_SO;
    if (door->count == LANDDOOR_ANSWERS) {
        if (door->unnamed != 0) return LANDDOOR_ALREADY_SO;
        door->unnamed = 1;
        return LANDDOOR_APPLIED;
    }
    answer = &door->answers[door->count];
    memcpy(answer->question, fact->question, sizeof answer->question);
    answer->since_s = fact->time_s;
    door->count++;
    return LANDDOOR_APPLIED;
}

landdoor_rc landdoor_prove_again(landdoor *door, const landdoor_fact *fact) {
    uint32_t index = index_of(door, fact->question);
    if (index == door->count) return LANDDOOR_NO_SUCH_ANSWER;
    if (!fact->fresh) return LANDDOOR_NOT_FRESH;
    if (!fact->green) return LANDDOOR_NOT_GREEN;
    door->count--;
    memmove(&door->answers[index], &door->answers[index + 1u], (door->count - index) * sizeof door->answers[0]);
    return LANDDOOR_APPLIED;
}
