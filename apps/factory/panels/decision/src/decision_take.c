#include "apps/factory/panels/decision/src/decision_internal.h"

#include <string.h>

static decision_told take_refuse(decision_order *order, const char *words) {
    decision_set_sentence(order->sentence, words);
    return DECISION_REFUSED;
}

static decision_told take_too_long(decision_order *order, size_t extra_bytes) {
    core_buf_t line;
    order->extra = extra_bytes;
    if (core_buf_init(&line, order->sentence, DECISION_SENTENCE_MOST)) {
        decision_put(&line, "The note is ");
        core_buf_put_u64(&line, order->extra);
        decision_put(&line, order->extra == 1 ? " byte too long." : " bytes too long.");
    }
    return DECISION_REFUSED;
}

static bool take_allowed(const decision_facts *now, decision_action action) {
    switch (action) {
        case DECISION_PUBLISH:
            return (now->can & PANEL_CAN_PUBLISH) != 0;
        case DECISION_RETRY:
            return (now->can & PANEL_CAN_RETRY) != 0 && now->kind == PANEL_ENTRY_FAILED;
        case DECISION_SEND_BACK:
            return (now->can & PANEL_CAN_SEND_BACK) != 0;
        case DECISION_DISCARD:
            return (now->can & PANEL_CAN_DISCARD) != 0;
        default:
            return false;
    }
}

static void take_fill(decision_order *order, const decision_facts *now, decision_action action) {
    order->run = now->run;
    memcpy(order->digest, now->change.digest, PANEL_DIGEST_BYTES);
    order->action = action;
}

static decision_told take_send_back(const decision_facts *now, const decision_press *press, decision_order *order) {
    if (core_str_trim(press->note).len == 0) return take_refuse(order, "Write what should change.");
    if (press->note.len > DECISION_NOTE_MOST) return take_too_long(order, press->note.len - DECISION_NOTE_MOST);
    take_fill(order, now, DECISION_SEND_BACK);
    order->note = press->note;
    return DECISION_ORDERED;
}

static decision_told take_confirmed(const decision_facts *now, const decision_press *press, decision_order *order) {
    if (press->action == DECISION_PUBLISH && !decision_all_opened(now)) {
        return take_refuse(order, "Open every part of the change first.");
    }
    if (!press->agreed) return DECISION_OPEN_QUESTION;
    take_fill(order, now, press->action);
    return DECISION_ORDERED;
}

decision_told decision_take(const decision_facts *now, const decision_press *press, decision_order *order) {
    if (order == NULL) return DECISION_REFUSED;
    memset(order, 0, sizeof *order);
    if (press == NULL || !decision_sound(now)) return take_refuse(order, "This decision cannot be used.");
    if (press->run != now->run || !decision_digest_same(press->digest, now->change.digest)) {
        return take_refuse(order, "There is a newer one. Look at it first.");
    }
    if (!take_allowed(now, press->action)) return take_refuse(order, "This is not possible any more.");
    if (press->action == DECISION_PUBLISH || press->action == DECISION_DISCARD) return take_confirmed(now, press, order);
    if (press->action == DECISION_SEND_BACK) return take_send_back(now, press, order);
    take_fill(order, now, DECISION_RETRY);
    return DECISION_ORDERED;
}
