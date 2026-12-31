#include "apps/club/face/tests/invented/invented_calendar_internal.h"

#include <string.h>

#include "lib/rt/evcontract/evcontract.h"

bool invented_calendar_words_valid(invented_words words) {
    return words == INVENTED_SHORT || words == INVENTED_LONG || words == INVENTED_HOSTILE || words == INVENTED_EMPTY ||
           words == INVENTED_FULL;
}

void invented_calendar_fold_into(const ev_module *module, void *state, const ev_head *head, const void *payload) {
    const ev_selector *selector = &module->selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == head->kind) {
            fold->fold(state, head, payload);
            return;
        }
    }
}

void invented_calendar_write_event_id(uint32_t event, uint8_t identity[16]) {
    if (identity == NULL) {
        return;
    }
    memset(identity, 0, 16);
    identity[0] = INVENTED_CALENDAR_EVENT_MARK;
    identity[12] = (event >> 24) & UINT8_MAX;
    identity[13] = (event >> 16) & UINT8_MAX;
    identity[14] = (event >> 8) & UINT8_MAX;
    identity[15] = event & UINT8_MAX;
}

uint32_t invented_calendar_pick_bytes(char *dest, uint32_t capacity, invented_words words, uint32_t *turn) {
    core_buf_t room;
    core_str_t text = {NULL, 0};
    if (capacity < 2u || !core_buf_init(&room, dest, capacity)) {
        return 0;
    }
    if (words == INVENTED_HOSTILE) {
        uint32_t number = (*turn % INVENTED_HOSTILES) + 1u;
        *turn = *turn + 1u;
        text = invented_hostile(number, capacity - 1u, &room);
    } else if (words == INVENTED_LONG) {
        text = invented_sentence(INVENTED_LONG, capacity - 1u, &room);
    }
    return text.len < capacity ? text.len & UINT32_MAX : 0u;
}

uint16_t invented_calendar_copy_field(char *dest, uint32_t capacity, const char *plain) {
    size_t size = strlen(plain);
    if (capacity == 0u) {
        return 0;
    }
    if (size >= capacity) {
        size = capacity - 1u;
    }
    if (size > UINT16_MAX) {
        return 0;
    }
    memcpy(dest, plain, size);
    return size & UINT16_MAX;
}

uint16_t invented_calendar_put_field(const invented_calendar_field *field, invented_words words, uint32_t *turn) {
    if (words == INVENTED_HOSTILE || words == INVENTED_LONG) {
        uint32_t length = invented_calendar_pick_bytes(field->dest, field->capacity, words, turn);
        return length <= UINT16_MAX ? length & UINT16_MAX : 0u;
    }
    return invented_calendar_copy_field(field->dest, field->capacity, field->plain);
}
