#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static bool judge_item(const rules_state *state, uint8_t channel, const posting_outgoing_item *item,
                       rules_text_answer *answer) {
    const rules_post_text_req request = {.bytes = (const uint8_t *)item->value.ptr, .length = item->value.len, .channel = channel};
    rules_check_post_text(state, &request, answer);
    return answer->allowed != 1u;
}

static void say_field(posting_outgoing_refusal *out, const posting_outgoing_item *item, const rules_text_answer *answer) {
    const bool is_price = answer->reason == RULES_REFUSE_PRICE;
    if (!is_price && answer->reason != RULES_REFUSE_RESTRICTED_TERM) return;
    out->field = item->field;
    out->is_price = is_price ? 1u : 0u;
    if (answer->match_offset > item->value.len || answer->match_len > item->value.len - answer->match_offset) return;
    posting_outgoing_quote(out, (core_str_t){item->value.ptr + answer->match_offset, answer->match_len});
}

uint8_t rules_judge_outgoing(const rules_state *state, uint8_t channel, const posting_outgoing_list *list,
                             posting_outgoing_refusal *out) {
    rules_text_answer answer;
    *out = (posting_outgoing_refusal){0};
    for (uint32_t index = 0; index < list->count; index++) {
        if (!judge_item(state, channel, &list->items[index], &answer)) continue;
        say_field(out, &list->items[index], &answer);
        return answer.reason;
    }
    if (list->has_ticket_price == 0 || !rules_forbids_prices(state, channel)) return RULES_OK;
    *out = (posting_outgoing_refusal){.field = POSTING_OUTGOING_TICKET_PRICE, .is_price = 1u};
    return RULES_REFUSE_PRICE;
}
