#include "systems/money/money/view_money/tests/view_money_bench.h"

void vmb_direct(const money_answered_money *answered, const char *tail, uint32_t tail_bytes, vmb_direct_run *run) {
    vmb_given given = {.fixed = answered, .fixed_bytes = sizeof *answered, .handler = 0, .tail = tail, .tail_bytes = tail_bytes};
    vmb_direct_given(&given, run);
}

void vmb_direct_income(const money_answered_income *answered, vmb_direct_run *run) {
    vmb_given given = {.fixed = answered, .fixed_bytes = sizeof *answered, .handler = 1, .tail = ""};
    vmb_direct_given(&given, run);
}

money_answered_income vmb_income(uint8_t outcome, const char *date) {
    money_answered_income answered = {.call = vmb_answered(MONEY_TOOL_SET_NIGHT_INCOME, outcome).call, .outcome = outcome};
    answered.night = vmb_night(date);
    return answered;
}

bool vmb_income_shows(const money_answered_income *answered) {
    core_str_t text;
    bool is_error = false;
    return vmb_deliver_income(answered) == EVTEST_OK && vmb_rendered(&text, &is_error);
}

bool vmb_income_reply_is(const money_answered_income *answered, const vmb_reply *reply) {
    return vmb_income_shows(answered) && vmb_is_error() == reply->is_error && vmb_text_is(reply->text);
}
