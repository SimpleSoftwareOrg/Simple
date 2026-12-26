#include "lib/sim/tillsim/tests/tillsim_kit.h"

enum { NO_ANSWER = 255, CALL_GAP_MS = 400, PRICE_CENTS = 800 };

tillsim tillsim_kit_till;
int64_t tillsim_kit_now_ms;

void tillsim_kit_begin(void) {
    tillsim_init(&tillsim_kit_till, 71);
    tillsim_kit_now_ms = 1000000;
}

tillsim_answer tillsim_kit_call(const tillsim_call *call) {
    tillsim_answer answer = {.result = NO_ANSWER};
    uint32_t number = tillsim_ask(&tillsim_kit_till, tillsim_kit_now_ms, call);
    tillsim_kit_now_ms += CALL_GAP_MS;
    if (number == 0 || !tillsim_take(&tillsim_kit_till, tillsim_kit_now_ms, &answer) || answer.call != number) {
        return (tillsim_answer){.result = NO_ANSWER};
    }
    return answer;
}

uint32_t tillsim_kit_open(void) {
    tillsim_call call = {.act = TILLSIM_OPEN, .reference = TILLSIM_KIT_REFERENCE, .seller = TILLSIM_KIT_SELLER};
    return tillsim_kit_call(&call).sale;
}

tillsim_answer tillsim_kit_add(uint32_t sale, int32_t price_cents, uint16_t pieces, uint8_t percent_off) {
    tillsim_call call = {.act = TILLSIM_ADD, .sale = sale, .price_cents = price_cents, .pieces = pieces, .percent_off = percent_off,
                         .product = 11};
    return tillsim_kit_call(&call);
}

tillsim_answer tillsim_kit_close(uint32_t sale, uint8_t way) {
    tillsim_call call = {.act = TILLSIM_CLOSE, .sale = sale, .way = way};
    return tillsim_kit_call(&call);
}

tillsim_answer tillsim_kit_look(uint32_t sale) {
    tillsim_call call = {.act = TILLSIM_LOOK, .sale = sale};
    return tillsim_kit_call(&call);
}

tillsim_answer tillsim_kit_search(uint32_t reference, bool all_states) {
    tillsim_call call = {.act = TILLSIM_LOOK, .reference = reference, .all_states = all_states};
    return tillsim_kit_call(&call);
}

uint32_t tillsim_kit_filled(void) {
    uint32_t sale = tillsim_kit_open();
    return tillsim_kit_add(sale, PRICE_CENTS, 1, 0).result == TILLSIM_DONE ? sale : 0;
}

uint32_t tillsim_kit_answers_until(int64_t end_ms) {
    tillsim_answer answer = {0};
    uint32_t answers = 0;
    while (tillsim_take(&tillsim_kit_till, end_ms, &answer)) answers++;
    if (end_ms > tillsim_kit_now_ms) tillsim_kit_now_ms = end_ms;
    return answers;
}
