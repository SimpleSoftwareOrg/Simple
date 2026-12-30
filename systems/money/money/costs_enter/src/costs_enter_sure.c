#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

void costs_enter_put_events(costs_enter_call *call) {
    const costs_night_scratch *night = &call->room->night;
    core_buf_t *text = call->work.text;
    if (call->how != MONEY_COSTS_PER_PERSON_EVENT) return;
    costs_words_text(text, " On ");
    costs_words_day(text, call->at_source ? call->moved_from : call->night);
    if (night->n_events == 0) {
        costs_words_text(text, " there is no event now.");
        return;
    }
    costs_words_text(text, " there is now:");
    for (uint32_t index = 0; index < night->n_events; index++) costs_enter_choice(call, night->events[index].event);
}

static bool refuse_unnamed(costs_enter_call *call, const char *argument, const uint8_t event[MONEY_COSTS_ID_BYTES]) {
    costs_ask_refuse(&call->work, "confirm needs ");
    costs_words_text(call->work.text, argument);
    costs_words_text(call->work.text, ", the 8 digits the look before gave. There is now:");
    costs_enter_choice(call, event);
    costs_words_text(call->work.text, "\nLook again without confirm. Nothing changed.");
    return false;
}

bool costs_enter_sure(costs_enter_call *call) {
    if (call->how != MONEY_COSTS_PER_PERSON_EVENT) return true;
    if (!costs_enter_digits_are(call->said.event, call->event_given)) return refuse_unnamed(call, "event", call->said.event);
    if (!call->moved || costs_enter_digits_are(call->old->said.event, call->moved_event)) return true;
    return refuse_unnamed(call, "moved_event", call->old->said.event);
}
