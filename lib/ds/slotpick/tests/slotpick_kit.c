#include "lib/ds/slotpick/tests/slotpick_kit.h"

#include <string.h>

slotpick_digest slotpick_kit_digest(uint8_t mark) {
    slotpick_digest digest;
    memset(digest.bytes, mark, sizeof digest.bytes);
    return digest;
}

void slotpick_kit_begin(slotpick_kit_case *given) {
    memset(given, 0, sizeof *given);
    given->question.project = SLOTPICK_KIT_NORTH;
    given->question.engine = slotpick_kit_digest(1);
    given->question.tree = slotpick_kit_digest(99);
    given->question.modes = 1;
    given->question.trust_group = 1;
    given->question.now_s = 10000;
    given->question.use = SLOTPICK_LOOK;
}

slotpick_slot *slotpick_kit_add(slotpick_kit_case *given, slotpick_kit_project project, uint64_t used_s) {
    slotpick_slot *slot = &given->slots[given->count++];
    *slot = (slotpick_slot){.project = project, .modes = 1, .trust_group = 1, .used_s = used_s};
    slot->engine = slotpick_kit_digest(1);
    slot->tree = slotpick_kit_digest(7);
    return slot;
}

slotpick_answer slotpick_kit_ask(const slotpick_kit_case *given) {
    slotpick_table table = {given->count == 0 ? NULL : given->slots, given->count};
    return slotpick_choose(&table, &given->question);
}

bool slotpick_kit_says(const slotpick_kit_case *given, slotpick_kind kind, slotpick_reason reason, uint32_t slot) {
    slotpick_answer answer = slotpick_kit_ask(given);
    return answer.kind == kind && answer.reason == reason && answer.slot == slot;
}
